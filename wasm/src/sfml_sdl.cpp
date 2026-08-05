/*
** R-Type — cible WebAssembly
**
** Implémentation du shim SFML sur SDL2. Seul fichier du portage à connaître
** SDL : le code de jeu ne voit que les en-têtes de wasm/shims/SFML.
**
** Choix structurants :
**
**  - La View devient la « logical size » de SDL. Le client dessine dans un
**    espace virtuel 1920x1080 affiché en 960x540 ; SDL_RenderSetLogicalSize
**    fait exactement cette mise à l'échelle, et fournit au passage la
**    conversion pixel -> monde dont mapPixelToCoords a besoin.
**
**  - Le clavier et la souris sont lus par scrutation. SDL entretient déjà un
**    instantané de l'état, donc isKeyPressed n'a rien à mettre en cache.
**
**  - Le texte est coûteux à rendre : chaque sf::Text garde sa texture tant
**    que la chaîne, la taille et la police ne bougent pas.
*/

#include <emscripten/em_js.h>

#include <SDL.h>
#include <SDL_image.h>
#include <SDL_mixer.h>
#include <SDL_ttf.h>

#include <cmath>
#include <iostream>
#include <unordered_map>

#include "SFML/Audio.hpp"
#include "SFML/Graphics.hpp"

namespace sf {

// ============================================================ données natives

namespace priv {

struct TextureData {
    SDL_Texture *texture{nullptr};
    int width{0};
    int height{0};

    ~TextureData()
    {
        if (texture)
            SDL_DestroyTexture(texture);
    }
};

struct FontData {
    std::string path;
    // TTF_OpenFont fige la taille : on garde une police par corps demandé.
    std::unordered_map<unsigned int, TTF_Font *> sizes;

    TTF_Font *at(unsigned int size)
    {
        auto it = sizes.find(size);
        if (it != sizes.end())
            return it->second;
        TTF_Font *font = TTF_OpenFont(path.c_str(), static_cast<int>(size));
        if (!font) {
            std::cerr << "TTF_OpenFont: " << TTF_GetError() << '\n';
            return nullptr;
        }
        sizes.emplace(size, font);
        return font;
    }

    ~FontData()
    {
        for (auto &[size, font] : sizes)
            if (font)
                TTF_CloseFont(font);
    }
};

struct WindowData {
    SDL_Window *window{nullptr};
    SDL_Renderer *renderer{nullptr};
    int pixelWidth{0};
    int pixelHeight{0};
    // Décalage du coin haut-gauche de la vue dans le monde.
    Vector2f viewOrigin{0.f, 0.f};
    Vector2f viewSize{0.f, 0.f};

    ~WindowData()
    {
        if (renderer)
            SDL_DestroyRenderer(renderer);
        if (window)
            SDL_DestroyWindow(window);
    }
};

struct MusicData {
    Mix_Music *music{nullptr};
    ~MusicData()
    {
        if (music)
            Mix_FreeMusic(music);
    }
};

struct ChunkData {
    Mix_Chunk *chunk{nullptr};
    ~ChunkData()
    {
        if (chunk)
            Mix_FreeChunk(chunk);
    }
};

/** Fenêtre courante : Mouse::getPosition et le rendu du texte en ont besoin. */
WindowData *g_activeWindow = nullptr;

bool ensureSdl()
{
    static bool ready = false;
    if (ready)
        return true;

    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_EVENTS) != 0) {
        std::cerr << "SDL_Init: " << SDL_GetError() << '\n';
        return false;
    }
    if (IMG_Init(IMG_INIT_PNG | IMG_INIT_JPG) == 0)
        std::cerr << "IMG_Init: " << IMG_GetError() << '\n';
    if (TTF_Init() != 0)
        std::cerr << "TTF_Init: " << TTF_GetError() << '\n';
    if (Mix_OpenAudio(44100, MIX_DEFAULT_FORMAT, 2, 1024) != 0)
        std::cerr << "Mix_OpenAudio: " << Mix_GetError() << '\n';
    else
        Mix_AllocateChannels(32);

    ready = true;
    return true;
}

SDL_Color toSdl(const Color &c) { return SDL_Color{c.r, c.g, c.b, c.a}; }

/**
 * Le build web embarque les sons réencodés en MP3 — 75 Mo de WAV n'ont rien
 * à faire dans un navigateur. Le code de jeu continue de demander des .wav ;
 * on retombe donc sur le .mp3 de même nom quand le premier est absent.
 */
