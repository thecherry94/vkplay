#include "base/file_lamps.h"

void file_lamps_play(FileLamps& file, std::span<const glm::mat4> nodes, bool on, FreeLamps& lamps)
{
    file.there.resize(file.lamps.size());
    for (size_t i = 0; i < file.lamps.size(); ++i) {
        const LampData& l = file.lamps[i];
        Handle& handle = file.there[i];
        if (!on) {
            lamp_remove(lamps, handle);
            continue;
        }
        const glm::mat4& world = l.moving < nodes.size() ? nodes[l.moving] : l.world;       // kNoNode is more than there are
        const FreeLamp lamp = {.place = glm::vec3(world[3]), .radius = l.radius, .light = l.light, .ahead = -glm::vec3(world[2]), .cone = l.cone, .edge = l.edge, .body = l.body};
        if (!lamp_change(lamps, handle, lamp)) handle = lamp_add(lamps, lamp);
    }
}
