#pragma once

// Calling the game's own functions in order from host code, for tests: a
// coroutine that suspends in each call until the guest function returns.
#include "hle/hle_common.hpp"

#include <coroutine>
#include <exception>
#include <initializer_list>
#include <optional>

namespace bz {

constexpr std::uint32_t kBase = 0x08804000u; // add to every address of the code map

class Script {
public:
    struct promise_type {
        Script get_return_object() { return Script{std::coroutine_handle<promise_type>::from_promise(*this)}; }
        std::suspend_always initial_suspend() noexcept { return {}; }
        std::suspend_never final_suspend() noexcept { return {}; }
        void return_void() {}
        void unhandled_exception() { std::terminate(); }
    };
    // Starts it from inside an import; the guest thread then runs the script.
    static void start(Script script, portablekit::AllegrexContext &ctx) {
        context() = &ctx;
        script.handle_.resume();
    }
    [[nodiscard]] static portablekit::AllegrexContext *&context() {
        static portablekit::AllegrexContext *value = nullptr;
        return value;
    }

private:
    explicit Script(std::coroutine_handle<promise_type> handle) : handle_(handle) {}
    std::coroutine_handle<promise_type> handle_;
};

// co_await call(0x56cc4) runs the function at that code-map address and gives
// its v0. `f12` and `f13` are its first two float arguments.
struct Call {
    std::uint32_t function;
    portablekit::GuestCallArguments arguments{};
    std::uint32_t count{};
    std::optional<float> f12{}, f13{}, f14{};
    std::uint32_t result{};

    bool await_ready() const noexcept { return false; }
    void await_suspend(std::coroutine_handle<> next) {
        auto &ctx = *Script::context();
        if (f12) ctx.fpr[12] = *f12;
        if (f13) ctx.fpr[13] = *f13;
        if (f14) ctx.fpr[14] = *f14;
        portablekit::kernel().call_guest(ctx, kBase + function, arguments,
                                         [this, next](portablekit::AllegrexContext &after, std::uint32_t v0) {
                                             Script::context() = &after;
                                             result = v0;
                                             next.resume();
                                         },
                                         count > 4u ? count : 4u);
    }
    std::uint32_t await_resume() const noexcept { return result; }
};

inline Call call(std::uint32_t function, std::initializer_list<std::uint32_t> arguments = {},
                 std::optional<float> f12 = {}, std::optional<float> f13 = {}) {
    Call out{function};
    for (const std::uint32_t value : arguments) out.arguments[out.count++] = value;
    out.f12 = f12;
    out.f13 = f13;
    return out;
}

} // namespace bz
