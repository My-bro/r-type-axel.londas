/*
** R-Type — cible WebAssembly
**
** Remplace <SFML/Graphics.hpp>.
**
** Les ressources (Texture, Font) sont tenues par shared_ptr : TextureHandler
** range des sf::Texture par valeur dans une std::map et en distribue des
** pointeurs, donc le type doit rester copiable sans dupliquer la texture GPU.
**
** SDL n'apparaît pas dans cet en-tête : les données natives vivent derrière
** des types incomplets, définis dans wasm/src/sfml_sdl.cpp. Le code de jeu
** compile donc sans jamais voir SDL.
*/

#ifndef WASM_SHIM_SFML_GRAPHICS_HPP_
    #define WASM_SHIM_SFML_GRAPHICS_HPP_

#include <cstdint>
#include <memory>
#include <string>

#include "System.hpp"
#include "Window.hpp"

namespace sf {

namespace priv {
struct TextureData;
struct FontData;
struct WindowData;
}

class RenderWindow;

// -------------------------------------------------------------------- Color

class Color {
    public:
        constexpr Color() = default;
        constexpr Color(std::uint8_t red, std::uint8_t green, std::uint8_t blue,
                        std::uint8_t alpha = 255)
            : r(red), g(green), b(blue), a(alpha) {}

        std::uint8_t r{0};
        std::uint8_t g{0};
        std::uint8_t b{0};
        std::uint8_t a{255};

        static const Color Black;
        static const Color White;
        static const Color Red;
        static const Color Green;
        static const Color Blue;
        static const Color Yellow;
        static const Color Magenta;
        static const Color Cyan;
        static const Color Transparent;
};

inline const Color Color::Black{0, 0, 0};
inline const Color Color::White{255, 255, 255};
inline const Color Color::Red{255, 0, 0};
inline const Color Color::Green{0, 255, 0};
inline const Color Color::Blue{0, 0, 255};
inline const Color Color::Yellow{255, 255, 0};
inline const Color Color::Magenta{255, 0, 255};
inline const Color Color::Cyan{0, 255, 255};
inline const Color Color::Transparent{0, 0, 0, 0};

constexpr bool operator==(const Color &a, const Color &b)
{
    return a.r == b.r && a.g == b.g && a.b == b.b && a.a == b.a;
}
constexpr bool operator!=(const Color &a, const Color &b) { return !(a == b); }

// ----------------------------------------------------------------- Drawable

class Drawable {
    public:
        virtual ~Drawable() = default;
        virtual void draw(RenderWindow &target) const = 0;
};

/** Position, échelle, rotation et origine — le tronc commun de SFML. */
class Transformable {
    public:
        void setPosition(float x, float y) { _position = {x, y}; }
        void setPosition(const Vector2f &p) { _position = p; }
        void move(float dx, float dy) { _position.x += dx; _position.y += dy; }
        void move(const Vector2f &d) { _position += d; }
        const Vector2f &getPosition() const { return _position; }

        void setScale(float sx, float sy) { _scale = {sx, sy}; }
        void setScale(const Vector2f &s) { _scale = s; }
        const Vector2f &getScale() const { return _scale; }

        void setRotation(float degrees) { _rotation = degrees; }
        float getRotation() const { return _rotation; }

        void setOrigin(float x, float y) { _origin = {x, y}; }
        void setOrigin(const Vector2f &o) { _origin = o; }
        const Vector2f &getOrigin() const { return _origin; }

    protected:
        Vector2f _position{0.f, 0.f};
        Vector2f _scale{1.f, 1.f};
        Vector2f _origin{0.f, 0.f};
        float _rotation{0.f};
};

// ------------------------------------------------------------------ Texture

class Texture {
    public:
        Texture();
        Texture(const Texture &other);
        Texture(Texture &&other) noexcept;
        Texture &operator=(const Texture &other);
        Texture &operator=(Texture &&other) noexcept;
        ~Texture();

        bool loadFromFile(const std::string &path, const IntRect &area = IntRect());
        Vector2u getSize() const;
        void setSmooth(bool smooth);
        bool isSmooth() const { return _smooth; }
        void setRepeated(bool) {}

        /** Réservé à l'implémentation SDL. */
        const std::shared_ptr<priv::TextureData> &data() const { return _data; }

    private:
        std::shared_ptr<priv::TextureData> _data;
        bool _smooth{false};
};

// ------------------------------------------------------------------- Sprite

class Sprite : public Drawable, public Transformable {
    public:
        Sprite() = default;
        explicit Sprite(const Texture &texture) { setTexture(texture); }

        void setTexture(const Texture &texture, bool resetRect = false);
        const Texture *getTexture() const { return _texture; }

        void setTextureRect(const IntRect &rect) { _textureRect = rect; _hasRect = true; }
        const IntRect &getTextureRect() const { return _textureRect; }

        void setColor(const Color &color) { _color = color; }
        const Color &getColor() const { return _color; }

        FloatRect getLocalBounds() const;
        FloatRect getGlobalBounds() const;

        void draw(RenderWindow &target) const override;

    private:
        const Texture *_texture{nullptr};
        IntRect _textureRect{};
        bool _hasRect{false};
        Color _color{Color::White};
};

// --------------------------------------------------------------------- Font

class Font {
    public:
        Font();
        Font(const Font &other);
        Font &operator=(const Font &other);
        ~Font();

        bool loadFromFile(const std::string &path);

