#pragma once

#include <functional>

namespace psprecomp {
struct AllegrexContext;
class Runtime;
class Elf32Image;
}
namespace portablekit {
class HleRegistrar;
}

namespace bz {
void register_extra_hle(portablekit::HleRegistrar &hle);
void register_nettest(portablekit::HleRegistrar &hle); // bz_nettest.cpp
void register_replacement_test(portablekit::HleRegistrar &hle); // bz_replacement_test.cpp
// Hands over the main thread once the game has started up.
void when_started_up(portablekit::HleRegistrar &hle, std::function<void(psprecomp::AllegrexContext &)> then);
void patch_loaded_image(psprecomp::Runtime &rt, const psprecomp::Elf32Image &elf);
}
