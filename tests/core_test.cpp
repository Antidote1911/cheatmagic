// Test de bout en bout du cœur sur le jeu d'exemple (lancé comme processus enfant).
#include "disasm.hpp"
#include "expression.hpp"
#include "pointerscan.hpp"
#include "process.hpp"
#include "scanner.hpp"
#include "script.hpp"
#include "trainer.hpp"
#include "watcher.hpp"

#include <signal.h>
#include <sys/wait.h>
#include <unistd.h>

#include <chrono>
#include <cstdio>
#include <cstring>
#include <iostream>
#include <thread>

using namespace cm;

static int failures = 0;
#define CHECK(cond)                                                                                                    \
    do {                                                                                                               \
        if (cond)                                                                                                      \
            std::cout << "  OK   " #cond "\n";                                                                         \
        else {                                                                                                         \
            std::cout << "  ÉCHEC " #cond "  (ligne " << __LINE__ << ")\n";                                            \
            ++failures;                                                                                                \
        }                                                                                                              \
    } while (0)

static void sleepMs(int ms) { std::this_thread::sleep_for(std::chrono::milliseconds(ms)); }

// Tests sans processus : analyseurs de texte et format des trainers.
static void unitTests()
{
    std::cout << "== Unitaires : motifs, valeurs, expressions, trainer\n";
    auto pat = parsePattern("48 8B ?? 05 4?");
    CHECK(pat && pat->size() == 5 && pat->bytes[0] == 0x48 && pat->mask[2] == 0x00 && pat->mask[4] == 0xF0);
    CHECK(parsePattern("488B??05") && parsePattern("488B??05")->size() == 4);
    CHECK(!parsePattern("48 8G") && !parsePattern("") && !parsePattern("48 8B0"));
    CHECK(parsePattern("4") && parsePattern("4")->bytes[0] == 0x04); // un seul chiffre = octet complété à gauche

    CHECK(encodeValue(ValueType::Byte, "255") && encodeValue(ValueType::Byte, "-128"));
    CHECK(!encodeValue(ValueType::Byte, "300") && !encodeValue(ValueType::Byte, "-129"));
    CHECK(!encodeValue(ValueType::Int16, "70000") && encodeValue(ValueType::Int16, "FFFF", true));
    CHECK(encodeValue(ValueType::Int32, "4294967295") && !encodeValue(ValueType::Int32, "4294967296"));
    CHECK(!encodeValue(ValueType::Int32, "12abc") && !encodeValue(ValueType::Float, "x"));

    std::string e;
    CHECK(evaluateAddress(nullptr, "1F00+10", &e) == 0x1F10);
    CHECK(evaluateAddress(nullptr, "#100+8", &e) == 108);
    SymbolMap syms{{"base", 0x1000}};
    CHECK(evaluateAddress(nullptr, "base+20", &e, &syms) == 0x1020);
    CHECK(!evaluateAddress(nullptr, "", &e) && !evaluateAddress(nullptr, "[[", &e) && !evaluateAddress(nullptr, "1+", &e));

    // Tampon d'instantané : RAM et fichier mappé se comportent pareil, le déplacement transfère la propriété.
    for (bool disk : {false, true}) {
        SnapBuf a;
        CHECK(a.allocate(3 << 20, disk) && a.size() == (3u << 20) && (!disk || a.onDisk() || SnapBuf::spillDirectory().empty()));
        for (size_t i = 0; i < a.size(); i += 4093) a.data()[i] = static_cast<uint8_t>(i * 7);
        a.shrink(1 << 20);
        SnapBuf b = std::move(a);
        bool same = b.size() == (1u << 20) && a.size() == 0 && a.data() == nullptr;
        for (size_t i = 0; i < b.size(); i += 4093) same &= b.data()[i] == static_cast<uint8_t>(i * 7);
        CHECK(same);
    }

    // Charge utile de trainer : valeurs d'énumération forgées et troncatures refusées, jamais de plantage.
    TrainerConfig tc;
    tc.processName = "jeu";
    tc.cheats.push_back({"Vie", HotKey::F1, TrainerAction::SetValue, "jeu+10", ValueType::Int32, "1", false, ""});
    const auto good = serializeTrainer(tc);
    CHECK(deserializeTrainer(good).has_value());
    for (auto [needle, bad] : {std::pair<uint8_t, uint8_t>{1, 99}, {static_cast<uint8_t>(ValueType::Int32), 200}}) {
        // l'action (1) et le type (2) suivent respectivement la touche et l'adresse
        auto data = good;
        size_t pos = needle == 1 ? good.size() - 9 - 8 - 4 - 1 - 4 - 1 - 1 - 4 - 6 - 1 : good.size() - 9 - 8 - 4 - 1 - 4 - 1 - 1;
        CHECK(data[pos] == needle);
        data[pos] = bad;
        CHECK(!deserializeTrainer(data));
    }
    bool allRejected = true;
    for (size_t n = 0; n < good.size(); ++n)
        if (deserializeTrainer(std::vector<uint8_t>(good.begin(), good.begin() + static_cast<std::ptrdiff_t>(n)))) allRejected = false;
    CHECK(allRejected);
    {
        // Exécutable dont la taille de charge utile annoncée est énorme : pas d'allocation géante.
        const std::string path = "/tmp/cm_core_test_" + std::to_string(getpid());
        std::vector<uint8_t> f(64, 0);
        const uint64_t huge = ~0ull - 3;
        std::memcpy(f.data() + 48, &huge, 8);
        std::memcpy(f.data() + 56, "CMTRAIN1", 8);
        if (FILE* fp = std::fopen(path.c_str(), "wb")) {
            std::fwrite(f.data(), 1, f.size(), fp);
            std::fclose(fp);
        }
        CHECK(!loadEmbeddedTrainer(path));
        std::remove(path.c_str());
    }
}

