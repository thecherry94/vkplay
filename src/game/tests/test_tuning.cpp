// The file of numbers: what stands in it, and what happens while somebody writes nonsense into it.
#include "base/platform.h"
#include "game/sim/tuning.h"
#include "game/sim/world.h"
#include "game/tests/check.h"

#include <fstream>
#include <string>
#include <vector>

namespace {

const std::filesystem::path g_committed = std::filesystem::path(VKPLAY_SOURCE_ASSETS) / "game" / "tuning.txt";

std::string text_of(const std::filesystem::path& file)
{
    std::vector<uint8_t> bytes;
    CHECK(read_file(file, bytes), "%s is not there", path_text(file).c_str());
    return {bytes.begin(), bytes.end()};
}

std::string replaced(std::string text, const std::string& what, const std::string& with)
{
    const size_t at = text.find(what);
    CHECK(at != std::string::npos, "the file does not say '%s'", what.c_str());
    return at == std::string::npos ? text : text.replace(at, what.size(), with);
}

int line_of(const std::string& text, const std::string& what)
{
    int line = 1;
    for (size_t i = 0, end = text.find(what); i < end && i < text.size(); ++i) line += text[i] == '\n';
    return line;
}

void as_designed()
{
    Tuning t;
    const std::string wrong = tuning_read(text_of(g_committed), t);
    CHECK(wrong.empty(), "%s", wrong.c_str());
    const auto same = [](const ShipNumbers& n, float length, float speed, float boost, float turning, float full_after) {
        return n.length == length && n.speed == speed && n.boost == boost && n.turning == turning && n.full_after == full_after;
    };
    CHECK(same(t.ships[static_cast<int>(ShipKind::Fighter)], 18, 180, 400, 90, 1.5f), "the design's table for fighters");
    CHECK(same(t.ships[static_cast<int>(ShipKind::Light)], 18, 160, 340, 90, 1.5f), "light enemies are a little slower than fighters, or nobody catches them (Philipp, 2026-12-28: \"hard to hit in a frustrating way\")");
    CHECK(same(t.ships[static_cast<int>(ShipKind::Heavy)], 35, 120, 220, 45, 3), "the design's table for heavy ships");

    Tuning again;
    const std::string back = tuning_read(tuning_text(t), again);
    CHECK(back.empty() && again == t, "written and read again it is the same: %s", back.c_str());
    // On Windows an editor may end its lines in another way.
    std::string windows;
    for (const char c : text_of(g_committed)) c == '\n' ? windows += "\r\n" : windows += c;
    again = {};
    CHECK(tuning_read(windows, again).empty() && again == t, "with the line ends of Windows");
}

void nonsense()
{
    const std::string good = text_of(g_committed);
    Tuning before;
    CHECK(tuning_read(good, before).empty(), "the committed file is good");
    before.ships[0].speed = 123;                       // to be told from the file's
    const auto refused = [&](const std::string& text, int line, const char* why) {
        Tuning t = before;
        const std::string wrong = tuning_read(text, t);
        CHECK(wrong.find("line " + std::to_string(line) + ":") == 0, "%s: '%s' instead of line %d", why, wrong.c_str(), line);
        CHECK(t == before, "%s: the numbers before stay", why);
    };
    const int speed = line_of(good, "fighter.speed 180"), last = line_of(good, "no such words");
    refused(replaced(good, "fighter.speed 180", "fighter.sped 180"), speed, "an unknown name");
    refused(replaced(good, "fighter.speed 180", "fighter.speed    "), speed, "no number");
    refused(replaced(good, "fighter.speed 180", "fighter.speed nan"), speed, "nan");
    refused(replaced(good, "fighter.speed 180", "fighter.speed inf"), speed, "inf");
    refused(replaced(good, "fighter.speed 180", "fighter.speed -180"), speed, "below its limits");
    refused(replaced(good, "fighter.speed 180", "fighter.speed 1e9"), speed, "beyond its limits");
    refused(replaced(good, "fighter.speed 180", "fighter.speed 1e999"), speed, "more than a number can be");
    refused(replaced(good, "fighter.speed 180", "fighter.speed 180m"), speed, "something behind the number");
    refused(replaced(good, "fighter.speed 180", "fighter.speed 180 200"), speed, "two numbers");
    refused(replaced(good, "fighter.speed 180", "fighter.speed 180\nfighter.speed 190"), speed + 1, "the same twice");
    refused(replaced(good, "fighter.speed 180", ""), last, "a name that is missing is noticed at the end");
    refused("", 1, "an empty file");
    refused(std::string(3, '\0'), 1, "zeros");

    // Saved half, at whatever byte: either refused, or nothing was lost but words.
    const size_t last_line = good.rfind('\n', good.size() - 2);
    Tuning full;
    tuning_read(good, full);
    for (size_t cut = 0; cut < good.size(); ++cut) {
        Tuning t = before;
        const bool taken = tuning_read(std::string_view(good).substr(0, cut), t).empty();
        CHECK(taken ? t == full : t == before, "cut after %zu bytes", cut);
        CHECK(!taken || cut > last_line, "cut after %zu bytes, and taken for a whole file", cut);
    }
}

void followed()
{
    const std::filesystem::path path = "followed_tuning.txt";
    const std::string good = text_of(g_committed);
    int written = 0;
    const auto write = [&](const std::string& text) {
        std::ofstream(path, std::ios::binary) << text;
        // Two changes within one tick of the disk's clock would look like one.
        std::filesystem::last_write_time(path, std::filesystem::file_time_type::clock::now() + std::chrono::seconds(++written));
    };
    std::filesystem::remove(path);
    TuningFile file = {path};
    Tuning t;
    const auto look = [&] { file.next = {}; return tuning_follow(file, t); };
    CHECK(!look(), "no file, no numbers");
    write(good);
    CHECK(look() && t.ships[0].speed == 180, "the first look reads it");
    CHECK(!look(), "nobody has changed it");
    write(replaced(good, "fighter.speed 180", "fighter.speed 200"));
    CHECK(!tuning_follow(file, t) && t.ships[0].speed == 180, "it looks only once a second");
    CHECK(look() && t.ships[0].speed == 200, "now it does");
    write(replaced(good, "fighter.speed 180", "fighter.speed 20000"));
    CHECK(!look() && t.ships[0].speed == 200, "the last good numbers stay");
    write(good.substr(0, good.size() / 2));
    CHECK(!look() && t.ships[0].speed == 200, "also when it is half written");
    write(good);
    CHECK(look() && t.ships[0].speed == 180, "and a good one is taken again");
    std::filesystem::remove(path);
    CHECK(!look() && t.ships[0].speed == 180, "gone: the numbers stay");
}

}   // namespace

int main()
{
    as_designed();
    nonsense();
    followed();
    return all_checked("tuning");
}
