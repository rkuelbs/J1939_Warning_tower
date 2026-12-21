#include "monitor.hpp"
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
Health Alarm::evaluate(double rpm, const Config &c, Time now) {
  Health target = Health::Normal;
  if (rpm == 0)
    target = c.stoppedWarning ? Health::Warning : Health::Normal;
  else {
    int warningBand = active == Health::Warning ? c.hysteresis : 0;
    int cautionBand = active != Health::Normal ? c.hysteresis : 0;
    if (rpm <= c.lowWarning + warningBand || rpm >= c.highWarning - warningBand)
      target = Health::Warning;
    else if (rpm <= c.lowCaution + cautionBand ||
             rpm >= c.highCaution - cautionBand)
      target = Health::Caution;
  }
  if (target != pending) {
    pending = target;
    since = now;
  }
  if (now - since >= (target > active ? c.activateMs : c.recoverMs))
    active = target;
  return active;
}
Output Monitor::update(const Config &c, const Reading &r, Time now,
                       bool fault) {
  Output o;
  o.quality = r.at(now, c.timeoutMs);
  if (o.quality == Quality::Valid)
    o.engine = r.value == 0             ? Engine::Stopped
               : r.value < c.runningRpm ? Engine::Starting
                                        : Engine::Running;
  if (fault)
    o.health = Health::Internal;
  else if (!c.confirmed)
    o.health = Health::Unconfigured;
  else if (now < c.graceMs)
    o.health = Health::Initializing;
  else if (o.quality != Quality::Valid)
    o.health = Health::Communication;
  else {
    o.health = alarm.evaluate(r.value, c, now);
    // Never light green on first acquisition of an out-of-range value.
    if (!acquired && o.health == Health::Normal &&
        alarm.pending != Health::Normal)
      o.health = Health::Initializing;
    else
      acquired = true;
    o.green = o.health == Health::Normal;
    o.red = !o.green &&
            !(o.health == Health::Caution && c.flash && (now / 2000) % 2);
    return o;
  }
  acquired = false;
  alarm = {};
  return o;
}
} // namespace hpu
