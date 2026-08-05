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
*/

#include <emscripten/emscripten.h>

#include <cstdio>
#include <exception>
#include <memory>

#include "GameApp.hpp"

namespace {

std::unique_ptr<GameApp> g_app;

void frame()
{
    if (!g_app)
        return;

    try {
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
