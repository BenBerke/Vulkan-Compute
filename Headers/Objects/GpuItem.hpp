//
// Created by berke on 8/12/2026.
//

#ifndef NOITA_GPUITEM_HPP
#define NOITA_GPUITEM_HPP

#include <array>
#include <cstdint>

struct alignas(16) GpuItem {
    std::array<float, 4> position;
    std::array<float, 4> velocity;
    std::array<float, 4> color;
};

static_assert(sizeof(GpuItem) == 48);

struct alignas(16) SimulationPushConstants {
    uint32_t itemCount;
    float deltaTime;
    uint32_t padding[2];
};

static_assert(sizeof(SimulationPushConstants) == 16);

#endif //NOITA_GPUITEM_HPP