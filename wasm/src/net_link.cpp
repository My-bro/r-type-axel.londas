/*
** R-Type — cible WebAssembly
**
** Transport WebSocket vers le relais. Voir wasm/shims/net_link.hpp.
**
** Les rappels de l'API WebSocket d'Emscripten sont des fonctions C : ils ne
** peuvent pas porter de référence C++. Plutôt que de leur confier un `this`
** — que la destruction d'un WsLink rendrait pendant, alors que des
** évènements peuvent encore être en vol —, les files vivent dans une table
** indexée par le descripteur. Un rappel qui n'y trouve rien laisse tomber le
** message : c'est exactement le cas d'une connexion déjà fermée.
*/

#include "net_link.hpp"

#include <cstring>
#include <deque>
#include <unordered_map>
#include <utility>
#include <vector>

#include <emscripten/emscripten.h>
#include <emscripten/websocket.h>

namespace rtype::wasm {

namespace {

/** État d'une connexion, détaché de l'objet C++ qui l'a ouverte. */
struct Channel {
    std::deque<Datagram> inbox;
    /** Envois faits avant l'ouverture, réémis dans l'ordre à la connexion. */
    std::deque<Datagram> pending;
    bool open{false};
    bool closed{false};
};

std::unordered_map<int, Channel> &channels()
{
    static std::unordered_map<int, Channel> table;
    return table;
}

Channel *find(int socket)
{
    auto it = channels().find(socket);
    return it == channels().end() ? nullptr : &it->second;
}

/**
 * Le jeu tourne à 20 tics par seconde. Au-delà de quelques messages en
 * attente, les plus anciens décrivent un monde périmé — même arbitrage que
 * dans le bus mémoire.
 */
constexpr std::size_t kMaxInbox = 64;

/** Une poignée de main dure quelques centaines de millisecondes : peu de
 *  datagrammes à garder, et les inputs sont réémis à chaque frame. */
constexpr std::size_t kMaxPending = 8;

bool onOpen(int, const EmscriptenWebSocketOpenEvent *event, void *)
{
    Channel *channel = find(event->socket);
    if (!channel)
        return true;

    channel->open = true;
    for (auto &datagram : channel->pending) {
        emscripten_websocket_send_binary(event->socket, datagram.data(),
                                         static_cast<std::uint32_t>(datagram.size()));
    }
    channel->pending.clear();
    return true;
}

bool onMessage(int, const EmscriptenWebSocketMessageEvent *event, void *)
{
    Channel *channel = find(event->socket);
    // Le relais ne parle qu'en binaire ; un message texte ne vient pas de lui.
    if (!channel || event->isText || event->numBytes == 0)
        return true;

    if (channel->inbox.size() >= kMaxInbox)
        channel->inbox.pop_front();
    channel->inbox.emplace_back(event->data, event->data + event->numBytes);
    return true;
}

bool onError(int, const EmscriptenWebSocketErrorEvent *event, void *)
{
    if (Channel *channel = find(event->socket)) {
        channel->closed = true;
        channel->open = false;
    }
    return true;
}

bool onClose(int, const EmscriptenWebSocketCloseEvent *event, void *)
{
    if (Channel *channel = find(event->socket)) {
        channel->closed = true;
        channel->open = false;
    }
    return true;
}

}

const std::string &relayUrl()
{
    // Lue une seule fois : la page la fixe avant de charger le module.
    static const std::string url = [] {
        char *raw = emscripten_run_script_string(
            "(typeof window !== 'undefined' && window.RTYPE_RELAY) ? window.RTYPE_RELAY : ''");
        return std::string(raw ? raw : "");
    }();
    return url;
}

bool isOnline()
{
    return !relayUrl().empty();
}

WsLink::WsLink(const std::string &query)
{
    if (!emscripten_websocket_is_supported())
        return;

    // Le relais lit sa cible dans la requête ; l'URL de base vient de la page.
    const std::string url = relayUrl() + "/?" + query;

    EmscriptenWebSocketCreateAttributes attributes;
    emscripten_websocket_init_create_attributes(&attributes);
    attributes.url = url.c_str();
    attributes.createOnMainThread = true;

    const int socket = emscripten_websocket_new(&attributes);
    if (socket <= 0)
        return;

    _socket = socket;
    channels().emplace(socket, Channel{});

    emscripten_websocket_set_onopen_callback(socket, nullptr, onOpen);
    emscripten_websocket_set_onmessage_callback(socket, nullptr, onMessage);
    emscripten_websocket_set_onerror_callback(socket, nullptr, onError);
    emscripten_websocket_set_onclose_callback(socket, nullptr, onClose);
}

WsLink::~WsLink()
{
    if (_socket <= 0)
        return;

    // L'entrée disparaît d'abord : les évènements encore en vol trouveront
    // une table vide et n'écriront nulle part.
    channels().erase(_socket);
    emscripten_websocket_close(_socket, 1000, "fin de partie");
    emscripten_websocket_delete(_socket);
}

bool WsLink::isOpen() const
{
    const Channel *channel = find(_socket);
    return channel != nullptr && channel->open;
}

bool WsLink::isClosed() const
{
    const Channel *channel = find(_socket);
    return channel == nullptr || channel->closed;
}

void WsLink::send(const std::uint8_t *data, std::size_t size)
{
    Channel *channel = find(_socket);
    if (!channel || channel->closed || size == 0)
        return;

    if (!channel->open) {
        if (channel->pending.size() >= kMaxPending)
            channel->pending.pop_front();
        channel->pending.emplace_back(data, data + size);
        return;
    }

    emscripten_websocket_send_binary(_socket, const_cast<std::uint8_t *>(data),
                                     static_cast<std::uint32_t>(size));
}

std::optional<Datagram> WsLink::receive()
{
    Channel *channel = find(_socket);
    if (!channel || channel->inbox.empty())
        return std::nullopt;

    Datagram front = std::move(channel->inbox.front());
    channel->inbox.pop_front();
    return front;
}

}
