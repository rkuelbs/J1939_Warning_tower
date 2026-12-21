#pragma once
#include "configuration.hpp"
#include <cstdint>
#include <iterator>
namespace hpu {
using Time = int64_t;
struct Frame {
  Time ms;
  uint32_t id;
  uint8_t data[8], length;
  bool extended, remote;
};
struct Identifier {
  unsigned priority, page, pf, ps, pgn, source;
  int destination;
};
Identifier split(uint32_t id);
struct Parameter {
  const char *name, *unit;
  unsigned pgn, spn, byte, width;
  double scale, offset;
  int timeoutMs;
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
enum class Quality {
  Never,
  Valid,
  Reserved,
  Error,
  Unavailable,
  Malformed,
  Stale
};
enum class Health {
  Normal,
  Caution,
  Warning,
  Communication,
  Internal,
  Initializing,
  Unconfigured
};
enum class Engine { Unknown, Stopped, Starting, Running };
inline constexpr const char *qualities[] = {
    "never", "valid", "reserved", "error", "unavailable", "malformed", "stale"};
inline constexpr const char *states[] = {
    "NORMAL",         "CAUTION",      "WARNING",     "COMMUNICATION_FAULT",
    "INTERNAL_FAULT", "INITIALIZING", "UNCONFIGURED"};
inline constexpr const char *engines[] = {"UNKNOWN", "STOPPED", "STARTING",
                                          "RUNNING"};
struct Reading {
  Quality quality = Quality::Never;
  uint32_t raw = 0;
  double value = 0;
  Time received = -1, lastValid = -1;
  unsigned count = 0, hz = 0;
  Quality at(Time now, int timeout) const {
    return received >= 0 && now - received >= timeout ? Quality::Stale
                                                      : quality;
  }
};
struct Observation {
  unsigned pgn, source, count;
};
struct Bus {
  Reading readings[std::size(parameters)]{};
  unsigned total = 0, extended = 0, supported = 0, fps = 0;
  Time last = -1;
  Frame latest{}, eec1{};
  Observation observed[32]{};
  void receive(const Frame &, int source);
};
struct Alarm {
  Health active = Health::Normal, pending = Health::Normal;
  Time since = 0;
  Health evaluate(double value, const Config &, Time);
};
struct Output {
  Health health = Health::Unconfigured;
  Engine engine = Engine::Unknown;
  Quality quality = Quality::Never;
  bool green = false, red = true;
};
struct Monitor {
  Alarm alarm;
  bool acquired = false;
  Output update(const Config &, const Reading &, Time, bool fault = false);
};
} // namespace hpu
