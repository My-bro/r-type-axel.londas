/*
** EPITECH PROJECT, 2024
** rtype
** File description:
** GameState - A class representing the state of the game, including win/lose conditions and rendering.
*/

#ifndef GAMESTATE_HPP_
    #define GAMESTATE_HPP_

    #include <cstddef>
    #include <string>
    #include <vector>
    #include <SFML/Graphics.hpp>

/**
 * @class GameState
 * @brief Manages the state of the game, including win/lose conditions and the game window.
 *
 * The GameState class tracks whether the player has won or lost the game, and it provides
 * access to the rendering window for managing graphics using SFML.
 */
class GameState {
    public:
        /**
         * @brief Constructs a GameState object.
         *
         * Initializes the game state with default win/lose conditions set to false
         * and creates an SFML render window with a resolution of 1920x1080.
         */
        GameState();

        /**
         * @brief Checks if the game has been won.
         * @return True if the game is in a win state, false otherwise.
         */
        bool getWin() const;

        /**
         * @brief Checks if the game has been lost.
         * @return True if the game is in a lose state, false otherwise.
         */
        bool getLose() const;

        /**
         * @brief Sets the win state of the game.
         * @param win A boolean value indicating whether the game has been won.
         */
        void setWin(bool win);

        /**
         * @brief Sets the lose state of the game.
         * @param lose A boolean value indicating whether the game has been lost.
         */
        void setLose(bool lose);

        /**
         * @brief Gets the current level of the game.
         * @return The current level of the game.
         */
        std::size_t getLevel() const;

        /**
         * @brief Sets the current level of the game.
         * @param level The new level of the game.
         */
        void incrementLevel();

        /**
         * @brief Retient qu'un client a reçu son vaisseau dans cette partie.
         *
         * La liste ne s'efface pas à la mort : un joueur mort reste un joueur
         * servi. Sans cette mémoire, le système d'apparition — qui ne voit
         * que les vaisseaux vivants — prenait un mort pour un nouvel arrivant
         * et le ressuscitait au tic suivant, indéfiniment.
         */
        void noteSpawned(const std::string &client);

        /** Vrai si ce client a déjà eu un vaisseau, vivant ou mort. */
        bool hasSpawned(const std::string &client) const;

        /**
         * @brief Vrai dès qu'un joueur est apparu.
         *
         * Une partie qui n'a encore vu personne n'est pas une partie perdue :
         * c'est une partie qui n'a pas commencé.
         */
        bool anySpawned() const;

    private:
        bool _win = false; /**< Tracks whether the game has been won. */
        bool _lose = false; /**< Tracks whether the game has been lost. */
        std::size_t _level = 1; /**< Tracks the current level of the game. */
        std::size_t _score = 0; /**< Tracks the player's score. */
        /** Clients servis depuis le début de la partie. Deux au plus. */
        std::vector<std::string> _spawned;
};

#endif /* !GAMESTATE_HPP_ */
