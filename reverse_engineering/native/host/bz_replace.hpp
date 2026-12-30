#pragma once

// Replacing one of the game's functions with C++ source.
//
// A replacement is a coroutine taking the PSP registers. It works on the
// game's own memory, so replaced and recompiled functions mix freely, and it
// calls the game's other functions with `co_await call(...)`.
//
//   Task<std::uint32_t> Vehicle_takeDamage(AllegrexContext &ctx) { ... co_return v0; }
//
// All replacements are on by default; BZPSP_ORIGINAL=all, or a comma-separated
// list of names, runs the game's own code instead.
#include "bz_guest.hpp"

#include <functional>
#include <string_view>
#include <utility>

namespace bz {

using portablekit::AllegrexContext;

template <class T> class Task {
public:
    struct promise_type {
        T value{};
        std::coroutine_handle<> waiting{};
        std::function<void(T)> finished{};
        Task get_return_object() { return Task{std::coroutine_handle<promise_type>::from_promise(*this)}; }
        std::suspend_always initial_suspend() noexcept { return {}; }
        struct Final {
            bool await_ready() noexcept { return false; }
            std::coroutine_handle<> await_suspend(std::coroutine_handle<promise_type> self) noexcept {
                auto &promise = self.promise();
                if (promise.waiting) return promise.waiting;
                const auto finished = std::move(promise.finished);
                const T value = promise.value;
                self.destroy();
                finished(value);
                return std::noop_coroutine();
            }
            void await_resume() noexcept {}
        };
        Final final_suspend() noexcept { return {}; }
        void return_value(T result) { value = result; }
        void unhandled_exception() { std::terminate(); }
    };
    Task(Task &&other) noexcept : handle_(std::exchange(other.handle_, {})) {}
    Task(const Task &) = delete;
    ~Task() { if (handle_) handle_.destroy(); }

    // Awaited by another task: runs to its end first.
    bool await_ready() const noexcept { return false; }
    std::coroutine_handle<> await_suspend(std::coroutine_handle<> waiting) {
        handle_.promise().waiting = waiting;
        return handle_;
    }
    T await_resume() { return handle_.promise().value; }

    // Started on its own: `finished` gets the result, at once or later.
    void start(std::function<void(T)> finished) {
        const auto handle = std::exchange(handle_, {});
        handle.promise().finished = std::move(finished);
        handle.resume();
    }

private:
    explicit Task(std::coroutine_handle<promise_type> handle) : handle_(handle) {}
    std::coroutine_handle<promise_type> handle_;
};

inline AllegrexContext &registers() { return *Script::context(); }

// Room on the calling thread's own stack, for what the game must be given a
// pointer to.
class StackRoom {
public:
    explicit StackRoom(std::uint32_t bytes) : bytes_((bytes + 15u) & ~15u) {
        registers().gpr[29] -= bytes_;
        address_ = registers().gpr[29];
    }
    ~StackRoom() { registers().gpr[29] += bytes_; }
    StackRoom(const StackRoom &) = delete;
    [[nodiscard]] std::uint32_t address() const { return address_; }

private:
    std::uint32_t bytes_, address_;
};

using Replacement = Task<std::uint32_t> (*)(AllegrexContext &);
using Stub = std::uint32_t (*)(std::uint32_t function, AllegrexContext &);

void install_replacements(psprecomp::Runtime &rt);
// False: the game's own code runs. For functions with a body in game/.
void use_replacement(std::uint32_t function, bool on);
void set_stub(std::uint32_t function, Stub stub); // tests; nullptr takes it off
void each_function(const std::function<void(std::uint32_t function, const char *name, bool replaced)> &visit);

} // namespace bz
