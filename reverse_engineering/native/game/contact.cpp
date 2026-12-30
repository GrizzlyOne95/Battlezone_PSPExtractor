// The physics library's contact impulse: 0x13661c.
//
// The original also counts its vector operations in a statistics block at
// 0x2c3108; nothing here depends on those counters and they are left out.
#include "guest_types.hpp"

#include <cmath>

namespace bz {
namespace {
constexpr std::uint32_t kTransformVector = 0x1b5df4; // RwV3dTransformVector
}

// (impulse, relative velocity, inverse mass, its inverse, friction, restitution, grip)
// in the contact's own frame, z along the normal.
Task<std::uint32_t> contactImpulse(AllegrexContext &ctx) {
    const auto out = ptr<Vec4>(ctx.gpr[4]);
    const auto velocity = ptr<Vec4>(ctx.gpr[5]);
    const auto inverse_mass = ptr<Matrix>(ctx.gpr[6]);
    const std::uint32_t mass = ctx.gpr[7];
    const float friction = ctx.fpr[12], bounce = ctx.fpr[13] + 1.0f, grip = ctx.fpr[14];

    // Along the normal: just enough to stop the approach.
    const float stop = -velocity->z / inverse_mass->at.z;
    // Enough to stop the contact point altogether.
    Vec4 stick;
    {
        StackRoom room(sizeof(Vec4));
        (void)co_await call(kTransformVector, {room.address(), velocity.address, mass});
        stick = *ptr<Vec4>(room.address()).get();
    }
    const Vec4 slide{-stick.x - 0.0f, -stick.y - 0.0f, -stick.z - stop, 0.0f};

    const auto impulse = [&](float amount) {
        return Vec4{0.0f * bounce + slide.x * amount, 0.0f * bounce + slide.y * amount,
                    stop * bounce + slide.z * amount, 0.0f};
    };
    Vec4 result = impulse(grip);
    const float limit = friction * result.z;
    if (!(result.x * result.x + result.y * result.y + 0.0f <= limit * limit)) {
        // Outside the friction cone: slide along it.
        const float reach = std::sqrt(slide.x * slide.x + slide.y * slide.y + 0.0f) - friction * slide.z;
        if (std::fabs(reach) <= 1e-5f) result = {};
        else result = impulse(friction * bounce * stop / reach);
    }
    *out.get() = result;
    co_return 0u;
}

} // namespace bz
