/*
** EPITECH PROJECT, 2024
** rtype
** File description:
** wait_spawn_players_system
*/

#include <algorithm>
#include <string>
#include <vector>

#include <ecs/Registry.hpp>
#include "../GameState.hpp"
#include "../network/NetworkServer.hpp"
#include "../components/Player.hpp"
#include "../components/NetworkPlayer.hpp"
#include "../components/Position.hpp"
#include "../components/Velocity.hpp"
#include "../components/Controllable.hpp"
#include "../components/Health.hpp"
#include "../components/HitBox.hpp"
#include "../components/Drawable.hpp"
#include "../components/ShootCooldown.hpp"
#include "../components/BasicCanon.hpp"

/**
 * @brief Donne un vaisseau à tout client qui n'en a pas encore.
 *
 * Ce système tourne à chaque tic, et plus une seule fois au démarrage.
 *
 * Un client n'existe pour le serveur qu'à partir du moment où il lui a
 * parlé — c'est-à-dire quand il entre en jeu. Deux joueurs n'arrivent donc
 * jamais tout à fait ensemble : celui qui prenait son personnage un instant
 * plus tard que l'autre trouvait la partie déjà montée, et restait sans
 * vaisseau. À deux, on n'en voyait qu'un.
 *
 * Un client n'est servi qu'une fois par partie, et la mémoire de ce service
 * vit dans GameState — pas dans les vaisseaux vivants. Un mort reste un
 * joueur servi : le lire sur les NetworkPlayer présents revenait à prendre
 * un disparu pour un nouvel arrivant et à le ressusciter au tic suivant,
 * indéfiniment, ce qui faisait osciller la partie entre défaite et reprise.
 */
void spawn_players_system(Registry &r)
{
    static const std::vector<std::pair<int, int>> positions = {
        {300, 135},
        {300, 405}
        // {300, 675},
        // {300, 945}
    };

    const auto ids = r.get_class_instance<NetworkServer>().getClientIds();
    auto &network_players = r.get_components<NetworkPlayer>();
    GameState &state = r.get_class_instance<GameState>();

    std::vector<std::size_t> taken;
    for (std::size_t i = 0; i < network_players.size(); ++i) {
        if (network_players[i]) {
            taken.push_back(network_players[i].value().getMiniId());
        }
    }

    for (const auto &id : ids) {
        if (state.hasSpawned(id)) {
            continue;
        }

        // Première place libre. Au-delà, la table est pleine et le client
        // reste spectateur — mieux vaut cela que deux vaisseaux superposés.
        std::size_t slot = positions.size();
        for (std::size_t i = 0; i < positions.size(); ++i) {
            if (std::find(taken.begin(), taken.end(), i + 1) == taken.end()) {
                slot = i;
                break;
            }
        }
        if (slot == positions.size()) {
            break;
        }
        taken.push_back(slot + 1);

        auto player = r.spawn_entity();
        r.add_component(player, Player());
        r.add_component(player, NetworkPlayer(id, slot + 1));
        r.add_component(player, Position(positions[slot].first, positions[slot].second));
        r.add_component(player, Velocity(20, 20));
        r.add_component(player, Controllable());
        r.add_component(player, Health(200));
        r.add_component(player, HitBox(50));
        r.add_component(player, ShootCooldown(0.2));
        r.add_component(player, BasicCanon());
        r.add_component(player, Drawable("src/server/assets/player.png"));
        state.noteSpawned(id);

        std::cout << "Player " << id << " joined on slot " << slot + 1 << std::endl;
    }
}
