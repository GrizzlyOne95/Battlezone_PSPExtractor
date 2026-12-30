// Battlezone (USA), ULUS10156: what the framework cannot read off the executable.
#include "profile.hpp"
#include "bz_hooks.hpp"

namespace {
constexpr portablekit::SaveFolder kSaveFolders[] = {
    {"ULUS10156USER00", "Player profile", true},
};

// A tank: the stick steers and drives, L and R strafe, both together are the
// nitro. The weapons are Cross, Square and Circle, the special is Triangle.
void keyboard_defaults(portablekit::input::Bindings &bindings, bool &) {
    using namespace portablekit::input;
    constexpr std::uint16_t kC = 6, kE = 8, kF = 9, kQ = 20, kR = 21, kSpace = 44, kLeftShift = 225;
    const auto set = [&](Action action, Binding first, Binding second = kNone) {
        bindings[static_cast<std::size_t>(action)] = {first, second};
    };
    set(Action::Cross, key(kSpace), mouse_button(1));
    set(Action::Square, key(kF), mouse_button(3));
    set(Action::Circle, key(kR), mouse_button(2));
    set(Action::Triangle, key(kC));
    set(Action::L, key(kQ), key(kLeftShift));
    set(Action::R, key(kE), key(kLeftShift));
}
} // namespace

namespace portablekit {

const GameProfile &game() {
    static const GameProfile profile{
        .app_name = "BattlezoneNative",
        .project_name = "Battlezone PSP",
        .env_prefix = "BZPSP",
        .data_organization = "BZPSP",
        .data_application = "BattlezoneNative",
        .disc_id = "ULUS10156",
        .disc_id_display = "ULUS-10156",
        .game_title = "BattleZone",
        // The disc carries the same program unencrypted beside EBOOT.BIN, so
        // the setup takes that one and needs no keys.
        .executable_path_on_disc = "PSP_GAME/SYSDIR/BOOT.BIN",
        .param_sfo_path_on_disc = "PSP_GAME/PARAM.SFO",
        .release_name = "the USA release",
        .encrypted_executable_sha256 = "8719ffd70f6258b144871e4414b0854a4616004e0783a5c6a4cac7bfd85e2c28",
        // BOOT.BIN, which the disc carries unencrypted beside EBOOT.BIN.
        .executable_sha256 = "8db03a35f6c2c376ca79c093bb33b5725acd6de087b87abb706ebd4a56fa6b79",
        .decryption_tag = 0xC0CB167Cu,
        // Not filled in: BOOT.BIN is used as it is, so nothing is decrypted.
        .decryption_key = {},
        .load_base = 0x08804000u,
        .guest_ram_bytes = 32u * 1024u * 1024u,
        .boot_path = "disc0:/PSP_GAME/SYSDIR/EBOOT.BIN",
        .overlay_slots = {},
        .save_game_name = "ULUS10156USER00",
        .save_folders = kSaveFolders,
        .adhoc_product_code = "ULUS10156",
        .keyboard_defaults = &keyboard_defaults,
        .register_extra_hle = &bz::register_extra_hle,
        .patch_loaded_image = &bz::patch_loaded_image,
        .system_language = 1u,
        .confirm_button = 1u,
    };
    return profile;
}

} // namespace portablekit
