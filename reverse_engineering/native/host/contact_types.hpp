#pragma once

#include "guest_types.hpp"

#include <vector>

namespace bz {

// One contact as the test lays it out in the game's memory.
struct ContactCase {
    Vec4 impulse, velocity;
    Matrix inverse_mass, mass;
    float friction, bounce, grip;

    static ContactCase make(const std::vector<float> &k, const std::vector<float> &v, const std::vector<float> &m,
                            const std::vector<float> &n) {
        const auto matrix = [](const std::vector<float> &a) {
            return Matrix{{a[0], a[1], a[2], 0}, {a[3], a[4], a[5], 0}, {a[6], a[7], a[8], 0}, {0, 0, 0, 1}};
        };
        return {{}, {v[0], v[1], v[2], 0}, matrix(m), matrix(n), k[0], k[1], k[2]};
    }
};

} // namespace bz
