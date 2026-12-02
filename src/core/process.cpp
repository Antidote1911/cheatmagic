// Partie commune (multiplateforme) de Process.
#include "process_impl.hpp"
#include "types.hpp"

#include <algorithm>

namespace cm {

Process::Process() : d(std::make_unique<Impl>()) {}
Process::~Process() { close(); }

bool Process::isOpen() const { return d->opened; }
uint32_t Process::pid() const { return d->pid; }
const std::string& Process::name() const { return d->name; }
const std::string& Process::path() const { return d->path; }
bool Process::is64Bit() const { return d->is64; }
bool Process::isSuspended() const { return d->suspended; }
std::string Process::lastError() const
{
    std::lock_guard lock(d->errMtx);
    return d->lastError;
}

std::optional<uint64_t> Process::readPointer(uint64_t address) const
{
    if (is64Bit()) return readValue<uint64_t>(address);
    auto v = readValue<uint32_t>(address);
    if (!v) return std::nullopt;
    return *v;
}

std::vector<ModuleInfo> Process::modules(bool forceRefresh) const
{
    std::lock_guard lock(d->mtx);
    auto now = std::chrono::steady_clock::now();
    if (forceRefresh || d->modCache.empty() || now - d->modTime > std::chrono::seconds(1)) {
        d->modCache = platformModules();
        std::sort(d->modCache.begin(), d->modCache.end(),
                  [](const ModuleInfo& a, const ModuleInfo& b) { return a.base < b.base; });
        d->modTime = now;
    }
    return d->modCache;
}

std::optional<ModuleInfo> Process::findModule(std::string_view name) const
{
    for (auto& m : modules())
        if (iequals(m.name, name)) return m;
    return std::nullopt;
}

std::optional<ModuleInfo> Process::moduleAt(uint64_t address) const
{
    auto mods = modules();
    auto it = std::upper_bound(mods.begin(), mods.end(), address,
                               [](uint64_t a, const ModuleInfo& m) { return a < m.base; });
    if (it == mods.begin()) return std::nullopt;
    --it;
    if (address >= it->base && address < it->end()) return *it;
    return std::nullopt;
}

std::string Process::describeAddress(uint64_t address) const
{
    if (auto m = moduleAt(address)) {
        std::string off = hexAddress(address - m->base);
        size_t nz = off.find_first_not_of('0');
        off.erase(0, nz == std::string::npos ? off.size() - 1 : nz);
        return m->name + "+" + off;
    }
    return hexAddress(address);
}

void Process::registerSymbol(const std::string& name, uint64_t address)
{
    std::lock_guard lock(d->mtx);
    d->symbols[toLower(name)] = address;
}

void Process::unregisterSymbol(const std::string& name)
{
    std::lock_guard lock(d->mtx);
    d->symbols.erase(toLower(name));
}

std::optional<uint64_t> Process::symbol(const std::string& name) const
{
    std::lock_guard lock(d->mtx);
    auto it = d->symbols.find(toLower(name));
    if (it == d->symbols.end()) return std::nullopt;
    return it->second;
}

std::optional<uint32_t> Process::findByName(std::string_view name)
{
    for (auto& p : enumerate())
        if (iequals(p.name, name)) return p.pid;
    // Linux tronque "comm" à 15 caractères : on tolère un préfixe.
    if (name.size() > 15) {
        for (auto& p : enumerate())
            if (p.name.size() == 15 && iequals(p.name, name.substr(0, 15))) return p.pid;
    }
    return std::nullopt;
}

} // namespace cm
