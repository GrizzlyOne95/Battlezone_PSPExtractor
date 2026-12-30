// BZPSP_REPLTEST=<golden folder>: runs each decompiled function and the game's
// own code from the same memory, on the inputs of the golden traces and on
// random ones, and compares results, memory and the calls each one makes.
#include "bz_hooks.hpp"
#include "contact_types.hpp"
#include "hover_tank.hpp"
#include "profile.hpp"
#include "vehicle.hpp"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <random>
#include <sstream>
#include <string>
#include <vector>

namespace bz {
namespace {

constexpr std::uint32_t kTakeDamage = 0x99be8, kAddComboHit = 0x98808, kContact = 0x13661c, kHover = 0x94da0,
                        kDrive = 0x954a0, kStopNitro = 0x900b0, kReadMotionFile = 0x965ac;
constexpr std::uint32_t kArea = 0x2000;

using Words = std::vector<std::uint32_t>;
Words calls;              // every stubbed call with its arguments
std::uint32_t answer = 0; // what the stubs return

std::uint32_t bits(float value) { return std::bit_cast<std::uint32_t>(value); }

// What stands in for the physics engine and the level under a tank: the same
// as the recorded traces had.
struct {
    double slope_x = 0, slope_y = 1; // the ground's normal
    std::uint32_t geometry = 0, triangle = 0, materials = 0, name = 0;
} world;
struct Body { Vec3 velocity; float pad; Vec3 spin; };

std::uint32_t tank_world(std::uint32_t function, AllegrexContext &ctx) {
    const auto *r = &ctx.gpr[0];
    const auto note = [](std::uint32_t address, int words) {
        for (int i = 0; i < words; ++i) calls.push_back(*ptr<std::uint32_t>(address + 4u * i).get());
    };
    switch (function) {
    case 0xe0f84: calls.push_back(r[4]); *ptr<Vec3>(r[5]).get() = ptr<Body>(r[4])->velocity; return r[5];
    case 0xe1080: calls.push_back(r[4]); *ptr<Vec3>(r[5]).get() = ptr<Body>(r[4])->spin; return r[5];
    case 0xdfa68: calls.push_back(r[4]); note(r[5], 3); ptr<Body>(r[4])->velocity = *ptr<Vec3>(r[5]).get(); return 0u;
    case 0xdfb44: calls.push_back(r[4]); note(r[5], 3); ptr<Body>(r[4])->spin = *ptr<Vec3>(r[5]).get(); return 0u;
    case 0xe11bc: {
        calls.push_back(r[4]);
        note(r[5], 3);
        note(r[6], 3);
        Body &body = *ptr<Body>(r[4]).get();
        const Vec3 push = *ptr<Vec3>(r[5]).get(), turn = *ptr<Vec3>(r[6]).get();
        const auto push_to = [](float &to, float by) { to = to + by * (1.0f / 100.0f); };
        const auto spin_to = [](float &to, float by) { to = (to * 300.0f + by) * (1.0f / 300.0f); };
        push_to(body.velocity.x, push.x); push_to(body.velocity.y, push.y); push_to(body.velocity.z, push.z);
        spin_to(body.spin.x, turn.x); spin_to(body.spin.y, turn.y); spin_to(body.spin.z, turn.z);
        return 0u;
    }
    case 0x1df614: {
        calls.push_back(r[4]);
        note(r[5], 6);
        calls.push_back(r[6]);
        note(r[7], 3);
        const float *from = *ptr<float[6]>(r[5]).get(), *to = from + 3;
        const double a = world.slope_x * from[0] + world.slope_y * from[1], b = world.slope_x * to[0] + world.slope_y * to[1];
        const double t = a < 0 || b > 0 || a == b ? -1.0 : a / (a - b);
        if (t >= 0 && t < *ptr<float>(r[7]).get()) {
            *ptr<float>(r[7]).get() = static_cast<float>(t);
            *ptr<std::uint32_t>(r[7] + 4u).get() = world.geometry;
            *ptr<std::uint32_t>(r[7] + 8u).get() = world.triangle;
        }
        return 0u;
    }
    case 0x151f08: calls.push_back(r[4]); return 2u;
    case 0x151f2c: calls.insert(calls.end(), {r[4], r[5]}); return world.materials + 16u * r[5];
    case 0x1522b8: calls.push_back(r[4]); return *ptr<std::uint32_t>(r[4]).get();
    case 0x1522d0: calls.insert(calls.end(), {r[4], r[5]}); return 77u + r[5];
    case 0x90018: calls.insert(calls.end(), {r[4], r[5]}); return 0u;
    case 0x4c748: calls.insert(calls.end(), {r[4], bits(ctx.fpr[12])}); return 0u;
    case 0x943b8: calls.insert(calls.end(), {r[4], r[5], r[6], r[7], r[8], bits(ctx.fpr[12])}); return 0u;
    case 0x20c870: calls.insert(calls.end(), {r[4], r[5], r[6], r[7], r[8], r[9], r[10], r[11]}); return 0u;
    default: return answer;
    }
}

std::uint32_t record(std::uint32_t function, AllegrexContext &ctx) {
    const auto *r = &ctx.gpr[0];
    const auto f = [&](int i) { return bits(ctx.fpr[i]); };
    calls.push_back(function);
    const auto add = [](std::initializer_list<std::uint32_t> values) { calls.insert(calls.end(), values); };
    switch (function) {
    case 0x98ea0: add({r[4], r[5], r[6]}); break;
    case 0x9861c: add({r[4], r[5], r[6], r[7], f(12)}); break;
    case 0x7d814: add({r[4], *ptr<std::uint32_t>(r[5]).get()}); break;
    case 0x7afd8: add({r[4], r[5], f(12)}); break;
    case 0x99e5c: add({r[4]}); break;
    case 0x99ad4: case 0x99b6c: add({r[4], r[5]}); break;
    case 0x4c750: add({r[4], f(12), f(13)}); break;
    default: return tank_world(function, ctx);
    }
    return answer;
}

struct Outcome {
    std::uint32_t v0;
    Words memory, calls;
    bool operator==(const Outcome &) const = default;
};
void explain(const char *what, const Outcome &game, const Outcome &ours) {
    static int shown = 0;
    if (game == ours || shown++ >= 6) return;
    std::printf("[repltest] %s: result %x / %x", what, game.v0, ours.v0);
    for (std::size_t i = 0; i < game.memory.size(); ++i)
        if (game.memory[i] != ours.memory[i])
            std::printf(", +%zx %08x / %08x", i * 4u, game.memory[i], ours.memory[i]);
    std::printf("\n[repltest]   game's calls:");
    for (const auto w : game.calls) std::printf(" %x", w);
    std::printf("\n[repltest]   our calls:   ");
    for (const auto w : ours.calls) std::printf(" %x", w);
    std::printf("\n");
}
Outcome outcome(std::uint32_t v0, std::uint32_t area) {
    const auto *words = ptr<std::uint32_t>(area).get();
    (void)ptr<std::uint8_t[kArea]>(area).get();
    return {v0, Words(words, words + kArea / 4u), std::move(calls)};
}

std::vector<float> floats(const std::string &text) {
    std::vector<float> out;
    std::istringstream in(text);
    for (std::string word; in >> word;) out.push_back(std::strtof(word.c_str(), nullptr));
    return out;
}
std::vector<std::string> columns(const std::string &line) {
    std::vector<std::string> out;
    std::size_t start = 0;
    for (std::size_t bar; (bar = line.find(" | ", start)) != std::string::npos; start = bar + 3u)
        out.push_back(line.substr(start, bar - start));
    out.push_back(line.substr(start));
    return out;
}
std::vector<std::vector<std::string>> traces(const std::string &path) {
    std::vector<std::vector<std::string>> out;
    std::ifstream file(path);
    for (std::string line; std::getline(file, line);)
        if (!line.empty() && line[0] != '#') out.push_back(columns(line));
    return out;
}

struct Tally {
    unsigned cases = 0, original_exact = 0, original_near = 0, ours_exact = 0, ours_near = 0, same = 0;
    void against(const std::vector<float> &got, const std::vector<float> &want, unsigned &exact, unsigned &near) {
        bool all_exact = got.size() == want.size(), all_near = all_exact;
        for (std::size_t i = 0; i < got.size() && i < want.size(); ++i) {
            all_exact &= got[i] == want[i];
            all_near &= got[i] == want[i] || std::fabs(got[i] - want[i]) <= 2e-4f * (1.0f + std::fabs(want[i]));
        }
        exact += all_exact;
        near += all_near;
    }
    void print(const char *name, unsigned random, unsigned random_same) const {
        std::printf("[repltest] %s %s: %u trace steps: game's code matches %u (%u to the bit), decompiled %u (%u to the bit); "
                    "the two agree to the bit on %u of %u trace steps and %u of %u random ones\n",
                    cases != 0u && original_near == cases && ours_near == cases && same == cases && random == random_same
                        ? "PASS" : "FAIL",
                    name, cases, original_near, original_exact, ours_near, ours_exact, same, cases, random_same, random);
    }
};

// The objects a hit needs, in one block of guest memory.
struct Damage {
    std::uint32_t area;
    Ptr<Vehicle> vehicle{area + 0x000};
    Ptr<Projectile> projectile{area + 0x200};
    Ptr<GameType> game{area + 0x240};
    std::uint32_t vehicle_table = area + 0x300, player = area + 0x400, player_table = area + 0x420,
                  answer_object = area + 0x500, effect = area + 0x700, damage = area + 0x710;

