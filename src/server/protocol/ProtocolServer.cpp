/* ------------------------------------------------------------------------------------ *
 *                                                                                      *
 * EPITECH PROJECT - Sun, Nov, 2024                                                     *
 * Title           - R-type                                                             *
 * Description     -                                                                    *
 *     Protocol                                                                         *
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
/**
 * @file Protocol.cpp
 * @brief Implementation of the Protocol class for handling message encoding and decoding.
 */

#include "ProtocolServer.hpp"

#include <algorithm>

namespace {

/**
 * Écrit un compteur, puis exactement le nombre d'éléments annoncé.
 *
 * Le compteur tient sur un octet, la liste non. Au-delà de 255 entités
 * d'une même sorte — ce qu'une salve nourrie de balles atteint vite —,
 * l'annonce et le contenu ne décrivaient plus le même paquet : le client
 * lisait 44 balles là où le serveur en avait écrit 300, puis prenait les
 * octets de la 45ᵉ pour le champ suivant. Tout le reste du paquet partait
 * de travers, et les compteurs tirés de ces octets faisaient dimensionner
 * des vecteurs absurdes.
 *
 * Le compteur fait donc foi. Le surplus reste au sol : une balle
 * manquante à l'écran vaut mieux qu'une partie qui s'arrête.
 */
template <typename T, typename Serializer>
void writeList(std::vector<uint8_t>& buffer, uint8_t count,
               const std::vector<T>& items, Serializer serializeOne)
{
    const std::size_t written = std::min<std::size_t>(count, items.size());

    buffer.push_back(static_cast<uint8_t>(written));
    for (std::size_t i = 0; i < written; ++i) {
        serializeOne(items[i], buffer);
    }
}

}

std::vector<uint8_t> ProtocolServer::serializePacket(const server_protocol::packet& pkt) {
    std::vector<uint8_t> buffer;

    buffer.push_back(static_cast<uint8_t>(pkt.message_id >> 8));
    buffer.push_back(static_cast<uint8_t>(pkt.message_id & 0xFF));
    buffer.push_back(pkt.level);
    buffer.push_back(pkt.outcome);

    writeList(buffer, pkt.player_count, pkt.players, serializePlayerData);
    writeList(buffer, pkt.player_animation_count, pkt.players_animations, serializePlayerAnimation);
    writeList(buffer, pkt.player_bullet_count, pkt.player_bullets, serializePlayerBulletData);
    writeList(buffer, pkt.player_laser_count, pkt.player_lasers, serializePlayerLaserData);
    writeList(buffer, pkt.enemy_count, pkt.enemies, serializeMobData);
    writeList(buffer, pkt.enemy_animation_count, pkt.enemies_animations, serializeMobAnimation);
    writeList(buffer, pkt.enemy_bullet_count, pkt.enemy_bullets, serializeMobBulletData);
    writeList(buffer, pkt.turret_count, pkt.turrets, serializeTurretData);
    writeList(buffer, pkt.turret_animation_count, pkt.turrets_animations, serializeTurretAnimation);
    writeList(buffer, pkt.turret_bullet_count, pkt.turret_bullets, serializeTurretBulletData);
    writeList(buffer, pkt.boulder_count, pkt.boulders, serializeBoulderData);
    writeList(buffer, pkt.health_collectable_count, pkt.health_collectables, serializeHealthCollectableData);
    writeList(buffer, pkt.laser_collectable_count, pkt.laser_collectables, serializeLaserCollectableData);
    writeList(buffer, pkt.boss_count, pkt.bosses, serializeBossData);
    writeList(buffer, pkt.boss_animation_count, pkt.bosses_animations, serializeBossAnimation);
    writeList(buffer, pkt.boss_bullet_count, pkt.boss_bullets, serializeBossBulletData);
    writeList(buffer, pkt.boss_bullet_animation_count, pkt.boss_bullets_animations, serializeBossBulletAnimation);

    return buffer;
}

server_protocol::Input ProtocolServer::deserializePacket(const std::vector<uint8_t>& buffer) {
    // Un datagramme vide n'est l'entrée de personne.
    if (buffer.empty()) {
        return server_protocol::Input::NONE;
    }
    return static_cast<server_protocol::Input>(buffer[0]);
}

