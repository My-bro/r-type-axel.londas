/*
** R-Type — cible WebAssembly
**
** Transport WebSocket vers le relais.
**
** Le bus mémoire (net_bus.hpp) suffit tant que le serveur tourne dans le
** même module. Pour jouer contre le serveur hébergé, il faut sortir de
** l'onglet — et un navigateur n'ouvre ni socket UDP ni socket TCP brute. Les
** datagrammes passent donc par le relais (docker/relay.js), qui les recopie
** tels quels vers la vraie socket : le protocole ne change pas d'un octet.
**
** La page choisit le mode avant de charger le module, comme elle le fait
** déjà pour les cinématiques avec RTYPE_VIDEO_BASE :
**
**     window.RTYPE_RELAY = 'wss://rtype.exemple.fr';   // en ligne
**     window.RTYPE_RELAY = '';                         // local
**
** Sans relais, on reste sur le bus et le serveur embarqué.
*/

#ifndef WASM_NET_LINK_HPP_
    #define WASM_NET_LINK_HPP_

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>

#include "net_bus.hpp"

namespace rtype::wasm {

/** URL du relais telle que la page l'a fixée. Vide en mode local. */
const std::string &relayUrl();

/** Vrai quand un relais est configuré : la partie se joue en ligne. */
bool isOnline();

/**
 * Une connexion au relais.
 *
 * `query` désigne la cible côté serveur, dans la grammaire qu'attend le
 * relais : « udp=8090 » pour une partie, « tcp=8080 » pour le serveur de
 * salons.
 *
 * Les envois faits avant la fin de la poignée de main sont gardés puis
 * réémis à l'ouverture. Sans cela, la première requête de salons — envoyée
 * dès la construction — serait perdue à tous les coups.
 */
class WsLink {
    public:
        explicit WsLink(const std::string &query);
        ~WsLink();

        WsLink(const WsLink &) = delete;
        WsLink &operator=(const WsLink &) = delete;

        /** Vrai une fois la connexion établie. */
        bool isOpen() const;

        /** Vrai si la connexion a échoué ou s'est refermée. */
        bool isClosed() const;

        void send(const std::uint8_t *data, std::size_t size);

        /** Un message reçu, ou rien : même sémantique que le bus. */
        std::optional<Datagram> receive();

    private:
        int _socket{0};
};

}

#endif /* !WASM_NET_LINK_HPP_ */
