#include "scenes/space/pen.h"

#include "scenes/space/hud.h"

#include <algorithm>
#include <cmath>
#include <format>

ImU32 faded(ImU32 colour, float share)
{
    const auto alpha = static_cast<ImU32>(static_cast<float>(colour >> IM_COL32_A_SHIFT) * std::clamp(share, 0.0f, 1.0f));
    return (colour & ~IM_COL32_A_MASK) | alpha << IM_COL32_A_SHIFT;
}
ImU32 feels_colour(int feels) { constexpr ImU32 k[] = {kWarn, kTheirs, kSoft, kGood, kGood}; return k[std::clamp(feels, 0, 4)]; }

std::string how_far(double metres)
{
    if (metres < 1e3) return std::format("{:.0f} m", metres);
    if (metres < 1e4) return std::format("{:.1f} km", metres / 1e3);
    if (metres < 1e6) return std::format("{:.0f} km", metres / 1e3);
    if (metres < 1e9) return std::format("{:.0f} thousand km", metres / 1e6);
    return std::format("{:.1f} million km", metres / 1e9);
}
std::string how_fast(double speed)
{
    constexpr double kLight = 299792458;
    if (speed < 1e4) return std::format("{:.0f} m/s", speed);
    if (speed < 0.1 * kLight) return std::format("{:.0f} km/s", speed / 1e3);
    return std::format("{:.1f} times light", speed / kLight);
}
std::string capitals(std::string words)
{
    std::ranges::transform(words, words.begin(), [](char c) { return c >= 'a' && c <= 'z' ? static_cast<char>(c - 32) : c; });
    return words;
}

// book-begin: letters
// A size in ImGui is from the highest to the lowest letter; ours is that of a typesetter, as in the drafts. The one is so many times the other (ui_face_scale).
float Pen::width(const std::string& words, float high, UiFace face) const { return ui_face(face)->CalcTextSizeA(unit(high) * ui_face_scale(), 1e9f, 0, words.c_str()).x; }

void Pen::text(glm::vec2 m, float high, ImU32 c, const std::string& words, float align, UiFace face)
{
    ImFont* font = ui_face(face);
    const float pixels = unit(high) * ui_face_scale();
    const ImVec2 wide = font->CalcTextSizeA(pixels, 1e9f, 0, words.c_str()), to = {std::round(m.x - wide.x * align), std::round(m.y - wide.y * 0.5f)};
    list.AddText(font, pixels, {to.x + thin(), to.y + thin()}, faded(IM_COL32(0, 0, 0, 170), static_cast<float>(c >> IM_COL32_A_SHIFT) / 255), words.c_str());
    list.AddText(font, pixels, to, c, words.c_str());
    if (!pen_words || words.empty()) return;
    const float a = m.x - wide.x * align, b = a + wide.x, half = 0.35f * unit(high);
    pen_words->push_back({words, {{a, m.y - half}, {b, m.y - half}, {b, m.y + 1.3f * half}, {a, m.y + 1.3f * half}}, unit(high)});
}
void Pen::spaced(glm::vec2 m, float high, ImU32 c, const std::string& words, float gap, UiFace face)
{
    for (const char letter : words) text(m, high, c, std::string(1, letter), 0, face), m.x += width(std::string(1, letter), high, face) + unit(gap);
}
std::vector<std::string> Pen::wrapped(const std::string& words, float high, float room, UiFace face) const
{
    std::vector<std::string> lines(1);
    for (size_t i = 0; i < words.size();) {
        const size_t end = std::min(words.find(' ', i), words.size());
        const std::string word = words.substr(i, end - i), next = lines.back().empty() ? word : lines.back() + " " + word;
        if (!lines.back().empty() && width(next, high, face) > room) lines.push_back(word);
        else lines.back() = next;
        i = end + 1;
    }
    return lines;
}
// book-end: letters