        /** Réservé à l'implémentation SDL. */
        const std::shared_ptr<priv::FontData> &data() const { return _data; }

    private:
        std::shared_ptr<priv::FontData> _data;
};

// --------------------------------------------------------------------- Text

class Text : public Drawable, public Transformable {
    public:
        enum Style { Regular = 0, Bold = 1, Italic = 2, Underlined = 4, StrikeThrough = 8 };

        Text() = default;
        Text(const std::string &string, const Font &font, unsigned int characterSize = 30)
            : _font(&font), _string(string), _characterSize(characterSize) {}

        void setFont(const Font &font) { _font = &font; _dirty = true; }
        const Font *getFont() const { return _font; }

        void setString(const std::string &value)
        {
            if (value != _string) { _string = value; _dirty = true; }
        }
        const std::string &getString() const { return _string; }

        void setCharacterSize(unsigned int size)
        {
            if (size != _characterSize) { _characterSize = size; _dirty = true; }
        }
        unsigned int getCharacterSize() const { return _characterSize; }

        void setFillColor(const Color &color) { _fillColor = color; }
        void setColor(const Color &color) { _fillColor = color; }
        const Color &getFillColor() const { return _fillColor; }

        void setOutlineColor(const Color &color) { _outlineColor = color; }
        void setOutlineThickness(float thickness) { _outlineThickness = thickness; }
        void setStyle(std::uint32_t style) { _style = style; _dirty = true; }

        FloatRect getLocalBounds() const;
        FloatRect getGlobalBounds() const;

        void draw(RenderWindow &target) const override;

    private:
        void ensureTexture() const;

        const Font *_font{nullptr};
        std::string _string;
        unsigned int _characterSize{30};
        Color _fillColor{Color::White};
        Color _outlineColor{Color::Black};
        float _outlineThickness{0.f};
        std::uint32_t _style{Regular};

        // Le rendu d'un texte est coûteux : on le garde en cache tant que la
        // chaîne, la taille et la police ne changent pas.
        mutable std::shared_ptr<priv::TextureData> _cache;
        mutable Vector2f _cacheSize{0.f, 0.f};
        mutable bool _dirty{true};
};

// ----------------------------------------------------------- RectangleShape

class RectangleShape : public Drawable, public Transformable {
    public:
        RectangleShape() = default;
        explicit RectangleShape(const Vector2f &size) : _size(size) {}

        void setSize(const Vector2f &size) { _size = size; }
        const Vector2f &getSize() const { return _size; }

        void setFillColor(const Color &color) { _fillColor = color; }
        const Color &getFillColor() const { return _fillColor; }
        void setOutlineColor(const Color &color) { _outlineColor = color; }
        void setOutlineThickness(float thickness) { _outlineThickness = thickness; }

        FloatRect getLocalBounds() const { return {0.f, 0.f, _size.x, _size.y}; }
        FloatRect getGlobalBounds() const;

        void draw(RenderWindow &target) const override;

    private:
        Vector2f _size{0.f, 0.f};
        Color _fillColor{Color::White};
        Color _outlineColor{Color::Transparent};
        float _outlineThickness{0.f};
};

// --------------------------------------------------------------------- View

class View {
    public:
        View() = default;
        explicit View(const FloatRect &rect)
            : _center(rect.left + rect.width / 2.f, rect.top + rect.height / 2.f),
              _size(rect.width, rect.height) {}
        View(const Vector2f &center, const Vector2f &size) : _center(center), _size(size) {}

        void setCenter(float x, float y) { _center = {x, y}; }
        void setCenter(const Vector2f &center) { _center = center; }
        const Vector2f &getCenter() const { return _center; }

        void setSize(float w, float h) { _size = {w, h}; }
        void setSize(const Vector2f &size) { _size = size; }
        const Vector2f &getSize() const { return _size; }

    private:
        Vector2f _center{0.f, 0.f};
        Vector2f _size{0.f, 0.f};
};

// ------------------------------------------------------------- RenderWindow

class RenderWindow {
    public:
        RenderWindow();
        RenderWindow(VideoMode mode, const std::string &title);
        ~RenderWindow();

        RenderWindow(const RenderWindow &) = delete;
        RenderWindow &operator=(const RenderWindow &) = delete;

        void create(VideoMode mode, const std::string &title);
        void close();
        bool isOpen() const;

        /** Sans effet : c'est requestAnimationFrame qui cadence la page. */
        void setFramerateLimit(unsigned int) {}
        void setVerticalSyncEnabled(bool) {}
        void setKeyRepeatEnabled(bool) {}
        void setMouseCursorVisible(bool visible);
        void setTitle(const std::string &title);

        bool pollEvent(Event &event);

        void clear(const Color &color = Color::Black);
        void draw(const Drawable &drawable);
        void display();

        Vector2u getSize() const;

        void setView(const View &view);
        const View &getView() const { return _view; }
        View getDefaultView() const;

        Vector2f mapPixelToCoords(const Vector2i &point) const;
        Vector2f mapPixelToCoords(const Vector2i &point, const View &view) const;
        Vector2i mapCoordsToPixel(const Vector2f &point) const;

        /** Réservé à l'implémentation SDL. */
        priv::WindowData *data() const { return _data.get(); }

    private:
        std::unique_ptr<priv::WindowData> _data;
        View _view;
        bool _open{false};
};

}

#endif /* !WASM_SHIM_SFML_GRAPHICS_HPP_ */
