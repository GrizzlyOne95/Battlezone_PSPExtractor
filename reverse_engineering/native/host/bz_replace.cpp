#include "bz_replace.hpp"
#include "bz_hooks.hpp"
#include "profile.hpp"

#include <cstdio>
#include <string>

namespace bz {
#define BZ_FUNCTION(address, name) Task<std::uint32_t> name(AllegrexContext &ctx);
#define BZ_POINT(address, name)
#include "replaced_functions.inc"
#undef BZ_FUNCTION
#undef BZ_POINT
namespace {
struct Entry {
    std::uint32_t function;
    const char *name;
    Replacement body;
    bool replaced{};
    Stub stub{};
};
#define BZ_FUNCTION(address, name) {address, #name, &name},
#define BZ_POINT(address, name) {address, #name, nullptr},
Entry entries[] = {
#include "replaced_functions.inc"
};
#undef BZ_FUNCTION
#undef BZ_POINT
constexpr std::size_t kEntries = sizeof(entries) / sizeof(entries[0]);
psprecomp::Runtime *runtime = nullptr;
bool recompiled = false;

void run(Entry &entry, AllegrexContext &ctx) {
    const std::uint32_t back = ctx.gpr[31];
    if (entry.stub != nullptr) {
        ctx.gpr[2] = entry.stub(entry.function, ctx);
        ctx.pc = back;
        return;
    }
    Script::context() = &ctx;
    entry.body(ctx).start([back](std::uint32_t v0) {
        auto &now = registers();
        now.gpr[2] = v0;
        now.set_gpr(31, back);
        now.pc = back;
    });
}

void enter(psprecomp::CorpusRuntime &, AllegrexContext &ctx) {
    for (Entry &entry : entries)
        if (kBase + entry.function == ctx.pc) return run(entry, ctx);
    runtime->stop("no replacement at this address");
}
} // namespace
} // namespace bz

// Read by the checks tools/hook_units.py adds, one byte per line of the list.
namespace psprecomp {
extern unsigned char bz_step_in[];
unsigned char bz_step_in[bz::kEntries]{};
void bz_enter(unsigned index, AllegrexContext &ctx) { bz::run(bz::entries[index], ctx); }
} // namespace psprecomp

namespace bz {
namespace {
void apply(Entry &entry) {
    const bool on = entry.stub != nullptr || (entry.body != nullptr && entry.replaced);
    psprecomp::bz_step_in[&entry - entries] = on ? 1u : 0u;
    if (recompiled || runtime == nullptr) return;
    // Interpreted: the interpreter leaves at any address with a host function.
    const std::uint32_t address = kBase + entry.function;
    if (on) runtime->register_function(address, &enter, entry.name);
    else runtime->unregister_functions(address, address + 4u);
}
Entry *find(std::uint32_t function) {
    for (Entry &entry : entries) if (entry.function == function) return &entry;
    return nullptr;
}
} // namespace

void install_replacements(psprecomp::Runtime &rt) {
    runtime = &rt;
    recompiled = rt.has_function(kBase + entries[0].function);
    const char *text = portablekit::env("ORIGINAL");
    const std::string original = text != nullptr ? "," + std::string(text) + "," : "";
    for (Entry &entry : entries) {
        entry.replaced = entry.body != nullptr && original != ",all," &&
                         original.find("," + std::string(entry.name) + ",") == std::string::npos;
        if (entry.replaced) apply(entry);
    }
}
void use_replacement(std::uint32_t function, bool on) {
    if (Entry *entry = find(function)) { entry->replaced = on; apply(*entry); }
}
void set_stub(std::uint32_t function, Stub stub) {
    if (Entry *entry = find(function)) { entry->stub = stub; apply(*entry); }
}
void each_function(const std::function<void(std::uint32_t, const char *, bool)> &visit) {
    for (const Entry &entry : entries) visit(entry.function, entry.name, entry.replaced);
}
} // namespace bz
