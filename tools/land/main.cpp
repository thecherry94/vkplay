// Writes the scene "open land": a meadow in June, a lime tree, a valley and hills. Its plan is in land.h.
//   make_land trial "<form>" <dir>     a trial (trial.cpp): the same plants in one of several forms
#include "land.h"

#include <cstdio>
#include <string>

namespace land {
void materials();
bool write_pictures(const std::filesystem::path& out);
}

int main(int argc, char** argv)
{
    if (argc != 4 || std::string(argv[1]) != "trial") {
        std::printf("usage: make_land trial \"leaves six|two|card|boughs|few\"|\"meadow 1|2|4|8|thin|one\" <dir>\n");
        return 2;
    }
    const std::filesystem::path dir = argv[3];
    std::error_code error;
    std::filesystem::create_directories(dir / "textures", error);
    if (error) {
        std::printf("cannot use the folder %s\n", dir.string().c_str());
        return 1;
    }
    land::materials();
    return land::write_pictures(dir / "textures") && land::write_trial(argv[2], dir) ? 0 : 1;
}
