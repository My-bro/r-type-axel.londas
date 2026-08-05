/*
** R-Type — cible WebAssembly
**
** Remplace src/client/src/VideoComponent/Video/Video.hpp.
**
** L'original décode à la main des centaines de frames JPEG réparties sur
** plusieurs threads, synchronisées sur une piste MP3. Dans un navigateur,
** décoder une vidéo est le métier de la plateforme : une balise <video> le
** fait avec accélération matérielle, sans thread et pour dix fois moins
** lourd — 56 Mo de frames deviennent 3,8 Mo de MP4.
**
** Le shim garde donc l'interface et délègue :
**
**  - un <video> HTML est posé au-dessus du canvas, positionné à chaque frame
**    d'après la position et l'échelle demandées ;
**  - le sprite continue de porter un poster, ce qui donne à getGlobalBounds
**    les mêmes dimensions qu'en natif — les hitbox de l'écran de sélection
**    de personnage restent donc valides.
*/

#ifndef INCLUDED_VIDEO_HPP
#define INCLUDED_VIDEO_HPP

#include <memory>
#include <string>

#include <SFML/Graphics.hpp>

enum class SOUNDSTATUS {
    SOUND_OFF = 0,
    SOUND_ON = 1,
};
enum class VIDEOSTATUS {
    WITH_LOOP = 0,
    WITHOUT_LOOP = 1,
};
enum class SPAWNSTATUS {
    NO_DISPLAY = 0,
    DISPLAY = 1,
};

class Video {
    public:
        Video() = default;
        Video(const std::string &path, SOUNDSTATUS sound, VIDEOSTATUS loop,
              SPAWNSTATUS spawn, int nbThreads, int frameBatch);
        ~Video();

        void ActualiseFrame() {}
        sf::Sprite &getSprite() { return *_sprite; }

        /** Synchronise l'élément HTML puis dessine le poster en dessous. */
        void draw(sf::RenderWindow &window);

        void setScale(sf::Vector2f scale) { _scale = scale; _sprite->setScale(scale); }
        void setScale(float x, float y) { setScale(sf::Vector2f(x, y)); }
        void setPosition(sf::Vector2f position)
        {
            _position = position;
            _sprite->setPosition(position);
        }
        void setPosition(float x, float y) { setPosition(sf::Vector2f(x, y)); }
        void setRotation(float angle) { _sprite->setRotation(angle); }
        void setFillColor(sf::Color color) { _sprite->setColor(color); }
        void setColor(sf::Color color) { _sprite->setColor(color); }

        /** Dimensions du poster : identiques à celles d'une frame en natif. */
        sf::FloatRect getGlobalBounds() const { return _sprite->getGlobalBounds(); }

        bool GetWorkingStatus() const { return _playing; }

        void Play();
        void Stop();
        void RestartVideo();
        void LaunchOnce();
        void Close();

        sf::Clock _clock;
        sf::Clock _animationClock;

    private:
        void ensureElement();

        /** Vrai quand la balise a de quoi afficher et qu'elle avance. */
        bool isElementPlaying() const;

        std::string _name;
        int _element{-1};
        bool _loop{false};
        bool _muted{true};
        bool _playing{false};
        bool _visible{false};

        sf::Vector2f _position{0.f, 0.f};
        sf::Vector2f _scale{1.f, 1.f};

        std::shared_ptr<sf::Texture> _poster = std::make_shared<sf::Texture>();
        std::shared_ptr<sf::Sprite> _sprite = std::make_shared<sf::Sprite>();
};

#endif