int main(int argc, char** argv)
{
    setenv("CHEATMAGIC_TMPDIR", "/var/tmp", 0); // ne pas écrire dans ~/.cache pendant les tests
    unitTests();
    if (argc < 2) {
        std::cerr << "usage: core_test <testgame>\n";
        return 2;
    }
    int pipefd[2];
    if (pipe(pipefd) != 0) return 2;
    pid_t child = fork();
    if (child == 0) {
        dup2(pipefd[1], 1);
        close(pipefd[0]);
        execl(argv[1], argv[1], "--fast", nullptr);
        _exit(127);
    }
    close(pipefd[1]);
    FILE* out = fdopen(pipefd[0], "r");
    char line[256];
    uint64_t healthAddr = 0;
    while (fgets(line, sizeof(line), out)) {
        if (auto* p = std::strstr(line, "adresse vie : ")) {
            healthAddr = std::strtoull(p + 14, nullptr, 16);
            break;
        }
    }
    // Vide la sortie du jeu en tâche de fond.
    std::thread drain([out] {
        char b[256];
        while (fgets(b, sizeof(b), out)) {}
    });
    drain.detach();

    std::cout << "== Processus\n";
    Process proc;
    CHECK(healthAddr != 0);
    CHECK(proc.open(static_cast<uint32_t>(child)));
    CHECK(proc.is64Bit());
    auto mod = proc.findModule("testgame");
    CHECK(mod.has_value());

    std::cout << "== Scan exact (vie, int32)\n";
    Scanner sc(proc);
    ScanParams p;
    p.type = ValueType::Int32;
    auto readHealth = [&] { return proc.readValue<int32_t>(healthAddr).value_or(-1); };
    p.value1 = std::to_string(readHealth());
    std::string err;
    CHECK(sc.firstScan(p, &err));
    std::cout << "     premier scan : " << sc.count() << " résultats\n";
    for (int i = 0; i < 15 && sc.count() > 1; ++i) {
        int before = readHealth();
        for (int tries = 0; readHealth() == before && tries < 250; ++tries) sleepMs(20); // 5 s au plus
        p.value1 = std::to_string(readHealth());
        sc.nextScan(p, &err);
        std::cout << "     scan suivant (" << p.value1 << ") : " << sc.count() << " résultats\n";
    }
    auto res = sc.results(0, 10);
    bool found = false;
    for (auto& h : res) found |= h.address == healthAddr;
    CHECK(found);
    CHECK(sc.canUndo());

    std::cout << "== Valeur inconnue + augmenté (mana, float)\n";
    Scanner sf(proc);
    ScanParams pf;
    pf.type = ValueType::Float;
    pf.scan = ScanType::Unknown;
    CHECK(sf.firstScan(pf, &err));
    std::cout << "     inconnu : " << sf.count() << " candidats\n";
    for (int i = 0; i < 6; ++i) {
        sleepMs(130);
        float m = proc.readValue<float>(healthAddr + 4).value_or(0);
        pf.scan = (m > 1.0f) ? ScanType::Increased : ScanType::Changed;
        sf.nextScan(pf, &err);
        pf.scan = ScanType::Unchanged;
        sf.nextScan(pf, &err);
        std::cout << "     après itération " << i << " : " << sf.count() << "\n";
    }
    found = false;
    for (auto& h : sf.results(0, 1000)) found |= h.address == healthAddr + 4;
    CHECK(found);

    std::cout << "== Valeur inconnue avec instantané sur disque\n";
    if (SnapBuf::spillDirectory().empty()) {
        std::cout << "  SAUTÉ : aucun dossier temporaire sur disque (" << "CHEATMAGIC_TMPDIR" << ")\n";
    } else {
        Scanner sd(proc);
        ScanParams pd;
        pd.type = ValueType::Float;
        pd.scan = ScanType::Unknown;
        pd.diskThreshold = 0; // force les fichiers mappés
        CHECK(sd.firstScan(pd, &err));
        CHECK(sd.count() > 0 && sd.snapshotBytes() > 0 && sd.snapshotBytesOnDisk() == sd.snapshotBytes());
        const size_t all = sd.count();
        sleepMs(200);
        pd.scan = ScanType::Changed;
        CHECK(sd.nextScan(pd, &err) && sd.count() > 0 && sd.count() < all);
        found = false;
        for (auto& h : sd.results(0, 100000)) found |= h.address == healthAddr + 4;
        CHECK(found);
        CHECK(sd.undo() && sd.count() == all && sd.snapshotBytesOnDisk() > 0);
        pd.diskThreshold = ~0ull; // et le même scan entièrement en RAM
        pd.scan = ScanType::Unknown;
        CHECK(sd.firstScan(pd, &err) && sd.snapshotBytesOnDisk() == 0 && sd.snapshotBytes() > 0);
    }

    std::cout << "== Texte et AOB\n";
    Scanner ss(proc);
    ScanParams ps;
    ps.type = ValueType::String;
    ps.value1 = "heros";
    ps.caseSensitive = false;
    CHECK(ss.firstScan(ps, &err));
    found = false;
    for (auto& h : ss.results(0, 100)) found |= h.address == healthAddr - 16;
    CHECK(found);

    std::cout << "== Scan de pointeurs\n";
    PointerScanner pscan;
    PointerScanParams pp;
    pp.target = healthAddr;
    pp.maxLevel = 3;
    pp.maxOffset = 0x100;
    auto paths = pscan.scan(proc, pp, &err);
    std::cout << "     " << paths.size() << " chemins, carte de " << pscan.mapSize << " pointeurs\n";
    CHECK(!paths.empty());
    bool good = false;
    for (auto& path : paths) {
        if (path.module.find("testgame") == std::string::npos) continue;
        auto a = PointerScanner::resolve(proc, path);
        auto e = evaluateAddress(&proc, path.toExpression(), &err);
        if (a && *a == healthAddr && e && *e == healthAddr) {
            std::cout << "     " << path.toString() << "   =>   " << path.toExpression() << "\n";
            good = true;
            break;
        }
    }
    CHECK(good);

    std::cout << "== Débogueur : qu'est-ce qui écrit la vie ?\n";
    Watcher w;
    CHECK(w.start(proc.pid(), healthAddr, 4, WatchKind::Write, &err));
    if (!err.empty()) std::cout << "     " << err << "\n";
    sleepMs(800);
    w.stop();
    auto hits = w.hits();
    CHECK(!hits.empty());
    uint64_t writer = 0;
    for (auto& h : hits) {
        auto prev = previousInstruction(proc, h.ip);
        std::cout << "     " << proc.describeAddress(h.ip) << " x" << h.count << "  "
                  << (prev ? prev->text() + " @ " + proc.describeAddress(prev->address) : "?") << "\n";
        if (prev && prev->mnemonic.rfind("sub", 0) == 0) writer = prev->address;
        if (!writer && prev) writer = prev->address;
    }
    CHECK(writer != 0);
    // Le jeu tourne toujours après détachement ?
    int h1 = readHealth();
    sleepMs(700);
    CHECK(readHealth() != h1);

    std::cout << "== Script : NOP de l'instruction d'écriture\n";
    std::string sig, modName;
    auto signature = makeSignature(proc, writer, &modName, &err);
    if (disassemblerAvailable())
        CHECK(signature.has_value());
    else
        std::cout << "  SAUTÉ signature AOB et script NOP : Capstone absent\n";
    auto ins = disassembleOne(proc, writer);
    if (signature && ins) {
        std::cout << "     signature : " << *signature << " (" << modName << ")\n";
        std::string script = "[ENABLE]\naobscanmodule(DMG, " + modName + ", " + *signature +
                             ")\nregistersymbol(DMG)\nDMG:\n  nop " + std::to_string(ins->bytes.size()) +
                             "\n[DISABLE]\nunregistersymbol(DMG)\n";
        ScriptState st;
        CHECK(PatchScript::run(proc, script, true, st, &err));
        if (!err.empty()) std::cout << "     " << err << "\n";
        CHECK(proc.symbol("DMG").has_value());
        int before = readHealth();
        sleepMs(800);
        CHECK(readHealth() == before);
        CHECK(PatchScript::run(proc, script, false, st, &err));
        sleepMs(800);
        CHECK(readHealth() != before);
    }

    std::cout << "== Trainer (sérialisation)\n";
    TrainerConfig tc;
    tc.title = "Test";
    tc.processName = "testgame";
    tc.cheats.push_back({"Vie", HotKey::F1, TrainerAction::ToggleFreeze, "[[testgame+10]+28]+10", ValueType::Int32,
                         "999", false, ""});
    auto back = deserializeTrainer(serializeTrainer(tc));
    CHECK(back && back->cheats.size() == 1 && back->cheats[0].address == tc.cheats[0].address);
    tc.accent = 0xFF4FD8;
    tc.music = {'X', 'M', 0, 1, 2, 255};
    auto v2 = serializeTrainer(tc);
    back = deserializeTrainer(v2);
    CHECK(back && back->accent == 0xFF4FD8 && back->music == tc.music && back->cheats.size() == 1);
    tc.bannerW = 3;
    tc.bannerH = 2;
    tc.banner.assign(3 * 2 * 4, 0x7F);
    tc.icons.push_back({48, std::vector<uint8_t>(48 * 48 * 4, 0x11)});
    tc.icons.push_back({16, std::vector<uint8_t>(16 * 16 * 4, 0x22)}); // seule la 48 px est embarquée
    v2 = serializeTrainer(tc);
    back = deserializeTrainer(v2);
    CHECK(back && back->bannerW == 3 && back->bannerH == 2 && back->banner == tc.banner && back->music == tc.music);
    CHECK(back && back->icons.size() == 1 && back->icons[0].size == 48 && back->icons[0].bgra == tc.icons[0].bgra);
    {
        std::vector<uint8_t> notPe(4096, 0); // un ELF ou un fichier quelconque n'est pas modifié
        CHECK(patchPeIcons(notPe, tc.icons) == 0);
    }
    tc.banner.clear();
    tc.bannerW = tc.bannerH = 0;
    tc.icons.clear();
    v2 = serializeTrainer(tc);
    v2.pop_back(); // charge utile tronquée : refusée
    CHECK(!deserializeTrainer(v2));
    {
        // Les trainers au format v1 (sans musique ni couleur) restent lisibles.
        auto v1 = serializeTrainer(TrainerConfig{"Ancien", "jeu", "", tc.cheats});
        v1.resize(v1.size() - 8 - 9); // retire les champs v3 (9 octets) puis v2 (8 octets)
        v1[0] = 1;
        back = deserializeTrainer(v1);
        CHECK(back && back->title == "Ancien" && back->cheats.size() == 1 && back->music.empty());
    }

    std::cout << "== Écriture\n";
    int32_t v = 4242;
    CHECK(proc.write(healthAddr, &v, 4));
    CHECK(readHealth() == 4242 || readHealth() == 4242 - 7);

    kill(child, SIGKILL);
    waitpid(child, nullptr, 0);
    std::cout << (failures ? "\nÉCHECS : " + std::to_string(failures) + "\n" : "\nTous les tests sont passés.\n");
    return failures ? 1 : 0;
}
