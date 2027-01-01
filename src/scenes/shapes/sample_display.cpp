#include "scenes/shapes/sample_display.h"

#include "base/ui.h"

#include <iterator>

namespace {

// Measures as in the drafts (docs/superpowers/research/ui-2027-01-01), which are 1440 lines high, and the colours of the first one.
constexpr ImU32 kTitle = IM_COL32(255, 255, 255, 255), kValue = IM_COL32(223, 246, 255, 255), kText = IM_COL32(185, 233, 255, 255), kLabel = IM_COL32(147, 205, 232, 255);
constexpr ImU32 kInk = IM_COL32(4, 18, 27, 255), kDanger = IM_COL32(255, 107, 87, 255), kGoal = IM_COL32(255, 184, 77, 255);
constexpr ImU32 blue(int opaque) { return IM_COL32(127, 216, 255, opaque); }

struct Sheet {
    ImDrawList& list;
    float line;         // of 1440
    ImVec2 at(float x, float y) const { return {x * line, y * line}; }
    void words(float x, float y, float size, ImU32 color, const char* text, UiFace face = UiFace::SairaMedium) const
    {
        list.AddText(ui_face(face), size * line * ui_face_measures(face).size, at(x, y), color, text);
    }
    void box(float x, float y, float w, float h, ImU32 color) const { list.AddRectFilled(at(x, y), at(x + w, y + h), color); }
    void corner(float x, float y, float right, float down, ImU32 color) const
    {
        const ImVec2 bend[] = {at(x + right, y), at(x, y), at(x, y + down)};
        list.AddPolyline(bend, 3, color, 4 * line);
    }
};

}   // namespace

void sample_display(ImDrawList& list, ImVec2 size, ImTextureID behind, bool whole)
{
    const Sheet s = {list, size.y / 1440};
    const float wide = size.x / s.line;         // in lines
    // The screen: at the left two thirds, so that the picture itself is still seen beside it; or all of it.
    const float right = whole ? wide : wide * 0.66f;
    if (behind) list.AddImage(behind, {0, 0}, s.at(right, 1440), {0, 0}, {right / wide, 1}, IM_COL32(165, 165, 165, 255));
    s.box(0, 0, right, 1440, IM_COL32(2, 8, 13, behind ? 184 : 235));

    s.words(120, 130, 84, kTitle, "TRADE");
    s.words(420, 160, 42, kText, "Kestrel, port");
    s.box(120, 232, right - 240, 2, blue(70));
    s.words(120, 262, 24, kLabel, "KESTREL WANTS", UiFace::SairaBroadBold);
    const char* const rows[][2] = {{"Plates", "117"}, {"Fuel", "82"}, {"Lance", "6,960"}, {"Scatter gun", "3,100"}};
    for (int i = 0; i < static_cast<int>(std::size(rows)); ++i) {
        const float y = 320 + 96 * static_cast<float>(i);
        const bool chosen = i == 2;
        if (chosen) s.box(120, y, right - 240, 88, IM_COL32(235, 248, 255, 255));
        else s.box(120, y, right - 240, 88, blue(i == 0 ? 50 : 19));
        s.words(160, y + 16, 40, chosen ? kInk : kText, rows[i][0], chosen ? UiFace::SairaBroadBold : UiFace::SairaMedium);
        s.words(right - 290, y + 10, 50, chosen ? kInk : kValue, rows[i][1], chosen ? UiFace::SairaBroadBold : UiFace::SairaMedium);
    }
    // A limit: what is used, and one that is nearly reached.
    s.words(120, 740, 24, kLabel, "ENERGY", UiFace::SairaBroadBold);
    s.words(120, 770, 64, kValue, "34");
    s.words(200, 794, 34, kLabel, "of 40");
    s.box(120, 850, 420, 12, blue(46)), s.box(120, 850, 330, 12, blue(255));
    s.words(620, 740, 24, kLabel, "HEAT", UiFace::SairaBroadBold);
    s.words(620, 770, 64, kDanger, "29");
    s.words(700, 794, 34, kLabel, "of 30");
    s.box(620, 850, 420, 12, blue(46)), s.box(620, 850, 300, 12, blue(255)), s.box(920, 850, 100, 12, kDanger);
    s.words(120, 920, 32, kText, "Hold the trigger for a second, then one huge hit.");
    s.words(120, 966, 32, kText, "After three it has to cool down.");
    s.box(right - 620, 1250, 500, 92, kGoal);
    s.words(right - 560, 1268, 42, kInk, "Buy and fit  6,960", UiFace::SairaBroadBold);

    if (whole) return;

    // Marks over the open picture, as in flight.
    const float x = wide * 0.72f, y = 500, w = wide * 0.16f, h = 260;
    s.corner(x, y, 34, 34, kTitle), s.corner(x + w, y, -34, 34, kTitle), s.corner(x, y + h, 34, -34, kTitle), s.corner(x + w, y + h, -34, -34, kTitle);
    s.words(x + w + 18, y - 8, 42, kTitle, "Vargo"), s.words(x + w + 18, y + 44, 56, kValue, "640 m");
    s.box(x, y + h + 30, w, 6, blue(60)), s.box(x, y + h + 30, w * 0.3f, 6, kValue);
    list.AddCircle(s.at(x - 120, y + 120), 40 * s.line, kTitle, 48, 5 * s.line);
    list.AddLine(s.at(x + w / 2, 200), s.at(x + w / 2, y - 60), blue(255), 3 * s.line);
    s.words(x, 130, 38, kDanger, "Missile coming"), s.words(x + w * 0.9f, 110, 96, kDanger, "4");
    list.AddNgonFilled(s.at(x - 30, 156), 14 * s.line, kDanger, 4);
}
