/*
** EPITECH PROJECT, 2024
** rtype
** File description:
** win_detection_system
*/

#include <ecs/Registry.hpp>
#include "../GameState.hpp"
#include "../components/Player.hpp"


void lose_detection_system(Registry &r, SparseArray<Player> &players)
{
    GameState &state = r.get_class_instance<GameState>();

    // Une partie qui n'a encore vu personne n'est pas perdue : elle n'a pas
    // commencé. Le premier tic précède parfois l'arrivée du premier
    // vaisseau, et la défaite tombait alors avant le début — le salon se
    // refermait aussitôt, pour rouvrir et recommencer.
    if (!state.anySpawned()) {
        return;
    }

    for (std::size_t i = 0; i < players.size(); i++) {
        auto &player = players[i];
        if (player) {
            return;
        }
    }
    state.setLose(true);
}
