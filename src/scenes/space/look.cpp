#include "scenes/space/look.h"

#include <array>

namespace {

constexpr ImU32 rgb(uint32_t c, float share = 1) { return IM_COL32(c >> 16 & 255, c >> 8 & 255, c & 255, static_cast<int>(share * 255 + 0.5f)); }

// book-begin: looks
constexpr std::array<DisplayLook, static_cast<size_t>(LookKind::kCount)> kLooks = {{
    {.kind = LookKind::Ice, .name = "Ice",
     .title = rgb(0xFFFFFF), .value = rgb(0xDFF6FF), .text = rgb(0xB9E9FF), .label = rgb(0x93CDE8), .quiet = rgb(0x93CDE8, 0.62f),
     .lit = rgb(0x7FD8FF), .line = rgb(0x7FD8FF, 0.27f), .hair = rgb(0x7FD8FF, 0.13f),
     .chosen = rgb(0xFFFFFF), .chosen_end = rgb(0xCFEEFF), .on_chosen = rgb(0x04121B), .open = rgb(0x7FD8FF, 0.26f), .open_end = rgb(0x7FD8FF, 0.10f), .on_open = rgb(0xFFFFFF),
     .button = rgb(0xFFB84D), .button_end = rgb(0xFFB84D), .on_button = rgb(0x1C1000),
     .own = rgb(0x7FD8FF), .friends = rgb(0x7FD8FF), .danger = rgb(0xFF6B57), .goal = rgb(0xFFB84D), .added = rgb(0xFFFFFF), .used = rgb(0x6FB4D6),
     .ground = rgb(0x02080D, 0.72f), .ground_thin = rgb(0x02080D, 0.38f), .air = rgb(0x02080D, 0.55f), .glow = 0.50f,
     .type = {.heading = {UiFace::SairaWideThin, px(78), 0.15f, true}, .name = {UiFace::Saira, px(36)}, .number = {UiFace::SairaBroadLight, px(42)}, .figure = {UiFace::SairaBroadLight, px(62)}, .huge = {UiFace::SairaBroadLight, px(104)},
              .sentence = {UiFace::Saira, px(30)}, .label = {UiFace::Saira, px(27)}, .group = {UiFace::SairaBroadMedium, px(24), 0.13f, true}, .button = {UiFace::SairaBroadBold, px(36)}, .key = {UiFace::SairaMedium, px(23)}}},
    {.kind = LookKind::Ember, .name = "Ember",
     .title = rgb(0xFFF1DA), .value = rgb(0xFFC26B), .text = rgb(0xF0DDBE), .label = rgb(0xD9AE74), .quiet = rgb(0x9C7340),
     .lit = rgb(0xFFC26B), .line = rgb(0xFFC476, 0.42f), .hair = rgb(0xFFC476, 0.20f),
     .chosen = rgb(0xFBC476), .chosen_end = rgb(0xEBA548), .on_chosen = rgb(0x150D04), .open = rgb(0x8A5F2A), .open_end = rgb(0x7A5122), .on_open = rgb(0xFFF1DA),
     .button = rgb(0xFFE2AE), .button_end = rgb(0xF7B14C), .on_button = rgb(0x150D04),
     .own = rgb(0xA9DDF8), .friends = rgb(0xA9DDF8), .danger = rgb(0xFF6450), .goal = rgb(0xFFE2AE), .added = rgb(0xFFC26B), .used = rgb(0x8A6537),
     .ground = rgb(0x0D0803, 0.82f), .ground_thin = rgb(0x0D0803, 0.45f), .air = rgb(0x0D0803, 0.62f), .glow = 0.38f,
     .type = {.heading = {UiFace::ArchivoWide, px(58), 0.055f, true}, .name = {UiFace::ArchivoBroadSemiBold, px(37)}, .number = {UiFace::ArchivoBroadSemiBold, px(42)}, .figure = {UiFace::ArchivoBroadSemiBold, px(56)}, .huge = {UiFace::ArchivoBroadSemiBold, px(84)},
              .sentence = {UiFace::ArchivoMedium, px(30)}, .label = {UiFace::ArchivoMedium, px(28)}, .group = {UiFace::ArchivoBroadSemiBold, px(23), 0.075f, true}, .button = {UiFace::ArchivoBroadBold, px(38)}, .key = {UiFace::ArchivoBroadSemiBold, px(25)}}},
    {.kind = LookKind::Signal, .name = "Signal",
     .title = rgb(0xF1F0EC), .value = rgb(0xF1F0EC), .text = rgb(0xC3C5C4), .label = rgb(0xA2A6A7), .quiet = rgb(0xA2A6A7, 0.76f),
     .lit = rgb(0xF1F0EC), .line = rgb(0xF1F0EC, 0.30f), .hair = rgb(0xF1F0EC, 0.16f),
     .chosen = rgb(0xFF5B2E, 0.24f), .chosen_end = rgb(0xFF5B2E, 0.08f), .on_chosen = rgb(0xF1F0EC), .open = rgb(0xFF5B2E, 0.24f), .open_end = rgb(0xFF5B2E, 0.08f), .on_open = rgb(0xF1F0EC),
     .button = rgb(0xFF5B2E), .button_end = rgb(0xFF5B2E), .on_button = rgb(0x0B0705),
     .own = rgb(0x9FD0EE), .friends = rgb(0x9FD0EE), .danger = rgb(0xFF5B2E), .goal = rgb(0x9FD0EE), .added = rgb(0xFF5B2E), .used = rgb(0xF1F0EC),
     .ground = rgb(0x08090A, 0.86f), .ground_thin = rgb(0x08090A, 0.40f), .air = rgb(0x08090A, 0.58f), .glow = 0.18f,
     .type = {.heading = {UiFace::ArchivoBroadThin, px(84), -0.015f}, .name = {UiFace::ArchivoBroadSemiBold, px(34)}, .number = {UiFace::ArchivoLight, px(42), -0.010f}, .figure = {UiFace::ArchivoLight, px(66), -0.015f}, .huge = {UiFace::ArchivoThin, px(196), -0.035f},
              .sentence = {UiFace::Archivo, px(30)}, .label = {UiFace::ArchivoMedium, px(26)}, .group = {UiFace::ArchivoMedium, px(26)}, .button = {UiFace::ArchivoBroadSemiBold, px(40)}, .key = {UiFace::ArchivoBroadSemiBold, px(24)}}},
}};
// book-end: looks

LookKind g_kind = LookKind::Ice;

}   // namespace

const DisplayLook& look_of(LookKind kind) { return kLooks[static_cast<size_t>(kind) % kLooks.size()]; }
const DisplayLook& look() { return look_of(g_kind); }
void look_use(LookKind kind) { g_kind = look_of(kind).kind; }
LookKind look_next(LookKind kind) { return static_cast<LookKind>((static_cast<size_t>(kind) + 1) % kLooks.size()); }
