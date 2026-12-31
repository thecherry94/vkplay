// The script of things that come and go: what it says, what it refuses, and that nonsense does no harm. And what comings_reserve refuses.
#include "scenes/model/things_script.h"

#include <cstdio>
#include <random>

namespace {

int g_failures = 0;
#define CHECK(cond)                                                              \
    do {                                                                         \
        if (!(cond)) {                                                           \
            std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond);          \
            ++g_failures;                                                        \
        }                                                                        \
    } while (0)

void script()
{
    using What = ThingsScript::Event::What;
    const std::string good = "# a comment\nrun rests 40 crate door_cloth\nrun moves 2 ball\n\nat 3 a goes\nat 0.5 a comes door_cloth 1 0 -3 90 2 0.5 # turned\nat 1 b moves 1 2 3\nat 2 c comes ball 0 0 0 0 1 1 25\n";
    ThingsScript s;
    CHECK(things_read(good, s).empty() && s.runs.size() == 2 && s.events.size() == 4);
    CHECK(s.runs[0].kind == Kind::Rests && s.runs[0].count == 40 && s.runs[0].meshes == std::vector<std::string>({"crate", "door cloth"}) && s.runs[1].kind == Kind::Moves);
    CHECK(s.events[0].who == "a" && s.events[0].what == What::Comes && s.events[0].mesh == "door cloth" && s.events[0].place == glm::vec3(1, 0, -3) && s.events[0].yaw == 90 && s.events[0].size == 2 &&
          s.events[0].sways == 0.5f && s.events[0].count == 1);
    CHECK(s.events[1].what == What::Moves && s.events[2].count == 25 && s.events[3].what == What::Goes);          // in the order of time
    CHECK(things_read("room 1000 500\nrun rests 10 *4\nat 1 car arrives a/car.gltf\nat 2 a comes car 1 2 3\nat 9 car leaves\n", s).empty() && s.room && s.room->vertices == 1000 && s.room->triangles == 500 && s.room->textures == 64);
    CHECK(s.runs[0].parts == 4 && s.runs[0].meshes.empty() && s.events[0].what == What::Arrives && s.events[0].mesh == "a/car.gltf" && s.events[2].what == What::Leaves);
    for (const char* bad : {"room", "room 5", "room 0 5", "room 5 5 -1", "room 5 5 1 1 0", "run rests 3 *", "run rests 3 *0", "run rests 3 *65", "run rests 3 *2 crate", "at 1 car arrives", "walk 1", "run", "run flies 3 crate", "run rests crate", "run rests 0 crate", "run rests 5", "run rests 1e9 crate", "at", "at x a goes", "at -1 a goes", "at 1", "at 1 a", "at 1 a sings",
                            "at 1 a comes crate", "at 1 a comes crate 1 2", "at 1 a comes crate 1 2 nan", "at 1 a comes crate 1 2 3 0 0", "at 1 a moves 1 2", "at 1 a comes crate 1 2 1e30"}) {
        const std::string why = things_read(std::string("run rests 1 crate\n") + bad, s);
        if (!why.starts_with("line 2: ")) std::printf("  '%s': '%s'\n", bad, why.c_str());
        CHECK(why.starts_with("line 2: "));
    }
    std::mt19937 random(3);
    for (int round = 0; round < 20'000; ++round) {
        std::string any = good;
        for (int i = 0; i < 3; ++i) any[random() % any.size()] = static_cast<char>(random() % 128);
        things_read(any, s);
        for (const ThingsScript::Event& e : s.events) CHECK(e.count >= 1 && e.count <= 100'000 && e.size > 0 && e.at >= 0);
    }
}

// Two meshes of one part, one of two parts, one of glass, one that wind bends.
ModelData some_meshes()
{
    ModelData m;
    m.materials = {{}, {}};
    m.materials[1].pane = 1.5f;
    for (int i = 0; i < 6; ++i) m.primitives.push_back({0, 3, 0, 3, i == 4 ? 1u : 0u, {}, {}});
    m.meshes = {{0, 1}, {1, 1}, {2, 2}, {4, 1}, {5, 1}};
    m.meshes[4].windy = Windy::Grass;
    m.nodes = {{.mesh = 0}, {.mesh = 2}};
    model_moving_last(m);
    return m;
}

void places()
{
    const auto refused = [](std::vector<ComingWish> wishes) {
        ModelData m = some_meshes();
        const std::string why = comings_reserve(m, wishes);
        if (!why.empty()) CHECK(m.nodes.size() == 2 && m.instances.size() == 3 && m.animation.nodes.empty());         // and nothing has been changed
        return !why.empty();
    };
    CHECK(refused({{Kind::Rests, 5, {}}}) && refused({{Kind::Rests, 0, {0}}}) && refused({{Kind::Rests, 1, {0, 1}}}) && refused({{Kind::Rests, 5, {9}}}) && refused({{Kind::Rests, 5, {0, 0}}}));
    CHECK(refused({{Kind::Rests, 5, {0, 2}}}));              // one part and two
    CHECK(!refused({{Kind::Moves, 5, {3}}}) && refused({{Kind::Rests, 5, {0, 3}}}) && refused({{Kind::Rests, 5, {3, 0}}}));      // glass: by itself, never beside a wall
    {
        ModelData m = some_meshes();
        m.materials[1].pane = 0, m.materials[1].clear = 1.33f;
        const std::vector<ComingWish> water = {{Kind::Rests, 5, {3}}};
        CHECK(!comings_reserve(m, water).empty());
    }
    CHECK(refused({{Kind::Rests, 5, {4}}}) && !refused({{Kind::Sways, 5, {4}}}));
    CHECK(refused({{Kind::Moves, 5, {0}}, {Kind::Rests, 5, {9}}}) && refused({{Kind::Rests, kMostPlaces, {0}}}));
    CHECK(refused({{Kind::Rests, 5, {}, kMostParts + 1}}) && refused({{Kind::Rests, 0, {}, 3}}) && refused({{Kind::Rests, 5, {}, 3}, {Kind::Rests, 5, {9}}}));
    {
        // Places for what arrives: a mesh of as many parts stands in for it, and shows nothing that is there.
        ModelData m = some_meshes();
        CHECK(comings_reserve(m, std::vector<ComingWish>{{Kind::Rests, 5, {}, 3}, {Kind::Sways, 2, {}, 1}}).empty());
        CHECK(m.meshes.size() == 7 && m.meshes[5].primitive_count == 3 && m.meshes[6].primitive_count == 1 && m.nodes.size() == 9 && m.instances.size() == 3 + 15 + 2 && m.nodes[2].mesh == 5);
        CHECK(meshes_reserve(m, {.vertices = 100, .triangles = 50}).empty() && m.room.indices == 150 && m.room.attributes == 400 && !meshes_reserve(m, {}).empty() && !meshes_reserve(m, {.vertices = 1, .triangles = 1, .textures = 5000}).empty());
    }

    ModelData m = some_meshes();
    const std::vector<ComingWish> wishes = {{Kind::Moves, 3, {0}}, {Kind::Rests, 5, {0, 1}}, {Kind::Sways, 4, {4}}, {Kind::Rests, 2, {2}}};
    CHECK(comings_reserve(m, wishes).empty() && m.nodes.size() == 16 && m.instances.size() == 3 + 3 + 5 + 4 + 4);
    CHECK(m.swaying_instances == 4 && m.moving_instances == 3 && m.travelling_instances == 3 && m.animation.nodes.size() == 3);
    // What was there before keeps its numbers; then come those that rest, sway and move, each run in one piece and in the pattern that tells its meshes.
    CHECK(!m.nodes[0].reserved && !m.nodes[1].reserved && !m.instances[2].reserved && m.instances[3].reserved);
    for (int i = 0; i < 5; ++i) CHECK(m.nodes[2 + i].reserved == 2 && m.nodes[2 + i].mesh == static_cast<uint32_t>(i % 2));
    for (int i = 0; i < 2; ++i) CHECK(m.nodes[7 + i].reserved == 4 && m.nodes[7 + i].mesh == 2);
    for (int i = 0; i < 4; ++i) CHECK(m.nodes[9 + i].reserved == 3 && m.nodes[9 + i].sways > 0);
    for (int i = 0; i < 3; ++i) CHECK(m.nodes[13 + i].reserved == 1 && m.nodes[13 + i].moving == static_cast<uint32_t>(i));
}

// Room that would cost the scene its table of triangles.
void room()
{
    constexpr uint64_t kEntry = sizeof(CompactTriangle), kGiB = 1ull << 30;
    TableQuestion q = {.table = 6'858'361 * kEntry, .others = 2 * kGiB, .card = 10 * kGiB};         // the world on a card of 10 GiB
    CHECK(meshes_room_problem(q, 1'000'000).empty() && meshes_room_problem(q, 1'530'247).empty());
    const std::string why = meshes_room_problem(q, 1'530'248);
    CHECK(why.find("1530248") != std::string::npos && why.find("1530247") != std::string::npos);    // what is wanted, and what there is
    // Enough entries, but the card's memory would no longer do.
    q.others = 10 * kGiB - kRoomForPictures - kRoomForOthers - q.table - 100 * kEntry;
    CHECK(compact_answer(q) == TableAnswer::Yes && meshes_room_problem(q, 100).empty() && !meshes_room_problem(q, 101).empty());
    q.share = ShareTriangles::Repeated;                 // somebody insists on the table: only its entries count
    CHECK(meshes_room_problem(q, 101).empty() && !meshes_room_problem(q, 1'530'248).empty());
    // Where there is no table, none can be lost.
    q.share = ShareTriangles::Nowhere;
    CHECK(meshes_room_problem(q, 5'000'000).empty());
    q.share = ShareTriangles::IfFew, q.others = 10 * kGiB;
    CHECK(meshes_room_problem(q, 5'000'000).empty());
}

}   // namespace

int main()
{
    script();
    places();
    room();
    std::printf(g_failures == 0 ? "the script means what it says\n" : "the script is WRONG\n");
    return g_failures == 0 ? 0 : 1;
}
