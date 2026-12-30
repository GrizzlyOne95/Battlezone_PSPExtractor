// Vehicle damage: 0x98808 and 0x99be8.
#include "vehicle.hpp"

namespace bz {
namespace {

constexpr std::uint32_t kSetShield = 0x98ea0, kAudioPfx = 0x9861c, kFlash = 0x7d814, kSetWear = 0x7afd8,
                        kHitEffect = 0x99ad4, kHitEffectAt = 0x99b6c, kHudShowHit = 0x4c750;

// The third hit in a row with a combo weapon counts many times over, if no
// gap between hits was longer than two seconds.
Task<float> add_combo_hit(Ptr<Vehicle> vehicle, Ptr<Projectile> projectile, float damage) {
    constexpr Bullet kBullets[2] = {Bullet::Swarm, Bullet::Fusion};
    constexpr float kScale[2] = {13.0f, 15.0f};
    constexpr float kLongestGap = 2.0f;
    if (!projectile) co_return damage;
    for (int kind = 0; kind < 2; ++kind) {
        if (projectile->bullet != kBullets[kind]) continue;
        auto &time = vehicle->combo[kind].time;
        auto &count = vehicle->combo_count[kind];
        time[count] = game_type()->clock;
        if (projectile->shooter.address == game_type()->local_player) {
            const std::uint32_t player = co_await virtual_call(projectile->shooter, 0x48);
            (void)co_await call(kHudShowHit, {*ptr<std::uint32_t>(player + 0x108).get()}, time[count], kLongestGap);
        }
        if (++count != 3) co_return damage;
        for (int i = 0; i < 2; ++i) {
            if (time[i + 1] - time[i] <= kLongestGap) continue;
            time[0] = time[1];
            time[1] = time[2];
            time[2] = 0.0f;
            count = 2;
            co_return damage;
        }
        time[0] = time[1] = time[2] = 0.0f;
        count = 0;
        co_return damage * kScale[kind];
    }
    co_return damage;
}

Task<bool> take_damage(Ptr<Vehicle> vehicle, Ptr<Projectile> projectile, std::uint32_t effect_at, float damage) {
    if (vehicle->invulnerable) co_return false;
    damage = co_await add_combo_hit(vehicle, projectile, damage);
    if (vehicle->armor_on) damage *= vehicle->armor_scale;

    if (vehicle->shield_on) {
        if (damage <= vehicle->shield_health) {
            vehicle->shield_health -= damage;
            damage = 0.0f;
        } else {
            damage -= vehicle->shield_health;
            vehicle->shield_on = 0;
            (void)co_await call(kSetShield, {vehicle.address, 0u, 0u});
            (void)co_await call(kAudioPfx,
                                {vehicle.address, 7u, vehicle.address + offsetof(Vehicle, unknown_164), 0u}, 0.0f);
        }
    }

    // Any hit shatters a frozen vehicle.
    if (vehicle->frozen && !(damage <= 0.0f)) {
        vehicle->health = 0.0f;
        StackRoom white(4u);
        *ptr<std::uint32_t>(white.address()).get() = 0xFFFFFFFFu;
        (void)co_await call(kFlash, {vehicle->model, white.address()});
    }

    if (!(damage <= 0.0f)) vehicle->since_damage = 0.0f;
    vehicle->health -= damage;
    if (!vehicle->unknown_124)
        (void)co_await call(kSetWear, {vehicle->model, 0u}, 1.0f - vehicle->health / vehicle->max_health);

    if (projectile && !vehicle->frozen && !vehicle->unknown_124) {
        switch (static_cast<std::uint32_t>(projectile->bullet)) {
        case 4: (void)co_await call(kHitEffect, {vehicle.address, 0x61u}); break;
        case 5: (void)co_await call(kHitEffectAt, {vehicle.address, effect_at}); break;
        case 7: case 13: (void)co_await call(kHitEffect, {vehicle.address, 0x63u}); break;
        case 12: (void)co_await call(kHitEffect, {vehicle.address, 0x62u}); break;
        case 17: (void)co_await call(kHitEffect, {vehicle.address, 0x65u}); break;
        default: break;
        }
    }

    if (vehicle->health <= 0.0f) {
        vehicle->state = VehicleState::Dead;
        vehicle->health = 0.0f;
        (void)co_await virtual_call(vehicle, 0xb8); // the death handler
    }
    co_return true;
}

} // namespace

// (vehicle, projectile, float *damage)
Task<std::uint32_t> Vehicle_addComboHit(AllegrexContext &ctx) {
    float *damage = ptr<float>(ctx.gpr[6]).get();
    *damage = co_await add_combo_hit(ptr<Vehicle>(ctx.gpr[4]), ptr<Projectile>(ctx.gpr[5]), *damage);
    co_return 0u;
}

// (vehicle, unused, projectile, where the effect goes, damage)
Task<std::uint32_t> Vehicle_takeDamage(AllegrexContext &ctx) {
    co_return co_await take_damage(ptr<Vehicle>(ctx.gpr[4]), ptr<Projectile>(ctx.gpr[6]), ctx.gpr[7], ctx.fpr[12]);
}

} // namespace bz
