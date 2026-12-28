// All numbers of the game that somebody may want to change while flying.
#pragma once

// What a kind of ship can do. Metres, seconds, degrees.
struct ShipNumbers {
    float length = 0;
    float speed = 0;             // the highest one without boost; against physics, so that a fight stays where one sees it
    float boost = 0;             // the highest one with it
    float full_after = 0;        // seconds from rest to either of them
    float sideways = 0;          // the highest speed sideways and upwards
    float grip = 0;              // m/s^2: how hard the assist bends the way to where the nose points
    float turning = 0;           // degrees a second, for the nose
    float rolling = 0;           // the same around the long axis
};

struct Tuning {
    ShipNumbers ships[3] = {
        {18, 180, 400, 1.5f, 90, 240, 90, 150},
        {35, 120, 220, 3, 50, 130, 45, 80},
        {18, 180, 400, 1.5f, 90, 240, 90, 150},
    };
};
