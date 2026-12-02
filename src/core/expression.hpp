// CheatMagic - évaluation d'expressions d'adresse compatibles Cheat Engine.
//
//   7FF61234ABCD            nombre hexadécimal (base par défaut, comme CE)
//   0x1234 / #100           hexadécimal explicite / décimal
//   game.exe+1F00           module + décalage
//   "ld-linux-x86-64.so.2"  nom de module entre guillemets
//   [[game.exe+10]+20]+8    déréférencement de pointeurs
//   monSymbole+4            symbole défini (define / registersymbol / aobscan)
#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>

namespace cm {

class Process;
using SymbolMap = std::unordered_map<std::string, uint64_t>; // clés en minuscules

std::optional<uint64_t> evaluateAddress(const Process* proc, std::string_view expr, std::string* error = nullptr,
                                        const SymbolMap* extra = nullptr);

} // namespace cm
