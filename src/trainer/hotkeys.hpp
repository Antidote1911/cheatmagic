// Lecture des raccourcis clavier du trainer (globaux si possible).
#pragma once

#include "trainer.hpp"

#include <vector>

class HotkeyReader {
public:
    HotkeyReader();
    ~HotkeyReader();
    // terminal : lit aussi les touches du terminal (interface console sous Linux).
    void init(const std::vector<cm::HotKey>& keys, bool terminal = true);
    // Touches nouvellement pressées depuis le dernier appel.
    std::vector<cm::HotKey> poll();
    // true : raccourcis globaux (fonctionnent pendant que le jeu a le focus).
    bool global() const { return global_; }

private:
    std::vector<cm::HotKey> keys_;
    bool global_ = false;
#ifdef _WIN32
    std::vector<bool> prev_;
#else
    std::vector<int> fds_;
    bool rawTerm_ = false;
#endif
};

#ifndef _WIN32
// Conversion d'un code de touche evdev (= keycode X11 - 8).
cm::HotKey hotkeyFromEvdev(int code);
#endif
