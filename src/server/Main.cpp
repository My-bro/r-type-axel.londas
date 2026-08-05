/*
** EPITECH PROJECT, 2024
** bsrtype
** File description:
** Main
*/

#include <ecs/Registry.hpp>
#include "network/CRoomServer.hpp"
#include "PacketRepresentation.hpp"

int main(int argc, char **argv)
{
    // Les journaux d'un conteneur ne sont pas un terminal : sans cela, la
    // sortie standard est mise en tampon par blocs de quatre kilo-octets, et
    // `docker service logs` reste désespérément vide pendant que le serveur
    // tourne très bien.
    std::cout << std::unitbuf;

    bool windows = false;
    if (argc > 2) {
        std::cerr << "Usage: ./server [-win]" << std::endl;
        return 1;
    }
    if (argc == 2 && std::string(argv[1]) != "-win") {
        std::cerr << "Usage: ./server [-win]" << std::endl;
        return 1;
    }
    if (argc == 2) {
        windows = true;
    }
    try {
        CRoomServer server(windows);
        // Une ligne au démarrage, faute de quoi le serveur reste muet
        // jusqu'au premier joueur : il se met en écoute puis bloque dans
        // select(). Muet et mort se ressemblent trop dans un journal.
        std::cout << "Serveur de salons en écoute, en attente de joueurs" << std::endl;
        while (true) {
            server.receiveMessage();
        }
    } catch (const std::exception &e) {
        std::cerr << "Error: " << e.what() << std::endl;
        return 1;
    }
}
