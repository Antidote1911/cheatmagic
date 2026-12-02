// CheatMagic - désassembleur x86/x64 (Capstone, optionnel).
#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace cm {

class Process;

struct Instruction {
    uint64_t address = 0;
    std::vector<uint8_t> bytes;
    std::string mnemonic;
    std::string operands;
    uint8_t dispOffset = 0, dispSize = 0, immOffset = 0, immSize = 0;
    bool relativeBranch = false;
    std::string text() const { return operands.empty() ? mnemonic : mnemonic + " " + operands; }
};

bool disassemblerAvailable();
std::vector<Instruction> disassemble(const uint8_t* data, size_t len, uint64_t address, bool is64, size_t maxCount);
std::vector<Instruction> disassemble(const Process& proc, uint64_t address, size_t maxCount);
std::optional<Instruction> disassembleOne(const Process& proc, uint64_t address);
// Retrouve l'instruction qui se termine juste avant 'address' (heuristique de décodage arrière).
std::optional<Instruction> previousInstruction(const Process& proc, uint64_t address);
// Signature AOB unique pour l'instruction (décalages/adresses relatives remplacés par ??).
std::optional<std::string> makeSignature(const Process& proc, uint64_t address, std::string* moduleName,
                                         std::string* error);

} // namespace cm
