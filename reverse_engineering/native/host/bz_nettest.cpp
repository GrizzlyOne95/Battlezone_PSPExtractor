// BZPSP_NETTEST=host|join: once the game has started up, runs its own lobby and lockstep code between two
// copies, and reports whether both saw the same inputs on every tick.
//
//   NetStart, NetLobbyCreateHost / NetLobbyJoinHost, NetLobbyToGame, then per
//   tick NetGameSetController, the network update and NetGameGetController.
//
// Not covered: the menus (this fills the player list the lobby screen would)
// and the match itself.
#include "bz_guest.hpp"
#include "bz_hooks.hpp"
#include "profile.hpp"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>

namespace bz {
namespace {

using portablekit::AllegrexContext;
using portablekit::Runtime;

// Functions and data of BOOT.BIN, as offsets from the load address.
constexpr std::uint32_t kNetStart = 0x565c4, kNetUpdate = 0x56cc4, kLobbyCreateHost = 0x5d3a4,
                        kLobbyJoinHost = 0x5d5ac, kLobbyToGame = 0x5e728, kSetController = 0x58738,
                        kGetController = 0x5881c, kGameExit = 0x5748c, kDelayThread = 0x23028c, kSetFrameSource = 0x24dd3c;
constexpr std::uint32_t kStationCount = 0x24cf84, kMemberCount = 0x24cf90, kStations = 0x30bee8, kStationSize = 0xc4,
                        kStationHosting = 0xbc, kPlayers = 0x30f6b8, kPlayerSize = 0x98, kMyStation = 0x24cf58,
                        kNetError = 0x24ce28;
constexpr std::uint32_t kPlayerSlots = 4;

// What a station feeds in for a tick: anything both sides can work out.
struct Input {
    std::uint32_t buttons;
    float x, y;
};
Input input_for(std::uint32_t station, std::uint32_t tick) {
    std::uint32_t v = (station + 1u) * 2654435761u ^ (tick * 40503u);
    v ^= v >> 13u;
    return {v & 0xFFFFu, static_cast<float>((v >> 16u) & 0xFFu) / 128.0f - 1.0f,
            static_cast<float>((v >> 24u) & 0xFFu) / 128.0f - 1.0f};
}

std::uint32_t read(std::uint32_t offset) { return portablekit::kernel().runtime().memory().load32(kBase + offset); }

Script run(bool hosting, std::uint32_t ticks) {
    auto &memory = portablekit::kernel().runtime().memory();
    const auto fail = [](const char *what) {
        std::printf("[nettest] FAIL %s (network error %#x)\n", what, read(kNetError));
        std::fflush(stdout);
        portablekit::kernel().runtime().stop("nettest failed");
    };
    std::printf("[nettest] %s\n", hosting ? "hosting" : "joining");
    if (co_await call(kNetStart) == 0u) co_return fail("NetStart");
    std::printf("[nettest] NetStart ok\n");

    if (hosting && co_await call(kLobbyCreateHost) == 0u) co_return fail("NetLobbyCreateHost");
    bool asked = hosting;
    std::uint32_t together = 0u;
    for (int round = 0; round < 600 && together < 40u; ++round) {
        if (co_await call(kNetUpdate) == 0u) co_return fail("lobby update");
        for (std::uint32_t i = 0; !asked && i < read(kStationCount); ++i) {
            const std::uint32_t station = kStations + i * kStationSize;
            if (memory.load8(kBase + station + kStationHosting) == 0u) continue;
            asked = true;
            if (co_await call(kLobbyJoinHost, {kBase + station}) == 0u) co_return fail("NetLobbyJoinHost");
        }
        together = read(kMemberCount) == 2u ? together + 1u : 0u;
    }
    if (together == 0u) co_return fail("two members in the lobby");
    std::printf("[nettest] lobby: 2 members\n");

    // The player list, host first, as the lobby screen's messages leave it.
    std::string macs[2];
    for (std::uint32_t i = 0; i < read(kStationCount); ++i) {
        const std::uint32_t station = kStations + i * kStationSize;
        const std::string mac = portablekit::read_cstring(memory, kBase + station, 20u);
        const char *mine = portablekit::env("ADHOC_MAC");
        const bool is_me = mine != nullptr && mac == mine;
        macs[is_me == hosting ? 0 : 1] = mac;
    }
    if (macs[0].empty() || macs[1].empty()) co_return fail("both stations known");
    for (std::uint32_t slot = 0; slot < kPlayerSlots; ++slot) {
        const std::uint32_t player = kBase + kPlayers + slot * kPlayerSize;
        for (std::uint32_t i = 0; i < kPlayerSize; ++i) memory.store8(player + i, 0u);
        memory.store32(player + 4u, slot < 2u ? slot : 0xFFFFFFFFu);
        if (slot < 2u) portablekit::write_cstring(memory, player + 8u, macs[slot], 20u);
    }
    // The tick code reads a frame counter through this; the game object that
    // owns it is made after the models are loaded.
    if (read(kSetFrameSource) == 0u) {
        const std::int32_t block = portablekit::kernel().allocate_block("nettest", 1u, 0x1100u, 0u);
        if (block < 0) co_return fail("memory for the frame counter");
        const std::uint32_t address = portablekit::kernel().find_block(block)->address;
        for (std::uint32_t i = 0; i < 0x1100u; i += 4u) memory.store32(address + i, 0u);
        memory.store32(kBase + kSetFrameSource, address);
    }
    if (co_await call(kLobbyToGame, {2u}) == 0u) co_return fail("NetLobbyToGame");
    const std::uint32_t me = read(kMyStation);
    std::printf("[nettest] in game mode as station %u\n", me);

    const std::int32_t scratch_block = portablekit::kernel().allocate_block("nettest out", 1u, 0x100u, 0u);
    if (scratch_block < 0) co_return fail("memory for the controller");
    const std::uint32_t out = portablekit::kernel().find_block(scratch_block)->address;
    std::uint32_t hash = 2166136261u, wrong = 0u, delay = 0u;
    bool delay_known = false;
    for (std::uint32_t tick = 0; tick < ticks; ++tick) {
        const Input input = input_for(me, tick);
        (void)co_await call(kSetController, {0u, input.buttons}, input.x, input.y);
        if (co_await call(kNetUpdate) == 0u) {
            std::printf("[nettest] stopped at tick %u of %u\n", tick, ticks);
            co_return fail("lockstep update");
        }
        for (std::uint32_t station = 0; station < 2u; ++station) {
            if (co_await call(kGetController, {station, 0u, out, out + 4u, out + 8u, out + 12u}) == 0u)
                co_return fail("NetGameGetController");
            const std::uint32_t got[3] = {memory.load32(out), memory.load32(out + 4u), memory.load32(out + 8u)};
            for (const std::uint32_t word : got) hash = (hash ^ word) * 16777619u;
            const auto matches = [&](std::uint32_t t) {
                const Input want = input_for(station, t);
                return got[2] == want.buttons && got[0] == std::bit_cast<std::uint32_t>(want.x) &&
                       got[1] == std::bit_cast<std::uint32_t>(want.y);
            };
            if (!delay_known) {
                for (std::uint32_t d = 0; d <= tick && d < 16u && !delay_known; ++d)
                    if (matches(tick - d)) { delay = d; delay_known = true; }
            } else if (!matches(tick - delay)) {
                ++wrong;
            }
        }
    }
    std::printf("[nettest] %s %u ticks, inputs hash %08x, input delay %u ticks, wrong inputs %u\n",
                delay_known && wrong == 0u ? "PASS" : "FAIL", ticks, hash, delay, wrong);
    std::fflush(stdout);
    // The other side may still need this one's last tick, which is sent again
    // until it leaves.
    (void)co_await call(kDelayThread, {1000000u});
    const std::uint32_t left = co_await call(kGameExit);
    std::printf("[nettest] left game mode: %s\n", left != 0u ? "ok" : "with an error");
    std::fflush(stdout);
    portablekit::kernel().runtime().stop("nettest finished");
}

} // namespace

void register_nettest(portablekit::HleRegistrar &hle) {
    const char *mode = portablekit::env("NETTEST");
    if (mode == nullptr) return;
    const bool hosting = std::string(mode) == "host";
    const char *ticks_text = portablekit::env("NETTEST_TICKS");
    const auto ticks = static_cast<std::uint32_t>(ticks_text != nullptr ? std::atoi(ticks_text) : 600);
    when_started_up(hle, [=](AllegrexContext &ctx) { Script::start(run(hosting, ticks), ctx); });
}

} // namespace bz
