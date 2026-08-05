/*
** R-Type — cible WebAssembly
**
** Bus réseau en mémoire.
**
** Un navigateur n'a ni socket UDP brut ni thread sans SharedArrayBuffer. Le
** client et le serveur tournant dans le même module WASM, le transport se
** réduit à deux files de datagrammes : ce que le client envoie, ce que le
** serveur renvoie. Le protocole, lui, ne change pas — ce sont les mêmes
** octets sérialisés par ProtocolClient qui transitent, si bien que le code
** de jeu ne fait pas la différence.
**
** Aucun verrou : tout est appelé depuis le même fil, celui de la frame.
*/

#ifndef WASM_NET_BUS_HPP_
    #define WASM_NET_BUS_HPP_

#include <cstdint>
#include <deque>
#include <optional>
#include <vector>

namespace rtype::wasm {

using Datagram = std::vector<std::uint8_t>;

class NetBus {
    public:
        static NetBus &instance()
        {
            static NetBus bus;
            return bus;
        }

        // ---- côté client ------------------------------------------------

        void sendToServer(Datagram datagram)
        {
            // Les entrées sont réémises à chaque frame : au-delà de quelques
            // datagrammes en attente, les plus anciens n'ont plus d'intérêt.
            if (_toServer.size() >= kMaxPending)
                _toServer.pop_front();
            _toServer.push_back(std::move(datagram));
        }

        std::optional<Datagram> receiveFromServer()
        {
            if (_toClient.empty())
                return std::nullopt;
            Datagram front = std::move(_toClient.front());
            _toClient.pop_front();
            return front;
        }

        // ---- côté serveur -----------------------------------------------

        std::optional<Datagram> receiveFromClient()
        {
            if (_toServer.empty())
                return std::nullopt;
            Datagram front = std::move(_toServer.front());
            _toServer.pop_front();
            return front;
        }

        void sendToClient(Datagram datagram)
        {
            if (_toClient.size() >= kMaxPending)
                _toClient.pop_front();
            _toClient.push_back(std::move(datagram));
        }

        void clear()
        {
            _toServer.clear();
            _toClient.clear();
        }

    private:
        NetBus() = default;

        /** Le jeu tourne à 20 tics par seconde : au-delà, c'est du retard. */
        static constexpr std::size_t kMaxPending = 64;

        std::deque<Datagram> _toServer;
        std::deque<Datagram> _toClient;
};

}

#endif /* !WASM_NET_BUS_HPP_ */
