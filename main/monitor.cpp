#include "monitor.hpp"
#include <cmath>
namespace hpu {
Identifier split(uint32_t id) {
  unsigned pf = (id >> 16) & 255, ps = (id >> 8) & 255;
  return {(id >> 26) & 7,
          (id >> 24) & 1,
          pf,
          ps,
          (id >> 8) & (pf < 240 ? 0x3ff00u : 0x3ffffu),
          id & 255,
          pf < 240 ? int(ps) : -1};
}
void Bus::receive(const Frame &f, int source) {
  ++total;
  last = f.ms;
  latest = f;
  if (!f.extended)
    return;
  ++extended;
  if (f.remote || f.id > 0x1fffffff)
    return;
  auto id = split(f.id);
  for (auto &o : observed) {
    if (!o.count || (o.pgn == id.pgn && o.source == id.source)) {
      o = {id.pgn, id.source, o.count + 1};
      break;
    }
  }
  bool matched = false;
  for (size_t i = 0; i < std::size(parameters); ++i) {
    const auto &p = parameters[i];
    if (p.pgn != id.pgn)
      continue;
    if (!matched) {
      ++supported;
      matched = true;
    }
    if (int(id.source) != source)
      continue;
    if (!i)
      eec1 = f;
    auto &r = readings[i];
    r.received = f.ms;
    ++r.count;
    if (f.length != 8) {
      r.quality = Quality::Malformed;
      continue;
    }
    r.raw = 0;
    for (unsigned j = 0; j < p.width; ++j)
      r.raw |= uint32_t(f.data[p.byte + j]) << (8 * j);
    auto top = f.data[p.byte + p.width - 1];
    r.quality = top == 255   ? Quality::Unavailable
                : top == 254 ? Quality::Error
                : top > 250  ? Quality::Reserved
                             : Quality::Valid;
    if (r.quality == Quality::Valid) {
      r.value = r.raw * p.scale + p.offset;
      r.lastValid = f.ms;
    }
  }
}
void Threshold::update(bool tripped, const Rule &r, Time now) {
  if (pending != tripped) {
    pending = tripped;
    since = now;
  }
  if (now - since >= (pending ? r.activateMs : r.recoverMs))
    active = pending;
}
Result Alarm::evaluate(double value, const Rule &r, Time now, bool stopped,
                       bool warnStopped) {
  // Each boundary has its own latch and timers. Escalation cannot reset
  // an already pending caution, nor can a low alarm bias a high limit.
  stop.update(stopped && warnStopped, r, now);
  bool pending = stop.pending;
  for (int j = 0; j < 4; ++j) {
    auto &t = limits[j];
    if (!r.use[j]) {
      t = {};
      continue;
    }
    // Compare at the registry's finest decimal precision. For instance,
    // 243 * 0.05 V can otherwise fall just above a 12.15 V low limit.
    const auto fixed = [](double n) { return std::llround(n * 100000); };
    auto band = t.active ? fixed(r.hysteresis) : 0;
    auto delta = fixed(value) - fixed(r.limit[j]);
    bool crossed = j < 2 ? delta <= band : delta >= -band;
    t.update(!stopped && crossed, r, now);
    pending |= t.pending;
  }
  if (!acquired && pending && !stop.active && !limits[0].active &&
      !limits[1].active && !limits[2].active && !limits[3].active)
    return {Health::Initializing, Reason::Pending};
  acquired = true;
  if (stop.active)
    return {Health::Warning, Reason::Stopped};
  for (int j : {0, 3, 1, 2})
    if (limits[j].active)
      return {j == 0 || j == 3 ? Health::Warning : Health::Caution,
              Reason(int(Reason::LowWarning) + j)};
  return {Health::Normal, pending ? Reason::Pending : Reason::None};
}
Output Monitor::update(const Config &c, const Bus &bus, Time now, bool fault) {
  Output o;
  const auto &rpm = bus.readings[0];
  o.quality = rpm.at(now, c.timeoutMs);
  if (o.quality == Quality::Valid)
    o.engine = rpm.value == 0             ? Engine::Stopped
               : rpm.value < c.runningRpm ? Engine::Starting
                                          : Engine::Running;
  if (fault || !c.confirmed || now < c.graceMs) {
    o.health = fault          ? Health::Internal
               : !c.confirmed ? Health::Unconfigured
                              : Health::Initializing;
    for (auto &a : alarms)
      a = {};
    return o;
  }
  o.health = Health::Normal;
  bool initializing = false;
  for (size_t i = 0; i < signalCount; ++i) {
    auto rule = c.rule(i);
    auto &a = alarms[i];
    auto &result = o.results[i];
    auto &reading = bus.readings[i];
    auto quality = reading.at(now, rule.timeoutMs);
    if (!rule.enabled || (rule.runningOnly && o.engine != Engine::Running)) {
      a = {};
      result.reason = rule.enabled ? Reason::Paused : Reason::Disabled;
    } else if (quality != Quality::Valid) {
      a = {};
      bool late = quality == Quality::Never || quality == Quality::Stale;
      result.reason = late ? Reason::Timeout : Reason::Invalid;
      if (rule.required) {
        auto severity = late ? rule.timeoutSeverity : rule.invalidSeverity;
        result.health = severity == Severity::Communication
                            ? Health::Communication
                        : severity == Severity::Warning ? Health::Warning
                                                        : Health::Caution;
      }
    } else {
      result = a.evaluate(reading.value, rule, now, i == 0 && rpm.value == 0,
                          c.stoppedWarning);
    }
    if (result.health == Health::Initializing)
      initializing = true;
    else if (result.health > o.health)
      o.health = result.health;
  }
  if (initializing && o.health == Health::Normal)
    o.health = Health::Initializing;
  o.green = o.health == Health::Normal;
  o.red =
      !o.green && !(o.health == Health::Caution && c.flash && (now / 2000) % 2);
  return o;
}
} // namespace hpu
