// CheatMagic - désassembleur x86/x64 (Capstone, optionnel).
#pragma once

#include <atomic>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace cm {

class Process;

// Registres dans l'ordre de CpuRegisters : rax rbx rcx rdx rsi rdi rbp rsp r8…r15, puis rip.
constexpr uint8_t kNoReg = 0xFF, kRegRip = 16;

// Opérande mémoire d'une instruction (le premier s'il y en a plusieurs).
struct MemOperand {
    bool present = false;
    uint8_t base = kNoReg, index = kNoReg, scale = 1;
    int64_t disp = 0;
    uint8_t size = 0;     // taille de l'accès en octets (0 = inconnue)
    bool segment = false; // fs:/gs: (base de segment inconnue)
};

struct Instruction {
    uint64_t address = 0;
    std::vector<uint8_t> bytes;
    std::string mnemonic;
    std::string operands;
    uint8_t dispOffset = 0, dispSize = 0, immOffset = 0, immSize = 0;
    bool relativeBranch = false;
    bool isCall = false, isJump = false, isRet = false;
    std::optional<uint64_t> target; // destination d'un saut ou d'un appel direct
    MemOperand mem;
    std::string text() const { return operands.empty() ? mnemonic : mnemonic + " " + operands; }
    uint64_t end() const { return address + bytes.size(); }
    // Adresse visée par un opérande [rip ± X].
    std::optional<uint64_t> ripTarget() const
    {
        if (!mem.present || mem.base != kRegRip || mem.index != kNoReg) return std::nullopt;
        return end() + static_cast<uint64_t>(mem.disp);
    }
};

struct CpuRegisters;
// Famille d'un registre général (rax/eax/ax/al/ah → 0, ordre de CpuRegisters), 16 pour rip, -1 sinon.
int registerFamily(std::string_view name);
uint64_t registerValue(const CpuRegisters& regs, uint8_t family);
// Adresse visée par l'opérande mémoire, d'après les registres avant l'exécution de l'instruction.
std::optional<uint64_t> effectiveAddress(const Instruction& ins, const CpuRegisters& regs, bool is64);

bool disassemblerAvailable();
std::vector<Instruction> disassemble(const uint8_t* data, size_t len, uint64_t address, bool is64, size_t maxCount);
std::vector<Instruction> disassemble(const Process& proc, uint64_t address, size_t maxCount);
std::optional<Instruction> disassembleOne(const Process& proc, uint64_t address);
// Retrouve l'instruction qui se termine juste avant 'address' (heuristique de décodage arrière).
std::optional<Instruction> previousInstruction(const Process& proc, uint64_t address);
// Signature AOB unique pour l'instruction (décalages/adresses relatives remplacés par ??).
std::optional<std::string> makeSignature(const Process& proc, uint64_t address, std::string* moduleName,
                                         std::string* error);

// Modèle de script d'injection de code à 'address' : les instructions recouvertes par un « jmp »
// de 5 octets sont recopiées dans une zone allouée (sauts et accès rip relogés en adresses
// "module"+décalage), suivies d'un retour. L'utilisateur ajoute son code sous « newmem: ».
std::optional<std::string> injectionScript(const Process& proc, uint64_t address, std::string* error);

// Parcours linéaire du code exécutable d'un module (ou de toute la mémoire exécutable si 'module'
// est vide). 'visit' reçoit chaque instruction décodée ; renvoyer false arrête le parcours.
// 'progress' (0 à 1) peut être nul ; le parcours s'arrête si *cancel devient vrai.
struct SweepOptions {
    const std::atomic<bool>* cancel = nullptr;
    void (*progress)(double, void*) = nullptr;
    void* progressData = nullptr;
};
void sweepCode(const Process& proc, const std::string& module, const SweepOptions& options,
               const std::function<bool(const Instruction&)>& visit);

} // namespace cm