void ProtocolServer::serializePlayerData(const server_protocol::PlayerData& player, std::vector<uint8_t>& buffer) {
    buffer.push_back(static_cast<uint8_t>(player.id >> 8));
    buffer.push_back(static_cast<uint8_t>(player.id & 0xFF));
    
    buffer.push_back(static_cast<uint8_t>(player.x >> 24));
    buffer.push_back(static_cast<uint8_t>(player.x >> 16));
    buffer.push_back(static_cast<uint8_t>(player.x >> 8));
    buffer.push_back(static_cast<uint8_t>(player.x & 0xFF));
    
    buffer.push_back(static_cast<uint8_t>(player.y >> 24));
    buffer.push_back(static_cast<uint8_t>(player.y >> 16));
    buffer.push_back(static_cast<uint8_t>(player.y >> 8));
    buffer.push_back(static_cast<uint8_t>(player.y & 0xFF));
    
    buffer.push_back(static_cast<uint8_t>(player.health >> 8));
    buffer.push_back(static_cast<uint8_t>(player.health & 0xFF));
    
    buffer.push_back(player.basic_canon ? 1 : 0);
    buffer.push_back(player.laser_canon ? 1 : 0);
}

void ProtocolServer::serializePlayerAnimation(const server_protocol::PlayerAnimation& anim, std::vector<uint8_t>& buffer) {
    buffer.push_back(static_cast<uint8_t>(anim.x >> 24));
    buffer.push_back(static_cast<uint8_t>(anim.x >> 16));
    buffer.push_back(static_cast<uint8_t>(anim.x >> 8));
    buffer.push_back(static_cast<uint8_t>(anim.x & 0xFF));
    
    buffer.push_back(static_cast<uint8_t>(anim.y >> 24));
    buffer.push_back(static_cast<uint8_t>(anim.y >> 16));
    buffer.push_back(static_cast<uint8_t>(anim.y >> 8));
    buffer.push_back(static_cast<uint8_t>(anim.y & 0xFF));
    
    buffer.push_back(anim.basic_shooting ? 1 : 0);
    buffer.push_back(anim.laser_shooting ? 1 : 0);
    buffer.push_back(anim.take_damage ? 1 : 0);
    buffer.push_back(anim.died ? 1 : 0);
    buffer.push_back(anim.animation_frame);
    buffer.push_back(static_cast<uint8_t>(anim.animation_speed));
}

void ProtocolServer::serializePlayerBulletData(const server_protocol::PlayerBulletData& bullet, std::vector<uint8_t>& buffer) {
    buffer.push_back(static_cast<uint8_t>(bullet.x >> 24));
    buffer.push_back(static_cast<uint8_t>(bullet.x >> 16));
    buffer.push_back(static_cast<uint8_t>(bullet.x >> 8));
    buffer.push_back(static_cast<uint8_t>(bullet.x & 0xFF));
    
    buffer.push_back(static_cast<uint8_t>(bullet.y >> 24));
    buffer.push_back(static_cast<uint8_t>(bullet.y >> 16));
    buffer.push_back(static_cast<uint8_t>(bullet.y >> 8));
    buffer.push_back(static_cast<uint8_t>(bullet.y & 0xFF));
}

void ProtocolServer::serializePlayerLaserData(const server_protocol::PlayerLaserData& laser, std::vector<uint8_t>& buffer) {
    buffer.push_back(static_cast<uint8_t>(laser.x >> 24));
    buffer.push_back(static_cast<uint8_t>(laser.x >> 16));
    buffer.push_back(static_cast<uint8_t>(laser.x >> 8));
    buffer.push_back(static_cast<uint8_t>(laser.x & 0xFF));
    
    buffer.push_back(static_cast<uint8_t>(laser.y >> 24));
    buffer.push_back(static_cast<uint8_t>(laser.y >> 16));
    buffer.push_back(static_cast<uint8_t>(laser.y >> 8));
    buffer.push_back(static_cast<uint8_t>(laser.y & 0xFF));

    uint32_t dir_bits;
    std::memcpy(&dir_bits, &laser.direction, sizeof(float));
    buffer.push_back(static_cast<uint8_t>(dir_bits >> 24));
    buffer.push_back(static_cast<uint8_t>(dir_bits >> 16));
    buffer.push_back(static_cast<uint8_t>(dir_bits >> 8));
    buffer.push_back(static_cast<uint8_t>(dir_bits & 0xFF));

    buffer.push_back(static_cast<uint8_t>(laser.damage >> 8));
    buffer.push_back(static_cast<uint8_t>(laser.damage & 0xFF));
}

