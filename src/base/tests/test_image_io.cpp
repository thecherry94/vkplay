// Pictures without compression, for films.
#include "base/image_io.h"
#include "base/platform.h"

#include <cstdio>
#include <string>

static int g_failures = 0;

#define CHECK(cond)                                                              \
    do {                                                                         \
        if (!(cond)) {                                                           \
            std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond);          \
            ++g_failures;                                                        \
        }                                                                        \
    } while (0)

int main()
{
    const std::filesystem::path file = std::filesystem::path("image_io.ppm");
    const uint8_t rgba[] = {255, 0, 10, 255, 1, 2, 3, 0, 9, 13, 10, 255, 26, 0, 128, 7, 4, 5, 6, 255, 7, 8, 9, 255};
    CHECK(write_ppm(file, 3, 2, rgba));

    // The whole file, byte for byte: 10, 13 and 26 are where text files go wrong.
    std::vector<uint8_t> bytes;
    CHECK(read_file(file, bytes));
    const std::string head = "P6\n3 2\n255\n";
    std::string expected = head;
    for (int i = 0; i < 24; ++i) {
        if (i % 4 != 3) expected += static_cast<char>(rgba[i]);
    }
    CHECK((std::string(bytes.begin(), bytes.end()) == expected));

    CHECK(!write_ppm("no such folder/x.ppm", 3, 2, rgba));
    if (g_failures == 0) std::printf("all picture tests passed\n");
    return g_failures;
}
