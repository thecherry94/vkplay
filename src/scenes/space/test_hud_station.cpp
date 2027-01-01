// The screen of a station, its radio and its talks, as they are drawn: in every look, in every shape of a picture, with the longest words and with nothing in a list. No words lie over other words, all of them are in the picture and large
// enough to be read from a chair, and a click on whatever can be clicked finds exactly that.
//
//   test_hud_station [break]       break: a name is moved on purpose, and the test has to notice
#include "base/ui_on_cpu.h"
#include "scenes/space/hud_samples.h"
#include "scenes/space/pen.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <set>
#include <string>
#include <string_view>

using glm::vec2;

namespace {

int g_failures = 0;
void expect(bool ok, const std::string& what)
{
    if (ok) return;
    ++g_failures;
    if (g_failures <= 60) std::printf("FAIL %s\n", what.c_str());
}

constexpr float kLeast = px(22);                // nothing at all is smaller than a label may be
constexpr glm::ivec2 kSizes[] = {{2560, 1440}, {1280, 720}, {3440, 1440}, {1920, 1200}, {1024, 768}};
constexpr const char* kOfStation[] = {"home", "trade", "sell", "bring", "rest", "full", "far", "home_far", "jobs", "his", "bar", "hangar", "leave", "radio", "civil", "talk", "berth"};
constexpr const char* kHow[] = {"plain", "long", "empty"};

std::vector<PenWords> written(const HudFacts& f, vec2 size)
{
    std::vector<PenWords> out;
    ImGui::NewFrame();
    pen_words = &out;
    // Of what one sees in flight only what is tested here: the rest belongs to somebody else's test.
    if (f.desk.on) hud_draw(f, *ImGui::GetBackgroundDrawList(), size);
    else { Pen pen{*ImGui::GetBackgroundDrawList(), size, glm::mat4(1)}; hud_talk(f, pen), hud_radio(f, pen); }
    pen_words = nullptr;
    ImGui::EndFrame();
    return out;
}

void words_stand_apart(const std::vector<PenWords>& all, vec2 size, const std::string& where)
{
    for (size_t i = 0; i < all.size(); ++i) {
        const PenWords& a = all[i];
        const auto& [a0, a1, a2, a3] = a.corners;
        expect(a0.x >= 0 && a0.y >= 0 && a2.x <= size.x + 0.5f && a2.y <= size.y + 0.5f, where + ": \"" + a.words + "\" leaves the picture");
        expect(a.high >= kLeast * std::min(size.y, size.x * 9 / 16) - 0.01f, where + ": \"" + a.words + "\" is only " + std::to_string(a.high * 1440 / size.y) + " high");
        for (size_t k = i + 1; k < all.size(); ++k) {
            const PenWords& b = all[k];
            const vec2 over = glm::min(a2, b.corners[2]) - glm::max(a0, b.corners[0]);
            expect(over.x <= 1 || over.y <= 1, where + ": \"" + a.words + "\" lies over \"" + b.words + "\"");
        }
    }
}

// Looks for everything that can be hit, in a fine net, and then clicks on the words that stand there.
struct Found { std::set<int> cards, rows, buttons, tonnes, amounts; bool back = false; };
Found clicked(const HudFacts::Desk& d, vec2 size, const std::string& where)
{
    Found out;
    const float step = size.y / 180;
    for (float y = step * 0.5f; y < size.y; y += step) for (float x = step * 0.5f; x < size.x; x += step) {
        const DeskAt at = desk_at(d, size, {x, y});
        out.cards.insert(at.card), out.rows.insert(at.row), out.buttons.insert(at.button), out.tonnes.insert(at.tonnes), out.amounts.insert(at.amount), out.back |= at.back;
        expect((at.card >= 0) + (at.row >= 0) + (at.button != 0) + (at.tonnes > 0) + (at.amount != 0) + at.back <= 1, where + ": two things under one pointer");
    }
    for (std::set<int>* s : {&out.cards, &out.rows}) s->erase(-1);
    for (std::set<int>* s : {&out.buttons, &out.tonnes, &out.amounts}) s->erase(0);
    return out;
}
void clicks_find(const HudFacts& f, const std::vector<PenWords>& all, vec2 size, const std::string& where)
{
    const HudFacts::Desk& d = f.desk;
    const Found found = clicked(d, size, where);
    // From its first letter to its last: words that are wider than their button find nothing at their ends.
    const auto find = [&](std::string_view words, const auto& fits) {
        for (const PenWords& w : all) if (w.words == words && fits(desk_at(d, size, w.corners[0])) && fits(desk_at(d, size, (w.corners[0] + w.corners[2]) * 0.5f)) && fits(desk_at(d, size, w.corners[2]))) return true;
        return false;
    };
    if (d.home) {
        for (size_t i = 0; i < d.seen.cards.size(); ++i) {
            const auto fits = [&](const DeskAt& at) { return at.card == static_cast<int>(i); };
            expect(found.cards.contains(static_cast<int>(i)) && find(d.seen.cards[i].first, fits) && find(d.seen.cards[i].second, fits), where + ": the card " + d.seen.cards[i].first);
        }
        return expect(!found.back && found.rows.empty() && found.buttons.empty(), where + ": only cards");
    }
    expect(found.back && find("back", [](const DeskAt& at) { return at.back; }), where + ": the way back");
    // The names of rows: the chosen one is written twice, in the list and above all about it.
    for (const int row : found.rows) expect(find(d.seen.rows[static_cast<size_t>(row)].about.title, [&](const DeskAt& at) { return at.row == row; }), where + ": row " + d.seen.rows[static_cast<size_t>(row)].about.title);
    if (d.seen.rows.empty()) return expect(found.rows.empty() && found.buttons.empty(), where + ": nothing to press");
    const int last = static_cast<int>(d.seen.rows.size()) - 1;
    expect(found.rows.contains(d.row) && found.rows.contains(std::min(d.row + 1, last)), where + ": the chosen row and the next are to be seen");
    const DeskRow& row = d.seen.rows[static_cast<size_t>(d.row)];
    expect(found.buttons.contains(1) == !row.more.empty() && (row.more.empty() || find(row.more, [](const DeskAt& at) { return at.button == 1; })), where + ": the button " + row.more);
    expect(found.buttons.contains(-1) == !row.less.empty() && (row.less.empty() || find(row.less, [](const DeskAt& at) { return at.button == -1; })), where + ": the other button " + row.less);
    if (!row.no.empty()) {                      // a button that cannot be pressed has to hold its words as well
        HudFacts::Desk could = d;
        could.seen.rows[static_cast<size_t>(d.row)].more = row.no;
        expect(std::ranges::any_of(all, [&](const PenWords& w) { return w.words == row.no && desk_at(could, size, w.corners[0]).button == 1 && desk_at(could, size, w.corners[2]).button == 1; }), where + ": too long for a button: " + row.no);
    }
    const int goes = row.ware ? row.ware->goes : 0;
    expect(goes == 0 ? found.tonnes.empty() : *found.tonnes.begin() == 1 && *found.tonnes.rbegin() == goes && found.tonnes.size() > static_cast<size_t>(std::min(goes, 30)) / 2, where + ": so many tonnes can be pointed at");
    expect(goes == 0 || look().kind == LookKind::Ice ? found.amounts.empty() : found.amounts == std::set<int>{-1, 1} && find("A", [](const DeskAt& at) { return at.amount == -1; }) && find("D", [](const DeskAt& at) { return at.amount == 1; }), where + ": the keys for more and fewer");
}

// The head of a screen ends where a page begins, and the way back lies where it is drawn.
void head_and_page()
{
    ImGui::NewFrame();
    for (const bool back : {false, true}) {
        Pen pen{*ImGui::GetBackgroundDrawList(), {2560, 1440}, glm::mat4(1)};
        expect(pen.head({.name = "Trade", .about = "Kestrel", .note = "port", .sign = "kestrel", .has = {{"Credits", "1"}}, .back = back}) == head_ends_at(pen.size, back), "the head ends where it says");
    }
    ImGui::EndFrame();
}

// Every row of every page, one after the other.
void every_row(vec2 size)
{
    for (const char* const name : {"trade", "jobs", "his", "bar", "hangar", "leave"})
        for (const HudSample how : {HudSample::Plain, HudSample::Long}) {
            HudFacts f = hud_sample(name, how);
            for (f.desk.row = 0; f.desk.row < static_cast<int>(f.desk.seen.rows.size()); ++f.desk.row) {
                const std::string where = std::string(look().name) + ", " + name + ", " + kHow[static_cast<size_t>(how)] + ", row " + std::to_string(f.desk.row);
                const std::vector<PenWords> all = written(f, size);
                words_stand_apart(all, size, where), clicks_find(f, all, size, where);
            }
        }
}

}   // namespace

