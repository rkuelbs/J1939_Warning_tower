#pragma once
#include "esp_err.h"
#include "monitor.hpp"
namespace hpu {
struct Event {
  Time ms;
  Health health;
};
struct Snapshot {
  Bus bus;
  Config config;
  Output output;
  unsigned dropped = 0, errors = 0;
  int kbps = 0, controller = -1;
  bool testing = false, storage = false, maintenance = false;
  Time now = 0;
  Event events[12]{};
  unsigned transitions = 0;
};
void snapshot(Snapshot &);
bool save(const Config &);
bool testRed();
esp_err_t startNetwork(const Config &);
} // namespace hpu
