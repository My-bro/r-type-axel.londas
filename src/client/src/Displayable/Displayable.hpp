/* ------------------------------------------------------------------------------------ *
 *                                                                                      *
 * EPITECH PROJECT - Tue, Dec, 2024                                                     *
 * Title           - B-CPP-500-PAR-5-2-rtype-axel.londas                                *
 * Description     -                                                                    *
 *     Displayable                                                                      *
 *                                                                                      *
 * ------------------------------------------------------------------------------------ *
 *                                                                                      *
 *       _|_|_|_|  _|_|_|    _|_|_|  _|_|_|_|_|  _|_|_|_|    _|_|_|  _|    _|           *
 *       _|        _|    _|    _|        _|      _|        _|        _|    _|           *
 *       _|_|_|    _|_|_|      _|        _|      _|_|_|    _|        _|_|_|_|           *
 *       _|        _|          _|        _|      _|        _|        _|    _|           *
 *       _|_|_|_|  _|        _|_|_|      _|      _|_|_|_|    _|_|_|  _|    _|           *
 *                                                                                      *
 * ------------------------------------------------------------------------------------ */

#ifndef INCLUDED_DISPLAYABLE_HPP
    #define INCLUDED_DISPLAYABLE_HPP

#include <algorithm>
#include <cstddef>
#include <iostream>
#include <SFML/Graphics.hpp>
#include <vector>
#include "AnimateShoot.hpp"
#include "ProtocolClient.hpp"

class Displayable
{
    private:
        std::vector<sf::Sprite> sprites;
        sf::Texture* texture;
        sf::RectangleShape lifeBar;

        /** Deux rectangles par entité : le fond, puis la part restante. */
        std::vector<sf::RectangleShape> healthBars;

        /**
         * Point de comparaison des barres de vie. Zéro tant qu'il n'est pas
         * fixé, et dans ce cas aucune barre n'est dessinée : le paquet donne
         * des points de vie, jamais le maximum dont ils sont partis.
         */
        int maxHealth = 0;

        /** Hauteur et marge des barres, en unités du monde (1920x1080). */
        static constexpr float kBarHeight = 10.f;
        static constexpr float kBarMargin = 8.f;

        /**
         * Redessine une barre au-dessus de chaque entité qui en porte une.
         *
         * La largeur suit celle du sprite, si bien qu'une barre reste
         * accordée à ce qu'elle surmonte sans qu'on ait à la régler par
         * famille.
         */
        template <typename T>
        void updateHealthBars(const std::vector<T>& data, std::size_t count)
        {
            if (maxHealth <= 0) {
                healthBars.clear();
                return;
            }
            if (healthBars.size() != count * 2) {
                healthBars.resize(count * 2);
            }

            for (std::size_t i = 0; i < count; ++i) {
                const sf::FloatRect box = sprites[i].getGlobalBounds();
                const float width = box.width > 1.f ? box.width : 60.f;
                const float top = box.top - kBarHeight - kBarMargin;

                const float share = std::clamp(
                    static_cast<float>(data[i].health) / static_cast<float>(maxHealth), 0.f, 1.f);

                sf::RectangleShape& back = healthBars[i * 2];
                back.setSize({width, kBarHeight});
                back.setPosition(box.left, top);
                back.setFillColor(sf::Color(0, 0, 0, 160));
                back.setOutlineColor(sf::Color(255, 255, 255, 90));
                back.setOutlineThickness(1.f);

                sf::RectangleShape& fill = healthBars[i * 2 + 1];
                fill.setSize({width * share, kBarHeight});
                fill.setPosition(box.left, top);
                // Vert, puis ambre, puis rouge : la couleur dit l'urgence
                // avant que la longueur ne se lise.
                fill.setFillColor(share > 0.5f  ? sf::Color(80, 200, 90)
                                  : share > 0.25f ? sf::Color(230, 170, 50)
                                                  : sf::Color(220, 60, 50));
                fill.setOutlineThickness(0.f);
            }
        }

    protected:
    public:
        Displayable();
        Displayable(const Displayable& other);
        Displayable& operator=(const Displayable& other);
        ~Displayable() = default;

        void setTexture(sf::Texture* texture);
        void setPosition(size_t index, sf::Vector2f position);
        void addSprite();
        void draw(sf::RenderWindow& window);

        /**
         * Place les sprites sur les positions reçues du serveur.
         *
         * Une seule définition sert toutes les familles d'entités : elles
         * n'exposent que `x` et `y`, et les treize spécialisations qui
         * vivaient dans le .cpp étaient identiques au nom du type près.
         */
        template <typename T>
        void MoveSprite(const std::vector<T>& data, int count)
        {
            // Sans texture, il n'y a rien à montrer — et surtout rien à
            // déréférencer.
            if (texture == nullptr) {
                return;
            }

            // Le compteur fait foi : c'est ce que le paquet annonce, et le
            // serveur écrête ses listes à 255 entités.
            const std::size_t wanted =
                std::min<std::size_t>(count < 0 ? 0 : static_cast<std::size_t>(count), data.size());

            // Les sprites sont réajustés, non reconstruits. La version
            // précédente vidait le vecteur puis le recréait à chaque paquet,
            // pour chacune des quatorze familles — soit, vingt fois par
            // seconde, autant de destructions et de constructions qu'il y
            // avait d'objets à l'écran. Une salve nourrie de balles se payait
            // donc en images perdues.
            if (sprites.size() != wanted) {
                sprites.resize(wanted);
            }

            for (std::size_t i = 0; i < wanted; ++i) {
                sprites[i].setTexture(*texture);
                sprites[i].setPosition(data[i].x, data[i].y);
            }

            // Seules les familles qui transportent des points de vie en ont
            // une : les balles et les ramassables n'y ont pas droit.
            if constexpr (requires(const T& item) { item.health; }) {
                updateHealthBars(data, wanted);
            }
        }

        /** Fixe le maximum auquel les barres se comparent. */
        void setMaxHealth(int max) { maxHealth = max; }

        /** Efface tout : la partie suivante ne doit rien hériter. */
        void clear()
        {
            sprites.clear();
            healthBars.clear();
        }

        template <typename T>
        void setLife(const std::vector<T>& data);
        std::vector<sf::Sprite> getSprites() { return sprites; }
        sf::Sprite& operator[](size_t index);
};


#endif