bool fileExists(const std::string &path)
{
    SDL_RWops *probe = SDL_RWFromFile(path.c_str(), "rb");
    if (!probe)
        return false;
    SDL_RWclose(probe);
    return true;
}

std::string audioPath(const std::string &requested)
{
    if (fileExists(requested))
        return requested;

    const std::size_t dot = requested.find_last_of('.');
    if (dot == std::string::npos)
        return requested;

    const std::string alternative = requested.substr(0, dot) + ".mp3";
    return fileExists(alternative) ? alternative : requested;
}

}

// ==================================================================== Clock

static std::int64_t nowMicroseconds()
{
    return static_cast<std::int64_t>(SDL_GetTicks64()) * 1000;
}

Clock::Clock() : _start(nowMicroseconds()) {}

Time Clock::getElapsedTime() const { return Time(nowMicroseconds() - _start); }

Time Clock::restart()
{
    const std::int64_t current = nowMicroseconds();
    const Time elapsed(current - _start);
    _start = current;
    return elapsed;
}

void sleep(Time) {}

// ================================================================ VideoMode

VideoMode VideoMode::getDesktopMode()
{
    SDL_DisplayMode mode;
    if (SDL_GetCurrentDisplayMode(0, &mode) == 0)
        return VideoMode(static_cast<unsigned>(mode.w), static_cast<unsigned>(mode.h));
    return VideoMode(1280, 720);
}

// ============================================================ Keyboard/Mouse

/*
** Les lettres suivent la disposition du clavier, pas la position des touches.
**
** SDL indexe son état clavier par scancode, c'est-à-dire par emplacement
** physique : SDL_SCANCODE_Z désigne la touche marquée Z sur un QWERTY, donc
** celle marquée W sur un AZERTY. Le jeu, lui, parle de lettres — ZQSD dans
** inputs.ini —, si bien qu'un joueur en AZERTY se retrouvait à jouer la
** disposition américaine.
**
** SDL_GetScancodeFromKey ne sauve pas la mise : sous Emscripten, la table de
** correspondance est celle d'un clavier américain, quelle que soit la
** disposition réelle. On lit donc directement KeyboardEvent.key, que le
** navigateur donne déjà traduit, et on tient notre propre état.
**
** Les autres touches — espace, flèches, modificateurs — occupent le même
** emplacement partout : elles restent sur le scancode.
*/
namespace priv {

/** Un octet par caractère ASCII minuscule. */
static unsigned char g_layoutKeys[128] = {0};

EM_JS(void, installLayoutKeys, (unsigned char *table), {
    var mark = function (event, down) {
        var key = event.key;
        if (typeof key !== 'string' || key.length !== 1)
            return;
        var code = key.toLowerCase().charCodeAt(0);
        if (code < 128)
            HEAPU8[table + code] = down ? 1 : 0;
    };

    // En capture : la page hôte pourrait arrêter la propagation.
    addEventListener('keydown', function (e) { mark(e, true); }, true);
    addEventListener('keyup', function (e) { mark(e, false); }, true);
    // Sans cela, une touche maintenue au moment où l'onglet perd le focus
    // resterait enfoncée pour toujours.
    addEventListener('blur', function () { HEAPU8.fill(0, table, table + 128); });
});

static void ensureLayoutKeys()
{
    static bool installed = [] {
        installLayoutKeys(g_layoutKeys);
        return true;
    }();
    (void)installed;
}

}

static SDL_Scancode toScancode(Keyboard::Key key)
{
    if (key >= Keyboard::A && key <= Keyboard::Z)
        return static_cast<SDL_Scancode>(SDL_SCANCODE_A + (key - Keyboard::A));
    if (key >= Keyboard::Num1 && key <= Keyboard::Num9)
        return static_cast<SDL_Scancode>(SDL_SCANCODE_1 + (key - Keyboard::Num1));

    switch (key) {
        case Keyboard::Num0: return SDL_SCANCODE_0;
        case Keyboard::Escape: return SDL_SCANCODE_ESCAPE;
        case Keyboard::LControl: return SDL_SCANCODE_LCTRL;
        case Keyboard::LShift: return SDL_SCANCODE_LSHIFT;
        case Keyboard::LAlt: return SDL_SCANCODE_LALT;
        case Keyboard::RControl: return SDL_SCANCODE_RCTRL;
        case Keyboard::RShift: return SDL_SCANCODE_RSHIFT;
        case Keyboard::RAlt: return SDL_SCANCODE_RALT;
        case Keyboard::Space: return SDL_SCANCODE_SPACE;
        case Keyboard::Enter: return SDL_SCANCODE_RETURN;
        case Keyboard::Backspace: return SDL_SCANCODE_BACKSPACE;
        case Keyboard::Tab: return SDL_SCANCODE_TAB;
        case Keyboard::Left: return SDL_SCANCODE_LEFT;
        case Keyboard::Right: return SDL_SCANCODE_RIGHT;
        case Keyboard::Up: return SDL_SCANCODE_UP;
        case Keyboard::Down: return SDL_SCANCODE_DOWN;
        default: return SDL_SCANCODE_UNKNOWN;
    }
}

