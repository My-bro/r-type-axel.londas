/* ------------------------------------------------------------------------------------ *
 *                                                                                      *
 * EPITECH PROJECT - Wed, Dec, 2024                                                     *
 * Title           - B-CPP-500-PAR-5-2-rtype-axel.londas                                *
 * Description     -                                                                    *
 *     MusicHandler                                                                     *
 *                                                                                      *
 * ------------------------------------------------------------------------------------ *
 *                                                                                      *
 *             ███████╗██████╗ ██╗████████╗███████╗ ██████╗██╗  ██╗                     *
 *             ██╔════╝██╔══██╗██║╚══██╔══╝██╔════╝██╔════╝██║  ██║                     *
 *             █████╗  ██████╔╝██║   ██║   █████╗  ██║     ███████║                     *
 *             ██╔══╝  ██╔═══╝ ██║   ██║   ██╔══╝  ██║     ██╔══██║                     *
 *             ███████╗██║     ██║   ██║   ███████╗╚██████╗██║  ██║                     *
 *             ╚══════╝╚═╝     ╚═╝   ╚═╝   ╚══════╝ ╚═════╝╚═╝  ╚═╝                     *
 *                                                                                      *
 * ------------------------------------------------------------------------------------ */

#ifndef INCLUDED_MUSIC_HPP
    #define INCLUDED_MUSIC_HPP


#include <iostream>
#include <SFML/Audio.hpp>
#include <map>
#include <string>
#include <memory>
#include <vector>
#include <chrono>

class MusicHandler {
public:
    // Load and play background music
    bool loadMusic(const std::string& filePath);
    // Change the main music
    bool changeMusic(const std::string& filePath);
    // Add a sound effect
    bool addSound(const std::string& key, const std::string& filePath);
    /**
     * Joue un bruitage.
     *
     * @param gain Facteur appliqué au volume des effets, pour les sons qui
     *             doivent rester en retrait — le tir se répète cinq fois par
     *             seconde, il n'a pas à couvrir la musique.
     */
    void playSound(const std::string& key, float gain = 1.f);

    int getBackgroundMusicVolume() const { return backgroundMusic.getVolume(); }
    void setBackgroundMusicVolume(int volume) { backgroundMusic.setVolume(volume);
    _backgroundVolume = volume; }
    int getEffectsVolume() const { return _effectsVolume; }
    void setEffectsVolume(int volume) { _effectsVolume = volume; }

private:
    sf::Music backgroundMusic;
    /**
     * Les bruitages sortaient à 1 sur 100 : personne ne les entendait, ni au
     * menu ni en jeu. À 80 ils tiennent leur place à côté de la musique, que
     * le réglage général de la page gouverne par ailleurs.
     */
    int _effectsVolume = 80;
    int _backgroundVolume = 2;
    std::map<std::string, std::shared_ptr<sf::SoundBuffer>> soundBuffers;
    std::vector<std::shared_ptr<sf::Sound>> sounds; // Store sounds to keep them alive while playing
    std::map<std::string, std::chrono::steady_clock::time_point> lastPlayTime;
};

#endif
