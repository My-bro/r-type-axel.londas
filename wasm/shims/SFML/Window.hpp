/*
** R-Type — cible WebAssembly
**
** Remplace <SFML/Window.hpp>.
**
** Le clavier et la souris sont lus par scrutation, comme dans SFML : le
** shim tient un instantané de l'état, rafraîchi par la pompe d'évènements
** SDL à chaque frame. Le code de jeu continue donc d'appeler
** sf::Keyboard::isKeyPressed sans rien savoir de SDL.
*/

#ifndef WASM_SHIM_SFML_WINDOW_HPP_
    #define WASM_SHIM_SFML_WINDOW_HPP_

#include <cstdint>
#include <string>

#include "System.hpp"

namespace sf {

class RenderWindow;

// ---------------------------------------------------------------- VideoMode

class VideoMode {
    public:
        constexpr VideoMode() = default;
        constexpr VideoMode(unsigned int w, unsigned int h, unsigned int bpp = 32)
            : width(w), height(h), bitsPerPixel(bpp) {}

        static VideoMode getDesktopMode();

        unsigned int width{};
        unsigned int height{};
        unsigned int bitsPerPixel{32};
};

// ----------------------------------------------------------------- Keyboard

class Keyboard {
    public:
        enum Key {
            Unknown = -1,
            A = 0, B, C, D, E, F, G, H, I, J, K, L, M,
            N, O, P, Q, R, S, T, U, V, W, X, Y, Z,
            Num0, Num1, Num2, Num3, Num4,
            Num5, Num6, Num7, Num8, Num9,
            Escape, LControl, LShift, LAlt, RControl, RShift, RAlt,
            Space, Enter, Backspace, Tab,
            Left, Right, Up, Down,
            KeyCount
        };

        static bool isKeyPressed(Key key);
};

// -------------------------------------------------------------------- Mouse

class Mouse {
    public:
        enum Button { Left = 0, Right, Middle, ButtonCount };

        static bool isButtonPressed(Button button);
        /** Position en pixels fenêtre, comme SFML. */
        static Vector2i getPosition();
        static Vector2i getPosition(const RenderWindow &relativeTo);
};

// -------------------------------------------------------------------- Event

class Event {
    public:
        enum EventType {
            Closed = 0,
            Resized,
            LostFocus,
            GainedFocus,
            TextEntered,
            KeyPressed,
            KeyReleased,
            MouseWheelScrolled,
            MouseButtonPressed,
            MouseButtonReleased,
            MouseMoved,
            MouseEntered,
            MouseLeft,
            Count
        };

        struct SizeEvent { unsigned int width; unsigned int height; };
        struct KeyEvent {
            Keyboard::Key code;
            bool alt; bool control; bool shift; bool system;
        };
        struct TextEvent { std::uint32_t unicode; };
        struct MouseMoveEvent { int x; int y; };
        struct MouseButtonEvent { Mouse::Button button; int x; int y; };
        struct MouseWheelScrollEvent { float delta; int x; int y; };

        EventType type{Count};

        // SFML expose ces champs dans une union anonyme. On les garde en
        // membres distincts : le coût mémoire est négligeable et l'accès
        // reste `event.mouseButton.button`, identique côté appelant.
        SizeEvent size{};
        KeyEvent key{};
        TextEvent text{};
        MouseMoveEvent mouseMove{};
        MouseButtonEvent mouseButton{};
        MouseWheelScrollEvent mouseWheelScroll{};
};

}

#endif /* !WASM_SHIM_SFML_WINDOW_HPP_ */
