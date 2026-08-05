/* ------------------------------------------------------------------------------------ *
 *                                                                                      *
 * EPITECH PROJECT - Tue, Dec, 2024                                                     *
 * Title           - B-CPP-500-PAR-5-2-rtype-axel.londas                                *
 * Description     -                                                                    *
 *     Displayable                                                                      *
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

#include "Displayable.hpp"
#include "AnimateShoot.hpp"

Displayable::Displayable() : texture(nullptr) {}

Displayable::Displayable(const Displayable& other) : sprites(other.sprites), texture(other.texture) {}

Displayable& Displayable::operator=(const Displayable& other) {
    if (this != &other) {
        sprites = other.sprites;
        texture = other.texture;
    }
    return *this;
}

void Displayable::setTexture(sf::Texture* texture) {
    this->texture = texture;
    for (auto& sprite : sprites) {
        sprite.setTexture(*texture);
    }
}

void Displayable::addSprite() {
    if (texture) {
        sf::Sprite sprite;
        sprite.setTexture(*texture);
        sprites.push_back(sprite);
    }
}

void Displayable::setPosition(size_t index, sf::Vector2f position) {
    if (index < sprites.size()) {
        sprites[index].setPosition(position);
    }
}

void Displayable::draw(sf::RenderWindow& window) {
    for (auto& sprite : sprites) {
        window.draw(sprite);
    }
    // Après les sprites : une barre se lit par-dessus ce qu'elle surmonte,
    // pas dessous.
    for (auto& bar : healthBars) {
        window.draw(bar);
    }
    window.draw(lifeBar);
}

sf::Sprite& Displayable::operator[](size_t index) {
    return sprites.at(index);
}


template <>
void Displayable::setLife<PlayerData>(const std::vector<PlayerData>& data)
{
    for (size_t i = 0; i < data.size() && i < sprites.size(); ++i) {
        this->lifeBar.setSize(sf::Vector2f(data[i].health * 10, 5));
        lifeBar.setFillColor(sf::Color::Green);
        lifeBar.setOutlineColor(sf::Color::White);
        lifeBar.setOutlineThickness(1);
        lifeBar.setPosition(50, 100);
    }
}

