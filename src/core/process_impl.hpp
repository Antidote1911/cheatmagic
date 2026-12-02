#pragma once

#include "process.hpp"

#include <chrono>
#include <mutex>

namespace cm {

struct Process::Impl {
    uint32_t pid = 0;
    std::string name;
    std::string path;
    bool is64 = true;
    bool suspended = false;
    bool opened = false;
    // lastError peut être écrit (gel, scripts) pendant qu'un autre fil le lit.
    mutable std::mutex errMtx;
    mutable std::string lastError;
    void setError(std::string e) const
    {
        std::lock_guard lock(errMtx);
        lastError = std::move(e);
    }

    mutable std::mutex mtx;
    mutable std::vector<ModuleInfo> modCache;
    mutable std::chrono::steady_clock::time_point modTime{};
    std::unordered_map<std::string, uint64_t> symbols;

#ifdef _WIN32
    void* handle = nullptr;
#else
    int memfd = -1;
#endif
};

} // namespace cm