void Pen::banner(glm::vec2 m, float high, ImU32 c, const std::string& words, UiFace face)
{
    const float half = 0.5f * width(words, high, face) + unit(0.05f), up = unit(high) * 0.82f, share = static_cast<float>(c >> IM_COL32_A_SHIFT) / 255;
    const ImU32 dark = faded(IM_COL32(5, 12, 20, 165), share), none = IM_COL32(5, 12, 20, 0);
    list.AddRectFilledMultiColor({m.x - half, m.y - up}, {m.x, m.y + up}, none, dark, dark, none);
    list.AddRectFilledMultiColor({m.x, m.y - up}, {m.x + half, m.y + up}, dark, none, none, dark);
    text(m, high, c, words, 0.5f, face);
}

void Pen::shade(glm::vec2 a, glm::vec2 b)
{
    const float soft = std::min(unit(0.022f), 0.5f * std::min(b.x - a.x, b.y - a.y));
    constexpr ImU32 dark = IM_COL32(5, 12, 20, 128), none = IM_COL32(5, 12, 20, 0);
    const glm::vec2 c = a + soft, d = b - soft;
    list.AddRectFilled(at(c), at(d), dark);
    list.AddRectFilledMultiColor({c.x, a.y}, {d.x, c.y}, none, none, dark, dark), list.AddRectFilledMultiColor({c.x, d.y}, {d.x, b.y}, dark, dark, none, none);
    list.AddRectFilledMultiColor({a.x, c.y}, {c.x, d.y}, none, dark, dark, none), list.AddRectFilledMultiColor({d.x, c.y}, {b.x, d.y}, dark, none, none, dark);
    list.AddRectFilledMultiColor({a.x, a.y}, {c.x, c.y}, none, none, dark, none), list.AddRectFilledMultiColor({d.x, a.y}, {b.x, c.y}, none, none, none, dark);
    list.AddRectFilledMultiColor({a.x, d.y}, {c.x, b.y}, none, dark, none, none), list.AddRectFilledMultiColor({d.x, d.y}, {b.x, b.y}, dark, none, none, none);
}

void Pen::corners(glm::vec2 m, float r, ImU32 c, float thick)
{
    const float l = std::min(r * 0.45f, unit(0.052f));
    for (const glm::vec2 s : {glm::vec2(-1, -1), glm::vec2(1, -1), glm::vec2(1, 1), glm::vec2(-1, 1)}) {
        line(m + s * r, m + s * r - glm::vec2(s.x * l, 0), c, thick);
        line(m + s * r, m + s * r - glm::vec2(0, s.y * l), c, thick);
    }
}

// book-begin: glass
void Pen::panel(glm::vec2 a, glm::vec2 b, float share, float cut, ImU32 edge)
{
    const float k = unit(cut);
    const ImVec2 shape[] = {at(a), {b.x - k, a.y}, {b.x, a.y + k}, at(b), {a.x + k, b.y}, {a.x, b.y - k}};
    list.AddConvexPolyFilled(shape, 6, faded(IM_COL32(8, 20, 33, 244), share));
    list.AddPolyline(shape, 6, faded(edge, 0.42f * share), ImDrawFlags_Closed, thin());
    // Light that catches in its upper edge.
    list.AddRectFilledMultiColor({a.x + thin(), a.y + thin()}, {b.x - k, a.y + unit(0.030f)}, faded(edge, 0.10f * share), faded(edge, 0.03f * share), faded(edge, 0), faded(edge, 0));
}
void Pen::tint(glm::vec2 a, glm::vec2 b, float cut, ImU32 c)
{
    const float k = unit(cut);
    const ImVec2 shape[] = {at(a), {b.x - k, a.y}, {b.x, a.y + k}, at(b), {a.x + k, b.y}, {a.x, b.y - k}};
    list.AddConvexPolyFilled(shape, 6, c);
}
void Pen::row(glm::vec2 a, glm::vec2 b, bool chosen, bool lit)
{
    const ImU32 c = chosen ? kAmber : kCyan, full = faded(c, chosen ? 0.28f : lit ? 0.16f : 0.09f), faint = faded(c, chosen ? 0.06f : lit ? 0.12f : 0.07f);
    list.AddRectFilledMultiColor(at(a), at(b), full, faint, faint, full);
    list.AddRectFilled(at(a), {a.x + unit(0.0045f), b.y}, faded(c, chosen ? 1.0f : 0.42f));
}
// book-end: glass

