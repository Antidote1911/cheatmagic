// CheatMagic - stub de trainer autonome.
// Ce programme lit la configuration ajoutée à la fin de son propre exécutable,
// attend le jeu, puis applique les cheats via les raccourcis clavier.

#include "expression.hpp"
#include "hotkeys.hpp"
#include "process.hpp"
#include "script.hpp"
#include "trainer.hpp"
#include "types.hpp"

#include <atomic>
#include <chrono>
#include <csignal>
#include <cstdio>
#include <cstring>
#include <iostream>
#include <string>
#include <thread>
#include <vector>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <unistd.h>
#endif

using namespace cm;
using Clock = std::chrono::steady_clock;

namespace {

std::atomic<bool> g_quit{false};

#ifdef _WIN32
BOOL WINAPI ctrlHandler(DWORD)
{
    g_quit = true;
    return TRUE;
}
std::string selfPath()
{
    wchar_t buf[32768];
    DWORD n = GetModuleFileNameW(nullptr, buf, 32768);
    int len = WideCharToMultiByte(CP_UTF8, 0, buf, static_cast<int>(n), nullptr, 0, nullptr, nullptr);
    std::string s(static_cast<size_t>(len), '\0');
    WideCharToMultiByte(CP_UTF8, 0, buf, static_cast<int>(n), s.data(), len, nullptr, nullptr);
    return s;
}
#else
void sigHandler(int) { g_quit = true; }
std::string selfPath() { return "/proc/self/exe"; }
#endif

const char* kReset = "\x1b[0m";
const char* kBold = "\x1b[1m";
const char* kGreen = "\x1b[32;1m";
const char* kRed = "\x1b[31m";
const char* kCyan = "\x1b[36;1m";
const char* kYellow = "\x1b[33;1m";
const char* kDim = "\x1b[2m";

struct CheatState {
    bool active = false;
    std::vector<uint8_t> bytes;
    ScriptState script;
};

class Trainer {
public:
    explicit Trainer(TrainerConfig c) : cfg(std::move(c)), states(cfg.cheats.size()) {}

    void run()
    {
        std::vector<HotKey> keys;
        for (auto& c : cfg.cheats)
            if (c.key != HotKey::None) keys.push_back(c.key);
        hk.init(keys);
        auto lastSearch = Clock::time_point{};
        auto lastFreeze = Clock::time_point{};
        auto lastDraw = Clock::time_point{};
        dirty = true;
        while (!g_quit) {
            auto now = Clock::now();
            if (!proc.isOpen() || !proc.isAlive()) {
                if (proc.isOpen()) {
                    proc.close();
                    for (auto& s : states) s = CheatState{};
                    message = "Le jeu s'est fermé.";
                    dirty = true;
                }
                if (now - lastSearch > std::chrono::seconds(1)) {
                    lastSearch = now;
                    if (auto pid = Process::findByName(cfg.processName)) {
                        if (proc.open(*pid)) {
                            message = "Jeu détecté (PID " + std::to_string(*pid) + ").";
                        } else {
                            message = proc.lastError();
                        }
                        dirty = true;
                    }
                }
            }
            for (auto k : hk.poll())
                for (size_t i = 0; i < cfg.cheats.size(); ++i)
                    if (cfg.cheats[i].key == k) trigger(i);
            if (proc.isOpen() && now - lastFreeze > std::chrono::milliseconds(50)) {
                lastFreeze = now;
                applyFreezes();
            }
            if (dirty || now - lastDraw > std::chrono::seconds(2)) {
                draw();
                lastDraw = now;
                dirty = false;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(15));
        }
        // Désactive proprement les scripts actifs.
        if (proc.isOpen())
            for (size_t i = 0; i < cfg.cheats.size(); ++i)
                if (states[i].script.enabled) {
                    std::string err;
                    PatchScript::run(proc, cfg.cheats[i].script, false, states[i].script, &err);
                }
        std::cout << kReset << "\nTrainer fermé.\n";
    }

private:
    TrainerConfig cfg;
    std::vector<CheatState> states;
    Process proc;
    HotkeyReader hk;
    std::string message;
    bool dirty = false;

    std::optional<uint64_t> resolve(const TrainerCheat& c, std::string* err)
    {
        return evaluateAddress(&proc, c.address, err);
    }

    void trigger(size_t i)
    {
        auto& c = cfg.cheats[i];
        auto& st = states[i];
        dirty = true;
        if (!proc.isOpen()) {
            message = "Jeu non détecté : lancez « " + cfg.processName + " ».";
            return;
        }
        std::string err;
        switch (c.action) {
        case TrainerAction::ToggleScript:
            if (PatchScript::run(proc, c.script, !st.script.enabled, st.script, &err)) {
                st.active = st.script.enabled;
                message = c.name + (st.active ? " : activé" : " : désactivé");
            } else {
                message = c.name + " : " + err;
            }
            return;
        case TrainerAction::ToggleFreeze:
            if (st.active) {
                st.active = false;
                message = c.name + " : désactivé";
                return;
            }
            [[fallthrough]];
        case TrainerAction::SetValue: {
            auto bytes = encodeValue(c.type, c.value, c.hex);
            auto addr = resolve(c, &err);
            if (!bytes || !addr) {
                message = c.name + " : " + (addr ? "valeur invalide" : err);
                return;
            }
            proc.write(*addr, *bytes);
            st.bytes = *bytes;
            if (c.action == TrainerAction::ToggleFreeze) {
                st.active = true;
                message = c.name + " : activé";
            } else {
                message = c.name + " : valeur définie à " + c.value;
            }
            return;
        }
        case TrainerAction::AddValue: {
            auto addr = resolve(c, &err);
            size_t sz = fixedSize(c.type);
            if (!addr || !sz) {
                message = c.name + " : " + (addr ? "type non numérique" : err);
                return;
            }
            std::vector<uint8_t> cur(sz);
            if (!proc.readExact(*addr, cur.data(), sz)) {
                message = c.name + " : lecture impossible";
                return;
            }
            std::vector<uint8_t> out(sz);
            if (isFloating(c.type)) {
                double add = parseDouble(c.value).value_or(0);
                if (c.type == ValueType::Float) {
                    float f;
                    std::memcpy(&f, cur.data(), 4);
                    f += static_cast<float>(add);
                    std::memcpy(out.data(), &f, 4);
                } else {
                    double d;
                    std::memcpy(&d, cur.data(), 8);
                    d += add;
                    std::memcpy(out.data(), &d, 8);
                }
            } else {
                int64_t v = 0;
                std::memcpy(&v, cur.data(), sz);
                if (sz < 8 && (v >> (sz * 8 - 1)) & 1 && c.type != ValueType::Byte) v |= ~((int64_t(1) << (sz * 8)) - 1);
                v += parseInt(c.value, c.hex).value_or(0);
                std::memcpy(out.data(), &v, sz);
            }
            proc.write(*addr, out);
            message = c.name + " : " + formatValue(c.type, out.data(), sz);
            return;
        }
        }
    }

