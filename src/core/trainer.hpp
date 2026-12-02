// CheatMagic - format des trainers autonomes.
//
// Un trainer = binaire "stub" (pré-compilé, sans dépendance) + configuration ajoutée à la fin :
//   [stub][charge utile][taille u64][magie "CMTRAIN1"]
// La charge utile v2 ajoute la couleur d'accent et un module de musique ; la v1 reste lisible.
#pragma once

#include "types.hpp"

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace cm {

enum class HotKey : uint16_t {
    None = 0,
    F1 = 1, F2, F3, F4, F5, F6, F7, F8, F9, F10, F11, F12,
    Num0 = 20, Num1, Num2, Num3, Num4, Num5, Num6, Num7, Num8, Num9,
    Key0 = 40, Key1, Key2, Key3, Key4, Key5, Key6, Key7, Key8, Key9,
    KeyA = 60, // ... KeyZ = 85
};
std::string hotkeyName(HotKey k);
std::vector<HotKey> allHotkeys();

enum class TrainerAction : uint8_t {
    ToggleFreeze = 0, // gèle / dégèle à la valeur donnée
    SetValue = 1,     // écrit la valeur une fois
    ToggleScript = 2, // active / désactive un script de patch
    AddValue = 3,     // ajoute la valeur (ex : +1000 or)
};
const char* trainerActionLabel(TrainerAction a);

struct TrainerCheat {
    std::string name;
    HotKey key = HotKey::None;
    TrainerAction action = TrainerAction::ToggleFreeze;
    std::string address; // expression
    ValueType type = ValueType::Int32;
    std::string value;
    bool hex = false;
    std::string script;
};

struct TrainerConfig {
    std::string title = "Trainer";
    std::string processName;
    std::string about;
    std::vector<TrainerCheat> cheats;
    // Interface graphique du trainer (format v2).
    uint32_t accent = 0x35E0FF;  // couleur d'accent 0xRRGGBB
    std::vector<uint8_t> music;  // module tracker (.xm / .mod / .s3m) joué en boucle, vide = silence
};

// Taille maximale du module embarqué.
constexpr size_t kMaxTrainerMusic = 32u << 20;

std::vector<uint8_t> serializeTrainer(const TrainerConfig& cfg);
std::optional<TrainerConfig> deserializeTrainer(const std::vector<uint8_t>& data);

// Concatène le stub et la configuration dans outPath (rendu exécutable sous Linux).
bool buildTrainer(const std::string& stubPath, const std::string& outPath, const TrainerConfig& cfg,
                  std::string* error);
// Lit la configuration embarquée à la fin d'un exécutable.
std::optional<TrainerConfig> loadEmbeddedTrainer(const std::string& exePath);

} // namespace cm