static Keyboard::Key fromScancode(SDL_Scancode code)
{
    if (code >= SDL_SCANCODE_A && code <= SDL_SCANCODE_Z)
        return static_cast<Keyboard::Key>(Keyboard::A + (code - SDL_SCANCODE_A));
    if (code >= SDL_SCANCODE_1 && code <= SDL_SCANCODE_9)
        return static_cast<Keyboard::Key>(Keyboard::Num1 + (code - SDL_SCANCODE_1));

    switch (code) {
        case SDL_SCANCODE_0: return Keyboard::Num0;
        case SDL_SCANCODE_ESCAPE: return Keyboard::Escape;
        case SDL_SCANCODE_SPACE: return Keyboard::Space;
        case SDL_SCANCODE_RETURN: return Keyboard::Enter;
        case SDL_SCANCODE_LEFT: return Keyboard::Left;
        case SDL_SCANCODE_RIGHT: return Keyboard::Right;
        case SDL_SCANCODE_UP: return Keyboard::Up;
        case SDL_SCANCODE_DOWN: return Keyboard::Down;
        default: return Keyboard::Unknown;
    }
}

bool Keyboard::isKeyPressed(Key key)
{
    // Une lettre se juge sur le caractère produit, pas sur l'emplacement.
    if (key >= Keyboard::A && key <= Keyboard::Z) {
        priv::ensureLayoutKeys();
        return priv::g_layoutKeys['a' + (key - Keyboard::A)] != 0;
    }

    const SDL_Scancode code = toScancode(key);
    if (code == SDL_SCANCODE_UNKNOWN)
        return false;
    const Uint8 *state = SDL_GetKeyboardState(nullptr);
    return state && state[code] != 0;
}

bool Mouse::isButtonPressed(Button button)
{
    const Uint32 state = SDL_GetMouseState(nullptr, nullptr);
    switch (button) {
        case Left: return (state & SDL_BUTTON(SDL_BUTTON_LEFT)) != 0;
        case Right: return (state & SDL_BUTTON(SDL_BUTTON_RIGHT)) != 0;
        case Middle: return (state & SDL_BUTTON(SDL_BUTTON_MIDDLE)) != 0;
        default: return false;
    }
}

Vector2i Mouse::getPosition()
{
    int x = 0, y = 0;
    SDL_GetMouseState(&x, &y);
    return {x, y};
}

Vector2i Mouse::getPosition(const RenderWindow &) { return getPosition(); }

// ================================================================== Texture

Texture::Texture() = default;
Texture::Texture(const Texture &other) = default;
Texture::Texture(Texture &&other) noexcept = default;
Texture &Texture::operator=(const Texture &other) = default;
Texture &Texture::operator=(Texture &&other) noexcept = default;
Texture::~Texture() = default;

bool Texture::loadFromFile(const std::string &path, const IntRect &area)
{
    if (!priv::ensureSdl() || !priv::g_activeWindow)
        return false;

    SDL_Surface *surface = IMG_Load(path.c_str());
    if (!surface) {
        std::cerr << "IMG_Load(" << path << "): " << IMG_GetError() << '\n';
        return false;
    }

    // SFML permet de ne charger qu'une sous-région du fichier.
    if (area.width > 0 && area.height > 0) {
        SDL_Surface *cropped = SDL_CreateRGBSurfaceWithFormat(
            0, area.width, area.height, 32, SDL_PIXELFORMAT_RGBA32);
        if (cropped) {
            SDL_Rect src{area.left, area.top, area.width, area.height};
            SDL_BlitSurface(surface, &src, cropped, nullptr);
            SDL_FreeSurface(surface);
            surface = cropped;
        }
    }

    auto data = std::make_shared<priv::TextureData>();
    data->texture = SDL_CreateTextureFromSurface(priv::g_activeWindow->renderer, surface);
    data->width = surface->w;
    data->height = surface->h;
    SDL_FreeSurface(surface);

    if (!data->texture) {
        std::cerr << "SDL_CreateTextureFromSurface: " << SDL_GetError() << '\n';
        return false;
    }

    SDL_SetTextureBlendMode(data->texture, SDL_BLENDMODE_BLEND);
    _data = std::move(data);
    return true;
}