    void applyFreezes()
    {
        for (size_t i = 0; i < cfg.cheats.size(); ++i) {
            auto& c = cfg.cheats[i];
            auto& st = states[i];
            if (c.action != TrainerAction::ToggleFreeze || !st.active || st.bytes.empty()) continue;
            if (auto a = resolve(c, nullptr)) proc.write(*a, st.bytes);
        }
    }

    void draw()
    {
        std::string o;
        o += "\x1b[2J\x1b[H";
        o += std::string(kCyan) + "  ★ " + cfg.title + " ★" + kReset + "\n";
        o += std::string(kDim) + "  Trainer généré avec CheatMagic" + kReset + "\n\n";
        if (!cfg.about.empty()) o += "  " + cfg.about + "\n\n";
        o += "  Jeu : " + std::string(kBold) + cfg.processName + kReset + "  ";
        if (proc.isOpen())
            o += std::string(kGreen) + "[connecté, PID " + std::to_string(proc.pid()) + "]" + kReset;
        else
            o += std::string(kYellow) + "[en attente du jeu…]" + kReset;
        o += "\n\n";
        o += std::string(kBold) + "  Touche        Cheat                                   État" + kReset + "\n";
        o += "  ──────────────────────────────────────────────────────────────\n";
        for (size_t i = 0; i < cfg.cheats.size(); ++i) {
            auto& c = cfg.cheats[i];
            std::string key = hotkeyName(c.key);
            std::string name = c.name;
            auto pad = [](std::string s, size_t w) {
                // largeur approximative en tenant compte de l'UTF-8
                size_t vis = 0;
                for (unsigned char ch : s)
                    if ((ch & 0xC0) != 0x80) ++vis;
                if (vis < w) s.append(w - vis, ' ');
                return s;
            };
            o += "  " + pad(key, 14) + pad(name, 40);
            bool toggle = c.action == TrainerAction::ToggleFreeze || c.action == TrainerAction::ToggleScript;
            if (toggle)
                o += states[i].active ? std::string(kGreen) + "[ ON ]" + kReset : std::string(kRed) + "[OFF ]" + kReset;
            else
                o += std::string(kDim) + "(action)" + kReset;
            o += "\n";
        }
        o += "\n  " + std::string(kYellow) + message + kReset + "\n\n";
        o += std::string(kDim);
#ifdef _WIN32
        o += "  Raccourcis globaux actifs (fonctionnent en jeu). Ctrl+C pour quitter.\n";
#else
        if (hk.global())
            o += "  Raccourcis globaux actifs (fonctionnent en jeu). Ctrl+C pour quitter.\n";
        else
            o += "  Raccourcis actifs quand ce terminal a le focus (lancez avec sudo pour des\n"
                 "  raccourcis globaux). Ctrl+C pour quitter.\n";
#endif
        o += kReset;
        std::fwrite(o.data(), 1, o.size(), stdout);
        std::fflush(stdout);
    }
};

} // namespace

int main()
{
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
    HANDLE out = GetStdHandle(STD_OUTPUT_HANDLE);
    DWORD mode = 0;
    if (GetConsoleMode(out, &mode)) SetConsoleMode(out, mode | 0x0004 /* ENABLE_VIRTUAL_TERMINAL_PROCESSING */);
    SetConsoleCtrlHandler(ctrlHandler, TRUE);
#else
    std::signal(SIGINT, sigHandler);
    std::signal(SIGTERM, sigHandler);
#endif
    auto cfg = loadEmbeddedTrainer(selfPath());
    if (!cfg) {
        std::cout << "Ceci est le modèle (stub) de trainer de CheatMagic.\n"
                     "Il ne contient aucun cheat : générez un trainer depuis CheatMagic\n"
                     "(menu Outils > Générer un trainer…).\n";
        return 1;
    }
#ifdef _WIN32
    {
        int n = MultiByteToWideChar(CP_UTF8, 0, cfg->title.c_str(), -1, nullptr, 0);
        std::wstring w(static_cast<size_t>(n), L'\0');
        MultiByteToWideChar(CP_UTF8, 0, cfg->title.c_str(), -1, w.data(), n);
        SetConsoleTitleW(w.c_str());
    }
#else
    std::printf("\x1b]0;%s\x07", cfg->title.c_str());
    if (::geteuid() != 0)
        std::fprintf(stderr, "Astuce : lancez ce trainer avec sudo pour accéder à la mémoire du jeu.\n");
#endif
    Trainer t(std::move(*cfg));
    t.run();
    return 0;
}
