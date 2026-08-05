/*
** R-Type — cible WebAssembly
**
** Remplace src/client/src/VideoComponent/Video/Video.hpp.
**
** L'original est un lecteur vidéo écrit à la main : il décode des centaines
** de frames JPEG réparties sur plusieurs threads, synchronisées par une
** horloge sur une piste MP3. Beau morceau en natif, mais intransposable ici
** pour deux raisons.
**
** D'abord std::thread, qui exige SharedArrayBuffer et des en-têtes
** COOP/COEP contraignant l'hébergement. Ensuite le poids : les cinématiques
** pèsent 56 Mo de frames, quand une balise <video> ferait le même travail
** pour une fraction de ça — le navigateur sait décoder une vidéo, c'est son
** métier.
**
** Ce shim garde donc l'interface et ne fait rien. L'écran de sélection de
** personnage reste navigable, sans ses aperçus animés ; les cinématiques
** sont montrées à côté, en <video>, hors du binaire.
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
        Video(const std::string &, SOUNDSTATUS, VIDEOSTATUS, SPAWNSTATUS, int, int) {}

        void ActualiseFrame() {}
        sf::Sprite &getSprite() { return *_sprite; }
        void draw(sf::RenderWindow &) {}

        void setScale(sf::Vector2f scale) { _scale = scale; }
        void setScale(float x, float y) { _scale = {x, y}; }
        void setPosition(sf::Vector2f position) { _position = position; }
        void setPosition(float x, float y) { _position = {x, y}; }
        void setRotation(float) {}
        void setFillColor(sf::Color) {}
        void setColor(sf::Color) {}

        /** Rectangle vide : rien n'est dessiné, donc rien n'est survolable. */
        sf::FloatRect getGlobalBounds() const
        {
            return {_position.x, _position.y, 0.f, 0.f};
        }

        bool GetWorkingStatus() { return false; }

        void Play() {}
        void Stop() {}
        void RestartVideo() {}
        void LaunchOnce() {}
        void Close() {}

        sf::Clock _clock;
        sf::Clock _animationClock;

    private:
        sf::Vector2f _position{0.f, 0.f};
        sf::Vector2f _scale{1.f, 1.f};
        std::shared_ptr<sf::Sprite> _sprite = std::make_shared<sf::Sprite>();
};

#endif
