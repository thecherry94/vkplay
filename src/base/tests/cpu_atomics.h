// Put in front of every shader that slangc has translated to C++
// (vkplay_shader_on_cpu): atomics, which its own prelude does not have. With
// them many threads may run a shader at once, as on a GPU.
#pragma once

#include <atomic>
#include <cstdint>

inline uint32_t shader_atomic_add(uint32_t* where, uint32_t amount)
{
    return std::atomic_ref<uint32_t>(*where).fetch_add(amount, std::memory_order_relaxed);
}

// Writes `value` if there was 0; returns what was there.
inline uint32_t shader_atomic_claim(uint32_t* where, uint32_t value)
{
    uint32_t before = 0;
    std::atomic_ref<uint32_t>(*where).compare_exchange_strong(before, value, std::memory_order_relaxed);
    return before;
}
