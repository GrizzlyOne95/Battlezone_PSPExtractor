#pragma once

#include "rw_math.hpp"
#include "vehicle.hpp"

namespace bz {

struct TankInput {
    std::uint8_t unknown_000[0x88];
    std::int16_t player;                 // 88, printed when a tank leaves the world
    std::uint8_t unknown_08a[0x7e];
    std::uint32_t hud;                   // 108
    std::uint32_t facing;                // 10c, set: turn to face `aim` and stand still
    std::uint8_t unknown_110[0x60];
    Frame aim;                           // 170
    std::uint8_t unknown_1b0[0xd4];
    float steer, throttle, strafe;       // 284, -1 to 1
    std::uint32_t unknown_290;
    std::uint32_t boost;                 // 294
};
static_assert(offsetof(TankInput, player) == 0x88 && offsetof(TankInput, facing) == 0x10c);
static_assert(offsetof(TankInput, aim) == 0x170 && offsetof(TankInput, steer) == 0x284 && offsetof(TankInput, boost) == 0x294);

struct HoverProbe {
    Vec3 end;                            // where its ray ended
    float hit;                           // how far along it met something, 0 to 1
};

struct HoverTank {
    std::uint32_t vtable;
    std::uint32_t state;                 // 04
    std::uint32_t size;                  // 08, small, medium or large
    Ptr<Object> model;                   // 0c
    std::uint8_t unknown_010[0xb0];
    Frame frame;                         // c0
    Vec3 velocity;                       // 100
    std::uint8_t unknown_10c[0x0c];
    Ptr<TankInput> input;                // 118
    std::uint8_t unknown_11c[0x0c];
    std::uint32_t times_nitro;           // 128
    float nitro_time;                    // 12c
    std::uint8_t unknown_130[0x478];
    std::uint32_t airborne;              // 5a8
    std::uint32_t too_steep;             // 5ac
    float forward_speed;                 // 5b0, after the last step
    float top_speed;                     // 5b4
    std::int16_t steer_side;             // 5b8, 0 right, 1 left
    std::int16_t unknown_5ba;
    float steer_held;                    // 5bc, seconds the stick was at its stop
    float still_time;                    // 5c0
    std::uint32_t body;                  // 5c4
    std::uint8_t unknown_5c8[0x25c];
    float nitro_scale;                   // 824
    float nitro_left;                    // 828, 0 to 1
    std::uint32_t nitro_on;              // 82c
    std::uint32_t unknown_830;
    float nitro_seconds;                 // 834
    float after_nitro;                   // 838, seconds of bleeding off speed
    std::uint32_t unknown_83c;
    std::uint32_t slowed;                // 840
    float slow_scale;                    // 844
    std::uint8_t unknown_848[0x08];
    HoverProbe probe[4];                 // 850
    std::int16_t next_probe;             // 890
    std::int16_t unknown_892;
    std::uint8_t unknown_894[0x6c];
    float push;                          // 900, smoothed forward acceleration
    std::uint8_t unknown_904[0x08];
    std::uint32_t ground_material;       // 90c
    std::uint8_t unknown_910[0x34];
    std::uint32_t nitro_forced;          // 944
};
static_assert(offsetof(HoverTank, frame) == 0xc0 && offsetof(HoverTank, input) == 0x118);
static_assert(offsetof(HoverTank, airborne) == 0x5a8 && offsetof(HoverTank, body) == 0x5c4);
static_assert(offsetof(HoverTank, nitro_scale) == 0x824 && offsetof(HoverTank, slow_scale) == 0x844);
static_assert(offsetof(HoverTank, probe) == 0x850 && offsetof(HoverTank, next_probe) == 0x890);
static_assert(offsetof(HoverTank, push) == 0x900 && offsetof(HoverTank, ground_material) == 0x90c);
static_assert(offsetof(HoverTank, nitro_forced) == 0x944);

// BZ_TANK_MOTION.CSV in memory: a row per setting, a column per size.
struct TankMotion {
    float turn_rate[3], top_speed[3], acceleration[3], side_speed[3], side_acceleration[3];
    float unknown_3c[7][3];
    float ride_height[3], hover_damping[3], hover_spring[3], upright[3];
};
static_assert(offsetof(TankMotion, ride_height) == 0x90);
inline const TankMotion &tank_motion() { return *ptr<TankMotion>(kBase + 0x24df58).get(); }

} // namespace bz
