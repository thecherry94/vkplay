// The raincoat of the person in the lane (tools/night_alley/oilskin.h): whether two cuts of it, one fine and one with few triangles, are the same coat, and
// whether the folds of the fine one get into the picture of the other the right way round.
#include "../night_alley/oilskin.h"

#include "base/image_io.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <format>
#include <string>

using namespace alley;
using glm::vec3;

namespace {

int g_failures = 0;
void expect(bool right, const std::string& what)
{
    std::printf("%s %s\n", right ? "  ok" : "FAIL", what.c_str());
    g_failures += !right;
}

// Which way the normal map leans on the front of the coat, on average, if the fine cloth looks a little more `towards` than the drawn one does.
vec3 leans(const Oilskin& drawn, const Oilskin& fine, vec3 towards, const std::filesystem::path& folder, uint32_t mistake = 0)
{
    const std::vector<vec3> normals = cloth_normals(drawn.cut, drawn.cut.points);
    std::vector<vec3> others = cloth_normals(fine.cut, fine.cut.points);
    for (vec3& n : others) n = glm::normalize(n + towards);
    oilskin_pictures({drawn, drawn.cut.points, normals}, {fine, fine.cut.points, others}, folder, mistake);
    uint32_t width = 0, height = 0;
    std::vector<uint8_t> rgba;
    if (!read_image(folder / "oilskin_normal.jpg", width, height, rgba) || width != 2048) return vec3(9);
    vec3 sum(0);
    float count = 0;
    for (size_t y = 560; y < 800; ++y) {       // the front between the yoke and the pockets, 40 cm wide
        for (size_t x = 312; x < 712; ++x, ++count) for (int k = 0; k < 3; ++k) sum[k] += static_cast<float>(rgba[4 * (y * width + x) + static_cast<size_t>(k)]) / 127.5f - 1;
    }
    return sum / count;
}

}   // namespace

int main(int argc, char** argv)
{
    if (argc != 2) return std::printf("usage: test_oilskin <folder for its pictures>\n"), 2;
    const std::filesystem::path folder = argv[1];
    std::error_code error;
    std::filesystem::create_directories(folder, error);
    const Oilskin drawn = sew_oilskin(0.03f), fine = sew_oilskin(0.018f, true);
    expect(fine.pieces.size() == 1 && drawn.pieces.size() > 10 && !fine.cuffs[0].empty() && !fine.cuffs[1].empty() && !fine.crown.empty(), std::format("{} pieces are sewn together, of the fine one only the cloth", drawn.pieces.size()));
    float farthest = 0;
    const std::vector<Sewn> places = lie_on(drawn.cut, fine.cut);
    for (size_t i = 0; i < places.size(); ++i) farthest = std::max(farthest, glm::distance(where(places[i], fine.cut.points, fine.cut.points), drawn.cut.points[i]));
    expect(places.size() == drawn.cut.points.size() && farthest < 0.012f, std::format("every point of one cut lies on the other: {:.1f} mm away at most", 1000 * farthest));
    // More cloth than there is room for in the sleeves, less at the cuffs.
    float most = 0, least = 9;
    for (const glm::mat3& m : fine.cut.looser) for (int k = 0; k < 3; ++k) most = std::max(most, glm::length(m[k])), least = std::min(least, glm::length(m[k]));
    expect(most > 1.15f && most < 1.45f && least > 0.6f && least < 0.8f, std::format("the cloth is up to {:.2f} times as large as the shape it was cut around, and {:.2f} times at the cuffs", most, least));

    const vec3 none = leans(drawn, fine, vec3(0), folder), up = leans(drawn, fine, vec3(0, 0.3f, 0), folder), right = leans(drawn, fine, vec3(0.3f, 0, 0), folder), wrong = leans(drawn, fine, vec3(0, 0.3f, 0), folder, 634);
    const auto words = [](vec3 v) { return std::format("({:.2f}, {:.2f})", v.x, v.y); };
    expect(std::abs(none.x) < 0.02f && std::abs(none.y) < 0.03f, "without folds the picture is flat: " + words(none));
    expect(std::abs(up.x - none.x) < 0.03f && up.y - none.y > 0.2f, "folds that look up do so in the picture: " + words(up));
    // Seen from the front, his right is at the left.
    expect(right.x - none.x < -0.15f && std::abs(right.y - none.y) < 0.03f, "and those that look to his right: " + words(right));
    expect(wrong.y - none.y < -0.2f, "upside down (634): " + words(wrong));
    std::printf("oilskin %s\n", g_failures ? "WRONG" : "ok");
    return g_failures ? 1 : 0;
}