float Pen::key(glm::vec2 m, const std::string& name, float high)
{
    const float wide = std::max(width(name, high) + unit(0.018f), unit(0.026f)), half = unit(high) * 0.66f;
    list.AddRectFilled({m.x, m.y - half}, {m.x + wide, m.y + half}, faded(kCyan, 0.10f), unit(0.004f));
    list.AddRect({m.x, m.y - half}, {m.x + wide, m.y + half}, IM_COL32(91, 138, 166, 255), unit(0.004f), 0, thin());
    text({m.x + wide / 2, m.y}, high, kPlain, name);
    return m.x + wide;
}
void Pen::button(glm::vec2 a, glm::vec2 b, const std::string& words, bool first, bool lit)
{
    const float k = unit(0.016f);
    const ImVec2 shape[] = {at(a), {b.x - k, a.y}, {b.x, a.y + k}, at(b), {a.x + k, b.y}, {a.x, b.y - k}};
    list.AddConvexPolyFilled(shape, 6, first ? lit ? kPale : kAmber : faded(kCyan, lit ? 0.34f : 0.14f));
    if (!first) list.AddPolyline(shape, 6, faded(kCyan, 0.7f), ImDrawFlags_Closed, thin());
    ImFont* font = ui_face(UiFace::Bold);
    const float pixels = unit(0.0285f) * ui_face_scale();
    const ImVec2 wide = font->CalcTextSizeA(pixels, 1e9f, 0, words.c_str());
    list.AddText(font, pixels, {(a.x + b.x - wide.x) / 2, (a.y + b.y - wide.y) / 2}, first ? IM_COL32(27, 18, 4, 255) : kPlain, words.c_str());
}
void Pen::bar(glm::vec2 a, glm::vec2 wide, float share, ImU32 c)
{
    const float lean = wide.y * 0.45f, x = a.x + wide.x * std::clamp(share, 0.0f, 1.0f);
    const auto piece = [&](float from, float to, ImU32 colour) { list.AddQuadFilled({from + lean, a.y}, {to + lean, a.y}, {to - lean, a.y + wide.y}, {from - lean, a.y + wide.y}, colour); };
    piece(a.x, a.x + wide.x, IM_COL32(8, 20, 32, 205));
    if (x > a.x + 1) piece(a.x, x, c);
    list.AddQuad({a.x + lean, a.y}, {a.x + wide.x + lean, a.y}, {a.x + wide.x - lean, a.y + wide.y}, {a.x - lean, a.y + wide.y}, faded(kCyan, 0.45f), thin());
}

void Pen::charges(glm::vec2 from, float high, float have, int most, bool burning)
{
    const float step = high * 0.95f, half = high / 2, thick = high * 0.42f;
    for (int i = 0; i < most; ++i) {
        const float full = std::clamp(have - static_cast<float>(i), 0.0f, 1.0f), x = from.x + step * static_cast<float>(i);
        // The one that is being stored grows from its tail, and is not bright before it can be used.
        const ImU32 c = full >= 1 ? (burning ? kAmber : kCyan) : faded(kCyan, 0.55f);
        const auto chevron = [&](float share, ImU32 colour) {
            if (share <= 0) return;
            const float in = half * share;
            for (const float s : {-1.0f, 1.0f}) {
                const glm::vec2 a = {x, from.y + half + s * half}, b = {x + half * share, a.y - s * in}, w = {thick, 0};
                list.AddQuadFilled(at(a), at(a + w), at(b + w), at(b), colour);
            }
        };
        chevron(1, faded(kCyan, 0.16f)), chevron(full, c);
    }
}