    void clear() const {
        std::memset(ptr<std::uint8_t[kArea]>(area).get(), 0, kArea);
        vehicle->vtable = vehicle_table;
        vehicle->model = area + 0x720;
        ptr<VirtualFunction>(vehicle_table + 0xb8)->function = kBase + 0x99e5c; // stubbed, so a death is recorded
        ptr<Object>(player)->vtable = player_table;
        ptr<VirtualFunction>(player_table + 0x48)->function = kBase + 0x99e5c;
        *ptr<std::uint32_t>(answer_object + 0x108).get() = 0x1234;
        answer = answer_object;
        *ptr<std::uint32_t>(kBase + 0x24b770).get() = game.address;
    }
    void load(const std::vector<float> &s) const {
        Vehicle &v = *vehicle.get();
        v.health = s[0]; v.max_health = s[1]; v.since_damage = s[2]; v.invulnerable = s[3] != 0;
        v.shield_on = s[4] != 0; v.shield_health = s[5]; v.armor_on = s[6] != 0; v.armor_scale = s[7];
        v.frozen = s[8] != 0; v.state = static_cast<VehicleState>(s[9] != 0 ? 2 : 0);
        for (int i = 0; i < 6; ++i) v.combo[i / 3].time[i % 3] = s[10 + i];
        for (int i = 0; i < 2; ++i) v.combo_count[i] = static_cast<std::uint16_t>(s[16 + i]);
    }
    std::vector<float> save() const {
        const Vehicle &v = *vehicle.get();
        std::vector<float> s{v.health, v.max_health, v.since_damage, float(v.invulnerable), float(v.shield_on),
                             v.shield_health, float(v.armor_on), v.armor_scale, float(v.frozen),
                             float(v.state == VehicleState::Dead)};
        for (int i = 0; i < 6; ++i) s.push_back(v.combo[i / 3].time[i % 3]);
        for (int i = 0; i < 2; ++i) s.push_back(v.combo_count[i]);
        return s;
    }
    void hit(float now, int bullet) const {
        game->clock = now;
        game->local_player = area + 0x280; // nobody, as in the traces
        projectile->bullet = static_cast<Bullet>(bullet);
        projectile->shooter = {area + 0x2c0};
    }
};

struct Drive {
    std::uint32_t area;
    Ptr<HoverTank> tank{area};
    Ptr<TankInput> input{area + 0xa00};
    Ptr<Body> body{area + 0xd00};
    std::uint32_t model = area + 0xd40, model_table = area + 0xe40, materials = area + 0xe80, triangle = area + 0xec0;
    Ptr<GameType> game{area + 0x1000};

