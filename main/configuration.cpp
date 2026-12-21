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
    FIELD(schema, 1, 1),         FIELD(confirmed, 0, 1),
    FIELD(source, 0, 253),       FIELD(kbps, 250, 500),
    FIELD(lowWarning, 0, 8031),  FIELD(lowCaution, 0, 8031),
    FIELD(highCaution, 0, 8031), FIELD(highWarning, 0, 8031),
    FIELD(hysteresis, 0, 4000),  FIELD(activateMs, 0, 10000),
    FIELD(recoverMs, 0, 30000),  FIELD(timeoutMs, 100, 30000),
    FIELD(runningRpm, 1, 8031),  FIELD(graceMs, 0, 60000),
    FIELD(stoppedWarning, 0, 1), FIELD(flash, 0, 1),
    FIELD(dhcp, 0, 1),           FIELD(ipLast, 1, 254)};
#undef FIELD
bool valid(const Config &c) {
  for (auto f : fields)
    if (c.*f.member < f.min || c.*f.member > f.max)
      return false;
  if (c.kbps != 250 && c.kbps != 500)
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
  for (auto f : fields) {
    int n =
        snprintf(out, space, "%c\"%s\":%d",
                 f.member == &Config::schema ? '{' : ',', f.name, c.*f.member);
    if (n < 0 || size_t(n) >= space)
      return false;
    out += n;
    space -= n;
  }
  return space >= 2 && snprintf(out, space, "}") == 1;
}
// Flat, complete integer objects only. No recursive descent or heap
// allocations.
bool parse(std::string_view s, Config &dest) {
  auto skip = [&] {
    s.remove_prefix(std::min(s.size(), s.find_first_not_of(" \t\r\n")));
  };
  auto take = [&](char ch) {
    skip();
    if (s.empty() || s.front() != ch)
      return false;
    s.remove_prefix(1);
    return true;
  };
  Config next;
  bool seen[std::size(fields)] = {};
  if (!take('{'))
    return false;
  for (size_t n = 0; n < std::size(fields); ++n) {
    if ((n && !take(',')) || !take('"'))
      return false;
    auto end = s.find('"');
    if (end == s.npos)
      return false;
    auto key = s.substr(0, end);
    s.remove_prefix(end + 1);
    size_t i = 0;
    while (i < std::size(fields) && key != fields[i].name)
      ++i;
    if (i == std::size(fields) || seen[i] || !take(':'))
      return false;
    seen[i] = true;
    skip();
    if (s.empty() || s.front() < '0' || s.front() > '9')
      return false;
    auto result =
        std::from_chars(s.data(), s.data() + s.size(), next.*fields[i].member);
    if (result.ec != std::errc{} ||
        (s.front() == '0' && result.ptr != s.data() + 1))
      return false;
    s.remove_prefix(result.ptr - s.data());
  }
  if (!take('}') || !valid(next))
    return false;
  skip();
  if (!s.empty())
    return false;
  dest = next;
  return true;
}
} // namespace hpu
