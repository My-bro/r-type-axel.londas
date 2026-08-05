/*
** R-Type — cible WebAssembly
**
** Le serveur de jeu, dans le module du client. Voir wasm/shims/local_server.hpp.
*/

#include "local_server.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdio>

#include "net_bus.hpp"

#include <emscripten/emscripten.h>

#include <ecs/Registry.hpp>

#include "Server.hpp"
#include "network/NetworkServer.hpp"

namespace rtype::wasm {

namespace {

/** Le jeu tourne à 20 tics par seconde, comme en natif. */
constexpr double kTickMs = 1000.0 / 20.0;

/**
 * Plafond de rattrapage.
 *
 * requestAnimationFrame s'arrête quand l'onglet passe en arrière-plan. Sans
 * plafond, revenir sur la page déclencherait d'un coup tous les tics de
 * l'absence — le vaisseau se retrouverait à l'autre bout du niveau.
 */
constexpr double kMaxCatchUpMs = 250.0;

}

struct LocalServer::State {
    Registry registry;
    bool started{false};
    bool over{false};
    std::size_t nextLevel{2};
    double lastTime{0.0};
    double accumulator{0.0};
};

LocalServer::LocalServer(unsigned short port) : _state(std::make_unique<State>())
{
    // Un serveur neuf ouvre une conversation neuve : ce qui restait du bus
    // décrit une partie qui n'existe plus.
    NetBus::instance().clear();

    _state->registry.register_class<NetworkServer>(port);
    _state->registry.get_class_instance<NetworkServer>().start();
    _state->lastTime = emscripten_get_now();
}

LocalServer::~LocalServer() = default;

void LocalServer::tick()
{
    if (_state->over) {
        return;
    }

    NetworkServer &server = _state->registry.get_class_instance<NetworkServer>();
    server.poll();

    if (!_state->started) {
        // Le client n'existe pour le serveur qu'une fois qu'il a parlé, et
        // il ne parle qu'en entrant dans la partie. Tant qu'il est au menu,
        // il n'y a rien à monter — et l'horloge ne doit pas courir, sinon
        // le premier tic rattraperait toute la traversée des menus.
        if (server.getClientIds().empty()) {
            _state->lastTime = emscripten_get_now();
            return;
        }
        Server::setupGame(_state->registry, false);
        _state->started = true;
    }

    const double now = emscripten_get_now();
    _state->accumulator += std::min(now - _state->lastTime, kMaxCatchUpMs);
    _state->lastTime = now;

    while (_state->accumulator >= kTickMs) {
        _state->accumulator -= kTickMs;
        // Les entrées du joueur arrivent à la cadence de l'écran : on relit
        // le bus à chaque tic plutôt qu'une fois par frame.
        server.poll();
        if (!Server::stepGame(_state->registry, _state->nextLevel, false)) {
            // Le dernier paquet, celui qui porte l'issue, vient d'être émis
            // par stepGame. On le dit aussi ici : un serveur qui s'arrête
            // sans un mot est indistinguable d'un client qui décroche.
            std::fprintf(stderr, "R-Type: partie terminée, le serveur local s'arrête\n");
            _state->over = true;
            break;
        }
    }
}

}