void ProtocolServer::serializeMobData(const server_protocol::MobData& mob, std::vector<uint8_t>& buffer) {
    buffer.push_back(static_cast<uint8_t>(mob.x >> 24));
    buffer.push_back(static_cast<uint8_t>(mob.x >> 16));
    buffer.push_back(static_cast<uint8_t>(mob.x >> 8));
    buffer.push_back(static_cast<uint8_t>(mob.x & 0xFF));
    
    buffer.push_back(static_cast<uint8_t>(mob.y >> 24));
    buffer.push_back(static_cast<uint8_t>(mob.y >> 16));
    buffer.push_back(static_cast<uint8_t>(mob.y >> 8));
    buffer.push_back(static_cast<uint8_t>(mob.y & 0xFF));
    
    buffer.push_back(static_cast<uint8_t>(mob.health >> 8));
    buffer.push_back(static_cast<uint8_t>(mob.health & 0xFF));
}

void ProtocolServer::serializeMobAnimation(const server_protocol::MobAnimation& anim, std::vector<uint8_t>& buffer) {
    buffer.push_back(static_cast<uint8_t>(anim.x >> 24));
    buffer.push_back(static_cast<uint8_t>(anim.x >> 16));
    buffer.push_back(static_cast<uint8_t>(anim.x >> 8));
    buffer.push_back(static_cast<uint8_t>(anim.x & 0xFF));
    
    buffer.push_back(static_cast<uint8_t>(anim.y >> 24));
    buffer.push_back(static_cast<uint8_t>(anim.y >> 16));
    buffer.push_back(static_cast<uint8_t>(anim.y >> 8));
    buffer.push_back(static_cast<uint8_t>(anim.y & 0xFF));
    
    buffer.push_back(anim.shooting ? 1 : 0);
    buffer.push_back(anim.take_damage ? 1 : 0);
    buffer.push_back(anim.died ? 1 : 0);
    buffer.push_back(anim.animation_frame);
    buffer.push_back(static_cast<uint8_t>(anim.animation_speed));
}

void ProtocolServer::serializeMobBulletData(const server_protocol::MobBulletData& bullet, std::vector<uint8_t>& buffer) {
    buffer.push_back(static_cast<uint8_t>(bullet.x >> 24));
    buffer.push_back(static_cast<uint8_t>(bullet.x >> 16));
    buffer.push_back(static_cast<uint8_t>(bullet.x >> 8));
    buffer.push_back(static_cast<uint8_t>(bullet.x & 0xFF));
    
    buffer.push_back(static_cast<uint8_t>(bullet.y >> 24));
    buffer.push_back(static_cast<uint8_t>(bullet.y >> 16));
    buffer.push_back(static_cast<uint8_t>(bullet.y >> 8));
    buffer.push_back(static_cast<uint8_t>(bullet.y & 0xFF));
}

void ProtocolServer::serializeTurretData(const server_protocol::TurretData& turret, std::vector<uint8_t>& buffer) {
    buffer.push_back(static_cast<uint8_t>(turret.x >> 24));
    buffer.push_back(static_cast<uint8_t>(turret.x >> 16));
    buffer.push_back(static_cast<uint8_t>(turret.x >> 8));
    buffer.push_back(static_cast<uint8_t>(turret.x & 0xFF));
    
    buffer.push_back(static_cast<uint8_t>(turret.y >> 24));
    buffer.push_back(static_cast<uint8_t>(turret.y >> 16));
    buffer.push_back(static_cast<uint8_t>(turret.y >> 8));
    buffer.push_back(static_cast<uint8_t>(turret.y & 0xFF));
}

