/*
** R-Type — point d'entrée WebAssembly
**
** Remplace src/client/main.cpp.
**
** Un navigateur ne peut pas être bloqué : le fil principal doit rendre la
** main pour que la page continue de vivre. La boucle `while (isOpen())` du
** client cède donc la place à emscripten_set_main_loop, qui rappelle une
** fonction de frame depuis requestAnimationFrame — au rythme de l'écran, et
** sans jamais dormir.
**
** GameApp::tick(), extraite de run(), est exactement le corps de cette
** boucle. La version native, elle, continue de tourner dans son while.
**
** Deux modes cohabitent, selon ce que la page a demandé :
**
**   - **local** — le serveur tourne ici même, et sa boucle devient un second
**     tic dans la frame. Le bus mémoire fait le transport.
**   - **en ligne** — rien à monter : les paquets partent vers le serveur
**     hébergé par le relais WebSocket. Voir wasm/shims/net_link.hpp.
*/

#include <emscripten/emscripten.h>

#include <cstdio>
#include <exception>
#include <memory>

#include "GameApp.hpp"
#include "CRoomClient.hpp"
#include "local_server.hpp"
#include "net_link.hpp"

namespace {

std::unique_ptr<GameApp> g_app;
std::unique_ptr<rtype::wasm::LocalServer> g_server;

void frame()
{
    if (!g_app)
        return;

    try {
        // Le serveur d'abord : les entrées de la frame précédente sont
        // consommées et l'état du monde est prêt quand le client le lit.
        if (g_server)
            g_server->tick();
        g_app->tick();
    } catch (const std::exception &error) {
        std::fprintf(stderr, "R-Type: %s\n", error.what());
        emscripten_cancel_main_loop();
    }
}

}

int main(int argc, char **argv)
{
    try {
        if (!rtype::wasm::isOnline()) {
            // Le port est celui qu'annonce le salon local : la socket du
            // shim s'en sert pour distinguer le serveur du client.
            g_server = std::make_unique<rtype::wasm::LocalServer>(kLocalLobbyPort);

            // Une partie finie laisse un serveur arrêté : rejouer demande
            // d'en remonter un neuf, registre et files compris. En natif
            // c'est le salon suivant qui joue ce rôle, et le crochet reste
            // vide.
            GameApp::onRestart = [] {
                g_server = std::make_unique<rtype::wasm::LocalServer>(kLocalLobbyPort);
            };
        }
        g_app = std::make_unique<GameApp>(argc, argv);
    } catch (const std::exception &error) {
        std::fprintf(stderr, "R-Type: démarrage impossible — %s\n", error.what());
        return 84;
    }

    // fps = 0 : on suit requestAnimationFrame plutôt qu'un minuteur.
    // simulate_infinite_loop = 1 : main() ne rend pas la main, comme le
    // ferait la boucle native, ce qui garde les objets locaux en vie.
    emscripten_set_main_loop(frame, 0, 1);
    return 0;
}