Vector2u Texture::getSize() const
{
    if (!_data)
        return {0u, 0u};
    return {static_cast<unsigned>(_data->width), static_cast<unsigned>(_data->height)};
}

void Texture::setSmooth(bool smooth)
{
    _smooth = smooth;
    if (_data && _data->texture)
        SDL_SetTextureScaleMode(_data->texture,
                                smooth ? SDL_ScaleModeLinear : SDL_ScaleModeNearest);
}

// ===================================================================== Font

Font::Font() = default;
Font::Font(const Font &other) = default;
Font &Font::operator=(const Font &other) = default;
Font::~Font() = default;

bool Font::loadFromFile(const std::string &path)
{
    if (!priv::ensureSdl())
        return false;

    auto data = std::make_shared<priv::FontData>();
    data->path = path;
    if (!data->at(30)) // Charge un corps témoin pour valider le fichier.
        return false;

    _data = std::move(data);
    return true;
}

// ==================================================================== Sprite

void Sprite::setTexture(const Texture &texture, bool resetRect)
{
    _texture = &texture;
    if (resetRect || !_hasRect) {
        const Vector2u size = texture.getSize();
        _textureRect = IntRect(0, 0, static_cast<int>(size.x), static_cast<int>(size.y));
        _hasRect = true;
    }
}

FloatRect Sprite::getLocalBounds() const
{
    const float w = static_cast<float>(std::abs(_textureRect.width));
    const float h = static_cast<float>(std::abs(_textureRect.height));
    return {0.f, 0.f, w, h};
}

FloatRect Sprite::getGlobalBounds() const
{
    const FloatRect local = getLocalBounds();
    return {_position.x - _origin.x * _scale.x,
            _position.y - _origin.y * _scale.y,
            local.width * _scale.x,
            local.height * _scale.y};
}

// ====================================================================== Text

void Text::ensureTexture() const
{
    if (!_dirty && _cache)
        return;

    _cache.reset();
    _cacheSize = {0.f, 0.f};
    _dirty = false;

    if (!_font || !_font->data() || _string.empty() || !priv::g_activeWindow)
        return;

    TTF_Font *font = _font->data()->at(_characterSize);
    if (!font)
        return;

    int style = TTF_STYLE_NORMAL;
    if (_style & Bold) style |= TTF_STYLE_BOLD;
    if (_style & Italic) style |= TTF_STYLE_ITALIC;
    if (_style & Underlined) style |= TTF_STYLE_UNDERLINE;
    if (_style & StrikeThrough) style |= TTF_STYLE_STRIKETHROUGH;
    TTF_SetFontStyle(font, style);

    // Le texte est rendu en blanc : la teinte est appliquée au dessin, ce qui
    // évite de tout refaire quand seule la couleur change.
    SDL_Color white{255, 255, 255, 255};
    SDL_Surface *surface = TTF_RenderUTF8_Blended_Wrapped(font, _string.c_str(), white, 0);
    if (!surface) {
        surface = TTF_RenderUTF8_Blended(font, _string.c_str(), white);
        if (!surface)
            return;
    }

    auto data = std::make_shared<priv::TextureData>();
    data->texture = SDL_CreateTextureFromSurface(priv::g_activeWindow->renderer, surface);
    data->width = surface->w;
    data->height = surface->h;
    _cacheSize = {static_cast<float>(surface->w), static_cast<float>(surface->h)};
    SDL_FreeSurface(surface);

    if (!data->texture)
        return;

    SDL_SetTextureBlendMode(data->texture, SDL_BLENDMODE_BLEND);
    _cache = std::move(data);
}

FloatRect Text::getLocalBounds() const
{
    ensureTexture();
    return {0.f, 0.f, _cacheSize.x, _cacheSize.y};
}

FloatRect Text::getGlobalBounds() const
{
    const FloatRect local = getLocalBounds();
    return {_position.x - _origin.x * _scale.x,
            _position.y - _origin.y * _scale.y,
            local.width * _scale.x,
            local.height * _scale.y};
}

// ============================================================ RectangleShape