void ProtocolServer::serializeTurretAnimation(const server_protocol::TurretAnimation& anim, std::vector<uint8_t>& buffer) {
    buffer.push_back(static_cast<uint8_t>(anim.x >> 24));
    buffer.push_back(static_cast<uint8_t>(anim.x >> 16));
    buffer.push_back(static_cast<uint8_t>(anim.x >> 8));
    buffer.push_back(static_cast<uint8_t>(anim.x & 0xFF));
    
    buffer.push_back(static_cast<uint8_t>(anim.y >> 24));
    buffer.push_back(static_cast<uint8_t>(anim.y >> 16));
    buffer.push_back(static_cast<uint8_t>(anim.y >> 8));
    buffer.push_back(static_cast<uint8_t>(anim.y & 0xFF));
    
    buffer.push_back(anim.shooting ? 1 : 0);
    buffer.push_back(anim.animation_frame);
    buffer.push_back(static_cast<uint8_t>(anim.animation_speed));
}

void ProtocolServer::serializeTurretBulletData(const server_protocol::TurretBulletData& bullet, std::vector<uint8_t>& buffer) {
    buffer.push_back(static_cast<uint8_t>(bullet.x >> 24));
    buffer.push_back(static_cast<uint8_t>(bullet.x >> 16));
    buffer.push_back(static_cast<uint8_t>(bullet.x >> 8));
    buffer.push_back(static_cast<uint8_t>(bullet.x & 0xFF));
    
    buffer.push_back(static_cast<uint8_t>(bullet.y >> 24));
    buffer.push_back(static_cast<uint8_t>(bullet.y >> 16));
    buffer.push_back(static_cast<uint8_t>(bullet.y >> 8));
    buffer.push_back(static_cast<uint8_t>(bullet.y & 0xFF));
}

void ProtocolServer::serializeBoulderData(const server_protocol::BoulderData& boulder, std::vector<uint8_t>& buffer) {
    buffer.push_back(static_cast<uint8_t>(boulder.x >> 24));
    buffer.push_back(static_cast<uint8_t>(boulder.x >> 16));
    buffer.push_back(static_cast<uint8_t>(boulder.x >> 8));
    buffer.push_back(static_cast<uint8_t>(boulder.x & 0xFF));
    
    buffer.push_back(static_cast<uint8_t>(boulder.y >> 24));
    buffer.push_back(static_cast<uint8_t>(boulder.y >> 16));
    buffer.push_back(static_cast<uint8_t>(boulder.y >> 8));
    buffer.push_back(static_cast<uint8_t>(boulder.y & 0xFF));
}

void ProtocolServer::serializeHealthCollectableData(const server_protocol::HealthCollectableData& collectable, std::vector<uint8_t>& buffer) {
    buffer.push_back(static_cast<uint8_t>(collectable.x >> 24));
    buffer.push_back(static_cast<uint8_t>(collectable.x >> 16));
    buffer.push_back(static_cast<uint8_t>(collectable.x >> 8));
    buffer.push_back(static_cast<uint8_t>(collectable.x & 0xFF));
    
    buffer.push_back(static_cast<uint8_t>(collectable.y >> 24));
    buffer.push_back(static_cast<uint8_t>(collectable.y >> 16));
    buffer.push_back(static_cast<uint8_t>(collectable.y >> 8));
    buffer.push_back(static_cast<uint8_t>(collectable.y & 0xFF));
}

void ProtocolServer::serializeLaserCollectableData(const server_protocol::LaserCollectableData& collectable, std::vector<uint8_t>& buffer) {
    buffer.push_back(static_cast<uint8_t>(collectable.x >> 24));
    buffer.push_back(static_cast<uint8_t>(collectable.x >> 16));
    buffer.push_back(static_cast<uint8_t>(collectable.x >> 8));
    buffer.push_back(static_cast<uint8_t>(collectable.x & 0xFF));
    
    buffer.push_back(static_cast<uint8_t>(collectable.y >> 24));
    buffer.push_back(static_cast<uint8_t>(collectable.y >> 16));
    buffer.push_back(static_cast<uint8_t>(collectable.y >> 8));
    buffer.push_back(static_cast<uint8_t>(collectable.y & 0xFF));
}

