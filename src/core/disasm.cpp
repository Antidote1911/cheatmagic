#include "i18n.hpp"
#include "disasm.hpp"

#include "process.hpp"
#include "script.hpp"
#include "types.hpp"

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
                if (grp == CS_GRP_JUMP || grp == CS_GRP_CALL || grp == CS_GRP_BRANCH_RELATIVE) {
                    if (grp == CS_GRP_BRANCH_RELATIVE) i.relativeBranch = true;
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
