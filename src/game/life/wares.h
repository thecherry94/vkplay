// What is made, carried and used up in a system. Few kinds, so that everybody can remember where each comes from and where it goes:
//
//     rocks -> ore -> plates -> parts -> stations and yards
//          -> ice -> fuel -> ships
//               \-> food -> people
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

enum class Ware : uint8_t { Ore, Ice, Plates, Fuel, Food, Parts, kCount };
constexpr size_t kWares = static_cast<size_t>(Ware::kCount);
constexpr const char* kWareNames[kWares] = {"ore", "ice", "plates", "fuel", "food", "parts"};
using Goods = std::array<double, kWares>;      // tonnes
