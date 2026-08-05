/* ------------------------------------------------------------------------------------ *
 *                                                                                      *
 * EPITECH PROJECT - Fri, Nov, 2024                                                     *
 * Title           - R-type                                                             *
 * Description     -                                                                    *
 *     NetworkClient                                                                    *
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

/**
 * @file NetworkClient.cpp
 * @brief Implementation of the NetworkClient class for managing a UDP network client.
 */

#include "NetworkClient.hpp"

/**
 * @brief Constructs a new NetworkClient object.
 *
 * Opens a UDP socket, binds it, and initializes the destination endpoint.
 *
 * @param port_ The port to connect to on the server.
 * @param host_ The server's IP address or hostname.
 * @throw ClientWrongSocket Thrown if the socket cannot be opened or bound.
 */
NetworkClient::NetworkClient(unsigned short port_, const std::string& host_) : io_context(), socket(io_context), port(port_), host(host_)
{
    try {
        socket.open(asio::ip::udp::v4());
        socket.bind(asio::ip::udp::endpoint(asio::ip::udp::v4(), 0));
        // Envoi non bloquant : send_to est appelé depuis la boucle de rendu.
        // Si le tampon d'émission du noyau est plein, on préfère perdre le
        // datagramme plutôt que d'attendre — l'input est réémis à la frame
        // suivante puisqu'il est lu par scrutation, et l'image ne saute pas.
        socket.non_blocking(true);
        destination = asio::ip::udp::endpoint(asio::ip::make_address(host), port);
    } catch (const std::exception& e) {
        throw ClientWrongSocket();
    }
}

/**
 * @brief Destroys the NetworkClient object.
 *
 * Closes the socket if it is open and outputs a shutdown message.
 */
NetworkClient::~NetworkClient()
{
    try
    {
        if (socket.is_open()) {
            socket.close();
        }
        std::cout << "NetworkClient détruit, socket fermé." << std::endl;
    }
    catch (const std::exception& e)
    {
        std::cerr << ClientWrongSocket() << std::endl;
        std::cerr << "Fermeture du Client" << std::endl;
    }
}

/**
 * @brief Sends a message to the server.
 *
 * @param message The message to send as a string.
 * @throw ClientWrongSend Thrown if the message cannot be sent.
 */
void NetworkClient::sendMessage(std::vector<uint8_t> message)
{
    // Surcharge à code d'erreur : pas d'exception à construire et à dérouler
    // dans la boucle de rendu, qui appelle cette fonction plusieurs fois par
    // frame.
    asio::error_code error;
    socket.send_to(asio::buffer(message), destination, 0, error);

    // Tampon d'émission plein : le datagramme est abandonné sans bruit. Les
    // touches étant lues par scrutation, l'état repart à la frame suivante.
    if (error && error != asio::error::would_block && error != asio::error::try_again) {
        std::cerr << ClientWrongSend() << '\n';
    }
}

/**
 * @brief Receives a message from the server.
 *
 * @return A string containing the received message.
 * @throw ClientWrongReceive Thrown if the message cannot be received.
 */
std::vector<uint8_t> NetworkClient::receiveMessage()
{
    std::vector<uint8_t> buffer(BUFFER_SIZE);
    asio::error_code error;
    size_t bytes_received = socket.receive_from(asio::buffer(buffer), destination, 0, error);

    // Rien à lire sur une socket non bloquante : ce n'est pas une erreur.
    // Le signaler serait même nuisible, la fonction étant appelée à chaque
    // frame — la sortie d'erreur y passerait son temps.
    if (error == asio::error::would_block || error == asio::error::try_again)
        return {};

    if (error || bytes_received == 0) {
        if (error)
            std::cerr << ClientWrongReceive() << '\n';
        return {};
    }

    buffer.resize(bytes_received);
    return buffer;
}