    void clear() const {
        std::memset(ptr<std::uint8_t[kArea]>(area).get(), 0, kArea);
        world = {};
        world.geometry = area + 0xee0;
        world.materials = materials;
        tank->vtable = kBase + 0x257974;
        tank->model = {model};
        tank->input = input;
        tank->body = body.address;
        *ptr<std::uint32_t>(model + 0xb4).get() = model_table;
        ptr<VirtualFunction>(model_table + 0x28)->function = kBase + 0x99e5c;
        *ptr<std::uint32_t>(area + 0x1000 + 0x184).get() = 0x5678u;
        *ptr<std::uint32_t>(kBase + 0x24b770).get() = game.address;
        *ptr<std::uint32_t>(kBase + 0x2aea54).get() = 0u; // the ride height is not known yet
    }
    // The fields of the traces, in their order.
    template <class F> void each(F &&field) const {
        HoverTank &t = *tank.get();
        for (Vec4 *row : {&t.frame.right, &t.frame.up, &t.frame.at, &t.frame.pos}) { field(row->x); field(row->y); field(row->z); }
        for (Vec3 *row : {&body->velocity, &body->spin}) { field(row->x); field(row->y); field(row->z); }
        for (HoverProbe &probe : t.probe) field(probe.hit);
        field(t.next_probe); field(t.airborne); field(t.too_steep); field(t.steer_held); field(t.steer_side);
        field(t.top_speed); field(t.nitro_left); field(t.nitro_scale); field(t.nitro_seconds); field(t.nitro_on);
        field(t.nitro_forced); field(t.after_nitro); field(t.forward_speed); field(t.slowed); field(t.slow_scale);
    }
    void load(const std::vector<float> &s) const {
        std::size_t i = 0;
        each([&](auto &field) { field = static_cast<std::remove_reference_t<decltype(field)>>(s[i++]); });
        tank->state = s[i] != 0 ? 2u : 0u;
    }
    std::vector<float> save() const {
        std::vector<float> s;
        each([&](auto &field) { s.push_back(static_cast<float>(field)); });
        s.push_back(tank->state == 2u ? 1.0f : 0.0f);
        return s;
    }
};

Script run(std::string golden) {
    const std::int32_t block = portablekit::kernel().allocate_block("repltest", 1u, kArea, 0u);
    const std::uint32_t area = portablekit::kernel().find_block(block)->address;
    const std::uint32_t game_type_before = *ptr<std::uint32_t>(kBase + 0x24b770).get();
    std::mt19937 random(98);
    const auto pick = [&](float low, float high) { return low + (high - low) * float(random() % 65536u) / 65535.0f; };
    const auto one_in = [&](unsigned n) { return random() % n == 0u; };
    each_function([](std::uint32_t function, const char *, bool) {
        if (function != kTakeDamage && function != kAddComboHit && function != kContact &&
            function != kHover && function != kDrive && function != kStopNitro)
            set_stub(function, &record);
    });

    const Damage d{area};
    {
        Tally tally;
        for (const auto &row : traces(golden + "/damage_traces.txt")) {
            const auto head = floats(row[0].substr(row[0].find(' ')));
            const int bullet = static_cast<int>(head[3]);
            Outcome got[2];
            ++tally.cases;
            for (const bool ours : {false, true}) {
                use_replacement(kTakeDamage, ours);
                use_replacement(kAddComboHit, ours);
                d.clear();
                d.load(floats(row[1]));
                d.hit(head[1], bullet);
                const std::uint32_t v0 = co_await call(
                    kTakeDamage, {d.vehicle.address, 0u, bullet >= 0 ? d.projectile.address : 0u, d.effect}, head[2]);
                tally.against(d.save(), floats(row[2]), ours ? tally.ours_exact : tally.original_exact,
                              ours ? tally.ours_near : tally.original_near);
                got[ours] = outcome(v0, area);
            }
            tally.same += got[0] == got[1];
            explain(row[0].c_str(), got[0], got[1]);
        }
        // Everything the traces leave out too: every bullet, the player's own
        // hits, and the flag at 0x124.
        constexpr unsigned kRandom = 20000u;
        unsigned same = 0u;
        for (unsigned i = 0; i < kRandom; ++i) {
            const auto seed = random();
            Outcome got[2];
            for (const bool ours : {false, true}) {
                random.seed(seed);
                use_replacement(kTakeDamage, ours);
                const bool combo_too = !one_in(4);
                use_replacement(kAddComboHit, ours && combo_too);
                d.clear();
                const float now = pick(0, 100);
                d.load({pick(0, 325), 325, pick(0, 9), float(one_in(12)), float(one_in(3)), pick(0, 150), float(one_in(3)),
                        pick(0, 1), float(one_in(6)), 0, now - pick(0, 4), now - pick(0, 3), 0, now - pick(0, 4),
                        now - pick(0, 3), 0, float(random() % 3u), float(random() % 3u)});
                const int bullet = one_in(3) ? (one_in(2) ? 8 : 14) : static_cast<int>(random() % 24u);
                d.hit(now, bullet);
                d.vehicle->unknown_124 = one_in(6);
                if (one_in(3)) { d.game->local_player = d.player; d.projectile->shooter = {d.player}; }
                const bool combo_alone = one_in(8);
                const float damage = one_in(10) ? 0.0f : pick(0, 120);
                std::uint32_t v0 = 0u;
                if (combo_alone) {
                    use_replacement(kAddComboHit, ours);
                    *ptr<float>(d.damage).get() = damage;
                    (void)co_await call(kAddComboHit, {d.vehicle.address, d.projectile.address, d.damage});
                } else {
                    v0 = co_await call(kTakeDamage,
                                       {d.vehicle.address, 0u, one_in(10) ? 0u : d.projectile.address, d.effect}, damage);
                }
                got[ours] = outcome(v0, area);
            }
            same += got[0] == got[1];
            explain("random", got[0], got[1]);
        }
        tally.print("vehicle damage", kRandom, same);
    }
    {
        Tally tally;
        const Drive t{area};
        // The traces were recorded with BZ_TANK_MOTION.CSV, which the game has
        // yet to read from the disc.
        (void)co_await call(kReadMotionFile);
        calls.clear(); // it prints a line
        const auto use = [](bool hover, bool drive, bool stop) {
            use_replacement(kHover, hover);
            use_replacement(kDrive, drive);
            use_replacement(kStopNitro, stop);
        };
        const auto finish = [&](std::uint32_t at) {
            calls.push_back(*ptr<std::uint32_t>(kBase + 0x2aea54).get());
            calls.push_back(*ptr<std::uint32_t>(kBase + 0x2aea58).get());
            return outcome(0u, at);
        };
        for (const auto &row : traces(golden + "/tank_traces.txt")) {
            const std::string name = row[0].substr(0, row[0].find(' '));
            const auto head = floats(row[0].substr(row[0].find(' ')));
            const double slope = std::strtod(row[0].substr(row[0].rfind(':') + 1u).c_str(), nullptr) * 3.14159265358979323846 / 180.0;
            Outcome got[2];
            ++tally.cases;
            for (const bool ours : {false, true}) {
                use(ours, ours, ours);
                t.clear();
                world.slope_x = -std::sin(slope);
                world.slope_y = std::cos(slope);
                t.tank->size = static_cast<std::uint32_t>(head[0]);
                t.load(floats(row[1]));
                t.input->steer = head[3]; t.input->throttle = head[4]; t.input->strafe = head[5];
                t.input->boost = head[6] != 0;
                (void)co_await call(kDrive, {t.tank.address}, head[2]);
                tally.against(t.save(), floats(row[2]), ours ? tally.ours_exact : tally.original_exact,
                              ours ? tally.ours_near : tally.original_near);
                got[ours] = finish(area);
            }
            tally.same += got[0] == got[1];
            explain(row[0].c_str(), got[0], got[1]);
        }
        constexpr unsigned kRandom = 20000u;
        unsigned same = 0u;
        for (unsigned i = 0; i < kRandom; ++i) {
            const auto seed = random();
            Outcome got[2];
            for (const bool ours : {false, true}) {
                random.seed(seed);
                const bool hover_alone = one_in(4), stop_alone = one_in(6);
                use(ours && !stop_alone, ours && !hover_alone && !stop_alone, ours);
                t.clear();
                HoverTank &k = *t.tank.get();
                TankInput &in = *t.input.get();
                k.size = random() % 3u;
                // Any way up, though mostly the right way.
                const float tilt = one_in(8) ? 3.0f : one_in(2) ? 0.1f : 0.6f, a = pick(-3.14f, 3.14f), b = pick(-tilt, tilt),
                            c = pick(-tilt, tilt);
                const float ca = std::cos(a), sa = std::sin(a), cb = std::cos(b), sb = std::sin(b), cc = std::cos(c), sc = std::sin(c);
                k.frame.right = {ca * cc + sa * sb * sc, cb * sc, -sa * cc + ca * sb * sc, 0};
                k.frame.up = {-ca * sc + sa * sb * cc, cb * cc, sa * sc + ca * sb * cc, 0};
                k.frame.at = {sa * cb, -sb, ca * cb, 0};
                k.frame.pos = {pick(-200, 200), one_in(20) ? pick(-240, -210) : pick(-1, 13), pick(-200, 200), 0};
                world.slope_x = one_in(2) ? 0.0 : pick(-0.02f, 0.02f);
                const bool resting = one_in(6);
                const auto any = [&](float most) { return resting ? pick(-0.08f, 0.08f) : one_in(8) ? 0.0f : pick(-most, most); };
                t.body->velocity = {any(90), any(30), any(90)};
                t.body->spin = {any(4), any(4), any(4)};
                for (HoverProbe &probe : k.probe) probe.hit = one_in(5) ? 0.0f : one_in(5) ? 3.0e38f : pick(0, 1.2f);
                k.next_probe = static_cast<std::int16_t>(random() % 4u);
                k.steer_held = pick(-0.05f, 0.7f); k.steer_side = static_cast<std::int16_t>(random() % 2u);
                k.top_speed = pick(30, 90); k.forward_speed = pick(-20, 110);
                k.nitro_left = one_in(4) ? 1.0f : one_in(4) ? pick(0, 0.02f) : pick(0, 1.02f);
                k.nitro_scale = pick(1, 2); k.nitro_seconds = pick(0.5f, 4); k.nitro_on = one_in(2); k.nitro_forced = one_in(6);
                k.after_nitro = one_in(2) ? 0.0f : pick(0, 3);
                k.times_nitro = one_in(2); k.nitro_time = pick(0, 9);
                k.slowed = one_in(4); k.slow_scale = pick(0.2f, 1);
                k.state = one_in(10) ? 2u : 1u;
                k.push = pick(0, 1); k.still_time = pick(0, 5);
                const auto stick = [&] { return one_in(3) ? 0.0f : one_in(3) ? (one_in(2) ? 1.0f : -1.0f) : pick(-1, 1); };
                in.steer = stick(); in.throttle = stick(); in.strafe = stick();
                in.boost = one_in(2); in.player = static_cast<std::int16_t>(random() % 8u) - 1; in.hud = 0x4321u;
                if (one_in(6)) {
                    in.facing = 1u;
                    const float f = pick(-3.14f, 3.14f);
                    in.aim.right = {std::cos(f), pick(-1, 1), -std::sin(f), 0};
                    in.aim.at = {std::sin(f), pick(-1, 1), std::cos(f), 0};
                }
                if (one_in(2)) t.game->local_player = t.tank.address;
                if (one_in(3)) {
                    world.triangle = t.triangle;
                    *ptr<std::uint32_t>(t.triangle + 0x18).get() = random() % 12u;
                    for (std::uint32_t m = 0; m < 2u; ++m) {
                        *ptr<std::uint32_t>(t.materials + 16u * m).get() = one_in(2) ? kBase + 0x23d700 : t.materials + 0x30u;
                        *ptr<std::uint32_t>(t.materials + 16u * m + 8u).get() = 8u;
                    }
                    *ptr<std::uint32_t>(t.materials + 0x30u).get() = 0x78u; // "x"
                }
                if (stop_alone) (void)co_await call(kStopNitro, {t.tank.address});
                else (void)co_await call(kDrive, {t.tank.address}, one_in(6) ? pick(0.05f, 0.2f) : pick(0.005f, 0.05f));
                got[ours] = finish(area);
            }
            same += got[0] == got[1];
            explain("random", got[0], got[1]);
        }
        tally.print("hover and drive", kRandom, same);
        each_function([](std::uint32_t function, const char *, bool) { set_stub(function, nullptr); });
    }
    *ptr<std::uint32_t>(kBase + 0x24b770).get() = game_type_before;

    {
        Tally tally;
        const auto run_contact = [&](const ContactCase &c, std::uint32_t at) {
            std::memset(ptr<std::uint8_t[kArea]>(at).get(), 0, kArea);
            *ptr<ContactCase>(at).get() = c;
        };
        const auto contact_call = [&](const ContactCase &c) {
            return Call{kContact, {area + offsetof(ContactCase, impulse), area + offsetof(ContactCase, velocity),
                                   area + offsetof(ContactCase, inverse_mass), area + offsetof(ContactCase, mass)},
                        4u, c.friction, c.bounce, c.grip};
        };
        for (const auto &row : traces(golden + "/contact_traces.txt")) {
            const auto k = floats(row[0].substr(row[0].find(' ')));
            const ContactCase c = ContactCase::make(k, floats(row[1]), floats(row[2]), floats(row[3]));
            Outcome got[2];
            ++tally.cases;
            for (const bool ours : {false, true}) {
                use_replacement(kContact, ours);
                run_contact(c, area);
                const std::uint32_t v0 = co_await contact_call(c);
                const Vec4 p = ptr<ContactCase>(area)->impulse;
                tally.against({p.x, p.y, p.z}, floats(row[4]), ours ? tally.ours_exact : tally.original_exact,
                              ours ? tally.ours_near : tally.original_near);
                got[ours] = outcome(v0, area);
            }
            tally.same += got[0] == got[1];
            explain(row[0].c_str(), got[0], got[1]);
        }
        constexpr unsigned kRandom = 20000u;
        unsigned same = 0u;
        for (unsigned i = 0; i < kRandom; ++i) {
            std::vector<float> k{one_in(5) ? 0.0f : pick(0, 1.2f), pick(0, 1), one_in(5) ? 0.0f : pick(0, 1.1f)}, v, m, n;
            for (int j = 0; j < 3; ++j) v.push_back(one_in(12) ? 0.0f : pick(-30, 30));
            for (int j = 0; j < 9; ++j) m.push_back(pick(-0.05f, 0.05f) + (j % 4 == 0 ? 0.06f : 0.0f));
            for (int j = 0; j < 9; ++j) n.push_back(pick(-40, 40) + (j % 4 == 0 ? 60.0f : 0.0f));
            const ContactCase c = ContactCase::make(k, v, m, n);
            Outcome got[2];
            for (const bool ours : {false, true}) {
                use_replacement(kContact, ours);
                run_contact(c, area);
                const std::uint32_t v0 = co_await contact_call(c);
                got[ours] = outcome(v0, area);
            }
            same += got[0] == got[1];
            explain("random", got[0], got[1]);
        }
        tally.print("contact impulse", kRandom, same);
    }
    std::fflush(stdout);
    portablekit::kernel().runtime().stop("repltest finished");
}

} // namespace

void register_replacement_test(portablekit::HleRegistrar &hle) {
    const char *golden = portablekit::env("REPLTEST");
    if (golden == nullptr) return;
    when_started_up(hle, [folder = std::string(golden)](AllegrexContext &ctx) { Script::start(run(folder), ctx); });
}

} // namespace bz