FloatRect RectangleShape::getGlobalBounds() const
{
    return {_position.x - _origin.x * _scale.x,
            _position.y - _origin.y * _scale.y,
            _size.x * _scale.x,
            _size.y * _scale.y};
}

// ============================================================== RenderWindow

RenderWindow::RenderWindow() = default;

RenderWindow::RenderWindow(VideoMode mode, const std::string &title)
{
    create(mode, title);
}

RenderWindow::~RenderWindow()
{
    if (_data && priv::g_activeWindow == _data.get())
        priv::g_activeWindow = nullptr;
}

void RenderWindow::create(VideoMode mode, const std::string &title)
{
    if (!priv::ensureSdl())
        return;

    // Un canal alpha sur le tampon de dessin, sans quoi le canvas est opaque
    // et rien ne peut apparaître derrière lui. La vidéo de décor est une
    // balise HTML posée en dessous : c'est cet attribut qui la rend visible,
    // l'effacement transparent de clear() ne suffisant pas à lui seul.
    SDL_GL_SetAttribute(SDL_GL_ALPHA_SIZE, 8);

    auto data = std::make_unique<priv::WindowData>();
    data->window = SDL_CreateWindow(
        title.c_str(), SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
        static_cast<int>(mode.width), static_cast<int>(mode.height),
        SDL_WINDOW_SHOWN | SDL_WINDOW_OPENGL);
    if (!data->window) {
        std::cerr << "SDL_CreateWindow: " << SDL_GetError() << '\n';
        return;
    }

    data->renderer = SDL_CreateRenderer(data->window, -1, SDL_RENDERER_ACCELERATED);
    if (!data->renderer)
        data->renderer = SDL_CreateRenderer(data->window, -1, 0);
    if (!data->renderer) {
        std::cerr << "SDL_CreateRenderer: " << SDL_GetError() << '\n';
        return;
    }

    SDL_SetRenderDrawBlendMode(data->renderer, SDL_BLENDMODE_BLEND);
    data->pixelWidth = static_cast<int>(mode.width);
    data->pixelHeight = static_cast<int>(mode.height);
    data->viewSize = {static_cast<float>(mode.width), static_cast<float>(mode.height)};

    _data = std::move(data);
    _open = true;
    priv::g_activeWindow = _data.get();

    _view.setSize(_data->viewSize);
    _view.setCenter(_data->viewSize / 2.f);
}

void RenderWindow::close() { _open = false; }
bool RenderWindow::isOpen() const { return _open; }

void RenderWindow::setMouseCursorVisible(bool visible)
{
    SDL_ShowCursor(visible ? SDL_ENABLE : SDL_DISABLE);
}

void RenderWindow::setTitle(const std::string &title)
{
    if (_data && _data->window)
        SDL_SetWindowTitle(_data->window, title.c_str());
}

bool RenderWindow::pollEvent(Event &event)
{
    SDL_Event sdl;
    while (SDL_PollEvent(&sdl)) {
        switch (sdl.type) {
            case SDL_QUIT:
                event.type = Event::Closed;
                return true;

            case SDL_KEYDOWN:
            case SDL_KEYUP:
                event.type = sdl.type == SDL_KEYDOWN ? Event::KeyPressed : Event::KeyReleased;
                event.key.code = fromScancode(sdl.key.keysym.scancode);
                event.key.alt = (SDL_GetModState() & KMOD_ALT) != 0;
                event.key.control = (SDL_GetModState() & KMOD_CTRL) != 0;
                event.key.shift = (SDL_GetModState() & KMOD_SHIFT) != 0;
                event.key.system = false;
                return true;

            case SDL_MOUSEBUTTONDOWN:
            case SDL_MOUSEBUTTONUP:
                event.type = sdl.type == SDL_MOUSEBUTTONDOWN ? Event::MouseButtonPressed
                                                             : Event::MouseButtonReleased;
                event.mouseButton.button =
                    sdl.button.button == SDL_BUTTON_RIGHT   ? Mouse::Right
                    : sdl.button.button == SDL_BUTTON_MIDDLE ? Mouse::Middle
                                                             : Mouse::Left;
                event.mouseButton.x = sdl.button.x;
                event.mouseButton.y = sdl.button.y;
                return true;

            case SDL_MOUSEMOTION:
                event.type = Event::MouseMoved;
                event.mouseMove.x = sdl.motion.x;
                event.mouseMove.y = sdl.motion.y;
                return true;

            case SDL_WINDOWEVENT:
                if (sdl.window.event == SDL_WINDOWEVENT_SIZE_CHANGED) {
                    event.type = Event::Resized;
                    event.size.width = static_cast<unsigned>(sdl.window.data1);
                    event.size.height = static_cast<unsigned>(sdl.window.data2);
                    if (_data) {
                        _data->pixelWidth = sdl.window.data1;
                        _data->pixelHeight = sdl.window.data2;
                    }
                    return true;
                }
                continue;

            default:
                continue;
        }
    }
    return false;
}

