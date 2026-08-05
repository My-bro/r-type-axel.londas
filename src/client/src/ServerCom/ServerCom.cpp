/* ------------------------------------------------------------------------------------ *
 *                                                                                      *
 * EPITECH PROJECT - Mon, Dec, 2024                                                     *
 * Title           - B-CPP-500-PAR-5-2-rtype-axel.londas                                *
 * Description     -                                                                    *
 *     ServerCom                                                                        *
 *                                                                                      *
 * ------------------------------------------------------------------------------------ *
 *                                                                                      *
 *             ███████╗██████╗ ██╗████████╗███████╗ ██████╗██╗  ██╗                     *
 *             ██╔════╝██╔══██╗██║╚══██╔══╝██╔════╝██╔════╝██║  ██║                     *
 *             █████╗  ██████╔╝██║   ██║   █████╗  ██║     ███████║                     *
 *             ██╔══╝  ██╔═══╝ ██║   ██║   ██╔══╝  ██║     ██╔══██║                     *
 *             ███████╗██║     ██║   ██║   ███████╗╚██████╗██║  ██║                     *
 *             ╚══════╝╚═╝     ╚═╝   ╚═╝   ╚══════╝ ╚═════╝╚═╝  ╚═╝                     *
 *                                                                                      *
 * ------------------------------------------------------------------------------------ */

#include "ServerCom.hpp"

// start the thread
ServerCom::ServerCom(NetworkClient *client)
{
    listenerThread = std::thread(&ServerCom::packetListener, this, client);
}

// Destructor joins the thread
ServerCom::~ServerCom()
{
    close = true;
    if (listenerThread.joinable()) {
        listenerThread.join();
        std::cout << "ServerCom closed !!!" << std::endl;
    }
}

void ServerCom::packetListener(NetworkClient *client)
{
    while (true) {
        std::vector<uint8_t> messages = client->receiveMessage();
        // Un tampon vide, c'est une socket sans rien à lire ; un tampon
        // tronqué, c'est un paquet plus gros que BUFFER_SIZE. Ni l'un ni
        // l'autre ne se déserialise, et aucun des deux ne doit emporter le
        // fil d'écoute.
        if (!messages.empty()) {
            try {
                this->queue.push(ProtocolClient::deserializePacket(messages));
            } catch (const std::out_of_range &) {
                std::cerr << "Paquet incomplet, ignoré" << std::endl;
            }
        }
        if (close) {
            break;
        }
    }
}

packet empty_packet()
{
    packet packet;
    return packet;
}

std::optional<packet> ServerCom::getPacket()
{
    std::optional<packet> packet = queue.tryPop();
    return packet;
}