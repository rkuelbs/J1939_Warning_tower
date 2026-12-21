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
void alarms() {
  auto c = example();
  Alarm a;
  assert(a.evaluate(1800, c, 0) == Health::Normal);
  assert(a.evaluate(1600, c, 1) == Health::Caution);
  assert(a.evaluate(1625, c, 2) == Health::Caution);
  assert(a.evaluate(1626, c, 3) == Health::Normal);
  assert(a.evaluate(1400, c, 4) == Health::Warning);
  assert(a.evaluate(1426, c, 5) == Health::Caution);
  assert(a.evaluate(2000, c, 6) == Health::Caution);
  assert(a.evaluate(2300, c, 7) == Health::Warning);
  assert(a.evaluate(2175, c, 8) == Health::Warning);
  assert(a.evaluate(2174, c, 9) == Health::Caution);
  a = {};
  c.activateMs = 100;
  c.recoverMs = 300;
  assert(a.evaluate(1000, c, 0) == Health::Normal);
  assert(a.evaluate(1000, c, 99) == Health::Normal);
  assert(a.evaluate(1000, c, 100) == Health::Warning);
  assert(a.evaluate(1800, c, 200) == Health::Warning);
  assert(a.evaluate(1800, c, 499) == Health::Warning);
  assert(a.evaluate(1800, c, 500) == Health::Normal);
}
void statesTest() {
  Bus bus;
  Monitor m;
  auto c = example();
  auto &r = bus.readings[0];
  assert(m.update({}, r, 0).health == Health::Unconfigured);
  c.graceMs = 100;
  assert(m.update(c, r, 0).health == Health::Initializing);
  assert(m.update(c, r, 100).health == Health::Communication);
  bus.receive(eec(), 0);
  auto normal = m.update(c, r, 100);
  assert(normal.green && !normal.red && normal.engine == Engine::Running);
  assert(m.update(c, r, 1100).engine == Engine::Unknown);
  assert(m.update(c, r, 1100).health == Health::Communication);
  r.received = 1200;
  r.value = 100;
  assert(m.update(c, r, 1200).engine == Engine::Starting);
  r.value = 1800;
  assert(m.update(c, r, 1220).green);
  r.value = 0;
  auto stopped = m.update(c, r, 1240);
  assert(stopped.engine == Engine::Stopped &&
         stopped.health == Health::Warning && stopped.red);
  c.stoppedWarning = 0;
  assert(m.update(c, r, 1260).green);
  r.quality = Quality::Unavailable;
  assert(m.update(c, r, 1280).health == Health::Communication);
  assert(m.update(c, r, 1300, true).health == Health::Internal);
  r.quality = Quality::Valid;
  r.value = 1500;
  c.flash = 1;
  c.timeoutMs = 5000;
  assert(m.update(c, r, 1400).red);
  assert(!m.update(c, r, 3400).red);
  c.activateMs = 200;
  m = {};
  assert(!m.update(c, r, 3500).green);
  r.value = 1800;
  assert(m.update(c, r, 3520).green);
  r.value = 1200;
  assert(m.update(c, r, 3540).green);
  assert(m.update(c, r, 3740).health == Health::Warning);
}
void configTest() {
  for (auto path : {"docs/factory.json", "docs/bench.json"}) {
    std::ifstream file(path);
    std::ostringstream data;
    data << file.rdbuf();
    Config imported;
    assert(parse(data.str(), imported) && !imported.confirmed);
    if (imported.lowWarning == 0) {
      char factory[512], defaults[512];
      assert(encode(imported, factory, sizeof factory));
      assert(encode({}, defaults, sizeof defaults));
      assert(std::string(factory) == defaults);
    }
  }
  Config c = example(), out;
  char json[512];
  assert(valid(c) && valid({}) && encode(c, json, sizeof json));
  assert(parse(json, out) && out.confirmed && out.lowWarning == 1400);
  assert(!parse("", out) && !parse("{}", out) &&
         !parse(std::string(json) + "x", out));
  for (auto bad :
       {"NaN", "1.0", "01", "-1", "2147483649", "2", "true", "null"}) {
    auto text = std::string(json);
    text.replace(text.find('1'), 1, bad);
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
  c.schema = 2;
  assert(!valid(c));
  c = example();
  c.hysteresis = 200;
  assert(!valid(c));
}
int main() {
  decoding();
  alarms();
  statesTest();
  configTest();
  puts("PASS decoding, alarms, engine states, configuration");
}