void Pen::powers(glm::vec2 from, glm::vec2 size, const float (&units)[3], float letters, float lit, int to)
{
    constexpr const char* kNames[] = {"ENG", "WEP", "SHD"};
    constexpr ImU32 kColours[] = {IM_COL32(111, 224, 168, 255), IM_COL32(255, 181, 71, 255), IM_COL32(94, 196, 255, 255)};
    const float each = size.x / 3, wide = each * 0.62f, down = unit(letters) * 1.05f, high = (size.y - down) / 4;
    for (int i = 0; i < 3; ++i) {
        const float x = from.x + each * static_cast<float>(i) + (each - wide) / 2, strong = i + 1 == to || to == 4 ? 0.85f + 0.15f * lit : 0.85f;
        for (int k = 0; k < 4; ++k) {
            const float y = from.y + size.y - down - high * static_cast<float>(k + 1), full = std::clamp(units[i] - static_cast<float>(k), 0.0f, 1.0f);
            list.AddRectFilled(at({x, y}), at({x + wide, y + high * 0.72f}), faded(kColours[i], 0.13f));
            if (full > 0) list.AddRectFilled(at({x, y}), at({x + wide * full, y + high * 0.72f}), faded(kColours[i], strong));
        }
        text({x + wide / 2, from.y + size.y - unit(letters) * 0.42f}, letters, units[i] > 2.01f ? kPlain : kSoft, kNames[i]);
    }
}

void Pen::icon(glm::vec2 m, float r, char what, ImU32 c)
{
    const float w = 1.7f * thin();
    const auto path = [&](std::initializer_list<glm::vec2> points, bool closed) {
        list.PathClear();
        for (const glm::vec2 p : points) list.PathLineTo(at(m + p * r));
        list.PathStroke(c, closed ? ImDrawFlags_Closed : 0, w);
    };
    switch (what) {
    case 'h': case 'w': path({{-0.75f, -0.42f}, {0, -0.84f}, {0.75f, -0.42f}, {0.75f, 0.42f}, {0, 0.84f}, {-0.75f, 0.42f}}, true), path({{-0.75f, -0.42f}, {0, 0}, {0.75f, -0.42f}}, false), path({{0, 0}, {0, 0.84f}}, false); break;
    case 'p': case 'g': list.AddCircle(at(m + glm::vec2(0, -0.38f) * r), 0.38f * r, c, 0, w), list.PathClear(), list.PathArcTo(at(m + glm::vec2(0, 0.85f) * r), 0.68f * r, 3.14159f, 6.28318f, 20), list.PathStroke(c, 0, w); break;
    case 'r': list.AddCircle(at(m), 0.62f * r, c, 0, w); for (const glm::vec2 d : {glm::vec2(1, 0), glm::vec2(-1, 0), glm::vec2(0, 1), glm::vec2(0, -1)}) path({d * 0.36f, d * 0.95f}, false); break;
    case 'n': path({{-0.85f, 0.8f}, {-0.45f, -0.7f}, {-0.05f, -0.15f}, {0.35f, -0.85f}, {0.85f, 0.8f}}, true), path({{-0.2f, 0.8f}, {-0.2f, 0.35f}, {0.2f, 0.35f}, {0.2f, 0.8f}}, false); break;
    case 's': path({{-0.85f, 0}, {-0.4f, -0.45f}, {0.4f, -0.45f}, {0.85f, 0}, {0.4f, 0.45f}, {-0.4f, 0.45f}}, true), path({{-0.75f, 0.75f}, {0.75f, -0.75f}}, false); break;
    case 'f': list.AddCircle(at(m), 0.42f * r, c, 0, w); for (int i = 0; i < 8; ++i) { const float a = 0.785398f * static_cast<float>(i); path({glm::vec2(std::cos(a), std::sin(a)) * 0.55f, glm::vec2(std::cos(a), std::sin(a)) * 0.9f}, false); } break;
    case 'l': path({{0.1f, -0.75f}, {-0.75f, -0.75f}, {-0.75f, 0.75f}, {0.1f, 0.75f}}, false), path({{-0.2f, 0}, {0.85f, 0}}, false), path({{0.5f, -0.35f}, {0.85f, 0}, {0.5f, 0.35f}}, false); break;
    default: break;
    }
}
