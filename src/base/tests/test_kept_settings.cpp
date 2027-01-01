// What somebody has chosen: kept, found again, and never believed.
#include "base/kept_settings.h"

#include <cstdio>
#include <fstream>

static int g_wrong = 0;
static void expect(bool is, const char* what) { if (!is) std::printf("WRONG: %s\n", what), ++g_wrong; }

int main()
{
    const std::filesystem::path file = std::filesystem::current_path() / "kept" / "settings.txt";
    std::filesystem::remove_all(file.parent_path());
    KeptSettings a = kept_settings_read(file);
    expect(a.all.empty() && a.number("look", 1, 2) == 1, "without a file, what the program would choose");
    a.keep("look", "2"), a.keep("sharpness", "0");
    expect(kept_settings_read(file).number("look", 0, 2) == 2 && kept_settings_read(file).all.size() == 2, "what was kept is found again");
    const auto then = std::filesystem::last_write_time(file);
    a.keep("look", "2");
    expect(std::filesystem::last_write_time(file) == then, "the same again is not written");
    a.keep("look", "two words"), a.keep("", "1"), a.keep("x#", "1");
    expect(kept_settings_read(file).all.size() == 2, "what would not come back is not written");
    { std::ofstream(file, std::ios::binary) << "look 7\nlook\nsharpness 1 2\n\xff\xfe 3\n# a word\nfine 1 # and why\n"; }
    const KeptSettings b = kept_settings_read(file);
    expect(b.all.size() == 2 && b.number("look", 1, 2) == 1 && b.number("fine", 0, 9) == 1, "a damaged file: what can be understood, within its limits");
    KeptSettings none;
    none.keep("look", "1");
    expect(none.number("look", 0, 2) == 1, "without a file it is kept as long as the program runs");
    if (!g_wrong) std::puts("ok");
    return g_wrong ? 1 : 0;
}
