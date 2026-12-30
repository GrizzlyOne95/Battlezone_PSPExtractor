#pragma once

#include "guest_types.hpp"

namespace bz {

struct GameType {
    std::uint8_t unknown_00[0x2c];
    float clock;                      // 2c, seconds
    std::uint8_t unknown_30[0x4c];
    std::uint32_t local_player;       // 7c
};
static_assert(offsetof(GameType, local_player) == 0x7c);
inline Ptr<GameType> game_type() { return *ptr<Ptr<GameType>>(kBase + 0x24b770).get(); }

enum class Bullet : std::uint32_t { Fusion = 8, Swarm = 14 };

struct Projectile {
    std::uint32_t vtable;
    Bullet bullet;                    // 04
    std::uint32_t unknown_08;
    Ptr<Object> shooter;              // 0c
};
static_assert(offsetof(Projectile, shooter) == 0x0c);

struct ComboHits { float time[3]; };

enum class VehicleState : std::uint32_t { Dead = 2 };

struct Vehicle {
    std::uint32_t vtable;
    VehicleState state;               // 04
    std::uint32_t unknown_08;
    std::uint32_t model;              // 0c
    std::uint8_t unknown_10[0x10];
    float health, max_health;         // 20
    float since_damage;               // 28, repair starts some seconds after the last hit
    std::uint32_t invulnerable;       // 2c
    ComboHits combo[2];               // 30, swarm then fusion
    std::uint16_t combo_count[2];     // 48
    std::uint8_t unknown_4c[0x14];
    std::uint32_t shield_on;          // 60
    float shield_health;              // 64
    std::uint8_t unknown_68[0x0c];
    std::uint32_t armor_on;           // 74
    float armor_scale;                // 78
    std::uint8_t unknown_7c[0xa8];
    std::uint8_t unknown_124;         // 124, set: no wear on the model and no hit effect
    std::uint8_t unknown_125[0x2b];
    std::uint32_t frozen;             // 150
    std::uint8_t unknown_154[0x10];
    std::uint8_t unknown_164[4];      // 164, given to AudioPFX
};
static_assert(offsetof(Vehicle, combo) == 0x30 && offsetof(Vehicle, combo_count) == 0x48);
static_assert(offsetof(Vehicle, shield_on) == 0x60 && offsetof(Vehicle, armor_on) == 0x74);
static_assert(offsetof(Vehicle, unknown_124) == 0x124 && offsetof(Vehicle, frozen) == 0x150);
static_assert(offsetof(Vehicle, unknown_164) == 0x164);

} // namespace bz
