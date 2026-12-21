#include "configuration.hpp"
#include <charconv>
#include <cstdio>
#include <iterator>
namespace hpu {
struct Field {
  const char *name;
  int Config::*member;
  int min, max;
};
#define FIELD(x, a, b) {#x, &Config::x, a, b}
static constexpr Field fields[] = {
    FIELD(schema, 2, 2),         FIELD(confirmed, 0, 1),
    FIELD(source, 0, 253),       FIELD(kbps, 250, 500),
    FIELD(lowWarning, 0, 8031),  FIELD(lowCaution, 0, 8031),
    FIELD(highCaution, 0, 8031), FIELD(highWarning, 0, 8031),
    FIELD(hysteresis, 0, 4000),  FIELD(activateMs, 0, 10000),
    FIELD(recoverMs, 0, 30000),  FIELD(timeoutMs, 100, 30000),
    FIELD(runningRpm, 1, 8031),  FIELD(graceMs, 0, 60000),
    FIELD(stoppedWarning, 0, 1), FIELD(flash, 0, 1),
    FIELD(dhcp, 0, 1),           FIELD(ipLast, 1, 254)};
#undef FIELD

Rule Config::rule(size_t i) const {
  if (i)
    return extra[i - 1];
  Rule rpm;
  rpm.enabled = rpm.required = true;
  rpm.limit[0] = lowWarning;
  rpm.limit[1] = lowCaution;
  rpm.limit[2] = highCaution;
  rpm.limit[3] = highWarning;
  for (auto &flag : rpm.use)
    flag = true;
  rpm.hysteresis = hysteresis;
  rpm.activateMs = activateMs;
  rpm.recoverMs = recoverMs;
  rpm.timeoutMs = timeoutMs;
  return rpm;
}
static bool validRule(const Parameter &p, const Rule &r) {
  if ((r.required && !r.enabled) || r.timeoutMs < 100 || r.timeoutMs > 60000 ||
      r.activateMs < 0 || r.activateMs > 10000 || r.recoverMs < 0 ||
      r.recoverMs > 30000)
    return false;
  for (auto severity : {r.timeoutSeverity, r.invalidSeverity})
    if (int(severity) < 1 || int(severity) > 3)
      return false;
  if (!(r.hysteresis >= 0 && r.hysteresis <= p.maximum() - p.offset))
    return false;
  int last = -1;
  for (int j = 0; j < 4; ++j) {
    if (!r.use[j])
      continue;
    double x = r.limit[j];
    if (!(x >= p.offset && x <= p.maximum()))
      return false;
    if (last >= 0 &&
        x <= r.limit[last] + (last < 2 && j >= 2 ? 2 * r.hysteresis : 0))
      return false;
    if (j < 2 ? x + r.hysteresis >= p.maximum() : x - r.hysteresis <= p.offset)
      return false;
    last = j;
  }
  return !r.enabled || r.required || last >= 0;
}
bool valid(const Config &c) {
  for (auto f : fields)
    if (c.*f.member < f.min || c.*f.member > f.max)
      return false;
  if (c.kbps != 250 && c.kbps != 500)
    return false;
  for (size_t i = 1; i < signalCount; ++i)
    if (!validRule(parameters[i], c.extra[i - 1]))
      return false;
  if (!c.confirmed &&
      !(c.lowWarning || c.lowCaution || c.highCaution || c.highWarning))
    return true;
  return c.lowWarning > 0 && c.lowWarning < c.lowCaution &&
         c.lowCaution + 2 * c.hysteresis < c.highCaution &&
         c.highCaution < c.highWarning && c.runningRpm <= c.lowCaution;
}
bool encode(const Config &c, char *out, size_t space) {
  if (!valid(c))
    return false;
  auto write = [&](const char *fmt, auto... args) {
    int n = snprintf(out, space, fmt, args...);
    if (n < 0 || size_t(n) >= space)
      return false;
    out += n;
    space -= n;
    return true;
  };
  for (auto f : fields)
    if (!write("%c\"%s\":%d", f.member == &Config::schema ? '{' : ',', f.name,
               c.*f.member))
      return false;
  if (!write(",\"rules\":["))
    return false;
  for (size_t i = 1; i < signalCount; ++i) {
    const auto &r = c.extra[i - 1];
    if (!write("%s[%u,%d,%d,%d", i == 1 ? "" : ",", parameters[i].spn,
               r.enabled, r.required, r.runningOnly))
      return false;
    for (int j = 0; j < 4; ++j) {
      if (r.use[j]) {
        if (!write(",%.5f", r.limit[j]))
          return false;
      } else if (!write(",null"))
        return false;
    }
    if (!write(",%.5f,%d,%d,%d,%d,%d]", r.hysteresis, r.activateMs, r.recoverMs,
               r.timeoutMs, int(r.timeoutSeverity), int(r.invalidSeverity)))
      return false;
  }
  return write("]}");
}
// Restricted JSON grammar. Fixed row count, no recursion or dynamic allocation.
struct Reader {
  std::string_view s;
  void skip() {
    s.remove_prefix(std::min(s.size(), s.find_first_not_of(" \t\r\n")));
  }
  bool take(char ch) {
    skip();
    if (s.empty() || s.front() != ch)
      return false;
    s.remove_prefix(1);
    return true;
  }
  bool integer(int &value) {
    skip();
    if (s.empty() || s.front() < '0' || s.front() > '9')
      return false;
    auto result = std::from_chars(s.data(), s.data() + s.size(), value);
    if (result.ec != std::errc{} ||
        (s.front() == '0' && result.ptr != s.data() + 1))
      return false;
    s.remove_prefix(result.ptr - s.data());
    return true;
  }
  bool decimal(double &v) {
    skip();
    bool negative = s.substr(0, 1) == "-";
    if (negative) {
      s.remove_prefix(1);
      if (s.empty() || s.front() < '0' || s.front() > '9')
        return false;
    }
    int whole;
    if (!integer(whole))
      return false;
    int frac = 0, scale = 1;
    if (!s.empty() && s.front() == '.') {
      s.remove_prefix(1);
      while (!s.empty() && s.front() >= '0' && s.front() <= '9' &&
             scale < 100000) {
        frac = frac * 10 + (s.front() - '0');
        scale *= 10;
        s.remove_prefix(1);
      }
      if (scale == 1)
        return false;
    }
    v = (negative ? -1 : 1) * (whole + double(frac) / scale);
    return true;
  }
  bool rules(Config &c) {
    if (!take('['))
      return false;
    for (size_t i = 1; i < signalCount; ++i) {
      Rule &r = c.extra[i - 1];
      int id;
      if ((i > 1 && !take(',')) || !take('[') || !integer(id) ||
          unsigned(id) != parameters[i].spn)
        return false;
      for (auto flag : {&r.enabled, &r.required, &r.runningOnly}) {
        int n;
        if (!take(',') || !integer(n) || n > 1)
          return false;
        *flag = n;
      }
      for (int j = 0; j < 4; ++j) {
        if (!take(','))
          return false;
        skip();
        if (s.substr(0, 4) == "null") {
          s.remove_prefix(4);
          continue;
        }
        r.use[j] = true;
        if (!decimal(r.limit[j]))
          return false;
      }
      if (!take(',') || !decimal(r.hysteresis))
        return false;
      int timeout, invalid;
      for (auto field :
           {&r.activateMs, &r.recoverMs, &r.timeoutMs, &timeout, &invalid})
        if (!take(',') || !integer(*field))
          return false;
      r.timeoutSeverity = Severity(timeout);
      r.invalidSeverity = Severity(invalid);
      if (!take(']'))
        return false;
    }
    return take(']');
  }
};
bool parse(std::string_view text, Config &dest, bool allowLegacy) {
  if (text.size() >= configCapacity)
    return false;
  Reader in{text};
  Config next;
  bool seen[std::size(fields)] = {}, hasRules = false;
  if (!in.take('{'))
    return false;
  for (size_t n = 0;; ++n) {
    if (n > std::size(fields) || (n && !in.take(',')) || !in.take('"'))
      return false;
    auto end = in.s.find('"');
    if (end == in.s.npos)
      return false;
    auto key = in.s.substr(0, end);
    in.s.remove_prefix(end + 1);
    if (!in.take(':'))
      return false;
    if (key == "rules") {
      if (hasRules || !in.rules(next))
        return false;
      hasRules = true;
    } else {
      size_t i = 0;
      while (i < std::size(fields) && key != fields[i].name)
        ++i;
      if (i == std::size(fields) || seen[i] ||
          !in.integer(next.*fields[i].member))
        return false;
      seen[i] = true;
    }
    if (in.take('}'))
      break;
  }
  for (bool present : seen)
    if (!present)
      return false;
  in.skip();
  if (!in.s.empty())
    return false;
  if (allowLegacy && next.schema == 1 && !hasRules) {
    next.schema = 2;
    if (next.ipLast == 100)
      next.ipLast = defaultHost;
  } else if (!hasRules || next.schema != 2)
    return false;
  if (!valid(next))
    return false;
  dest = next;
  return true;
}
} // namespace hpu
