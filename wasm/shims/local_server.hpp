/*
** R-Type — cible WebAssembly
**
** Le serveur de jeu, dans le module du client.
**
** En mode local il n'y a pas de réseau : le client parle au bus mémoire, et
** il faut bien que quelqu'un lui réponde. C'est le même serveur qu'en natif
** — mêmes composants, mêmes systèmes, même protocole —, seule sa mise en
** marche change. En natif, un fil par salon et une boucle qui dort entre
** deux tics ; ici, ni l'un ni l'autre n'est possible, alors la boucle
** devient un tic appelé depuis la frame du navigateur.
**
** Le joueur est seul par construction : un module, un client. La partie
** démarre donc dès qu'il entre en jeu, sans attendre de second vaisseau.
*/

#ifndef WASM_LOCAL_SERVER_HPP_
    #define WASM_LOCAL_SERVER_HPP_

#include <memory>

namespace rtype::wasm {

class LocalServer {
    public:
        explicit LocalServer(unsigned short port);
        ~LocalServer();

        LocalServer(const LocalServer &) = delete;
        LocalServer &operator=(const LocalServer &) = delete;

        /**
         * Avance la partie, à appeler à chaque frame.
         *
         * Le rendu suit l'écran, la simulation reste à 20 Hz : le temps est
         * accumulé et consommé par tics entiers, comme le faisait le sleep
         * de la version native.
         */
        void tick();

    private:
        struct State;
        std::unique_ptr<State> _state;
};

}

#endif /* !WASM_LOCAL_SERVER_HPP_ */
