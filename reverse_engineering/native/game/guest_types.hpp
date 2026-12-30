#pragma once

// The game's own objects, laid over its memory. A Ptr is a PSP address.
#include "bz_replace.hpp"

#include <cstddef>

namespace bz {

template <class T> struct Ptr {
    std::uint32_t address;
    explicit operator bool() const { return address != 0u; }
    T *operator->() const { return get(); }
    T *get() const {
        return reinterpret_cast<T *>(portablekit::kernel().runtime().memory().raw_pointer(address, sizeof(T)));
    }
    bool operator==(const Ptr &) const = default;
};
template <class T> Ptr<T> ptr(std::uint32_t address) { return {address}; }

struct Vec4 { float x, y, z, w; };       // RwV3d, with the fourth word the game keeps
struct Matrix { Vec4 right, up, at, pos; }; // RwMatrix

struct VirtualFunction { std::int16_t this_offset, pad; std::uint32_t function; };
struct Object { std::uint32_t vtable; };

// Calls slot `offset` of the object's table.
template <class T> Call virtual_call(Ptr<T> object, std::uint32_t offset) {
    const auto slot = ptr<VirtualFunction>(ptr<Object>(object.address)->vtable + offset);
    return call(slot->function - kBase, {object.address + static_cast<std::uint32_t>(slot->this_offset)});
}

} // namespace bz
