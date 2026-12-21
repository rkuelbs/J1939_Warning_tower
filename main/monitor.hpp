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
struct Threshold {
  bool active = false, pending = false;
  Time since = 0;
  void update(bool tripped, const Rule &, Time);
};
enum class Reason {
  None,
  Disabled,
  Paused,
  Waiting,
  LowWarning,
  LowCaution,
  HighCaution,
  HighWarning,
  Stopped,
  Timeout,
  Invalid,
  Pending
};
inline constexpr const char *reasons[] = {
    "within limits",  "display only",
    "running only",   "awaiting commissioning or grace",
    "low warning",    "low caution",
    "high caution",   "high warning",
    "engine stopped", "timeout",
    "invalid data",   "activation pending"};
struct Result {
  Health health = Health::Normal;
  Reason reason = Reason::Waiting;
};
struct Alarm {
  Threshold limits[4]{}, stop{};
  bool acquired = false;
  Result evaluate(double, const Rule &, Time, bool stopped = false,
                  bool warnStopped = false);
};
struct Output {
  Health health = Health::Unconfigured;
  Engine engine = Engine::Unknown;
  Quality quality = Quality::Never;
  bool green = false, red = true;
  Result results[signalCount]{};
};
struct Monitor {
  Alarm alarms[signalCount]{};
  Output update(const Config &, const Bus &, Time, bool fault = false);
};
} // namespace hpu
