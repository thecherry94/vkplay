// The reader for people made by others (tools/person.h), on a tiny person written here: two joints and a plank between
// them. Then the same files damaged in every way that comes to mind: they may be refused, but nothing may break.
#include "../person.h"

#include "base/platform.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <format>
#include <fstream>
#include <string>

using glm::vec3;
namespace fs = std::filesystem;

namespace {

int g_failures = 0;
void expect(bool right, const std::string& what)
{
    std::printf("%s %s\n", right ? "  ok" : "FAIL", what.c_str());
    g_failures += !right;
}

void write(const fs::path& file, const std::string& bytes) { std::ofstream(file, std::ios::binary).write(bytes.data(), static_cast<std::streamsize>(bytes.size())); }

struct Words {                         // what a test may change
    std::string arm_name = "arm", cloth = "cloth", arm_at = "0.5,0,0", weight = "1", tip = "1,1,0", uv = "1";
    bool mesh = true, last_corner_held = true;
};
// Centre: the hips at (0, 1, 0), the arm at (0.5, 1, 0), a plank of four corners from there to x = 1. In one second the
// arm turns by 90 degrees around z. FBX counts a second as 46186158000.
std::string fbx(const Words& w = {})
{
    std::string s = R"(; FBX 7.4.0 project file
FBXHeaderExtension:  { FBXHeaderVersion: 1003
 FBXVersion: 7400 }
GlobalSettings:  { Version: 1000
 Properties70:  {
  P: "UpAxis", "int", "Integer", "",1
  P: "UpAxisSign", "int", "Integer", "",1
  P: "FrontAxis", "int", "Integer", "",2
  P: "FrontAxisSign", "int", "Integer", "",1
  P: "CoordAxis", "int", "Integer", "",0
  P: "CoordAxisSign", "int", "Integer", "",1
  P: "UnitScaleFactor", "double", "Number", "",100
  P: "TimeMode", "enum", "", "",6
 } }
Objects:  {
 Model: 10, "Model::hips", "LimbNode" { Version: 232
  Properties70:  { P: "Lcl Translation", "Lcl Translation", "", "A",0,1,0 } }
)";
    s += " Model: 11, \"Model::" + w.arm_name + "\", \"LimbNode\" { Version: 232\n  Properties70:  { P: \"Lcl Translation\", \"Lcl Translation\", \"\", \"A\"," + w.arm_at + " } }\n";
    if (w.mesh) {
        s += " Geometry: 20, \"Geometry::plank\", \"Mesh\" {\n  Vertices: *12 { a: 0.5,0.9,0,1,0.9,0," + w.tip + ",0.5,1,0 }\n  PolygonVertexIndex: *4 { a: 0,1,2,-4 }\n  GeometryVersion: 124\n"
             "  LayerElementUV: 0 { Version: 101\n   Name: \"map\"\n   MappingInformationType: \"ByPolygonVertex\"\n   ReferenceInformationType: \"Direct\"\n   UV: *8 { a: 0,0," + w.uv + ",0,1,1,0,1 } }\n"
             "  Layer: 0 { Version: 100\n   LayerElement:  { Type: \"LayerElementUV\"\n    TypedIndex: 0 } } }\n"
             " Model: 21, \"Model::plank\", \"Mesh\" { Version: 232 }\n Material: 22, \"Material::" + w.cloth + "\", \"\" { Version: 102 }\n"
             " Deformer: 30, \"Deformer::skin\", \"Skin\" { Version: 101 }\n";
        const std::string one = "Transform: *16 { a: 1,0,0,0,0,1,0,0,0,0,1,0,";
        s += " Deformer: 31, \"SubDeformer::a\", \"Cluster\" { Version: 100\n  Indexes: *2 { a: 0,3 }\n  Weights: *2 { a: 1,1 }\n  " + one + "0,-1,0,1 }\n  TransformLink: *16 { a: 1,0,0,0,0,1,0,0,0,0,1,0,0,1,0,1 } }\n";
        s += " Deformer: 32, \"SubDeformer::b\", \"Cluster\" { Version: 100\n  Indexes: *3 { a: 1," + std::string(w.last_corner_held ? "2" : "1") + ",0 }\n  Weights: *3 { a: 1," + w.weight + ",3 }\n  " + one + "-0.5,-1,0,1 }\n  TransformLink: *16 { a: 1,0,0,0,0,1,0,0,0,0,1,0,0.5,1,0,1 } }\n";
    }
    s += " AnimationStack: 40, \"AnimStack::walk\", \"\" { Properties70:  { P: \"LocalStart\", \"KTime\", \"Time\", \"\",0\n   P: \"LocalStop\", \"KTime\", \"Time\", \"\",46186158000 } }\n"
         " AnimationLayer: 41, \"AnimLayer::base\", \"\" { }\n AnimationCurveNode: 42, \"AnimCurveNode::R\", \"\" { Properties70:  { P: \"d|Z\", \"Number\", \"\", \"A\",0 } }\n"
         " AnimationCurve: 43, \"AnimCurve::\", \"\" { Default: 0\n  KeyVer: 4008\n  KeyTime: *2 { a: 0,46186158000 }\n  KeyValueFloat: *2 { a: 0,90 }\n  KeyAttrFlags: *1 { a: 4 }\n  KeyAttrDataFloat: *4 { a: 0,0,0,0 }\n  KeyAttrRefCount: *1 { a: 2 } }\n}\n";
    s += "Connections:  {\n C: \"OO\",10,0\n C: \"OO\",11,10\n C: \"OO\",41,40\n C: \"OO\",42,41\n C: \"OP\",42,11, \"Lcl Rotation\"\n C: \"OP\",43,42, \"d|Z\"\n";
    if (w.mesh) s += " C: \"OO\",21,0\n C: \"OO\",20,21\n C: \"OO\",22,21\n C: \"OO\",30,20\n C: \"OO\",31,30\n C: \"OO\",32,30\n C: \"OO\",10,31\n C: \"OO\",11,32\n";
    return s + "}\n";
}

bool sensible(const Person& p)         // whatever was accepted must be usable
{
    for (size_t j = 0; j < p.joints.size(); ++j) if (p.joints[j].above >= static_cast<int>(j) || !std::isfinite(p.joints[j].bind[3].x)) return false;
    for (const PersonPart& part : p.parts) {
        if (part.holds.size() != part.mesh.vertices.size() || part.mesh.indices.size() % 3) return false;
        for (const uint32_t i : part.mesh.indices) if (i >= part.mesh.vertices.size()) return false;
        for (const Vertex& v : part.mesh.vertices) if (!std::isfinite(v.position.x + v.position.y + v.position.z + v.normal.x + v.normal.y + v.normal.z + v.uv.x + v.uv.y)) return false;
        for (const Hold& h : part.holds) {
            if (std::abs(h.weights.x + h.weights.y + h.weights.z + h.weights.w - 1) > 1e-4f) return false;
            for (int k = 0; k < 4; ++k) if (!(h.weights[k] >= 0) || h.joints[k] < 0 || h.joints[k] >= static_cast<int>(p.joints.size())) return false;
        }
    }
    return true;
}

}   // namespace

