#pragma once
#include "parameters.hpp"
#include <cstddef>
#include <string_view>
namespace hpu {
inline constexpr int defaultHost = 200;
inline constexpr size_t configCapacity = 3900;
enum class Severity { Caution = 1, Warning, Communication };
struct Rule {
  bool enabled = false, required = false, runningOnly = false;
  // Low warning, low caution, high caution, high warning
  bool use[4]{};
  double limit[4]{}, hysteresis = 0;
  int activateMs = 300, recoverMs = 1000, timeoutMs = 1000;
  Severity timeoutSeverity = Severity::Communication,
           invalidSeverity = Severity::Communication;
};
struct Config {
  int schema = 2, confirmed = 0, source = 0, kbps = 250;
  int lowWarning = 0, lowCaution = 0, highCaution = 0, highWarning = 0;
  int hysteresis = 0, activateMs = 300, recoverMs = 1000, timeoutMs = 1000;
  int runningRpm = 500, graceMs = 3000, stoppedWarning = 1, flash = 0;
  int dhcp = 0, ipLast = defaultHost;
  Rule extra[signalCount - 1]{};
  Config() {
    for (size_t i = 1; i < signalCount; ++i)
      extra[i - 1].timeoutMs = parameters[i].timeoutMs;
  }
  Rule rule(size_t i) const;
};
bool valid(const Config &);
bool parse(std::string_view, Config &, bool allowLegacy = false);
bool encode(const Config &, char *, size_t);
} // namespace hpu
