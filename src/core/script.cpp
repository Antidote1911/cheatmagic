#include "i18n.hpp"
#include "script.hpp"

#include "process.hpp"
#include "types.hpp"

#include <algorithm>
#include <cstring>
#include <sstream>

namespace cm {

std::vector<uint64_t> aobScan(const Process& proc, const std::string& patternText, uint64_t start, uint64_t end,
                              size_t limit, bool executableOnly)
{
    std::vector<uint64_t> out;
    auto pat = parsePattern(patternText);
    if (!pat || !proc.isOpen()) return out;
    const size_t n = pat->size();
    long fi = -1;
    for (size_t i = 0; i < n; ++i)
        if (pat->mask[i] == 0xFF) {
            fi = static_cast<long>(i);
            break;
        }
    auto matchAt = [&](const uint8_t* p) {
        for (size_t i = 0; i < n; ++i)
            if ((p[i] & pat->mask[i]) != (pat->bytes[i] & pat->mask[i])) return false;
        return true;
    };
    constexpr uint64_t kPiece = 4ull << 20;
    std::vector<uint8_t> buf;
    for (auto& r : proc.regions()) {
        if (!r.readable) continue;
        if (executableOnly && !r.executable) continue;
        if (r.file.rfind("/dev/", 0) == 0) continue;
        uint64_t b = std::max(r.base, start), e = std::min(r.end(), end);
        for (uint64_t a = b; a < e; a += kPiece) {
            size_t len = static_cast<size_t>(std::min<uint64_t>(kPiece, e - a));
            buf.resize(len + n - 1);
            size_t got = proc.read(a, buf.data(), buf.size());
            if (got < n) continue;
            size_t last = std::min(len, got - n + 1);
            const uint8_t* d = buf.data();
            if (fi >= 0) {
                size_t off = 0;
                while (off < last) {
                    auto* hit = static_cast<const uint8_t*>(std::memchr(d + off + fi, pat->bytes[fi], last - off));
                    if (!hit) break;
                    size_t cand = static_cast<size_t>(hit - d) - fi;
                    if (cand >= last) break;
                    if (matchAt(d + cand)) {
                        out.push_back(a + cand);
                        if (out.size() >= limit) return out;
                    }
                    off = cand + 1;
                }
            } else {
                for (size_t off = 0; off < last; ++off)
                    if (matchAt(d + off)) {
                        out.push_back(a + off);
                        if (out.size() >= limit) return out;
                    }
            }
        }
    }
    return out;
}

namespace {

std::string stripComments(const std::string& s)
{
    std::string out;
    out.reserve(s.size());
    bool inBrace = false;
    for (size_t i = 0; i < s.size(); ++i) {
        char c = s[i];
        if (inBrace) {
            if (c == '}') inBrace = false;
            else if (c == '\n') out.push_back('\n');
            continue;
        }
        if (c == '{') {
            inBrace = true;
            continue;
        }
        if (c == '/' && i + 1 < s.size() && s[i + 1] == '/') {
            while (i < s.size() && s[i] != '\n') ++i;
            out.push_back('\n');
            continue;
        }
        out.push_back(c);
    }
    return out;
}

std::vector<std::string> splitArgs(const std::string& s)
{
    std::vector<std::string> out;
    int depth = 0;
    std::string cur;
    for (char c : s) {
        if (c == '[' || c == '(') ++depth;
        if (c == ']' || c == ')') --depth;
        if (c == ',' && depth == 0) {
            out.push_back(trim(cur));
            cur.clear();
        } else {
            cur.push_back(c);
        }
    }
    if (!trim(cur).empty() || !out.empty()) out.push_back(trim(cur));
    return out;
}

struct Write {
    uint64_t address;
    std::vector<uint8_t> bytes;
};

struct Plan {
    std::vector<Write> writes;
    std::vector<std::string> registerSyms, unregisterSyms;
    SymbolMap symbols;
};

bool buildPlan(Process& proc, const std::string& script, bool enable, const ScriptState& state, Plan& plan,
               std::string* error)
{
    std::istringstream in(stripComments(script));
    std::string raw;
    int lineNo = 0;
    bool hasSections = false;
    std::vector<std::pair<int, std::string>> enableLines, disableLines, *target = &enableLines;
    while (std::getline(in, raw)) {
        ++lineNo;
        std::string line = trim(raw);
        if (line.empty()) continue;
        if (iequals(line, "[ENABLE]")) {
            hasSections = true;
            target = &enableLines;
            continue;
        }
        if (iequals(line, "[DISABLE]")) {
            hasSections = true;
            target = &disableLines;
            continue;
        }
        target->emplace_back(lineNo, line);
    }
    (void)hasSections;
    const auto& lines = enable ? enableLines : disableLines;
    plan.symbols = state.symbols;
    uint64_t cur = 0;
    bool haveCur = false;

    auto err = [&](int ln, const std::string& msg) {
        if (error) *error = "Ligne " + std::to_string(ln) + " : " + msg;
        return false;
    };
    auto eval = [&](int ln, const std::string& e, uint64_t& out) {
        std::string ee;
        auto v = evaluateAddress(&proc, e, &ee, &plan.symbols);
        if (!v) return err(ln, ee);
        out = *v;
        return true;
    };
    auto emit = [&](int ln, std::vector<uint8_t> bytes) {
        if (!haveCur) return err(ln, "aucune adresse courante (écrivez « adresse: » avant)");
        plan.writes.push_back({cur, bytes});
        cur += bytes.size();
        return true;
    };

    for (auto& [ln, line] : lines) {
        if (line.back() == ':') {
            uint64_t a;
            if (!eval(ln, line.substr(0, line.size() - 1), a)) return false;
            cur = a;
            haveCur = true;
            continue;
        }
        size_t paren = line.find('(');
        size_t space = line.find_first_of(" \t");
        size_t cut = std::min(paren, space);
        std::string cmd = toLower(trim(line.substr(0, cut)));
        std::string rest = cut == std::string::npos ? "" : trim(line.substr(cut));
        std::vector<std::string> args;
        if (!rest.empty() && rest.front() == '(') {
            auto close = rest.rfind(')');
            if (close == std::string::npos) return err(ln, "')' manquante");
            args = splitArgs(rest.substr(1, close - 1));
        }

        if (cmd == "define") {
            if (args.size() != 2) return err(ln, "define(nom, valeur)");
            uint64_t v;
            if (!eval(ln, args[1], v)) return false;
            plan.symbols[toLower(args[0])] = v;
        } else if (cmd == "aobscan" || cmd == "aobscanmodule" || cmd == "aobscanregion") {
            uint64_t s = 0, e = ~0ull;
            std::string pattern;
            if (cmd == "aobscan") {
                if (args.size() != 2) return err(ln, "aobscan(nom, motif)");
                pattern = args[1];
            } else if (cmd == "aobscanmodule") {
                if (args.size() != 3) return err(ln, "aobscanmodule(nom, module, motif)");
                auto m = proc.findModule(args[1]);
                if (!m) return err(ln, T("module introuvable : ") + args[1]);
                s = m->base;
                e = m->end();
                pattern = args[2];
            } else {
                if (args.size() != 4) return err(ln, "aobscanregion(nom, début, fin, motif)");
                if (!eval(ln, args[1], s) || !eval(ln, args[2], e)) return false;
                pattern = args[3];
            }
            if (!parsePattern(pattern)) return err(ln, T("motif invalide : ") + pattern);
            auto hits = aobScan(proc, pattern, s, e, 1);
            if (hits.empty()) return err(ln, T("motif introuvable : ") + pattern + T(" (jeu mis à jour ou script déjà actif ?)"));
            plan.symbols[toLower(args[0])] = hits[0];
        } else if (cmd == "registersymbol") {
            for (auto& a : args) plan.registerSyms.push_back(a);
        } else if (cmd == "unregistersymbol") {
            for (auto& a : args) plan.unregisterSyms.push_back(a);
        } else if (cmd == "label" || cmd == "fullaccess" || cmd == "globalalloc" || cmd == "dealloc") {
            // sans effet ici
        } else if (cmd == "alloc") {
            return err(ln, T("alloc() n'est pas encore supporté (injection de code prévue avec l'assembleur)"));
        } else if (cmd == "db") {
            auto p = parsePattern(rest);
            if (!p) return err(ln, T("octets invalides : ") + rest);
            for (auto m : p->mask)
                if (m != 0xFF) return err(ln, T("pas de joker dans db"));
            if (!emit(ln, p->bytes)) return false;
        } else if (cmd == "dw" || cmd == "dd" || cmd == "dq") {
            size_t size = cmd == "dw" ? 2 : cmd == "dd" ? 4 : 8;
            std::vector<uint8_t> bytes;
            for (auto& a : splitArgs(rest)) {
                std::vector<uint8_t> v(size);
                std::string t = a;
                if (toLower(t).rfind("(float)", 0) == 0) {
                    auto d = parseDouble(t.substr(7));
                    if (!d || size != 4) return err(ln, "(float) attend dd et un nombre");
                    float f = static_cast<float>(*d);
                    std::memcpy(v.data(), &f, 4);
                } else if (toLower(t).rfind("(double)", 0) == 0) {
                    auto d = parseDouble(t.substr(8));
                    if (!d || size != 8) return err(ln, "(double) attend dq et un nombre");
                    std::memcpy(v.data(), &*d, 8);
                } else {
                    uint64_t x;
                    if (!eval(ln, t, x)) return false;
                    std::memcpy(v.data(), &x, size);
                }
                bytes.insert(bytes.end(), v.begin(), v.end());
            }
            if (!emit(ln, bytes)) return false;
        } else if (cmd == "nop") {
            size_t count = 1;
            if (!rest.empty()) {
                auto c = parseInt(rest, true);
                if (!c || *c <= 0 || *c > 4096) return err(ln, T("nombre de NOP invalide"));
                count = static_cast<size_t>(*c);
            }
            if (!emit(ln, std::vector<uint8_t>(count, 0x90))) return false;
        } else if (cmd == "readmem") {
            if (args.size() != 2) return err(ln, "readmem(adresse, taille)");
            uint64_t a, n;
            if (!eval(ln, args[0], a) || !eval(ln, args[1], n)) return false;
            std::vector<uint8_t> b(static_cast<size_t>(n));
            if (!proc.readExact(a, b.data(), b.size())) return err(ln, T("lecture impossible en ") + hexAddress(a));
            if (!emit(ln, b)) return false;
        } else {
            return err(ln, T("instruction non supportée : « ") + line +
                               T(" » (l'assembleur x86 n'est pas encore intégré : utilisez db/nop/dd)"));
        }
    }
    return true;
}

} // namespace

bool PatchScript::check(Process& proc, const std::string& script, std::string* error)
{
    ScriptState st;
    Plan plan;
    return buildPlan(proc, script, true, st, plan, error);
}

bool PatchScript::run(Process& proc, const std::string& script, bool enable, ScriptState& state, std::string* error)
{
    if (!proc.isOpen()) {
        if (error) *error = T("Aucun processus ouvert.");
        return false;
    }
    Plan plan;
    if (!buildPlan(proc, script, enable, state, plan, error)) return false;

    if (enable) {
        std::vector<std::pair<uint64_t, std::vector<uint8_t>>> backup;
        for (auto& w : plan.writes) {
            std::vector<uint8_t> orig(w.bytes.size());
            if (!proc.readExact(w.address, orig.data(), orig.size())) {
                if (error) *error = T("Adresse illisible : ") + hexAddress(w.address);
                return false;
            }
            backup.emplace_back(w.address, std::move(orig));
        }
        for (size_t i = 0; i < plan.writes.size(); ++i) {
            if (!proc.write(plan.writes[i].address, plan.writes[i].bytes)) {
                // Annule les écritures déjà faites.
                for (size_t k = i; k-- > 0;) proc.write(backup[k].first, backup[k].second);
                if (error) *error = T("Écriture impossible en ") + hexAddress(plan.writes[i].address);
                return false;
            }
        }
        state.backup = std::move(backup);
        state.enabled = true;
    } else {
        if (plan.writes.empty()) {
            for (auto it = state.backup.rbegin(); it != state.backup.rend(); ++it) proc.write(it->first, it->second);
        } else {
            for (auto& w : plan.writes)
                if (!proc.write(w.address, w.bytes)) {
                    if (error) *error = T("Écriture impossible en ") + hexAddress(w.address);
                    return false;
                }
        }
        state.backup.clear();
        state.enabled = false;
    }
    for (auto& s : plan.registerSyms) {
        auto it = plan.symbols.find(toLower(s));
        if (it != plan.symbols.end()) proc.registerSymbol(s, it->second);
    }
    for (auto& s : plan.unregisterSyms) proc.unregisterSymbol(s);
    state.symbols = enable ? plan.symbols : SymbolMap{};
    return true;
}

std::string PatchScript::templateScript(const std::string& address)
{
    return "[ENABLE]\n"
           "// Exemple : remplacer une instruction par des NOP\n"
           "// aobscanmodule(INJECT, game.exe, 29 83 ?? ?? 00 00)\n"
           "// INJECT:\n"
           "//   nop 6\n" +
           address +
           ":\n"
           "  db 90 90\n"
           "\n"
           "[DISABLE]\n"
           "// Laisser vide : les octets d'origine sont restaurés automatiquement.\n";
}

} // namespace cm
