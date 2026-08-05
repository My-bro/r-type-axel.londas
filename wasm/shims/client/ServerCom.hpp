/*
** R-Type — cible WebAssembly
**
** Remplace src/client/src/ServerCom/ServerCom.hpp.
**
** L'original écoute le socket sur un std::thread dédié. Dans un navigateur,
** std::thread demande SharedArrayBuffer et des en-têtes COOP/COEP qui
** contraignent l'hébergement ; et surtout, il n'a plus lieu d'être : le
** serveur tourne dans le même module, ses paquets sont déjà là.
**
** getPacket lit donc directement le bus, avec la même signature et la même
** sémantique — un optional vide quand rien n'est arrivé. GameApp::update
** n'y voit aucune différence.
*/

#ifndef INCLUDED_SERVERCOM_HPP
#define INCLUDED_SERVERCOM_HPP

#include <cstdio>
#include <optional>
#include <stdexcept>

#include "NetworkClient.hpp"
#include "ProtocolClient.hpp"

class ServerCom
{
private:
    NetworkClient *_client{nullptr};

public:
    ServerCom() = default;
    explicit ServerCom(NetworkClient *client) : _client(client) {}
    ~ServerCom() = default;

    ServerCom(const ServerCom&) = delete;
    ServerCom& operator=(const ServerCom&) { return *this; }
    ServerCom(ServerCom&&) = delete;
    ServerCom& operator=(ServerCom&&) { return *this; }

    /** Plus de thread à joindre. */
    void Close() {}

    std::optional<packet> getPacket()
    {
        if (!_client)
            return std::nullopt;

        // receiveMessage rend un vecteur vide quand le bus est à sec.
        std::vector<uint8_t> message = _client->receiveMessage();
        if (message.empty())
            return std::nullopt;

        try {
            return ProtocolClient::deserializePacket(message);
        } catch (const std::out_of_range &) {
            // Paquet tronqué : on saute cette image plutôt que de lire
            // après la fin du tampon. Voir ProtocolClient.cpp.
            //
            // La taille est dite, car c'est elle qui renseigne : si elle
            // vaut BUFFER_SIZE, le paquet ne tenait pas dans le tampon et
            // aucun ne tiendra — le jeu se figerait sans autre signe.
            std::fprintf(stderr, "R-Type: paquet incomplet (%zu octets), ignoré\n",
                         message.size());
            return std::nullopt;
        }
    }
};

#endif