void RenderWindow::clear(const Color &)
{
    if (!_data)
        return;

    // Effacement transparent, quelle que soit la couleur demandée. Les
    // cinématiques étant des éléments HTML et non des textures, une vidéo de
    // fond doit pouvoir transparaître à travers le canvas ; un effacement
    // opaque la masquerait. Le noir de la page fait le fond par défaut.
    SDL_SetRenderDrawColor(_data->renderer, 0, 0, 0, 0);
    SDL_RenderClear(_data->renderer);
}

void RenderWindow::draw(const Drawable &drawable) { drawable.draw(*this); }

void RenderWindow::display()
{
    if (_data)
        SDL_RenderPresent(_data->renderer);
}

Vector2u RenderWindow::getSize() const
{
    if (!_data)
        return {0u, 0u};
    return {static_cast<unsigned>(_data->pixelWidth),
            static_cast<unsigned>(_data->pixelHeight)};
}

void RenderWindow::setView(const View &view)
{
    _view = view;
    if (!_data)
        return;

    _data->viewSize = view.getSize();
    _data->viewOrigin = {view.getCenter().x - view.getSize().x / 2.f,
                         view.getCenter().y - view.getSize().y / 2.f};

    // C'est SDL qui met le monde virtuel à l'échelle de la fenêtre.
    SDL_RenderSetLogicalSize(_data->renderer,
                             static_cast<int>(view.getSize().x),
                             static_cast<int>(view.getSize().y));
}

View RenderWindow::getDefaultView() const
{
    const Vector2u size = getSize();
    const Vector2f fsize{static_cast<float>(size.x), static_cast<float>(size.y)};
    return View(fsize / 2.f, fsize);
}

Vector2f RenderWindow::mapPixelToCoords(const Vector2i &point) const
{
    return mapPixelToCoords(point, _view);
}

Vector2f RenderWindow::mapPixelToCoords(const Vector2i &point, const View &view) const
{
    if (!_data || _data->pixelWidth == 0 || _data->pixelHeight == 0)
        return {static_cast<float>(point.x), static_cast<float>(point.y)};

    const float ratioX = view.getSize().x / static_cast<float>(_data->pixelWidth);
    const float ratioY = view.getSize().y / static_cast<float>(_data->pixelHeight);
    const Vector2f origin{view.getCenter().x - view.getSize().x / 2.f,
                          view.getCenter().y - view.getSize().y / 2.f};

    return {static_cast<float>(point.x) * ratioX + origin.x,
            static_cast<float>(point.y) * ratioY + origin.y};
}

Vector2i RenderWindow::mapCoordsToPixel(const Vector2f &point) const
{
    if (!_data || _view.getSize().x == 0.f || _view.getSize().y == 0.f)
        return {static_cast<int>(point.x), static_cast<int>(point.y)};

    const Vector2f origin{_view.getCenter().x - _view.getSize().x / 2.f,
                          _view.getCenter().y - _view.getSize().y / 2.f};
    const float ratioX = static_cast<float>(_data->pixelWidth) / _view.getSize().x;
    const float ratioY = static_cast<float>(_data->pixelHeight) / _view.getSize().y;

    return {static_cast<int>((point.x - origin.x) * ratioX),
            static_cast<int>((point.y - origin.y) * ratioY)};
}

// ================================================================== dessins

