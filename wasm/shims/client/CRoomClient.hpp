/*
** R-Type — cible WebAssembly
**
** Remplace src/client/src/TCP/CRoomClient.hpp.
**
** L'original gère les salons par socket TCP POSIX, avec des
** std::this_thread::sleep_for de deux secondes. Un navigateur n'a ni l'un
** ni l'autre : pas de socket brut, et un sleep sur le fil principal fige
** l'onglet.
**
** Le serveur tournant dans le même module, il n'y a de toute façon qu'un
** salon : celui-ci. Le shim se déclare connecté d'emblée et annonce un
** salon unique, ce qui laisse le parcours de menu intact — le joueur voit
** la liste, la choisit, et la partie démarre.
*/

#ifndef INCLUDED_CROOMCLIENT_HPP
#define INCLUDED_CROOMCLIENT_HPP

#include <cstdint>
#include <optional>
#include <unordered_map>
#include <string>
#include <vector>

enum message_type {
    ADD,
    DELETE,
    PORT,
    OK,
    KO
};

/** Port annoncé pour l'unique salon local. Le bus mémoire l'ignore. */
inline constexpr std::uint16_t kLocalLobbyPort = 4242;

class CRoomClient {
    private:
        std::unordered_map<std::string, std::string> client_info;

    public:
        CRoomClient() : isConnected(true) {}
        ~CRoomClient() = default;

        void connectToServer() { isConnected = true; }

        void sendMessage(const std::vector<std::uint16_t> &) {}

        std::vector<std::uint16_t> receiveMessage()
        {
            return {kLocalLobbyPort};
        }

        /** Un seul salon, toujours disponible. */
        std::vector<std::uint16_t> Refresh() { return {kLocalLobbyPort}; }

        std::vector<std::uint16_t> CreateLobby() { return {kLocalLobbyPort}; }

        void chooseMessage(message_type type, std::optional<int>)
        {
            _cmd_input = type;
        }

        message_type _cmd_input = KO;
        bool isConnected;
};

#endif
