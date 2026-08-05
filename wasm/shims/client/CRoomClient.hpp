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
** Deux modes, selon ce que la page a demandé (voir net_link.hpp) :
**
**   - **local** — le serveur tourne dans le même module, il n'y a donc qu'un
**     salon : celui-ci. Le shim se déclare connecté d'emblée et l'annonce,
**     ce qui laisse le parcours de menu intact.
**   - **en ligne** — les salons viennent du vrai serveur, par le relais. Le
**     protocole ne change pas : ce sont les mêmes uint16_t qui transitent,
**     seul le tuyau diffère.
**
** L'attente de deux secondes disparaît sans rien casser : les réponses
** arrivent dans la file du lien entre deux frames, et les méthodes rendent
** la dernière liste connue. Le joueur clique « Refresh » comme avant — c'est
** déjà ce que demandait la version native, dont la liste partait vide elle
** aussi.
*/

#ifndef INCLUDED_CROOMCLIENT_HPP
#define INCLUDED_CROOMCLIENT_HPP

#include <cstdint>
#include <cstring>
#include <memory>
#include <optional>
#include <unordered_map>
#include <string>
#include <vector>

#include "net_link.hpp"

enum message_type {
    ADD,
    DELETE,
    PORT,
    OK,
    KO
};

/** Port annoncé pour l'unique salon local. Le bus mémoire l'ignore. */
inline constexpr std::uint16_t kLocalLobbyPort = 4242;

/**
 * Port du serveur de salons, tel que le déclarent server.ini
 * (`listening_port`) et la pile Portainer (`ALLOWED_TCP`).
 */
inline constexpr std::uint16_t kLobbyServerPort = 8080;

class CRoomClient {
    private:
        std::unordered_map<std::string, std::string> client_info;

        /** Absent en local : il n'y a rien à joindre. */
        std::unique_ptr<rtype::wasm::WsLink> _link;
        /** Dernière liste reçue du serveur de salons. */
        std::vector<std::uint16_t> _lobbies;

        /**
         * Verse dans la liste ce que le lien a reçu depuis le dernier appel.
         *
         * Les réponses à ADD et DELETE valent {OK} : ce n'est pas une liste
         * de ports, et l'y confondre afficherait un salon fantôme.
         */
        void pump()
        {
            if (!_link)
                return;
            while (auto message = _link->receive()) {
                if (message->size() < sizeof(std::uint16_t))
                    continue;
                std::vector<std::uint16_t> values(message->size() / sizeof(std::uint16_t));
                std::memcpy(values.data(), message->data(),
                            values.size() * sizeof(std::uint16_t));
                if (values.size() == 1 && values[0] == static_cast<std::uint16_t>(OK))
                    continue;
                _lobbies = std::move(values);
            }
        }

    public:
        CRoomClient() : isConnected(!rtype::wasm::isOnline())
        {
            if (!rtype::wasm::isOnline()) {
                _lobbies = {kLocalLobbyPort};
                return;
            }
            _link = std::make_unique<rtype::wasm::WsLink>(
                "tcp=" + std::to_string(kLobbyServerPort));
            // Demandée tout de suite : le lien garde l'envoi jusqu'à
            // l'ouverture, si bien que la liste est déjà là quand le joueur
            // atteint l'écran des salons.
            chooseMessage(PORT, std::nullopt);
        }

        ~CRoomClient() = default;

        void connectToServer()
        {
            if (!_link) {
                isConnected = true;
                return;
            }
            pump();
            isConnected = _link->isOpen();
        }

        void sendMessage(const std::vector<std::uint16_t> &message)
        {
            if (!_link || message.empty())
                return;
            _link->send(reinterpret_cast<const std::uint8_t *>(message.data()),
                        message.size() * sizeof(std::uint16_t));
        }

        std::vector<std::uint16_t> receiveMessage()
        {
            pump();
            return _lobbies;
        }

        std::vector<std::uint16_t> Refresh()
        {
            pump();
            chooseMessage(PORT, std::nullopt);
            return _lobbies;
        }

        std::vector<std::uint16_t> CreateLobby()
        {
            pump();
            chooseMessage(ADD, std::nullopt);
            // La liste est redemandée dans la foulée : le rafraîchissement
            // différé que programme la fiche trouvera ainsi la nouvelle
            // session, sans que le joueur ait à recliquer.
            chooseMessage(PORT, std::nullopt);
            return _lobbies;
        }

        void chooseMessage(message_type type, std::optional<int>)
        {
            _cmd_input = type;
            switch (type) {
                case PORT:
                case ADD:
                case DELETE:
                    sendMessage({static_cast<std::uint16_t>(type)});
                    break;
                default:
                    break;
            }
        }

        message_type _cmd_input = KO;
        bool isConnected;
};

#endif
