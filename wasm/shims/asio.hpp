/*
** R-Type — cible WebAssembly
**
** Remplace <asio.hpp>.
**
** Le client n'utilise que neuf symboles d'asio et sept méthodes de socket,
** toutes dans NetworkClient.cpp. Plutôt que de porter asio — ce qui serait
** vain, un navigateur n'ayant pas de socket UDP —, on reproduit cette
** surface et on la branche sur le bus mémoire : send_to y dépose un
** datagramme, receive_from en retire un.
**
** NetworkClient.cpp compile donc sans modification, et le protocole reste
** exactement le même à l'octet près.
**
** Le rôle d'une socket se déduit du port auquel elle se lie : le client se
** lie au port 0 (éphémère), le serveur à un port choisi. Chacun lit ainsi
** la file que l'autre alimente.
**
** Deux destinations, donc, selon ce que la page a demandé :
**
**   - sans relais, le bus mémoire et le serveur embarqué — c'est le local ;
**   - avec un relais, un lien WebSocket par socket cliente, ouvert vers le
**     port de la partie choisie — c'est le multijoueur en ligne.
**
** Le serveur, lui, reste toujours sur le bus : il ne tourne dans le module
** qu'en local.
*/

#ifndef WASM_SHIM_ASIO_HPP_
    #define WASM_SHIM_ASIO_HPP_

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <optional>
#include <string>
#include <system_error>
#include <vector>

#include "net_bus.hpp"
#include "net_link.hpp"

namespace asio {

// ------------------------------------------------------------- error_code

using error_code = std::error_code;

namespace error {
/** Aucun datagramme en attente : le cas normal d'une socket non bloquante. */
inline const error_code would_block =
    std::make_error_code(std::errc::operation_would_block);
inline const error_code try_again =
    std::make_error_code(std::errc::resource_unavailable_try_again);
}

// ----------------------------------------------------------------- buffers

class const_buffer {
    public:
        const_buffer() = default;
        const_buffer(const void *data, std::size_t size) : _data(data), _size(size) {}
        const void *data() const { return _data; }
        std::size_t size() const { return _size; }

    private:
        const void *_data{nullptr};
        std::size_t _size{0};
};

class mutable_buffer {
    public:
        mutable_buffer() = default;
        mutable_buffer(void *data, std::size_t size) : _data(data), _size(size) {}
        void *data() const { return _data; }
        std::size_t size() const { return _size; }
        operator const_buffer() const { return const_buffer(_data, _size); }

    private:
        void *_data{nullptr};
        std::size_t _size{0};
};

template <typename T>
inline mutable_buffer buffer(std::vector<T> &v)
{
    return mutable_buffer(v.data(), v.size() * sizeof(T));
}

template <typename T>
inline const_buffer buffer(const std::vector<T> &v)
{
    return const_buffer(v.data(), v.size() * sizeof(T));
}

inline mutable_buffer buffer(void *data, std::size_t size)
{
    return mutable_buffer(data, size);
}

inline const_buffer buffer(const void *data, std::size_t size)
{
    return const_buffer(data, size);
}

// -------------------------------------------------------------- io_context

class io_context {
    public:
        io_context() = default;
        io_context(const io_context &) = delete;
        io_context &operator=(const io_context &) = delete;

        std::size_t run() { return 0; }
        std::size_t poll() { return 0; }
        void stop() {}
        bool stopped() const { return true; }
};

using io_service = io_context;

namespace ip {

// ------------------------------------------------------------------ address

class address {
    public:
        address() = default;
        explicit address(std::string text) : _text(std::move(text)) {}
        std::string to_string() const { return _text; }

    private:
        std::string _text{"127.0.0.1"};
};

inline address make_address(const std::string &text) { return address(text); }
inline address make_address(const char *text) { return address(text ? text : ""); }

namespace detail {
enum class protocol_family { v4, v6 };
}

// ---------------------------------------------------------------------- udp

class udp {
    public:
        class endpoint {
            public:
                endpoint() = default;
                endpoint(const udp &, unsigned short port_) : _port(port_) {}
                endpoint(const address &addr, unsigned short port_)
                    : _address(addr), _port(port_) {}