void ProtocolServer::serializeBossData(const server_protocol::BossData& boss, std::vector<uint8_t>& buffer) {
    buffer.push_back(static_cast<uint8_t>(boss.x >> 24));
    buffer.push_back(static_cast<uint8_t>(boss.x >> 16));
    buffer.push_back(static_cast<uint8_t>(boss.x >> 8));
    buffer.push_back(static_cast<uint8_t>(boss.x & 0xFF));
    
    buffer.push_back(static_cast<uint8_t>(boss.y >> 24));
    buffer.push_back(static_cast<uint8_t>(boss.y >> 16));
    buffer.push_back(static_cast<uint8_t>(boss.y >> 8));
    buffer.push_back(static_cast<uint8_t>(boss.y & 0xFF));
    
    buffer.push_back(static_cast<uint8_t>(boss.health >> 8));
    buffer.push_back(static_cast<uint8_t>(boss.health & 0xFF));
}

void ProtocolServer::serializeBossAnimation(const server_protocol::BossAnimation& anim, std::vector<uint8_t>& buffer) {
    buffer.push_back(static_cast<uint8_t>(anim.x >> 24));
    buffer.push_back(static_cast<uint8_t>(anim.x >> 16));
    buffer.push_back(static_cast<uint8_t>(anim.x >> 8));
    buffer.push_back(static_cast<uint8_t>(anim.x & 0xFF));
    
    buffer.push_back(static_cast<uint8_t>(anim.y >> 24));
    buffer.push_back(static_cast<uint8_t>(anim.y >> 16));
    buffer.push_back(static_cast<uint8_t>(anim.y >> 8));
    buffer.push_back(static_cast<uint8_t>(anim.y & 0xFF));
    
    buffer.push_back(anim.shooting ? 1 : 0);
    buffer.push_back(anim.take_damage ? 1 : 0);
    buffer.push_back(anim.died ? 1 : 0);
    buffer.push_back(anim.animation_frame);
    buffer.push_back(static_cast<uint8_t>(anim.animation_speed));
}

void ProtocolServer::serializeBossBulletData(const server_protocol::BossBulletData& bullet, std::vector<uint8_t>& buffer) {
    buffer.push_back(static_cast<uint8_t>(bullet.x >> 24));
    buffer.push_back(static_cast<uint8_t>(bullet.x >> 16));
    buffer.push_back(static_cast<uint8_t>(bullet.x >> 8));
    buffer.push_back(static_cast<uint8_t>(bullet.x & 0xFF));
    
    buffer.push_back(static_cast<uint8_t>(bullet.y >> 24));
    buffer.push_back(static_cast<uint8_t>(bullet.y >> 16));
    buffer.push_back(static_cast<uint8_t>(bullet.y >> 8));
    buffer.push_back(static_cast<uint8_t>(bullet.y & 0xFF));
}

void ProtocolServer::serializeBossBulletAnimation(const server_protocol::BossBulletAnimation& anim, std::vector<uint8_t>& buffer) {
    buffer.push_back(static_cast<uint8_t>(anim.x >> 24));
    buffer.push_back(static_cast<uint8_t>(anim.x >> 16));
    buffer.push_back(static_cast<uint8_t>(anim.x >> 8));
    buffer.push_back(static_cast<uint8_t>(anim.x & 0xFF));
    
    buffer.push_back(static_cast<uint8_t>(anim.y >> 24));
    buffer.push_back(static_cast<uint8_t>(anim.y >> 16));
    buffer.push_back(static_cast<uint8_t>(anim.y >> 8));
    buffer.push_back(static_cast<uint8_t>(anim.y & 0xFF));
    
    buffer.push_back(anim.take_damage ? 1 : 0);
    buffer.push_back(anim.died ? 1 : 0);
    buffer.push_back(anim.animation_frame);
    buffer.push_back(static_cast<uint8_t>(anim.animation_speed));
}