int main(int argc, char** argv)
{
    if (argc != 2) return 2;
    const fs::path dir = argv[1], file = dir / "person.fbx", walk = dir / "walk.fbx", picture = dir / "picture.tga";
    fs::create_directories(dir);
    write(file, fbx());
    const auto person = read_person(file);
    if (!person) return expect(false, "a small person can be read"), 1;
    const auto alike = [](vec3 a, vec3 b) { return glm::distance(a, b) < 1e-4f; };
    expect(person->joints.size() == 2 && person->joint("hips") == 0 && person->joint("arm") == 1 && person->joint("leg") == -1 && person->joints[0].above == -1 && person->joints[1].above == 0, "two joints, the arm on the hips");
    // They look along +Z there and along -Z here: half a turn, so what was at x = 0.5 is at -0.5.
    expect(alike(person->joints[1].bind[3], {-0.5f, 1, 0}) && alike(person->joints[1].bind[0], {-1, 0, 0}) && alike(person->joints[1].bind[1], {0, 1, 0}), "the arm is where it should be, turned by half a turn");
    const PersonPart& part = person->parts.at(0);
    expect(person->parts.size() == 1 && part.material == "cloth" && part.mesh.vertices.size() == 4 && part.mesh.indices.size() == 6 && sensible(*person), "one part of two triangles");
    size_t tip = 0, shared = 0;
    for (size_t v = 0; v < 4; ++v) {
        if (alike(part.mesh.vertices[v].position, {-1, 1, 0})) tip = v;
        if (alike(part.mesh.vertices[v].position, {-0.5f, 0.9f, 0})) shared = v;
    }
    expect(std::abs(part.mesh.vertices[tip].uv.x - 1) < 1e-5f && std::abs(part.mesh.vertices[tip].uv.y) < 1e-5f && std::abs(std::abs(part.mesh.vertices[tip].normal.z) - 1) < 1e-4f, "its picture hangs upright, and it has normals");
    expect(part.holds[shared].joints[0] == 1 && std::abs(part.holds[shared].weights[0] - 0.75f) < 1e-5f && std::abs(part.holds[shared].weights[1] - 0.25f) < 1e-5f, "a corner on two joints: weights 3 and 1 become 0.75 and 0.25");

    const auto recording = read_recording(file, *person);
    if (!recording) return expect(false, "its movement can be read"), 1;
    const float c = 0.5f * std::sqrt(0.5f);
    expect(recording->poses.size() == 31 && recording->rate == 30, std::format("a second has {} poses", recording->poses.size()));
    expect(alike(bent(*person, recording->poses[0], part.holds[tip], {-1, 1, 0}), {-1, 1, 0}) && alike(bent(*person, recording->poses[15], part.holds[tip], {-1, 1, 0}), {-0.5f - c, 1 + c, 0}), "after half a second the arm is raised by 45 degrees");

    // What must be refused.
    const auto refused = [&](const Words& w) { write(file, fbx(w)); return !read_person(file).has_value(); };
    expect(refused({.last_corner_held = false}) && refused({.weight = "0"}), "a corner that hangs from nothing");
    expect(refused({.tip = "1e30,1,0"}) && refused({.tip = "nan,1,0"}) && refused({.uv = "1e9"}) && refused({.arm_at = "1e30,0,0"}) && refused({.arm_at = "nan,0,0"}), "useless numbers");
    expect(refused({.arm_name = "hips"}) && refused({.mesh = false}), "two joints of one name, and nothing that bends");
    // Names become names of files and stand in ours.
    expect(refused({.arm_name = "../arm"}) && refused({.cloth = "../cloth"}) && refused({.cloth = "c:\\cloth"}) && refused({.arm_name = std::string(300, 'a')}), "names that lead somewhere else, or do not end");
    const auto unfit = [&](const Words& w) { write(walk, fbx(w)); return !read_recording(walk, *person).has_value(); };
    expect(unfit({.arm_name = "wing", .mesh = false}) && unfit({.arm_at = "0.6,0,0", .mesh = false}) && !unfit({.mesh = false}), "a walk of somebody with other joints, or longer bones");
    expect(!read_person(dir / "nobody.fbx") && !read_tga(dir / "nothing.tga"), "files that are not there");

    // Damage: cut off, letters changed, pieces swapped.
    const std::string good = fbx();
    Rng rng(5);
    int accepted = 0, wrong = 0;
    for (int i = 0; i < 1500; ++i) {
        std::string bad = good;
        if (i % 3 == 0) bad.resize(static_cast<size_t>(rng.unit() * static_cast<float>(good.size())));
        for (int k = 0; i % 3 && k < 1 + i % 7; ++k) {
            const size_t at = static_cast<size_t>(rng.unit() * static_cast<float>(good.size() - 9));
            if (i % 3 == 1) bad[at] = "0123456789,-*{}\"e\n"[static_cast<size_t>(rng.unit() * 17.99f)];
            else std::swap_ranges(bad.begin() + static_cast<std::ptrdiff_t>(at), bad.begin() + static_cast<std::ptrdiff_t>(at) + 8, bad.begin() + static_cast<std::ptrdiff_t>(rng.unit() * static_cast<float>(good.size() - 9)));
        }
        write(file, bad);
        if (const auto p = read_person(file)) {
            ++accepted, wrong += !sensible(*p);
            if (const auto r = read_recording(file, *p)) for (const JointPlaces& pose : r->poses) wrong += pose.size() != p->joints.size();
        }
    }
    expect(wrong == 0, std::format("1500 damaged files: {} could still be used, {} of them wrongly", accepted, wrong));

    // Pictures: two by two, the lowest row first, blue before green before red.
    std::string tga(18, '\0');
    tga[2] = 2, tga[12] = 2, tga[14] = 2, tga[16] = 24;
    tga += std::string("\x01\x02\x03\x04\x05\x06\x07\x08\x09\x0a\x0b\x0c", 12);
    write(picture, tga);
    const auto p = read_tga(picture);
    expect(p && p->width == 2 && p->height == 2 && p->rgba == std::vector<uint8_t>{9, 8, 7, 255, 12, 11, 10, 255, 3, 2, 1, 255, 6, 5, 4, 255}, "a picture, right way up");
    int read = 0;
    for (size_t at = 0; at < 18; ++at) {
        for (const int value : {0, 1, 3, 32, 255}) {
            std::string bad = tga;
            bad[at] = static_cast<char>(value);
            write(picture, bad);
            if (const auto q = read_tga(picture)) read += q->rgba.size() == static_cast<size_t>(q->width) * q->height * 4 ? 1 : 1000;
        }
    }
    for (size_t length = 0; length < tga.size(); ++length) write(picture, tga.substr(0, length)), read += read_tga(picture) ? 1000 : 0;
    expect(read < 1000, "damaged pictures are refused or whole");
    std::printf("person %s\n", g_failures ? "WRONG" : "ok");
    return g_failures ? 1 : 0;
}
