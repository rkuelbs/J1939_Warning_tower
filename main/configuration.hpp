#pragma once
#include <cstddef>
#include <string_view>
namespace hpu {
struct Config {
  int schema = 1, confirmed = 0, source = 0, kbps = 250;
  int lowWarning = 0, lowCaution = 0, highCaution = 0, highWarning = 0;
  int hysteresis = 0, activateMs = 300, recoverMs = 1000, timeoutMs = 1000;
  int runningRpm = 500, graceMs = 3000, stoppedWarning = 1, flash = 0;
  int dhcp = 0, ipLast = 100;
};
bool valid(const Config &);
bool parse(std::string_view, Config &);
bool encode(const Config &, char *, size_t);
} // namespace hpu
