#include "bz_hooks.hpp"
#include "bz_replace.hpp"

#include <string>

namespace bz {

void when_started_up(portablekit::HleRegistrar &hle, std::function<void(psprecomp::AllegrexContext &)> then) {
    // The game logs each file it opens. It asks for the first tank model once
    // it has started up, so the caller takes over at that line.
    const auto watch = [&](const char *library, std::uint32_t nid) {
        const auto original = hle.bound_function(library, nid);
        hle.bind(library, nid, [=](portablekit::Runtime &rt, psprecomp::AllegrexContext &ctx) {
            static bool started = false;
            for (unsigned i = 0; !started && i < 2u; ++i) {
                const std::uint32_t text = portablekit::arg(ctx, i);
                if (text < kBase || text >= 0x0A000000u) continue;
                if (portablekit::read_cstring(rt.memory(), text, 256u).find("BZ_tank_light.rws") == std::string::npos) continue;
                started = true;
                return then(ctx);
            }
            original(rt, ctx);
        });
    };
    watch("SysMemUserForUser", 0x13A5ABEFu); // sceKernelPrintf
    watch("IoFileMgrForUser", 0x42EC03ACu);  // sceIoWrite
}

void register_extra_hle(portablekit::HleRegistrar &hle) {
    register_nettest(hle);
    register_replacement_test(hle);
}
void patch_loaded_image(psprecomp::Runtime &rt, const psprecomp::Elf32Image &) {
    install_replacements(rt);
    // NetGameBuildStationList (0x588e0) copies 16 stations out of a buffer that
    // holds 4, and the main thread's stack is the last thing in memory, so the
    // copy runs off its end. Keep a page there that nothing uses.
    if (portablekit::kernel().allocate_block("end of memory", 1u, 0x1000u, 0u) < 0) rt.stop("no memory for the last page");
}

} // namespace bz