void Sprite::draw(RenderWindow &target) const
{
    priv::WindowData *win = target.data();
    if (!win || !_texture || !_texture->data() || !_texture->data()->texture)
        return;

    SDL_Texture *tex = _texture->data()->texture;
    SDL_SetTextureColorMod(tex, _color.r, _color.g, _color.b);
    SDL_SetTextureAlphaMod(tex, _color.a);

    const SDL_Rect src{_textureRect.left, _textureRect.top,
                       std::abs(_textureRect.width), std::abs(_textureRect.height)};

    const float w = static_cast<float>(src.w) * _scale.x;
    const float h = static_cast<float>(src.h) * _scale.y;
    const SDL_FRect dst{_position.x - _origin.x * _scale.x - win->viewOrigin.x,
                        _position.y - _origin.y * _scale.y - win->viewOrigin.y,
                        w, h};

    const SDL_FPoint pivot{_origin.x * _scale.x, _origin.y * _scale.y};

    // Un textureRect à dimension négative signifie un retournement, comme
    // dans SFML où l'on inverse la largeur pour retourner un sprite.
    int flip = SDL_FLIP_NONE;
    if (_textureRect.width < 0) flip |= SDL_FLIP_HORIZONTAL;
    if (_textureRect.height < 0) flip |= SDL_FLIP_VERTICAL;

    SDL_RenderCopyExF(win->renderer, tex, &src, &dst,
                      static_cast<double>(_rotation), &pivot,
                      static_cast<SDL_RendererFlip>(flip));
}

void Text::draw(RenderWindow &target) const
{
    priv::WindowData *win = target.data();
    if (!win)
        return;

    ensureTexture();
    if (!_cache || !_cache->texture)
        return;

    SDL_Texture *tex = _cache->texture;
    const float w = _cacheSize.x * _scale.x;
    const float h = _cacheSize.y * _scale.y;
    const float x = _position.x - _origin.x * _scale.x - win->viewOrigin.x;
    const float y = _position.y - _origin.y * _scale.y - win->viewOrigin.y;

    // Contour : on repasse le texte décalé autour, en couleur de contour.
    if (_outlineThickness > 0.f) {
        SDL_SetTextureColorMod(tex, _outlineColor.r, _outlineColor.g, _outlineColor.b);
        SDL_SetTextureAlphaMod(tex, _outlineColor.a);
        const float t = _outlineThickness;
        const float offsets[8][2] = {{-t, 0}, {t, 0}, {0, -t}, {0, t},
                                     {-t, -t}, {t, -t}, {-t, t}, {t, t}};
        for (const auto &off : offsets) {
            const SDL_FRect dst{x + off[0], y + off[1], w, h};
            SDL_RenderCopyF(win->renderer, tex, nullptr, &dst);
        }
    }

    SDL_SetTextureColorMod(tex, _fillColor.r, _fillColor.g, _fillColor.b);
    SDL_SetTextureAlphaMod(tex, _fillColor.a);
    const SDL_FRect dst{x, y, w, h};
    SDL_RenderCopyF(win->renderer, tex, nullptr, &dst);
}

void RectangleShape::draw(RenderWindow &target) const
{
    priv::WindowData *win = target.data();
    if (!win)
        return;

    // Un rectangle tourné ne peut pas passer par SDL_RenderFillRect, qui ne
    // connaît que les rectangles alignés sur les axes. On calcule donc les
    // quatre coins et on les envoie en deux triangles — sans quoi les traits
    // obliques de l'interface s'afficheraient à l'horizontale.
    if (_rotation != 0.f && _fillColor.a > 0) {
        const float radians = _rotation * 3.14159265358979f / 180.f;
        const float cosine = std::cos(radians);
        const float sine = std::sin(radians);

        const auto corner = [&](float localX, float localY) {
            const float dx = (localX - _origin.x) * _scale.x;
            const float dy = (localY - _origin.y) * _scale.y;
            return SDL_FPoint{
                _position.x + dx * cosine - dy * sine - win->viewOrigin.x,
                _position.y + dx * sine + dy * cosine - win->viewOrigin.y,
            };
        };

        const SDL_FPoint points[4] = {
            corner(0.f, 0.f), corner(_size.x, 0.f),
            corner(_size.x, _size.y), corner(0.f, _size.y),
        };
        const SDL_Color tint = priv::toSdl(_fillColor);

        SDL_Vertex vertices[4];
        for (int i = 0; i < 4; ++i)
            vertices[i] = SDL_Vertex{points[i], tint, SDL_FPoint{0.f, 0.f}};

        const int indices[6] = {0, 1, 2, 0, 2, 3};
        SDL_RenderGeometry(win->renderer, nullptr, vertices, 4, indices, 6);
        return;
    }

    const float x = _position.x - _origin.x * _scale.x - win->viewOrigin.x;
    const float y = _position.y - _origin.y * _scale.y - win->viewOrigin.y;
    const SDL_FRect rect{x, y, _size.x * _scale.x, _size.y * _scale.y};

    if (_fillColor.a > 0) {
        SDL_SetRenderDrawColor(win->renderer, _fillColor.r, _fillColor.g,
                               _fillColor.b, _fillColor.a);
        SDL_RenderFillRectF(win->renderer, &rect);
    }

    if (_outlineThickness > 0.f && _outlineColor.a > 0) {
        SDL_SetRenderDrawColor(win->renderer, _outlineColor.r, _outlineColor.g,
                               _outlineColor.b, _outlineColor.a);
        const float t = _outlineThickness;
        const SDL_FRect outer{rect.x - t, rect.y - t, rect.w + 2 * t, rect.h + 2 * t};
        // Quatre bandes plutôt qu'un contour : SDL ne sait pas épaissir un trait.
        const SDL_FRect bands[4] = {
            {outer.x, outer.y, outer.w, t},
            {outer.x, rect.y + rect.h, outer.w, t},
            {outer.x, rect.y, t, rect.h},
            {rect.x + rect.w, rect.y, t, rect.h},
        };
        SDL_RenderFillRectsF(win->renderer, bands, 4);
    }
}

