// People from FBX files, made by others: a mesh around a skeleton, and walks
// recorded for that skeleton. Read with ufbx, turned into our axes: metres, up
// is +Y, the person looks along -Z, the right hand is at +X.
//
// The files come from outside. Whatever does not fit is refused in words.
#pragma once

#include "model_file.h"

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

struct PersonJoint {
    std::string name;
    int above = -1;                    // comes earlier in the list; -1: hangs from nothing
    glm::mat4 bind = glm::mat4(1);     // its place in the pose the mesh was made in: a rotation and a place
};
struct PersonPart {                    // all triangles of one material
    std::string material;
    MeshData mesh;
    std::vector<Hold> holds;           // for each of its vertices
};
struct Person {
    std::vector<PersonJoint> joints;
    std::vector<PersonPart> parts;
    int joint(const std::string& name) const;   // -1: there is none
};
// Places of all joints of a person, a rotation and a place each.
using JointPlaces = std::vector<glm::mat4>;
struct Recording {
    float rate = 30;                   // poses a second
    std::vector<JointPlaces> poses;
};

std::optional<Person> read_person(const std::filesystem::path& file);
// `person` says which joints; one that the recording does not know, or whose bone is longer or
// shorter there by more than `other` metres, does not fit.
std::optional<Recording> read_recording(const std::filesystem::path& file, const Person& person, float other = 0.01f);

// Their pictures: TGA files of 24 or 32 bits a pixel, not compressed. 8-bit RGBA, top row first.
struct PersonPicture {
    uint32_t width = 0, height = 0;
    std::vector<uint8_t> rgba;
};
std::optional<PersonPicture> read_tga(const std::filesystem::path& file);

// Where a vertex is when the joints are at `places`.
glm::vec3 bent(const Person& person, const JointPlaces& places, const Hold& hold, glm::vec3 position);

// Changes poses by hand.
struct Poser {
    const Person& person;
    std::vector<std::vector<int>> below;   // of each joint: itself and all that hangs from it

    explicit Poser(const Person& p);
    // Everything below a joint goes along when it turns.
    void turn(JointPlaces& at, size_t j, const glm::quat& by, glm::vec3 around) const;
    void turn(JointPlaces& at, size_t j, const glm::quat& by) const { turn(at, j, by, glm::vec3(at[j][3])); }
    // Two bones, so that the third joint arrives at `goal`; the bend between them points `towards`.
    void reach(JointPlaces& at, size_t upper, size_t lower, size_t end, glm::vec3 goal, glm::vec3 towards) const;
};