                unsigned short port() const { return _port; }
                const ip::address &address() const { return _address; }

            private:
                ip::address _address;
                unsigned short _port{0};
        };

        class socket {
            public:
                explicit socket(io_context &) {}
                socket(const socket &) = delete;
                socket &operator=(const socket &) = delete;

                void open(const udp &) { _open = true; }
                bool is_open() const { return _open; }
                void close() { _open = false; _link.reset(); }
                void non_blocking(bool value) { _nonBlocking = value; }
                bool non_blocking() const { return _nonBlocking; }

                void bind(const endpoint &local)
                {
                    _open = true;
                    // Port 0 : socket éphémère, donc le client. Un port
                    // explicite désigne le serveur.
                    _isServer = local.port() != 0;
                }

                std::size_t send_to(const const_buffer &data, const endpoint &to)
                {
                    error_code ignored;
                    return send_to(data, to, 0, ignored);
                }

                std::size_t send_to(const const_buffer &data, const endpoint &to,
                                    int /*flags*/, error_code &error)
                {
                    error.clear();
                    if (!_open) {
                        error = std::make_error_code(std::errc::not_connected);
                        return 0;
                    }

                    const auto *bytes = static_cast<const std::uint8_t *>(data.data());

                    if (useRelay()) {
                        // Le port de destination identifie la partie : c'est
                        // celui que le joueur a choisi dans la liste des salons.
                        openLink(to.port());
                        _link->send(bytes, data.size());
                        return data.size();
                    }

                    rtype::wasm::Datagram datagram(bytes, bytes + data.size());
                    auto &bus = rtype::wasm::NetBus::instance();
                    if (_isServer)
                        bus.sendToClient(std::move(datagram));
                    else
                        bus.sendToServer(std::move(datagram));

                    return data.size();
                }

                std::size_t receive_from(const mutable_buffer &out, endpoint &sender)
                {
                    error_code ignored;
                    return receive_from(out, sender, 0, ignored);
                }

                std::size_t receive_from(const mutable_buffer &out, endpoint &,
                                         int /*flags*/, error_code &error)
                {
                    error.clear();

                    // Le lien n'existe qu'à partir du premier envoi : avant
                    // cela, il n'y a de toute façon rien à recevoir.
                    std::optional<rtype::wasm::Datagram> datagram;
                    if (useRelay()) {
                        if (_link)
                            datagram = _link->receive();
                    } else {
                        auto &bus = rtype::wasm::NetBus::instance();
                        datagram = _isServer ? bus.receiveFromClient()
                                             : bus.receiveFromServer();
                    }

                    if (!datagram) {
                        // Rien en attente : c'est would_block, pas une erreur.
                        error = error::would_block;
                        return 0;
                    }

                    const std::size_t length = std::min(out.size(), datagram->size());
                    std::memcpy(out.data(), datagram->data(), length);
                    return length;
                }

            private:
                /** Le serveur embarqué ne sort jamais du module : il reste au bus. */
                bool useRelay() const
                {
                    return !_isServer && rtype::wasm::isOnline();
                }

                void openLink(unsigned short port)
                {
                    if (_link)
                        return;
                    _link = std::make_unique<rtype::wasm::WsLink>(
                        "udp=" + std::to_string(port));
                }

                bool _open{false};
                bool _nonBlocking{false};
                bool _isServer{false};
                std::unique_ptr<rtype::wasm::WsLink> _link;
        };

        static udp v4() { return udp{}; }
        static udp v6() { return udp{}; }
};

// ---------------------------------------------------------------------- tcp
// Présent pour que les en-têtes qui l'évoquent compilent ; le lobby passe
// par un shim dédié, sans transport.

class tcp {
    public:
        class endpoint {
            public:
                endpoint() = default;
                endpoint(const address &addr, unsigned short port_)
                    : _address(addr), _port(port_) {}
                unsigned short port() const { return _port; }
                const ip::address &address() const { return _address; }

            private:
                ip::address _address;
                unsigned short _port{0};
        };

        static tcp v4() { return tcp{}; }
};

}

}

#endif /* !WASM_SHIM_ASIO_HPP_ */
