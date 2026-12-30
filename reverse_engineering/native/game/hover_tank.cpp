// How a hover tank floats and drives: 0x94da0, 0x954a0 and 0x900b0.
#include "psprecomp/fixed_math.hpp"
#include "hover_tank.hpp"
#include "profile.hpp"

#include <algorithm>
#include <cfloat>
#include <cstdio>
#include <cstring>

namespace bz {
namespace {

constexpr std::uint32_t kTransformPoint = 0x1b5d6c; // RwV3dTransformPoint
constexpr std::uint32_t kGetVelocity = 0xe0f84, kGetSpin = 0xe1080, kSetVelocity = 0xdfa68, kSetSpin = 0xdfb44,
                        kAddImpulse = 0xe11bc;
constexpr std::uint32_t kCastRay = 0x1df614, kNearestHit = 0x8dddc;
constexpr std::uint32_t kUserDataCount = 0x151f08, kUserData = 0x151f2c, kUserDataName = 0x1522b8, kUserDataInt = 0x1522d0;
constexpr std::uint32_t kNitroSound = 0x90018, kHudShowNitro = 0x4c748, kPrintf = 0x20c870;
constexpr std::uint32_t kIsDead = 0x38, kIsBoosting = 0xc8, kTakeDamage = 0x110; // virtual functions

constexpr std::uint32_t kProbeCorners = 0x24e0ac; // four corners of a 4 m square
constexpr std::uint32_t kRideHeightKnown = 0x2aea54, kRideHeight = 0x2aea58;
constexpr float kStep = 1.0f / 15.0f;             // the longest one

const Vec3 &world_up() { return *ptr<Vec3>(kBase + 0x24b7a8).get(); }
float &global_float(std::uint32_t offset) { return *ptr<float>(kBase + offset).get(); }

// What the physics engine is given and gives back, on the game's stack.
template <class T> class Shared {
public:
    explicit Shared(const T &value = {}) : room_(sizeof(T)) { *ptr<T>(room_.address()).get() = value; }
    [[nodiscard]] std::uint32_t address() const { return room_.address(); }
    T &operator*() const { return *ptr<T>(room_.address()).get(); }
    T *operator->() const { return ptr<T>(room_.address()).get(); }

private:
    StackRoom room_;
};

struct RayHit {
    float distance;
    std::uint32_t geometry;
    std::uint32_t triangle;
};

// The number the level gives the triangle a ray met, from the geometry's
// user data.
Task<std::uint32_t> remember_ground_material(Ptr<HoverTank> tank, RayHit hit) {
    struct Triangle { std::uint8_t unknown[0x18]; std::int32_t index; };
    struct UserData { std::uint32_t name, format; std::int32_t count; };
    if (hit.triangle == 0u) co_return 0u;
    const auto count = static_cast<std::int32_t>(co_await call(kUserDataCount, {hit.geometry}));
    for (std::int32_t i = 0; i < count; ++i) {
        const std::uint32_t data = co_await call(kUserData, {hit.geometry, static_cast<std::uint32_t>(i)});
        const std::uint32_t name = co_await call(kUserDataName, {data});
        auto &memory = portablekit::kernel().runtime().memory();
        if (portablekit::read_cstring(memory, name, 256u) != portablekit::read_cstring(memory, kBase + 0x23d700, 256u))
            continue;
        const std::int32_t triangle = ptr<Triangle>(hit.triangle)->index;
        tank->ground_material = triangle < ptr<UserData>(data)->count
                                    ? co_await call(kUserDataInt, {data, static_cast<std::uint32_t>(triangle)})
                                    : 0u;
    }
    co_return 0u;
}

// Springs the tank up from the ground, damps its bounce and turns it upright.
// One corner is measured per step, and the other three keep their last value.
Task<std::uint32_t> hover(Ptr<HoverTank> tank, Matrix3 to_world, Matrix3 to_local, float dt) {
    const TankMotion &motion = tank_motion();
    const std::uint32_t size = tank->size;
    // Set by the first tank to get here, and used by all of them.
    if (*ptr<std::uint32_t>(kBase + kRideHeightKnown).get() == 0u) {
        *ptr<std::uint32_t>(kBase + kRideHeightKnown).get() = 1u;
        global_float(kRideHeight) = motion.ride_height[size];
    }
    const float &height = global_float(kRideHeight);
    const Vec3 down_axis = world_up();
    const std::uint32_t frame = tank.address + offsetof(HoverTank, frame);

    Vec3 velocity;
    {
        Shared<Vec4> out;
        (void)co_await call(kGetVelocity, {tank->body, out.address()});
        velocity = xyz(*out);
    }
    const float rising = transform(to_local, velocity).y;

    HoverProbe &probe = tank->probe[tank->next_probe];
    RayHit hit;
    {
        Shared<Vec4> from;
        struct Segment { Vec3 from, to; };
        (void)co_await call(kTransformPoint, {from.address(), kBase + kProbeCorners + tank->next_probe * 12u, frame});
        const Vec3 start = xyz(*from);
        const Vec3 end{start.x + -(height * down_axis.x), start.y + -(height * down_axis.y),
                       start.z + -(height * down_axis.z)};
        Shared<Segment> ray({start, end});
        Shared<RayHit> nearest({FLT_MAX, 0u, 0u});
        (void)co_await call(kCastRay, {*ptr<std::uint32_t>(game_type().address + 0x184).get(), ray.address(),
                                       kBase + kNearestHit, nearest.address()});
        hit = *nearest;
        (void)co_await remember_ground_material(tank, hit);
        probe.end = end;
        probe.hit = hit.distance;
    }

    const float spring = motion.hover_spring[size] * 0.5f;
    float squeeze = 0.0f, damping = 0.0f;
    if (hit.distance <= 1.0f) {
        const float depth = (1.0f - hit.distance) * (height + 1.0f);
        squeeze = depth * depth;
        damping = -(motion.hover_damping[size] * height * 60.0f * dt * rising);
    }
    const Vec3 damped = transform(to_world, {0.0f, damping, 0.0f});
    Vec3 push{0.0f + damped.x, squeeze * spring * dt * tank->frame.up.y + damped.y, 0.0f + damped.z};

    tank->next_probe = static_cast<std::int16_t>(tank->next_probe + 1);
    if (tank->next_probe >= 4) tank->next_probe = 0;

    Vec3 torque{};
    for (std::uint32_t i = 0; i < 4u; ++i) {
        // A corner not measured yet goes by the first one.
        if (i > 0u && tank->probe[i].hit == 0.0f) tank->probe[i].hit = tank->probe[0].hit;
        float depth = 1.0f - tank->probe[i].hit;
        if (depth < 0.0f) depth = 0.0f;
        depth *= height + 1.0f;
        const float lift = depth * depth * spring * dt;
        Shared<Vec4> corner;
        (void)co_await call(kTransformPoint, {corner.address(), kBase + kProbeCorners + i * 12u, frame});
        torque.z = torque.z + lift * (corner->x - tank->frame.pos.x);
        torque.x = torque.x + -(lift * (corner->z - tank->frame.pos.z));
    }

    const Vec3 up = xyz(tank->frame.up), sky = world_up();
    const float upright = sky.x * up.x + sky.y * up.y + sky.z * up.z;
    Vec3 axis{sky.y * up.z - sky.z * up.y, sky.z * up.x - sky.x * up.z, sky.x * up.y - sky.y * up.x};
    if (upright <= 0.0f) axis = normalized(axis);
    const float lean = 2.0f - upright;
    const float righting = dt * (motion.upright[size] * 100.0f * (lean * lean * lean * lean * lean));
    const Vec3 turn{righting * axis.x, righting * axis.y, righting * axis.z};
    const auto turn_upright = [&] { torque = {torque.x - turn.x, torque.y - turn.y, torque.z - turn.z}; };
    turn_upright();
    if (square_root(push.x * push.x + push.y * push.y + push.z * push.z) == 0.0f) {
        turn_upright();
        tank->airborne = 1u;
    } else {
        tank->airborne = 0u;
    }
    torque = {torque.x * 0.4f, torque.y * 0.4f, torque.z * 0.4f};
    if (!(push.y <= 0.0f) && tank->too_steep) push.y = 0.0f;

    Shared<Vec3> linear(push), angular(torque);
    (void)co_await call(kAddImpulse, {tank->body, linear.address(), angular.address()});
    co_return 0u;
}

Task<std::uint32_t> stop_nitro(Ptr<HoverTank> tank) {
    tank->nitro_on = 0u;
    tank->after_nitro = 3.0f;
    tank->unknown_83c = 0u;
    // Turns the flames off: the model's own table is at b4.
    const std::uint32_t model = tank->model.address;
    const auto slot = ptr<VirtualFunction>(*ptr<std::uint32_t>(model + 0xb4).get() + 0x28);
    (void)co_await call(slot->function - kBase, {model + static_cast<std::uint32_t>(slot->this_offset),
                                                 *ptr<std::uint32_t>(kBase + 0x24e060).get()});
    (void)co_await call(kNitroSound, {tank.address, 0u});
    co_return 0u;
}

float clamp_turn(float turn) { return !(turn <= 1.0f) ? 1.0f : turn < -1.0f ? -1.0f : turn; }

// The stick at its stop turns harder the longer it is held.
float turn_from_stick(HoverTank &tank, float steer, float throttle, float dt) {
    float held = 0.0f;
    if (!(steer <= 0.98f)) {
        if (tank.steer_side == 0) held = tank.steer_held + dt;
        tank.steer_side = 0;
    } else if (steer < -0.98f) {
        if (tank.steer_side == 1) held = tank.steer_held + dt;
        tank.steer_side = 1;
    }
    if (held < 0.0f) held = 0.0f;
    tank.steer_held = held;
    float ramp = held * 2.0f;
    ramp *= ramp;
    ramp = !(ramp <= 1.0f) ? 1.0f : ramp < 0.1f ? 0.1f : ramp;
    const float turn = clamp_turn(static_cast<float>(static_cast<double>(steer * 0.3f) +
                                                     static_cast<double>(steer) * 0.7 * static_cast<double>(ramp)));
    return throttle < 0.0f ? turn * (1.0f - throttle) : turn;
}

// Turns the tank to face the way `aim` does.
float turn_to_face(const HoverTank &tank, const Frame &aim) {
    const auto flat = [](const Vec4 &v) { return normalized({v.x, 0.0f, v.z}); };
    const Vec3 side = flat(aim.right), ahead = flat(aim.at), mine = flat(tank.frame.at);
    float turn = -dot(mine, side);
    if (dot(mine, ahead) < 0.0f) turn = !(turn <= 0.0f) ? 1.0f : -1.0f;
    return clamp_turn(turn * 3.0f);
}

// Less push up a slope the steeper it is, and none past `limit`. `slope` is
// how far the way it pushes points up.
float up_slope(float push, float wanted, float slope, float limit) {
    if (!(wanted <= 0.0f)) {
        if (!(slope < limit)) return 0.0f;
        if (!(slope <= 0.0f)) return push * ((limit - slope) / limit);
    } else if (wanted < 0.0f) {
        if (slope <= -limit) return 0.0f;
        if (slope < 0.0f) return push * ((slope + limit) / limit);
    }
    return push;
}

// BZPSP_MATCH_TRACE=<file>: every tank at every step, to compare two copies of
// a network match. Both must write the same lines.
void trace_step(Ptr<HoverTank> tank, float dt) {
    static std::FILE *file = [] {
        const char *path = portablekit::env("MATCH_TRACE");
        return path != nullptr ? std::fopen(path, "w") : nullptr;
    }();
    if (file == nullptr) return;
    const auto bits = [](float v) { return std::bit_cast<std::uint32_t>(v); };
    const Vec4 &at = tank->frame.pos, &way = tank->frame.at;
    const float health = ptr<Vehicle>(tank.address)->health;
    std::fprintf(file, "%d %08x %08x %08x %08x %08x %08x %08x %08x %08x %.1f %.1f %.1f %.0f\n", tank->input->player,
                 bits(game_type()->clock), bits(dt), bits(at.x), bits(at.y), bits(at.z), bits(way.x), bits(way.z),
                 bits(tank->input->throttle), bits(health), at.x, at.y, at.z, health);
    std::fflush(file);
}

Task<std::uint32_t> drive(Ptr<HoverTank> tank, float dt) {
    trace_step(tank, dt);
    const TankMotion &motion = tank_motion();
    const std::uint32_t size = tank->size;
    const Matrix3 to_world{xyz(tank->frame.right), xyz(tank->frame.up), xyz(tank->frame.at)};
    const Matrix3 to_local = transposed(to_world);
    if (!(dt <= kStep)) dt = kStep;

    // Too steep to climb: 25 degrees.
    const float limit = psprecomp::fixed::sin(std::bit_cast<float>(0x3edf66f3u) * std::bit_cast<float>(0x3f22f983u) *
                                 1.57079632679489661923f);
    const Vec3 sky = world_up();
    const auto against_sky = [&](const Vec4 &v) { return v.x * sky.x + v.y * sky.y + v.z * sky.z; };
    const float nose = against_sky(tank->frame.at), roll = against_sky(tank->frame.right);
    tank->too_steep = !(nose <= limit) || !(std::fabs(roll) <= limit) ? 1u : 0u;
    (void)co_await hover(tank, to_world, to_local, dt);

    float turn_rate = motion.turn_rate[size], top_speed = tank->top_speed;
    const float side_speed = motion.side_speed[size];
    float throttle = tank->input->throttle, strafe = tank->input->strafe;
    if (tank->slowed) {
        top_speed *= tank->slow_scale;
        turn_rate *= tank->slow_scale;
        strafe *= tank->slow_scale;
    }

    float turn = turn_from_stick(*tank.get(), tank->input->steer, throttle, dt);
    if (tank->input->facing) {
        strafe = throttle = 0.0f;
        turn = turn_to_face(*tank.get(), tank->input->aim);
    }

    // Spin: dies down by itself, yaws with the stick and pitches with the throttle.
    {
        const Vec3 yaw = transform(to_world, {0.0f, dt * turn * turn_rate, 0.0f});
        const float lift = co_await virtual_call(tank, kIsBoosting) ? 1.5f : throttle;
        const Vec3 pitch = transform(to_world, {dt * lift * -2.0f, 0.0f, 0.0f});
        Shared<Vec4> spin;
        (void)co_await call(kGetSpin, {tank->body, spin.address()});
        const float keep = 1.0f - dt * 10.0f;
        spin->x = spin->x * keep + yaw.x + pitch.x;
        spin->y = spin->y * keep + yaw.y + pitch.y;
        spin->z = spin->z * keep + yaw.z + pitch.z;
        if (co_await virtual_call(tank, kIsDead) == 0u) (void)co_await call(kSetSpin, {tank->body, spin.address()});
    }

    float ahead = motion.acceleration[size], aside = motion.side_acceleration[size];
    bool show_nitro = false;
    if (tank->input->facing) {
        if (tank->nitro_on) (void)co_await stop_nitro(tank);
    } else if ((tank->nitro_on && !(tank->nitro_left <= 0.0f) && tank->input->boost) || tank->nitro_forced) {
        if (!tank->nitro_forced) {
            show_nitro = true;
            tank->nitro_left -= dt / tank->nitro_seconds;
            if (tank->nitro_left < 0.0f) tank->nitro_left = 0.0f;
        }
        if (!(tank->nitro_left <= 0.0f)) {
            ahead *= tank->nitro_scale;
            top_speed *= tank->nitro_scale;
            throttle = 1.0f;
        } else {
            (void)co_await stop_nitro(tank);
        }
        if (tank->times_nitro) tank->nitro_time += dt;
    }
    if (!tank->nitro_on) {
        if (tank->nitro_left < 1.0f) {
            tank->nitro_left += dt * 0.125f;
            show_nitro = true;
        }
        if (!(tank->nitro_left <= 1.0f)) tank->nitro_left = 1.0f;
    }
    if (show_nitro && game_type()->local_player == tank.address)
        (void)co_await call(kHudShowNitro, {tank->input->hud}, tank->nitro_left);

    Shared<Vec4> velocity;
    (void)co_await call(kGetVelocity, {tank->body, velocity.address()});
    tank->velocity = xyz(*velocity);
    const Vec3 local = transform(to_local, tank->velocity);
    const float speed = square_root(local.x * local.x + local.y * local.y + local.z * local.z);

    // Gravity, and a pull towards the ground under it that grows with speed.
    {
        const float fall = dt * -9.8f, hold = std::fabs(speed) * 1.5f / top_speed;
        velocity->x = velocity->x + fall * tank->frame.up.x * hold + fall * sky.x;
        velocity->y = velocity->y + fall * tank->frame.up.y * hold + fall * sky.y;
        velocity->z = velocity->z + fall * tank->frame.up.z * hold + fall * sky.z;
    }

    if (!tank->input->facing) {
        ahead *= std::fabs(throttle) * 0.5f + 0.5f;
        aside *= std::fabs(strafe) * 0.5f + 0.5f;
    }

    // The speed it is heading for, forwards and sideways.
    float want_ahead = top_speed * throttle;
    if (throttle < 0.0f) want_ahead *= 0.75f;
    float want_aside = side_speed * strafe;
    {
        const float both = square_root(want_ahead * want_ahead + want_aside * want_aside);
        const float most = top_speed < side_speed ? side_speed : top_speed;
        if (!(both <= top_speed)) {
            want_aside *= most / both;
            want_ahead *= most / square_root(want_ahead * want_ahead + local.x * local.x);
        }
    }

    ahead = up_slope(ahead, throttle, nose, limit);
    aside = up_slope(aside, strafe, roll, limit);
    {
        float effort = (co_await virtual_call(tank, kIsBoosting) ? tank->nitro_scale : 1.0f) * ahead /
                       motion.acceleration[size];
        if (throttle <= 0.0f) effort = 0.0f;
        tank->push = tank->push * 0.85f + effort * 0.15f;
    }
    if (tank->airborne && !tank->nitro_forced && !tank->nitro_on) {
        aside *= 0.25f;
        ahead *= 0.25f;
    }

    float gain_ahead = dt * ahead, gain_aside = dt * aside;
    const float off_ahead = std::fabs(local.z - want_ahead) / top_speed;
    const float off_aside = std::fabs(local.x - want_aside) / side_speed;
    if (off_ahead < 0.2f) gain_ahead = off_ahead * 5.0f * gain_ahead;
    if (off_aside < 0.2f) gain_aside = off_aside * 5.0f * gain_aside;
    if (!(local.z <= want_ahead)) {
        gain_ahead = -gain_ahead;
        if (!(throttle < 0.0f)) gain_ahead *= 0.5f;
    }
    if (!tank->nitro_on && !(tank->after_nitro <= 0.0f)) {
        tank->after_nitro -= dt;
        if (!(tank->forward_speed <= tank->top_speed)) gain_ahead -= tank->nitro_scale;
    }
    if (!(local.x <= want_aside)) gain_aside = -gain_aside;

    Vec3 gain = transform(to_world, {gain_aside, 0.0f, gain_ahead});
    if (tank->too_steep && !(gain.y <= 0.0f)) gain.y = 0.0f;
    velocity->x += gain.x;
    velocity->y += gain.y;
    velocity->z += gain.z;
    (void)co_await call(kSetVelocity, {tank->body, velocity.address()});
    tank->forward_speed = transform(to_local, xyz(*velocity)).z;

    const auto still = [](float v) { return std::fabs(v) < 0.075f; };
    tank->still_time =
        still(tank->velocity.x) && still(tank->velocity.y) && still(tank->velocity.z) ? tank->still_time + dt : 0.0f;

    if (tank->frame.pos.y < -225.0f) {
        // Fell out of the world.
        const auto words = [](float v) { return std::bit_cast<std::uint64_t>(static_cast<double>(v)); };
        const std::uint64_t x = words(tank->frame.pos.x), y = words(tank->frame.pos.y), z = words(tank->frame.pos.z);
        const auto low = [](std::uint64_t v) { return static_cast<std::uint32_t>(v); };
        const auto high = [](std::uint64_t v) { return static_cast<std::uint32_t>(v >> 32u); };
        (void)co_await call(kPrintf, {kBase + 0x23d6b0, static_cast<std::uint32_t>(std::int32_t{tank->input->player}),
                                      low(x), high(x), low(y), high(y), low(z), high(z)});
        const auto slot = ptr<VirtualFunction>(tank->vtable + kTakeDamage);
        (void)co_await call(slot->function - kBase,
                            {tank.address + static_cast<std::uint32_t>(slot->this_offset), 0u, 0u, 0u, 1u}, 10000.0f);
    }
    co_return 0u;
}

} // namespace

// (tank, to world, to local, seconds); the matrices are three rows of three.
Task<std::uint32_t> HoverTank_hover(AllegrexContext &ctx) {
    co_return co_await hover(ptr<HoverTank>(ctx.gpr[4]), *ptr<Matrix3>(ctx.gpr[5]).get(), *ptr<Matrix3>(ctx.gpr[6]).get(),
                             ctx.fpr[12]);
}

// (tank, seconds)
Task<std::uint32_t> HoverTank_drive(AllegrexContext &ctx) {
    co_return co_await drive(ptr<HoverTank>(ctx.gpr[4]), ctx.fpr[12]);
}

// (tank)
Task<std::uint32_t> HoverTank_stopNitro(AllegrexContext &ctx) {
    co_return co_await stop_nitro(ptr<HoverTank>(ctx.gpr[4]));
}

} // namespace bz
