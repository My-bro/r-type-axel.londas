/*
** EPITECH PROJECT, 2025
** rtype
** File description:
** Server
*/

#ifndef SERVER_HPP_
    #define SERVER_HPP_

    #include <ecs/Registry.hpp>
    #include <random>
    #include <iostream>
    #include <unordered_map>
    #include <thread>
    #include <mutex>
    #include <vector>
    #include <atomic>
    #include "systems/systems.hpp"
    #include "GameState.hpp"
    #include "network/NetworkServer.hpp"
    #include "PacketRepresentation.hpp"

class Server {
    public:
        Server(bool windows = false);
        ~Server();
        void createLobby(unsigned short port);
        std::vector<unsigned short> getLobbiesPorts() const;
        bool isRunning() const;

        /**
         * @brief Récupère les salons dont la partie s'est achevée.
         *
         * Rend leurs ports, joint leurs fils et les retire de la liste. Sans
         * cela une session finie restait annoncée indéfiniment, et son port
         * était perdu — au bout de onze parties, plus aucune n'était
         * créable.
         *
         * À appeler depuis le fil qui gère les salons, lui seul touchant à
         * la table des fils.
         */
        std::vector<unsigned short> collectFinishedLobbies();

        /** Une partie se joue à deux. */
        static constexpr std::size_t MAX_PLAYERS = 2;

        /**
         * Délai de courtoisie laissé au second joueur.
         *
         * spawn_players_system ne s'exécute qu'une fois, au démarrage : qui
         * arrive après n'a pas de vaisseau. On attend donc un peu — mais pas
         * indéfiniment, faute de quoi un joueur seul reste devant un décor
         * vide, sans mob ni tir.
         */
        static constexpr float JOIN_GRACE_SECONDS = 15.f;

        /**
         * @brief Monte la partie : composants, systèmes, entités du niveau 1.
         *
         * Extraite de startGame pour que la cible WebAssembly puisse monter
         * la même partie sans fil dédié — le serveur y tourne dans le module
         * du client, cadencé par la frame du navigateur.
         */
        static void setupGame(Registry &reg, bool window_flag);

        /**
         * @brief Un tic de partie : les systèmes, les paquets, les niveaux.
         *
         * @return Faux quand la partie est finie — victoire, défaite, ou
         *         fenêtre de débogage fermée.
         */
        static bool stepGame(Registry &reg, std::size_t &next_level, bool window_flag);

    private:
        void startGame(unsigned short port, bool window_flag);

        /**
         * @brief Attend de quoi jouer, sans y passer la nuit.
         *
         * Rend la main dès que la table est pleine, ou qu'un joueur patiente
         * depuis JOIN_GRACE_SECONDS.
         */
        void waitForPlayers(Registry &reg);

        std::unordered_map<unsigned short, std::thread> _threads;

        /** Ports signalés par les parties qui viennent de s'achever. */
        std::vector<unsigned short> _finished;
        /** Seule protection nécessaire : _finished est le seul champ que les
         *  fils de partie écrivent. */
        mutable std::mutex _finishedMutex;

        std::atomic<bool> _running = true;
        bool _windows;
};

#endif /* !SERVER_HPP_ */
