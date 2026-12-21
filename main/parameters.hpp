#pragma once
#include <cstddef>
#include <cstdint>
#include <iterator>
namespace hpu {
struct Parameter {
  const char *name, *unit;
  unsigned pgn, spn, byte, width;
  double scale, offset;
  int timeoutMs;
  constexpr double maximum() const {
    return offset + ((uint64_t{251} << (8 * (width - 1))) - 1) * scale;
  }
};
inline constexpr Parameter parameters[] = {
    {"Engine speed", "rpm", 61444, 190, 3, 2, .125, 0, 1000},
    {"Coolant", "°C", 65262, 110, 0, 1, 1, -40, 3500},
    {"Oil pressure", "kPa", 65263, 100, 3, 1, 4, 0, 2000},
    {"Oil temperature", "°C", 65262, 175, 2, 2, .03125, -273, 3500},
    {"Fuel temperature", "°C", 65262, 174, 1, 1, 1, -40, 3500},
    {"Load", "%", 61443, 92, 2, 1, 1, 0, 1000},
    {"Torque", "%", 61444, 513, 2, 1, 1, -125, 1000},
    {"Battery", "V", 65271, 168, 4, 2, .05, 0, 3500},
    {"Intake temperature", "°C", 65270, 105, 2, 1, 1, -40, 2000},
    {"Intake pressure", "kPa", 65270, 102, 1, 1, 2, 0, 2000},
    {"Fuel rate", "L/h", 65266, 183, 0, 2, .05, 0, 1000},
    {"Engine hours", "h", 65253, 247, 0, 4, .05, 0, 30000},
    {"Fuel level", "%", 65276, 96, 1, 1, .4, 0, 3500},
    {"Coolant level", "%", 65263, 111, 7, 1, .4, 0, 2000},
    {"DEF level", "%", 65110, 1761, 0, 1, .4, 0, 3500}};
inline constexpr size_t signalCount = std::size(parameters);
} // namespace hpu