int main(int many, char** args)
{
    const bool breaks = many > 1 && std::string_view(args[1]) == "break";
    size_t screens = 0, words = 0;
    for (const glm::ivec2 size : kSizes) {
        ui_on_cpu_begin(vec2(size), std::filesystem::path(args[0]).parent_path() / "fonts");
        for (int k = 0; k < static_cast<int>(LookKind::kCount); ++k) {
            look_use(static_cast<LookKind>(k));
            if (size == kSizes[0]) head_and_page();
            for (const char* const name : kOfStation) {
                expect(std::ranges::count(hud_sample_names(), name) == 1, std::string("there is no sample ") + name);
                for (const HudSample how : {HudSample::Plain, HudSample::Long, HudSample::Empty}) {
                    HudFacts f = hud_sample(name, how);
                    std::vector<PenWords> all = written(f, vec2(size));
                    const std::string where = std::string(look().name) + ", " + name + ", " + kHow[static_cast<size_t>(how)] + ", " + std::to_string(size.x) + "x" + std::to_string(size.y);
                    if (breaks && !all.empty()) for (glm::vec2& c : all.back().corners) c += all.front().corners[0] - all.back().corners[0];
                    ++screens, words += all.size();
                    expect(all.size() > 1, where + ": nothing is written");
                    words_stand_apart(all, vec2(size), where);
                    if (f.desk.on && !breaks) clicks_find(f, all, vec2(size), where);
                }
            }
            if (size == kSizes[0] && !breaks) every_row(vec2(size));
        }
        ImGui::DestroyContext();
    }
    std::printf("%zu screens with %zu pieces of writing, %d faults\n", screens, words, g_failures);
    if (breaks) return g_failures > 0 ? 0 : 1;
    return g_failures ? 1 : 0;
}
