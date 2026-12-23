// CheatMagic - noms de fonctions des modules : symboles ELF (.symtab / .dynsym, lus dans le
// fichier), exports PE (lus en mémoire, donc aussi sous Wine/Proton), emplacements GOT / IAT des
// fonctions importées, et décodage des noms Rust (v0 et ancien format) et C++.
#pragma once

#include <cstdint>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace cm {

class Process;

struct SymbolHit {
    std::string name;      // nom complet décodé : <chenille_neon::game::Game>::update
    std::string shortName; // nom court : Game::update
    uint64_t start = 0;    // adresse du début de la fonction
    uint64_t offset = 0;   // décalage de l'adresse demandée dans la fonction
};

class SymbolTable {
public:
    explicit SymbolTable(const Process& proc);
    ~SymbolTable();

    // Fonction qui contient 'address' (chargement paresseux des symboles du module).
    std::optional<SymbolHit> lookup(uint64_t address);
    // Fonction importée dont l'adresse est rangée à 'slot' (entrée GOT ou IAT).
    std::optional<std::string> importAt(uint64_t slot);
    // Oublie tout (processus changé, modules rechargés).
    void clear();

    struct Module;

private:
    Module* moduleFor(uint64_t address);
    const Process& proc_;
    std::mutex mtx_;
    std::map<std::string, std::unique_ptr<Module>> modules_; // clé : chemin + base
};

// Nom lisible d'un symbole décoré (Rust v0 « _R… », Rust ancien « _ZN…17h…E », C++ Itanium).
// Retourne le nom tel quel s'il n'est pas décoré ou pas reconnu.
std::string demangle(std::string_view name);
// Nom court pour l'affichage : sans paramètres génériques ni chemin de crate, deux derniers éléments.
std::string shortSymbolName(std::string_view demangled);

} // namespace cm