// ==================================================================== audio

SoundBuffer::SoundBuffer() = default;
SoundBuffer::SoundBuffer(const SoundBuffer &other) = default;
SoundBuffer &SoundBuffer::operator=(const SoundBuffer &other) = default;
SoundBuffer::~SoundBuffer() = default;

bool SoundBuffer::loadFromFile(const std::string &path)
{
    if (!priv::ensureSdl())
        return false;

    auto data = std::make_shared<priv::ChunkData>();
    const std::string resolved = priv::audioPath(path);
    data->chunk = Mix_LoadWAV(resolved.c_str());
    if (!data->chunk) {
        std::cerr << "Mix_LoadWAV(" << path << "): " << Mix_GetError() << '\n';
        return false;
    }
    _data = std::move(data);
    return true;
}

Time SoundBuffer::getDuration() const { return Time::Zero; }

void Sound::play()
{
    if (!_buffer || !_buffer->data() || !_buffer->data()->chunk)
        return;
    Mix_VolumeChunk(_buffer->data()->chunk,
                    static_cast<int>(_volume / 100.f * MIX_MAX_VOLUME));
    _channel = Mix_PlayChannel(-1, _buffer->data()->chunk, _loop ? -1 : 0);
}

void Sound::pause()
{
    if (_channel >= 0)
        Mix_Pause(_channel);
}

void Sound::stop()
{
    if (_channel >= 0) {
        Mix_HaltChannel(_channel);
        _channel = -1;
    }
}

SoundSource::Status Sound::getStatus() const
{
    if (_channel < 0)
        return Stopped;
    if (Mix_Paused(_channel))
        return Paused;
    return Mix_Playing(_channel) ? Playing : Stopped;
}

Music::Music() = default;
Music::~Music() = default;

bool Music::openFromFile(const std::string &path)
{
    if (!priv::ensureSdl())
        return false;

    auto data = std::make_shared<priv::MusicData>();
    const std::string resolved = priv::audioPath(path);
    data->music = Mix_LoadMUS(resolved.c_str());
    if (!data->music) {
        std::cerr << "Mix_LoadMUS(" << path << "): " << Mix_GetError() << '\n';
        return false;
    }
    _data = std::move(data);
    return true;
}

void Music::setVolume(float volume)
{
    _volume = volume;
    Mix_VolumeMusic(static_cast<int>(volume / 100.f * MIX_MAX_VOLUME));
}

void Music::play()
{
    if (!_data || !_data->music)
        return;
    Mix_VolumeMusic(static_cast<int>(_volume / 100.f * MIX_MAX_VOLUME));
    Mix_PlayMusic(_data->music, _loop ? -1 : 1);
}

void Music::pause() { Mix_PauseMusic(); }

void Music::stop() { Mix_HaltMusic(); }

SoundSource::Status Music::getStatus() const
{
    if (!Mix_PlayingMusic())
        return Stopped;
    return Mix_PausedMusic() ? Paused : Playing;
}

}

/**
 * Volume maître de l'audio SDL, en pourcentage.
 *
 * Exposé à la page : un jeu embarqué dans un portfolio doit pouvoir se taire
 * sans qu'on aille chercher son menu d'options. Les cinématiques étant des
 * balises <video>, c'est le JavaScript qui les règle de son côté.
 */
extern "C" void rtype_set_volume(int percent)
{
    if (percent < 0) percent = 0;
    if (percent > 100) percent = 100;

    const int level = percent * MIX_MAX_VOLUME / 100;
    Mix_VolumeMusic(level);
    Mix_Volume(-1, level);
}
