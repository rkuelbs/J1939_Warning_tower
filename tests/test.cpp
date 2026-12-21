#include "monitor.hpp"
#include <cassert>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>
using namespace hpu;
static Config example() {
  Config c;
  c.confirmed = 1;
  c.lowWarning = 1400;
  c.lowCaution = 1600;
  c.highCaution = 2000;
  c.highWarning = 2200;
  c.hysteresis = 25;
  c.graceMs = 0;
  c.activateMs = 0;
  c.recoverMs = 0;
  return c;
}
static Frame eec() {
  return {100, 0x0cf00400, {0, 0, 0, 0x40, 0x38}, 8, true, false};
}
void decoding() {
  for (unsigned prio = 0; prio < 8; ++prio) {
    auto a = split((prio << 26) | 0x00f004ab);
    assert(a.pgn == 61444 && a.priority == prio && a.source == 171 &&
           a.destination == -1);
    auto b = split((prio << 26) | 0x01ea3456);
    assert(b.pgn == 0x1ea00 && b.page == 1 && b.destination == 52 &&
           b.pf == 234 && b.ps == 52);
  }
  Bus b;
  auto &r = b.readings[0];
  auto f = eec();
  f.extended = false;
  b.receive(f, 0);
  f.extended = true;
  f.remote = true;
  b.receive(f, 0);
  f.remote = false;
  f.id |= 7;
  b.receive(f, 0);
  assert(r.quality == Quality::Never && b.observed[0].source == 7);
  b.receive(f, 7);
  assert(r.value == 1800 && r.raw == 14400 &&
         r.at(1099, 1000) == Quality::Valid &&
         r.at(1100, 1000) == Quality::Stale);
  f.data[3] = f.data[4] = 0;
  b.receive(f, 7);
  assert(r.value == 0 && r.quality == Quality::Valid);
  for (int msb = 250; msb < 256; ++msb) {
    f.data[4] = msb;
    f.data[3] = 255;
    b.receive(f, 7);
    assert(r.quality == (msb == 250   ? Quality::Valid
                         : msb <= 253 ? Quality::Reserved
                         : msb == 254 ? Quality::Error
                                      : Quality::Unavailable));
  }
  f.length = 4;
  b.receive(f, 7);
  assert(r.quality == Quality::Malformed);
  f = eec();
  f.id = 0x18feee00;
  f.data[0] = 120;
  b.receive(f, 0);
  assert(b.readings[1].value == 80);
  f.id = 0x18feef00;
  f.data[3] = 90;
  b.receive(f, 0);
  assert(b.readings[2].value == 360);
  f.id = 0x18fee500;
  f.data[0] = 0;
  f.data[1] = 0;
  f.data[2] = 1;
  f.data[3] = 0;
  b.receive(f, 0);
  assert(b.readings[11].value == 3276.8);
}
void registryTest() {
  // Independent payload vectors in registry order. Exercise shared PGNs and
  // verify every signal can drive a threshold without borrowing another ECU.
  Bus b;
  for (Frame frame :
       {Frame{100, 0x0cf00400, {0, 0, 175, 0x40, 0x38}, 8, true, false},
        Frame{100, 0x18feee00, {120, 90, 0x20, 0x2c}, 8, true, false},
        Frame{100, 0x18feef00, {0, 0, 0, 90, 0, 0, 0, 225}, 8, true, false},
        Frame{100, 0x0cf00300, {0, 0, 75}, 8, true, false},
        Frame{100, 0x18fef700, {0, 0, 0, 0, 0x04, 0x01}, 8, true, false},
        Frame{100, 0x18fef600, {0, 110, 70}, 8, true, false},
        Frame{100, 0x18fef200, {0x90, 0x01}, 8, true, false},
        Frame{100, 0x18fee500, {0x20, 0x4e, 0, 0}, 8, true, false},
        Frame{100, 0x18fefc00, {0, 125}, 8, true, false},
        Frame{100, 0x18fe5600, {200}, 8, true, false}}) {
    b.receive(frame, 0);
    frame.id |= 2;
    frame.data[0] = 255;
    b.receive(frame, 0);
  }
  const double expected[] = {1800, 80,  360, 80,   50, 75, 50, 13,
                             30,   220, 20,  1000, 50, 90, 80};
  static_assert(std::size(expected) == signalCount);
  for (size_t i = 0; i < signalCount; ++i) {
    const auto &r = b.readings[i];
    assert(r.quality == Quality::Valid && r.value == expected[i] &&
           r.count == 1);
    if (!i)
      continue;
    Config c = example();
    Rule &rule = c.extra[i - 1];
    rule.enabled = rule.use[3] = true;
    rule.limit[3] = expected[i];
    rule.activateMs = 0;
    assert(valid(c));
    Monitor m;
    auto out = m.update(c, b, 100);
    assert(out.health == Health::Warning &&
           out.results[i].reason == Reason::HighWarning);
  }
}
void alarms() {
  auto c = example();
  Alarm a;
  assert(a.evaluate(1800, c.rule(0), 0).health == Health::Normal);
  assert(a.evaluate(1600, c.rule(0), 1).health == Health::Caution);
  assert(a.evaluate(1625, c.rule(0), 2).health == Health::Caution);
  assert(a.evaluate(1626, c.rule(0), 3).health == Health::Normal);
  assert(a.evaluate(1400, c.rule(0), 4).health == Health::Warning);
  assert(a.evaluate(1426, c.rule(0), 5).health == Health::Caution);
  assert(a.evaluate(2000, c.rule(0), 6).health == Health::Caution);
  assert(a.evaluate(2300, c.rule(0), 7).health == Health::Warning);
  assert(a.evaluate(2175, c.rule(0), 8).health == Health::Warning);
  assert(a.evaluate(2174, c.rule(0), 9).health == Health::Caution);
  a = {};
  c.activateMs = 100;
  c.recoverMs = 300;
  assert(a.evaluate(1000, c.rule(0), 0).health == Health::Initializing);
  assert(a.evaluate(1000, c.rule(0), 99).health == Health::Initializing);
  assert(a.evaluate(1000, c.rule(0), 100).health == Health::Warning);
  assert(a.evaluate(1800, c.rule(0), 200).health == Health::Warning);
  assert(a.evaluate(1800, c.rule(0), 499).health == Health::Warning);
  assert(a.evaluate(1800, c.rule(0), 500).health == Health::Normal);
}
void statesTest() {
  Bus bus;
  Monitor m;
  auto c = example();
  auto &r = bus.readings[0];
  assert(m.update({}, bus, 0).health == Health::Unconfigured);
  c.graceMs = 100;
  assert(m.update(c, bus, 0).health == Health::Initializing);
  assert(m.update(c, bus, 100).health == Health::Communication);
  bus.receive(eec(), 0);
  auto normal = m.update(c, bus, 100);
  assert(normal.green && !normal.red && normal.engine == Engine::Running);
  assert(m.update(c, bus, 1100).engine == Engine::Unknown);
  assert(m.update(c, bus, 1100).health == Health::Communication);
  r.received = 1200;
  r.value = 100;
  assert(m.update(c, bus, 1200).engine == Engine::Starting);
  r.value = 1800;
  assert(m.update(c, bus, 1220).green);
  r.value = 0;
  auto stopped = m.update(c, bus, 1240);
  assert(stopped.engine == Engine::Stopped &&
         stopped.health == Health::Warning && stopped.red);
  c.stoppedWarning = 0;
  assert(m.update(c, bus, 1260).green);
  r.quality = Quality::Unavailable;
  assert(m.update(c, bus, 1280).health == Health::Communication);
  assert(m.update(c, bus, 1300, true).health == Health::Internal);
  r.quality = Quality::Valid;
  r.value = 1500;
  c.flash = 1;
  c.timeoutMs = 5000;
  assert(m.update(c, bus, 1400).red);
  assert(!m.update(c, bus, 3400).red);
  c.activateMs = 200;
  m = {};
  assert(!m.update(c, bus, 3500).green);
  r.value = 1800;
  assert(m.update(c, bus, 3520).green);
  r.value = 1200;
  assert(m.update(c, bus, 3540).green);
  assert(m.update(c, bus, 3740).health == Health::Warning);
}
void configTest() {
  for (auto path : {"docs/factory.json", "docs/bench.json"}) {
    std::ifstream file(path);
    std::ostringstream data;
    data << file.rdbuf();
    Config imported;
    assert(parse(data.str(), imported) && !imported.confirmed);
    if (imported.lowWarning == 0) {
      char factory[configCapacity], defaults[configCapacity];
      assert(encode(imported, factory, sizeof factory));
      assert(encode({}, defaults, sizeof defaults));
      assert(std::string(factory) == defaults);
    }
  }
  Config c = example(), out;
  char json[configCapacity];
  assert(valid(c) && valid({}) && encode(c, json, sizeof json));
  assert(parse(json, out) && out.confirmed && out.lowWarning == 1400);
  assert(!parse("", out) && !parse("{}", out) &&
         !parse(std::string(json) + "x", out));
  for (auto bad :
       {"NaN", "1.0", "01", "-1", "2147483649", "3", "true", "null"}) {
    auto text = std::string(json);
    text.replace(text.find('2'), 1, bad);
    assert(!parse(text, out) && out.confirmed == 1);
  }
  auto dup = std::string(json);
  dup.replace(dup.find("source"), 6, "schema");
  assert(!parse(dup, out));
  c.highWarning = 1900;
  assert(!valid(c));
  c = example();
  c.timeoutMs = 0;
  assert(!valid(c));
  c = example();
  c.kbps = 300;
  assert(!valid(c));
  c.kbps = 500;
  assert(valid(c));
  c.schema = 3;
  assert(!valid(c));
  c = example();
  c.hysteresis = 200;
  assert(!valid(c));
}
void multiSignal() {
  Rule volts;
  volts.use[0] = true;
  volts.limit[0] = 12.15;
  volts.activateMs = 0;
  Alarm battery;
  assert(battery.evaluate(243 * .05, volts, 0).health == Health::Warning);
  Bus b;
  b.receive(eec(), 0);
  Config c = example();
  c.timeoutMs = 10000;
  Monitor m;
  auto &coolant = c.extra[0];
  auto &oil = c.extra[1];
  assert(m.update(c, b, 100).green);
  coolant.enabled = true;
  coolant.use[2] = coolant.use[3] = true;
  coolant.limit[2] = 90;
  coolant.limit[3] = 100;
  coolant.hysteresis = 3;
  coolant.activateMs = 200;
  coolant.recoverMs = 300;
  coolant.timeoutMs = 2000;
  assert(valid(c));
  assert(m.update(c, b, 100).green); // optional, no data
  coolant.required = true;
  coolant.invalidSeverity = Severity::Warning;
  coolant.timeoutSeverity = Severity::Caution;
  assert(m.update(c, b, 120).health == Health::Caution);
  Frame temp = {140, 0x18feee00, {255}, 8, true, false};
  b.receive(temp, 0);
  auto out = m.update(c, b, 140);
  assert(out.results[1].reason == Reason::Invalid &&
         out.health == Health::Warning);
  temp.data[0] = 120;
  temp.ms = 160;
  b.receive(temp, 0);
  assert(m.update(c, b, 160).green);
  temp.data[0] = 131;
  temp.ms = 180;
  b.receive(temp, 0);
  assert(m.update(c, b, 180).green);
  // Escalating through caution preserves the first debounce clock.
  temp.data[0] = 142;
  temp.ms = 280;
  b.receive(temp, 0);
  assert(m.update(c, b, 280).green);
  assert(m.update(c, b, 380).health == Health::Caution);
  assert(m.update(c, b, 480).health == Health::Warning);
  b.readings[1].value = 97;
  assert(m.update(c, b, 500).health == Health::Warning);
  b.readings[1].value = 96;
  assert(m.update(c, b, 520).health == Health::Warning);
  assert(m.update(c, b, 819).health == Health::Warning);
  assert(m.update(c, b, 820).health == Health::Caution);
  oil.enabled = oil.required = oil.runningOnly = oil.use[0] = true;
  oil.limit[0] = 150;
  oil.activateMs = oil.recoverMs = 0;
  assert(valid(c));
  assert(m.update(c, b, 840).health == Health::Communication);
  Frame pressure = {860, 0x18feef00, {0, 0, 0, 30}, 8, true, false};
  b.receive(pressure, 0);
  out = m.update(c, b, 860);
  assert(out.results[1].health == Health::Caution &&
         out.results[2].health == Health::Warning);
  assert(out.results[2].reason == Reason::LowWarning &&
         out.health == Health::Warning && out.red && !out.green);
  b.readings[0].value = 0;
  c.stoppedWarning = 0;
  out = m.update(c, b, 880);
  assert(out.results[2].reason == Reason::Paused &&
         out.health == Health::Caution);
  assert(m.update(c, b, 2280).results[1].reason == Reason::Timeout);
  b.readings[0].value = 1800;
  assert(m.update(c, b, 2860).health == Health::Communication);
  oil.enabled = oil.required = false;
  coolant.enabled = coolant.required = false;
  assert(m.update(c, b, 2880).green);
}
void schemaTest() {
  Config c = example(), copy;
  char buffer[configCapacity];
  assert(c.ipLast == 200 && c.schema == 2 && !c.dhcp);
  assert(encode(c, buffer, sizeof buffer));
  std::string old = buffer;
  old.erase(old.find(",\"rules\""));
  old += "}";
  old.replace(old.find("\"schema\":2"), 10, "\"schema\":1");
  old.replace(old.find("\"ipLast\":200"), 12, "\"ipLast\":100");
  assert(!parse(old, copy));
  assert(parse(old, copy, true) && copy.ipLast == 200 && copy.confirmed &&
         copy.highWarning == 2200);
  for (auto &r : copy.extra)
    assert(!r.enabled && !r.required);
  old.replace(old.find("\"ipLast\":100"), 12, "\"ipLast\":123");
  old.replace(old.find("\"dhcp\":0"), 8, "\"dhcp\":1");
  assert(parse(old, copy, true) && copy.ipLast == 123 && copy.dhcp);
  c.ipLast = 100;
  auto &r = c.extra[0];
  r.enabled = r.use[0] = r.use[3] = true;
  r.limit[0] = -21.25;
  r.limit[3] = 90.125;
  r.hysteresis = 0.625;
  assert(encode(c, buffer, sizeof buffer) && parse(buffer, copy, true));
  assert(copy.ipLast == 100 && copy.extra[0].limit[0] == -21.25 &&
         copy.extra[0].limit[3] == 90.125);
  for (auto bad : {"-41", "--2", "01", "1.000001", "NaN", "1e3", "90.125",
                   "nullx", "true"}) {
    std::string text = buffer;
    text.replace(text.find("-21.25000"), 9, bad);
    assert(!parse(text, copy));
  }
  std::string wrongId = buffer;
  wrongId.replace(wrongId.find("[110,"), 5, "[100,");
  assert(!parse(wrongId, copy) && copy.extra[0].limit[0] == -21.25);
  r.timeoutMs = 99;
  assert(!valid(c));
  r.timeoutMs = 100;
  r.invalidSeverity = Severity(0);
  assert(!valid(c));
  r.invalidSeverity = Severity::Communication;
  r.hysteresis = 60;
  assert(!valid(c));
  r.hysteresis = 1;
  r.enabled = false;
  r.required = true;
  assert(!valid(c));
  r.required = false;
  for (size_t i = 1; i < signalCount; ++i) {
    auto &rule = c.extra[i - 1];
    rule.enabled = true;
    auto &p = parameters[i];
    for (int j = 0; j < 4; ++j) {
      rule.use[j] = true;
      rule.limit[j] = p.offset + j * (p.maximum() - p.offset) / 5;
    }
  }
  assert(valid(c) && encode(c, buffer, sizeof buffer) && parse(buffer, copy));
  assert(!encode(c, buffer, 512));
}

int main() {
  multiSignal();
  schemaTest();
  decoding();
  registryTest();
  alarms();
  statesTest();
  configTest();
  puts("PASS decoding, alarms, engine states, configuration, multi-signal "
       "aggregation, schema migration");
}
