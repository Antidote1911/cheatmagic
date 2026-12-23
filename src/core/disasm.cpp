#include "i18n.hpp"
#include "disasm.hpp"

#include "process.hpp"
#include "script.hpp"
#include "types.hpp"
#include "watcher.hpp"

#include <algorithm>
#include <map>

#ifdef CM_HAVE_CAPSTONE
#include <capstone/capstone.h>
#endif

namespace cm {

#ifdef CM_HAVE_CAPSTONE

namespace {
struct Handle {
    csh h = 0;
    bool ok = false;
    explicit Handle(bool is64)
    {
        ok = cs_open(CS_ARCH_X86, is64 ? CS_MODE_64 : CS_MODE_32, &h) == CS_ERR_OK;
        if (ok) cs_option(h, CS_OPT_DETAIL, CS_OPT_ON);
    }
    ~Handle()
    {
        if (ok) cs_close(&h);
    }
};
} // namespace

bool disassemblerAvailable() { return true; }

std::vector<Instruction> disassemble(const uint8_t* data, size_t len, uint64_t address, bool is64, size_t maxCount)
{
    std::vector<Instruction> out;
    thread_local Handle h64(true), h32(false);
    Handle& h = is64 ? h64 : h32;
    if (!h.ok) return out;
    cs_insn* insn = cs_malloc(h.h);
    const uint8_t* code = data;
    size_t size = len;
    uint64_t addr = address;
    while (out.size() < maxCount && size > 0) {
        if (!cs_disasm_iter(h.h, &code, &size, &addr, insn)) {
            // Octet non décodable : affiché comme "db".
            Instruction bad;
            bad.address = addr;
            bad.bytes = {*code};
            bad.mnemonic = "db";
            bad.operands = toHex(code, 1);
            out.push_back(bad);
            ++code;
            --size;
            ++addr;
            continue;
        }
        Instruction i;
        i.address = insn->address;
        i.bytes.assign(insn->bytes, insn->bytes + insn->size);
        i.mnemonic = insn->mnemonic;
        i.operands = insn->op_str;
        if (insn->detail) {
            const auto& x = insn->detail->x86;
            i.dispOffset = x.encoding.disp_offset;
            i.dispSize = x.encoding.disp_size;
            i.immOffset = x.encoding.imm_offset;
            i.immSize = x.encoding.imm_size;
            for (uint8_t g = 0; g < insn->detail->groups_count; ++g) {
                auto grp = insn->detail->groups[g];
                if (grp == CS_GRP_BRANCH_RELATIVE) i.relativeBranch = true;
                if (grp == CS_GRP_JUMP) i.isJump = true;
                if (grp == CS_GRP_CALL) i.isCall = true;
                if (grp == CS_GRP_RET) i.isRet = true;
            }
            auto family = [&](unsigned reg) -> uint8_t {
                if (reg == X86_REG_INVALID) return kNoReg;
                int f = registerFamily(cs_reg_name(h.h, reg));
                return f < 0 ? kNoReg : static_cast<uint8_t>(f);
            };
            for (uint8_t k = 0; k < x.op_count; ++k) {
                const auto& op = x.operands[k];
                if (op.type == X86_OP_IMM && (i.isJump || i.isCall) && i.relativeBranch)
                    i.target = static_cast<uint64_t>(op.imm) & (is64 ? ~0ull : 0xFFFFFFFFull);
                if (op.type == X86_OP_MEM && !i.mem.present) {
                    i.mem.present = true;
                    i.mem.base = family(op.mem.base);
                    i.mem.index = family(op.mem.index);
                    i.mem.scale = static_cast<uint8_t>(op.mem.scale);
                    i.mem.disp = op.mem.disp;
                    i.mem.size = op.size;
                    i.mem.segment = op.mem.segment == X86_REG_FS || op.mem.segment == X86_REG_GS;
                    // lea ne lit pas la mémoire : l'adresse calculée reste utile, la taille non.
                    if (insn->id == X86_INS_LEA) i.mem.size = 0;
                }
            }
        }
        out.push_back(std::move(i));
    }
    cs_free(insn, 1);
    return out;
}

#else

bool disassemblerAvailable() { return false; }
std::vector<Instruction> disassemble(const uint8_t* data, size_t len, uint64_t address, bool, size_t maxCount)
{
    std::vector<Instruction> out;
    for (size_t i = 0; i < len && out.size() < maxCount; ++i) {
        Instruction ins;
        ins.address = address + i;
        ins.bytes = {data[i]};
        ins.mnemonic = "db";
        ins.operands = toHex(data + i, 1);
        out.push_back(ins);
    }
    return out;
}

#endif

int registerFamily(std::string_view n)
{
    static const char* const names[8][5] = {{"rax", "eax", "ax", "al", "ah"},  {"rbx", "ebx", "bx", "bl", "bh"},
                                            {"rcx", "ecx", "cx", "cl", "ch"},  {"rdx", "edx", "dx", "dl", "dh"},
                                            {"rsi", "esi", "si", "sil", ""},   {"rdi", "edi", "di", "dil", ""},
                                            {"rbp", "ebp", "bp", "bpl", ""},   {"rsp", "esp", "sp", "spl", ""}};
    for (int f = 0; f < 8; ++f)
        for (const char* name : names[f])
            if (*name && n == name) return f;
    if (n == "rip" || n == "eip") return kRegRip;
    if (n.size() >= 2 && n[0] == 'r' && n[1] >= '0' && n[1] <= '9') {
        size_t k = 1;
        int num = 0;
        while (k < n.size() && n[k] >= '0' && n[k] <= '9') num = num * 10 + (n[k++] - '0');
        std::string_view suf = n.substr(k);
        if (num >= 8 && num <= 15 && (suf.empty() || suf == "d" || suf == "w" || suf == "b" || suf == "l")) return num;
    }
    return -1;
}

uint64_t registerValue(const CpuRegisters& r, uint8_t family)
{
    const uint64_t v[] = {r.rax, r.rbx, r.rcx, r.rdx, r.rsi, r.rdi, r.rbp, r.rsp, r.r8,
                          r.r9,  r.r10, r.r11, r.r12, r.r13, r.r14, r.r15, r.rip};
    return family < 17 ? v[family] : 0;
}

std::optional<uint64_t> effectiveAddress(const Instruction& ins, const CpuRegisters& regs, bool is64)
{
    if (!ins.mem.present || ins.mem.segment) return std::nullopt;
    uint64_t a = static_cast<uint64_t>(ins.mem.disp);
    if (ins.mem.base == kRegRip) a += ins.end();
    else if (ins.mem.base != kNoReg) a += registerValue(regs, ins.mem.base);
    if (ins.mem.index != kNoReg) a += registerValue(regs, ins.mem.index) * ins.mem.scale;
    return is64 ? a : (a & 0xFFFFFFFFull);
}

namespace {
// "module"+décalage pour une adresse d'un module (résistant à l'ASLR), sinon l'adresse brute.
std::string addressExpression(const Process& proc, uint64_t a)
{
    if (auto m = proc.moduleAt(a)) return "\"" + m->name + "\"+" + hexAddress(a - m->base);
    return hexAddress(a);
}
} // namespace

std::optional<std::string> injectionScript(const Process& proc, uint64_t address, std::string* error)
{
    auto fail = [&](const std::string& e) -> std::optional<std::string> {
        if (error) *error = e;
        return std::nullopt;
    };
    if (!disassemblerAvailable()) return fail(T("Désassembleur indisponible (CheatMagic compilé sans Capstone)"));
    auto insns = disassemble(proc, address, 8);
    // Instructions recouvertes par le saut de 5 octets.
    std::vector<Instruction> stolen;
    size_t len = 0;
    for (auto& i : insns) {
        if (len >= 5) break;
        if (i.mnemonic == "db") return fail(T("Code illisible ou invalide à cette adresse."));
        stolen.push_back(i);
        len += i.bytes.size();
    }
    if (len < 5) return fail(T("Code illisible ou invalide à cette adresse."));
    std::string modName, err;
    auto sig = makeSignature(proc, address, &modName, &err);
    if (!sig) return fail(err);

    std::string copied;
    for (auto& i : stolen) {
        std::string text = i.text();
        if (i.relativeBranch && i.target) {
            // Saut ou appel relatif : cible absolue, réassemblée en rel32 depuis la zone allouée.
            text = i.mnemonic + " " + addressExpression(proc, *i.target);
        } else if (auto t = i.ripTarget()) {
            // [rip ± X] : remplacé par l'adresse visée, que l'assembleur rend relative à la nouvelle position.
            const size_t open = text.find('['), close = text.find(']', open);
            if (open != std::string::npos && close != std::string::npos)
                text = text.substr(0, open + 1) + addressExpression(proc, *t) + text.substr(close);
        }
        copied += "  " + text + "\n";
    }
    std::string off = hexAddress(proc.moduleAt(address) ? address - proc.moduleAt(address)->base : address);
    off.erase(0, std::min(off.find_first_not_of('0'), off.size() - 1));
    const std::string name = "cm_inject_" + off;
    std::string orig;
    for (auto& i : stolen) orig += (orig.empty() ? "" : " ") + toHex(i.bytes.data(), i.bytes.size());
    std::string out = "[ENABLE]\n";
    out += std::string("// ") + T("Injection de code à ") + proc.describeAddress(address) + "\n";
    out += modName.empty() ? "aobscan(" + name + ", " + *sig + ")\n"
                           : "aobscanmodule(" + name + ", " + modName + ", " + *sig + ")\n";
    out += "alloc(newmem, 1000, " + name + ")\n"
           "label(code)\n"
           "label(return)\n"
           "\n"
           "newmem:\n"
           "  // " + std::string(T("votre code ici (nombres en hexadécimal, #10 = décimal)")) + "\n"
           "\n"
           "code:\n" +
           copied +
           "  jmp return\n"
           "\n" +
           name + ":\n"
           "  jmp newmem\n";
    if (len > 5) out += "  nop " + hexAddress(len - 5) + "\n";
    out += "return:\n"
           "registersymbol(" + name + ")\n"
           "\n"
           "[DISABLE]\n" +
           name + ":\n"
           "  db " + orig + "\n"
           "unregistersymbol(" + name + ")\n"
           "dealloc(newmem)\n";
    return out;
}

void sweepCode(const Process& proc, const std::string& module, const SweepOptions& opt,
               const std::function<bool(const Instruction&)>& visit)
{
    uint64_t lo = 0, hi = ~0ull;
    if (!module.empty()) {
        auto m = proc.findModule(module);
        if (!m) return;
        lo = m->base;
        hi = m->end();
    }
    std::vector<std::pair<uint64_t, uint64_t>> ranges;
    uint64_t total = 0, done = 0;
    for (auto& r : proc.regions())
        if (r.readable && r.executable && r.end() > lo && r.base < hi && r.file.rfind("/dev/", 0) != 0) {
            ranges.emplace_back(std::max(r.base, lo), std::min(r.end(), hi));
            total += ranges.back().second - ranges.back().first;
        }
    constexpr size_t kChunk = 64 * 1024, kTail = 16;
    std::vector<uint8_t> buf(kChunk + kTail);
    for (auto [start, end] : ranges) {
        uint64_t a = start;
        while (a < end) {
            if (opt.cancel && *opt.cancel) return;
            const size_t want = static_cast<size_t>(std::min<uint64_t>(buf.size(), end - a));
            const size_t got = proc.read(a, buf.data(), want);
            if (got == 0) break;
            const bool last = a + got >= end;
            uint64_t next = a + got;
            for (auto& ins : disassemble(buf.data(), got, a, proc.is64Bit(), ~size_t(0))) {
                // Une instruction près de la fin du morceau peut être coupée : elle sera relue au suivant.
                if (!last && ins.address + kTail > a + got) {
                    next = ins.address;
                    break;
                }
                if (!visit(ins)) return;
            }
            done += next - a;
            if (opt.progress && total) opt.progress(static_cast<double>(done) / static_cast<double>(total), opt.progressData);
            a = std::max(next, a + 1);
        }
    }
}

std::vector<Instruction> disassemble(const Process& proc, uint64_t address, size_t maxCount)
{
    std::vector<uint8_t> buf(maxCount * 16 + 16);
    size_t got = proc.read(address, buf.data(), buf.size());
    if (got == 0) return {};
    return disassemble(buf.data(), got, address, proc.is64Bit(), maxCount);
}

std::optional<Instruction> disassembleOne(const Process& proc, uint64_t address)
{
    auto v = disassemble(proc, address, 1);
    if (v.empty()) return std::nullopt;
    return v[0];
}

std::optional<Instruction> previousInstruction(const Process& proc, uint64_t address)
{
    constexpr size_t kBack = 48;
    if (address < kBack) return std::nullopt;
    uint8_t buf[kBack];
    if (!proc.readExact(address - kBack, buf, kBack)) return std::nullopt;
    // Vote : on décode depuis plusieurs points de départ et on garde la dernière
    // instruction qui tombe exactement sur 'address'.
    std::map<uint64_t, int> votes;
    std::map<uint64_t, Instruction> byAddr;
    for (size_t start = 0; start < kBack; ++start) {
        auto ins = disassemble(buf + start, kBack - start, address - kBack + start, proc.is64Bit(), 64);
        uint64_t pos = address - kBack + start;
        const Instruction* last = nullptr;
        for (auto& i : ins) {
            if (i.mnemonic == "db") {
                last = nullptr;
                break;
            }
            pos = i.address + i.bytes.size();
            last = &i;
            if (pos >= address) break;
        }
        if (last && pos == address) {
            votes[last->address] += 1;
            byAddr[last->address] = *last;
        }
    }
    if (votes.empty()) return std::nullopt;
    auto best = votes.begin();
    for (auto it = votes.begin(); it != votes.end(); ++it)
        if (it->second > best->second) best = it;
    return byAddr[best->first];
}

std::optional<std::string> makeSignature(const Process& proc, uint64_t address, std::string* moduleName,
                                         std::string* error)
{
    auto mod = proc.moduleAt(address);
    uint64_t s = mod ? mod->base : 0, e = mod ? mod->end() : ~0ull;
    if (moduleName) *moduleName = mod ? mod->name : "";
    auto insns = disassemble(proc, address, 24);
    std::string pattern;
    for (auto& i : insns) {
        for (size_t k = 0; k < i.bytes.size(); ++k) {
            bool wild = false;
            if (i.dispSize >= 4 && k >= i.dispOffset && k < size_t(i.dispOffset) + i.dispSize) wild = true;
            if (i.relativeBranch && i.immSize >= 4 && k >= i.immOffset && k < size_t(i.immOffset) + i.immSize) wild = true;
            if (!pattern.empty()) pattern += ' ';
            pattern += wild ? "??" : toHex(&i.bytes[k], 1);
        }
        if (pattern.size() >= 8) {
            auto hits = aobScan(proc, pattern, s, e, 2);
            if (hits.size() == 1 && hits[0] == address) return pattern;
        }
        if (pattern.size() > 64 * 3) break;
    }
    if (error) *error = T("Impossible de trouver une signature unique (code trop répétitif).");
    return std::nullopt;
}

} // namespace cm
