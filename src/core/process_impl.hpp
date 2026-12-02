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
    mutable std::string lastError;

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
