// What somebody does with keys and mouse in one frame, as plain data: for a scene that takes the controls itself (Scene::drives).
// Without a window, and while the window is not the one in front, nothing is held.
#pragma once

#include <glm/glm.hpp>

#include <bitset>

struct Controls {
    // Letters and digits stand for themselves ('A', '1'), upper case.
    enum Key : unsigned char { Shift = 1, Ctrl, Tab, Enter, Up, Down, Left, Right, Space = ' ' };
    std::bitset<128> held, pressed;     // pressed: went down since the last frame, however shortly
    bool buttons[3] = {};               // left, right, middle
    float wheel = 0;                    // notches since the last frame, away from oneself
    glm::vec2 looked = {};              // while the middle button is held the mouse turns the head: how far since the last frame, x right, y up; the pointer rests in the middle then
    glm::vec2 pointer = {};             // from the middle of the picture, x right, y up; 1 is half its height
};
