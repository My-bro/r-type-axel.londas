/*
** EPITECH PROJECT, 2024
** rtype
** File description:
** GameState
*/

#include "GameState.hpp"

#include <algorithm>

GameState::GameState() {}

bool GameState::getWin() const
{
    return _win;
}

bool GameState::getLose() const
{
    return _lose;
}

void GameState::setWin(bool win)
{
    this->_win = win;
}

void GameState::setLose(bool lose)
{
    this->_lose = lose;
}

std::size_t GameState::getLevel() const
{
    return _level;
}

void GameState::incrementLevel()
{
    this->_level++;
}

void GameState::noteSpawned(const std::string &client)
{
    if (!hasSpawned(client)) {
        this->_spawned.push_back(client);
    }
}

bool GameState::hasSpawned(const std::string &client) const
{
    return std::find(this->_spawned.begin(), this->_spawned.end(), client)
        != this->_spawned.end();
}

bool GameState::anySpawned() const
{
    return !this->_spawned.empty();
}
