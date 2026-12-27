#include "base/fast_paths.h"

#include "base/log.h"

bool fast_set(FastChoice& choice, std::string_view name, float value)
{
    const bool on = value != 0.0f;
    if (name == "fast") {
        choice.all = on;
        return true;
    }
    for (const FastSwitch& s : kFastSwitches) {
        if (name != s.setting) continue;
        (on ? choice.on : choice.off) |= s.feature;
        (on ? choice.off : choice.on) &= ~uint32_t{s.feature};
        return true;
    }
    return false;
}

uint32_t fast_features(const FastChoice& choice, bool otherwise, uint32_t all)
{
    uint32_t features = choice.all.value_or(otherwise) ? all : 0;
    features |= choice.on;
    if (choice.on & kTextureCones) features |= kCompactHits;   // where there are any, cones are cheaper with them
    features &= ~choice.off;
    return fast_possible(features, true, true);
}

uint32_t fast_possible(uint32_t features, bool has_triangles, bool has_micromaps, bool shared, bool deforms)
{
    features &= kAllFast;
    if (!has_triangles) features &= ~uint32_t{kCompactHits};
    if (!has_micromaps) features &= ~uint32_t{kMicromaps};
    if (shared && (features & kCompactHits)) features |= kMovingHits;
    if (deforms && (features & kCompactHits)) features |= kDeformingHits;
    return features;
}

const char* fast_why(bool rays_before_ada)
{
    return rays_before_ada ? "its hardware is older than Ada's (the driver says it would not sort threads) and has nothing for micromaps"
                           : "groups of 32 threads were never measured on such hardware, --set fast_groups=1 tries them";
}

uint32_t fast_now(const FastChoice& choice, bool otherwise, bool realtime, const FastBuilt& built)
{
    return fast_possible(fast_features(choice, otherwise, (realtime ? kFastRealtime : kFast) & built.worth_it), built.triangles, built.micromaps);
}

uint32_t fast_switches(bool realtime, const FastBuilt& built)
{
    // The real-time paths never wait between two bands.
    const uint32_t act = realtime ? kFastInRealtime : kFastInShader | kBandsTogether;
    return fast_possible(act, built.triangles, false);
}

std::string fast_text(uint32_t features)
{
    std::string text;
    for (const FastSwitch& s : kFastSwitches) {
        if (features & s.feature) text += (text.empty() ? "" : ", ") + std::string(s.setting);
    }
    return text.empty() ? "off" : text;
}

void fast_triangles_create(Gpu& gpu, const CompactTriangles& compact, FastTriangles& out, uint32_t room)
{
    if (compact.triangles.empty()) return;
    const VkBufferUsageFlags usage = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT;
    const VkDeviceSize bytes = compact.triangles.size() * sizeof(CompactTriangle);
    if (compact.triangles.size() + room > kMaxCompactTriangles) {
        log_warn("no room for {} triangles that may arrive beside {} in one piece, going on without the table", room, compact.triangles.size());
        return;
    }
    if (!buffer_create_with_data(gpu, usage, compact.triangles.data(), bytes, out.triangles, room * sizeof(CompactTriangle)) ||
        !buffer_create_with_data(gpu, usage, compact.first.data(), compact.first.size() * sizeof(uint32_t), out.first)) {
        log_warn("no room for the triangles in one piece ({:.1f} MiB), going on without", static_cast<double>(bytes) / (1024.0 * 1024.0));
        fast_triangles_destroy(gpu, out);
        return;
    }
    out.first_free = static_cast<uint32_t>(compact.triangles.size());
    out.placed = compact.placed;
    out.bent = compact.bent;
    log_info("{} triangles in one piece each, {:.1f} MiB", compact.triangles.size(), static_cast<double>(bytes) / (1024.0 * 1024.0));
}

void fast_triangles_destroy(Gpu& gpu, FastTriangles& triangles)
{
    buffer_destroy(gpu, triangles.triangles);
    buffer_destroy(gpu, triangles.first);
}
