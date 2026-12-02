#include "trainer.hpp"

#include <cstring>
#include <filesystem>
#include <fstream>

namespace cm {

namespace {

constexpr char kMagic[8] = {'C', 'M', 'T', 'R', 'A', 'I', 'N', '1'};
constexpr uint32_t kVersion = 2;

std::filesystem::path fsPath(const std::string& s)
{
    return std::filesystem::path(std::u8string(reinterpret_cast<const char8_t*>(s.data()), s.size()));
}

struct Writer {
    std::vector<uint8_t> out;
    void u8(uint8_t v) { out.push_back(v); }
    void u32(uint32_t v)
    {
        for (int i = 0; i < 4; ++i) out.push_back(static_cast<uint8_t>(v >> (8 * i)));
    }
    void str(const std::string& s)
    {
        u32(static_cast<uint32_t>(s.size()));
        out.insert(out.end(), s.begin(), s.end());
    }
};

struct Reader {
    const std::vector<uint8_t>& d;
    size_t p = 0;
    bool ok = true;
    uint8_t u8()
    {
        if (p + 1 > d.size()) return ok = false, 0;
        return d[p++];
    }
    uint32_t u32()
    {
        if (p + 4 > d.size()) return ok = false, 0;
        uint32_t v = 0;
        for (int i = 0; i < 4; ++i) v |= static_cast<uint32_t>(d[p++]) << (8 * i);
        return v;
    }
    std::string str()
    {
        uint32_t n = u32();
        if (!ok || p + n > d.size()) return ok = false, std::string();
        std::string s(reinterpret_cast<const char*>(d.data() + p), n);
        p += n;
        return s;
    }
};

} // namespace

std::string hotkeyName(HotKey k)
{
    auto v = static_cast<int>(k);
    if (k == HotKey::None) return "(aucun)";
    if (v >= 1 && v <= 12) return "F" + std::to_string(v);
    if (v >= 20 && v <= 29) return "Pavé num " + std::to_string(v - 20);
    if (v >= 40 && v <= 49) return std::to_string(v - 40);
    if (v >= 60 && v <= 85) return std::string(1, static_cast<char>('A' + v - 60));
    return "?";
}

std::vector<HotKey> allHotkeys()
{
    std::vector<HotKey> v{HotKey::None};
    for (int i = 1; i <= 12; ++i) v.push_back(static_cast<HotKey>(i));
    for (int i = 20; i <= 29; ++i) v.push_back(static_cast<HotKey>(i));
    for (int i = 40; i <= 49; ++i) v.push_back(static_cast<HotKey>(i));
    for (int i = 60; i <= 85; ++i) v.push_back(static_cast<HotKey>(i));
    return v;
}

const char* trainerActionLabel(TrainerAction a)
{
    switch (a) {
    case TrainerAction::ToggleFreeze: return "Geler / dégeler";
    case TrainerAction::SetValue: return "Définir la valeur";
    case TrainerAction::ToggleScript: return "Activer / désactiver le script";
    case TrainerAction::AddValue: return "Ajouter la valeur";
    }
    return "?";
}

std::vector<uint8_t> serializeTrainer(const TrainerConfig& cfg)
{
    Writer w;
    w.u32(kVersion);
    w.str(cfg.title);
    w.str(cfg.processName);
    w.str(cfg.about);
    w.u32(static_cast<uint32_t>(cfg.cheats.size()));
    for (auto& c : cfg.cheats) {
        w.str(c.name);
        w.u32(static_cast<uint32_t>(c.key));
        w.u8(static_cast<uint8_t>(c.action));
        w.str(c.address);
        w.u8(static_cast<uint8_t>(c.type));
        w.str(c.value);
        w.u8(c.hex ? 1 : 0);
        w.str(c.script);
    }
    w.u32(cfg.accent);
    w.u32(static_cast<uint32_t>(cfg.music.size()));
    w.out.insert(w.out.end(), cfg.music.begin(), cfg.music.end());
    return w.out;
}

std::optional<TrainerConfig> deserializeTrainer(const std::vector<uint8_t>& data)
{
    Reader r{data};
    const uint32_t version = r.u32();
    if (version < 1 || version > kVersion) return std::nullopt;
    TrainerConfig cfg;
    cfg.title = r.str();
    cfg.processName = r.str();
    cfg.about = r.str();
    uint32_t n = r.u32();
    if (!r.ok || n > 10000) return std::nullopt;
    for (uint32_t i = 0; i < n && r.ok; ++i) {
        TrainerCheat c;
        c.name = r.str();
        c.key = static_cast<HotKey>(r.u32());
        c.action = static_cast<TrainerAction>(r.u8());
        c.address = r.str();
        c.type = static_cast<ValueType>(r.u8());
        c.value = r.str();
        c.hex = r.u8() != 0;
        c.script = r.str();
        cfg.cheats.push_back(std::move(c));
    }
    if (r.ok && version >= 2) {
        cfg.accent = r.u32() & 0xFFFFFF;
        uint32_t len = r.u32();
        if (!r.ok || len > kMaxTrainerMusic || r.p + len > data.size()) return std::nullopt;
        cfg.music.assign(data.begin() + static_cast<std::ptrdiff_t>(r.p), data.begin() + static_cast<std::ptrdiff_t>(r.p + len));
        r.p += len;
    }
    if (!r.ok) return std::nullopt;
    return cfg;
}

bool buildTrainer(const std::string& stubPath, const std::string& outPath, const TrainerConfig& cfg,
                  std::string* error)
{
    std::ifstream in(fsPath(stubPath), std::ios::binary);
    if (!in) {
        if (error) *error = "Stub de trainer introuvable : " + stubPath;
        return false;
    }
    std::vector<uint8_t> stub((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    // Si le stub contient déjà une configuration (trainer existant), on la retire.
    if (stub.size() > 16 && std::memcmp(stub.data() + stub.size() - 8, kMagic, 8) == 0) {
        uint64_t sz = 0;
        std::memcpy(&sz, stub.data() + stub.size() - 16, 8);
        if (sz + 16 <= stub.size()) stub.resize(stub.size() - 16 - sz);
    }
    auto payload = serializeTrainer(cfg);
    uint64_t sz = payload.size();
    std::ofstream out(fsPath(outPath), std::ios::binary | std::ios::trunc);
    if (!out) {
        if (error) *error = "Impossible d'écrire " + outPath;
        return false;
    }
    out.write(reinterpret_cast<const char*>(stub.data()), static_cast<std::streamsize>(stub.size()));
    out.write(reinterpret_cast<const char*>(payload.data()), static_cast<std::streamsize>(payload.size()));
    out.write(reinterpret_cast<const char*>(&sz), 8);
    out.write(kMagic, 8);
    out.close();
    if (!out) {
        if (error) *error = "Erreur d'écriture : " + outPath;
        return false;
    }
#ifndef _WIN32
    std::error_code ec;
    std::filesystem::permissions(fsPath(outPath),
                                 std::filesystem::perms::owner_exec | std::filesystem::perms::group_exec |
                                     std::filesystem::perms::others_exec,
                                 std::filesystem::perm_options::add, ec);
#endif
    return true;
}

std::optional<TrainerConfig> loadEmbeddedTrainer(const std::string& exePath)
{
    std::ifstream in(fsPath(exePath), std::ios::binary | std::ios::ate);
    if (!in) return std::nullopt;
    auto total = static_cast<uint64_t>(in.tellg());
    if (total < 16) return std::nullopt;
    char tail[16];
    in.seekg(static_cast<std::streamoff>(total - 16));
    in.read(tail, 16);
    if (std::memcmp(tail + 8, kMagic, 8) != 0) return std::nullopt;
    uint64_t sz = 0;
    std::memcpy(&sz, tail, 8);
    if (sz + 16 > total) return std::nullopt;
    std::vector<uint8_t> payload(sz);
    in.seekg(static_cast<std::streamoff>(total - 16 - sz));
    in.read(reinterpret_cast<char*>(payload.data()), static_cast<std::streamsize>(sz));
    return deserializeTrainer(payload);
}

} // namespace cm
