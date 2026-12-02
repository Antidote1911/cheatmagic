// CheatMagic - « Qu'est-ce qui écrit / accède à cette adresse ? » via points d'arrêt matériels
// (registres de débogage x86 DR0-DR7 ; ptrace sous Linux, API de débogage sous Windows).
#pragma once

#include <atomic>
#include <cstdint>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace cm {

enum class WatchKind : uint8_t { Write, Access, Execute };

struct CpuRegisters {
    uint64_t rax = 0, rbx = 0, rcx = 0, rdx = 0, rsi = 0, rdi = 0, rbp = 0, rsp = 0;
    uint64_t r8 = 0, r9 = 0, r10 = 0, r11 = 0, r12 = 0, r13 = 0, r14 = 0, r15 = 0;
    uint64_t rip = 0, rflags = 0;
    std::string toString(bool is64) const;
};

struct WatchHit {
    uint64_t ip = 0;     // adresse renvoyée par le CPU (après l'instruction pour écriture/accès)
    uint64_t count = 0;
    uint32_t threadId = 0;
    CpuRegisters regs;   // registres lors du dernier passage
};

class Watcher {
public:
    Watcher();
    ~Watcher();

    // len : 1, 2, 4 ou 8 (adresse alignée sur len).
    bool start(uint32_t pid, uint64_t address, int len, WatchKind kind, std::string* error);
    void stop();
    bool running() const { return running_; }
    std::string error() const;
    std::vector<WatchHit> hits() const;
    uint64_t address() const { return address_; }
    WatchKind kind() const { return kind_; }

private:
    void loop();

    std::thread thread_;
    std::atomic<bool> running_{false}, stop_{false}, ready_{false};
    mutable std::mutex mtx_;
    std::map<uint64_t, WatchHit> hits_;
    std::string error_;
    uint32_t pid_ = 0;
    uint64_t address_ = 0;
    int len_ = 4;
    WatchKind kind_ = WatchKind::Write;
};

} // namespace cm
