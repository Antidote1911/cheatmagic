// Fenêtre minimale à tampon d'image logiciel (pixels 0x00RRGGBB), sans aucune bibliothèque :
// Win32/GDI sous Windows, protocole X11 parlé directement sur le socket sous Linux.
#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

struct WinEvent {
    enum Type { Close, MouseDown, MouseMove, MouseLeave, Wheel, Key } type;
    int x = 0, y = 0;
    int value = 0; // Wheel : +1 haut / -1 bas ; Key : code evdev (Linux)
};

class Window {
public:
    Window();
    ~Window();
    Window(const Window&) = delete;
    Window& operator=(const Window&) = delete;

    bool open(int width, int height, const std::string& title);
    void close();
    // false si la connexion au serveur d'affichage est perdue.
    bool poll(std::vector<WinEvent>& events);
    void present(const uint32_t* pixels);
    // Windows : appelé pendant les boucles modales (déplacement de la fenêtre).
    void setIdleCallback(std::function<void()> cb);

private:
    struct Impl;
    Impl* d_ = nullptr;
};
