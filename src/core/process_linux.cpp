// Implémentation Linux de Process : /proc, process_vm_readv/writev, /proc/pid/mem.
#ifndef _WIN32

#include "i18n.hpp"
#include "process_impl.hpp"
#include "types.hpp"

#include <dirent.h>
#include <fcntl.h>
#include <signal.h>
#include <sys/uio.h>
#include <unistd.h>

#include <cerrno>
#include <cstring>
#include <fstream>
#include <sstream>

namespace cm {

namespace {

std::string readFileStr(const std::string& path)
{
    std::ifstream f(path, std::ios::binary);
    if (!f) return {};
    std::ostringstream ss;
    ss << f.rdbuf();
    return ss.str();
}

std::string readLink(const std::string& path)
{
    char buf[4096];
    ssize_t n = ::readlink(path.c_str(), buf, sizeof(buf) - 1);
    if (n <= 0) return {};
    buf[n] = 0;
    std::string s(buf);
    const std::string del = " (deleted)";
    if (s.size() > del.size() && s.compare(s.size() - del.size(), del.size(), del) == 0)
        s.resize(s.size() - del.size());
    return s;
}

std::string baseName(const std::string& p)
{
    auto pos = p.find_last_of("/\\");
    return pos == std::string::npos ? p : p.substr(pos + 1);
}

// Nom "humain" du processus ; pour Wine/Proton on utilise argv[0] (le .exe Windows).
void processName(uint32_t pid, std::string& name, std::string& path)
{
    std::string dir = "/proc/" + std::to_string(pid);
    path = readLink(dir + "/exe");
    std::string exeBase = baseName(path);
    std::string cmd = readFileStr(dir + "/cmdline");
    std::string argv0 = cmd.substr(0, cmd.find('\0'));
    if (!exeBase.empty() && exeBase.rfind("wine", 0) != 0) {
        name = exeBase;
        return;
    }
    if (!argv0.empty()) {
        name = baseName(argv0);
        if (!exeBase.empty() && exeBase.rfind("wine", 0) == 0) path = argv0;
        return;
    }
    name = trim(readFileStr(dir + "/comm"));
}

struct MapLine {
    uint64_t start = 0, end = 0;
    char perms[5] = {};
    std::string path;
};

std::vector<MapLine> readMaps(uint32_t pid)
{
    std::vector<MapLine> out;
    std::ifstream f("/proc/" + std::to_string(pid) + "/maps");
    std::string line;
    while (std::getline(f, line)) {
        MapLine m;
        unsigned long long s = 0, e = 0;
        char perms[5] = {};
        int pathPos = 0;
        if (std::sscanf(line.c_str(), "%llx-%llx %4s %*s %*s %*s %n", &s, &e, perms, &pathPos) < 3) continue;
        m.start = s;
        m.end = e;
        std::memcpy(m.perms, perms, 5);
        if (pathPos > 0 && static_cast<size_t>(pathPos) < line.size()) m.path = trim(line.substr(pathPos));
        out.push_back(std::move(m));
    }
    return out;
}

} // namespace

std::string permissionHint()
{
    return T("Accès refusé à la mémoire du processus.\n"
           "Solutions :\n"
           "  • lancer CheatMagic avec sudo ;\n"
           "  • ou donner la capacité : sudo setcap cap_sys_ptrace=eip ./cheatmagic ;\n"
           "  • ou autoriser ptrace : echo 0 | sudo tee /proc/sys/kernel/yama/ptrace_scope ;\n"
           "  • ou lancer le jeu depuis CheatMagic (menu Processus > Lancer un exécutable).");
}

std::vector<ProcessInfo> Process::enumerate()
{
    std::vector<ProcessInfo> out;
    DIR* dir = ::opendir("/proc");
    if (!dir) return out;
    while (auto* ent = ::readdir(dir)) {
        char* endp = nullptr;
        unsigned long pid = std::strtoul(ent->d_name, &endp, 10);
        if (!endp || *endp || pid == 0) continue;
        ProcessInfo pi;
        pi.pid = static_cast<uint32_t>(pid);
        processName(pi.pid, pi.name, pi.path);
        if (pi.name.empty()) continue;
        out.push_back(std::move(pi));
    }
    ::closedir(dir);
    return out;
}

bool Process::open(uint32_t pid)
{
    close();
    std::string dir = "/proc/" + std::to_string(pid);
    if (::access(dir.c_str(), F_OK) != 0) {
        d->setError(T("Processus introuvable."));
        return false;
    }
    d->pid = pid;
    processName(pid, d->name, d->path);
    d->memfd = ::open((dir + "/mem").c_str(), O_RDWR | O_CLOEXEC);
    if (d->memfd < 0) d->memfd = ::open((dir + "/mem").c_str(), O_RDONLY | O_CLOEXEC);

    // Architecture : classe ELF de l'exécutable.
    d->is64 = true;
    {
        std::ifstream f(dir + "/exe", std::ios::binary);
        char hdr[5] = {};
        if (f.read(hdr, 5) && std::memcmp(hdr, "\x7f" "ELF", 4) == 0) d->is64 = (hdr[4] == 2);
    }
    d->opened = true;

    // Test d'accès réel.
    bool ok = false;
    for (auto& r : regions()) {
        uint8_t b;
        if (r.readable && read(r.base, &b, 1) == 1) {
            ok = true;
            break;
        }
    }
    if (!ok) {
        d->opened = false;
        if (d->memfd >= 0) ::close(d->memfd);
        d->memfd = -1;
        d->setError(permissionHint());
        return false;
    }

    // Jeu Windows sous Wine : regarde l'en-tête PE du .exe principal (32 ou 64 bits).
    if (d->name.size() > 4 && iequals(std::string_view(d->name).substr(d->name.size() - 4), ".exe")) {
        if (auto m = findModule(d->name)) {
            auto lfanew = readValue<uint32_t>(m->base + 0x3C);
            if (lfanew) {
                auto machine = readValue<uint16_t>(m->base + *lfanew + 4);
                if (machine && *machine == 0x14c) d->is64 = false;
                if (machine && *machine == 0x8664) d->is64 = true;
            }
        }
    }
    return true;
}

void Process::close()
{
    if (d->suspended) resume();
    if (d->memfd >= 0) ::close(d->memfd);
    d->memfd = -1;
    d->opened = false;
    d->pid = 0;
    std::lock_guard lock(d->mtx);
    d->modCache.clear();
    d->symbols.clear();
}

bool Process::isAlive() const
{
    if (!d->opened) return false;
    std::string stat = readFileStr("/proc/" + std::to_string(d->pid) + "/stat");
    if (stat.empty()) return false;
    auto p = stat.rfind(')');
    if (p != std::string::npos && p + 2 < stat.size() && (stat[p + 2] == 'Z' || stat[p + 2] == 'X')) return false;
    return true;
}

size_t Process::read(uint64_t address, void* buffer, size_t size) const
{
    if (!d->opened || size == 0) return 0;
    iovec local{buffer, size};
    iovec remote{reinterpret_cast<void*>(address), size};
    ssize_t n = ::process_vm_readv(static_cast<pid_t>(d->pid), &local, 1, &remote, 1, 0);
    if (n > 0) return static_cast<size_t>(n);
    if (n < 0 && errno == EFAULT) return 0;
    if (d->memfd >= 0) {
        ssize_t r = ::pread(d->memfd, buffer, size, static_cast<off_t>(address));
        if (r > 0) return static_cast<size_t>(r);
    }
    return 0;
}

bool Process::write(uint64_t address, const void* buffer, size_t size)
{
    if (!d->opened || size == 0) return false;
    iovec local{const_cast<void*>(buffer), size};
    iovec remote{reinterpret_cast<void*>(address), size};
    ssize_t n = ::process_vm_writev(static_cast<pid_t>(d->pid), &local, 1, &remote, 1, 0);
    if (n == static_cast<ssize_t>(size)) return true;
    // Pages en lecture seule (code) : /proc/pid/mem force l'écriture.
    if (d->memfd >= 0) {
        ssize_t r = ::pwrite(d->memfd, buffer, size, static_cast<off_t>(address));
        if (r == static_cast<ssize_t>(size)) return true;
    }
    d->setError(std::string(T("Écriture impossible : ")) + std::strerror(errno));
    return false;
}

std::vector<MemoryRegion> Process::regions() const
{
    std::vector<MemoryRegion> out;
    if (!d->pid) return out;
    for (auto& m : readMaps(d->pid)) {
        if (m.path == "[vvar]" || m.path == "[vsyscall]" || m.path == "[vvar_vclock]") continue;
        MemoryRegion r;
        r.base = m.start;
        r.size = m.end - m.start;
        r.readable = m.perms[0] == 'r';
        r.writable = m.perms[1] == 'w';
        r.executable = m.perms[2] == 'x';
        r.shared = m.perms[3] == 's';
        r.file = m.path;
        r.image = !m.path.empty() && m.path[0] == '/';
        out.push_back(std::move(r));
    }
    return out;
}

std::vector<ModuleInfo> Process::platformModules() const
{
    std::vector<ModuleInfo> mods;
    if (!d->pid) return mods;
    std::unordered_map<std::string, size_t> index;
    long last = -1;
    for (auto& m : readMaps(d->pid)) {
        bool isFile = !m.path.empty() && m.path[0] == '/' && m.path.rfind("/dev/", 0) != 0;
        if (isFile) {
            auto it = index.find(m.path);
            if (it == index.end()) {
                ModuleInfo mi;
                mi.path = m.path;
                mi.name = baseName(m.path);
                mi.base = m.start;
                mi.size = m.end - m.start;
                index[m.path] = mods.size();
                last = static_cast<long>(mods.size());
                mods.push_back(std::move(mi));
            } else {
                auto& mi = mods[it->second];
                if (m.end > mi.end()) mi.size = m.end - mi.base;
                last = static_cast<long>(it->second);
            }
        } else if (m.path.empty() && last >= 0 && mods[last].end() == m.start) {
            // .bss anonyme qui suit directement le module : fait partie de ses données statiques.
            mods[last].size = m.end - mods[last].base;
        } else {
            last = -1;
        }
    }
    return mods;
}

bool Process::suspend()
{
    if (!d->opened) return false;
    if (::kill(static_cast<pid_t>(d->pid), SIGSTOP) != 0) return false;
    d->suspended = true;
    return true;
}

bool Process::resume()
{
    if (!d->pid) return false;
    if (::kill(static_cast<pid_t>(d->pid), SIGCONT) != 0) return false;
    d->suspended = false;
    return true;
}

} // namespace cm

#endif
