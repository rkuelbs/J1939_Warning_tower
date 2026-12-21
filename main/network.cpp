#include "board_config.hpp"
#include "esp_app_desc.h"
#include "esp_check.h"
#include "esp_eth.h"
#include "esp_event.h"
#include "esp_http_server.h"
#include "esp_netif.h"
#include "esp_system.h"
#include "lwip/ip4_addr.h"
#include "runtime.hpp"
#include <cstdarg>
#include <cstdio>
#include <cstring>
namespace hpu {
static esp_netif_t *interface;
extern const char page[] asm("_binary_index_html_start");
// HTTPD invokes handlers serially. Keep the response buffer off its stack.
struct Json {
  char data[10240];
  size_t used;
  bool failed;
  void add(const char *fmt, ...) __attribute__((format(printf, 2, 3))) {
    if (failed)
      return;
    va_list list;
    va_start(list, fmt);
    int n = vsnprintf(data + used, sizeof data - used, fmt, list);
    va_end(list);
    if (n < 0 || size_t(n) >= sizeof data - used)
      failed = true;
    else
      used += n;
  }
};
static void frame(Json &j, const Frame &f) {
  j.add("{\"id\":%lu,\"ms\":%lld,\"dlc\":%u,\"extended\":%d,\"remote\":%d,"
        "\"hex\":\"",
        static_cast<unsigned long>(f.id), f.ms, f.length, f.extended, f.remote);
  for (unsigned i = 0; !f.remote && i < 8 && i < f.length; ++i)
    j.add("%02X", f.data[i]);
  j.add("\"}");
}
static void report(Json &j, const Snapshot &s, bool diagnostics) {
  auto &b = s.bus;
  auto &o = s.output;
  j.add("{\"ms\":%lld,\"health\":\"%s\",\"engine\":\"%s\",\"green\":%d,\"red\":"
        "%d,\"maintenance\":%d,\"testing\":%d,\"saved\":%d,\"kbps\":%d,"
        "\"source\":%d,\"fps\":%u,\"signals\":[",
        s.now, states[int(o.health)], engines[int(o.engine)], o.green, o.red,
        s.maintenance, s.testing, s.storage, s.kbps, s.config.source, b.fps);
  for (size_t i = 0; i < std::size(parameters); ++i) {
    const auto &r = b.readings[i];
    auto p = parameters[i];
    const auto rule = s.config.rule(i);
    auto quality = r.at(s.now, rule.timeoutMs);
    const auto &result = o.results[i];
    j.add("%s{\"name\":\"%s\",\"unit\":\"%s\",\"spn\":%u,\"quality\":\"%s\","
          "\"value\":",
          i ? "," : "", p.name, p.unit, p.spn, qualities[int(quality)]);
    if (quality == Quality::Valid)
      j.add("%.5f", r.value);
    else
      j.add("null");
    j.add(",\"monitor\":%d,\"required\":%d,\"alarm\":\"%s\",\"reason\":\"%s\","
          "\"raw\":",
          rule.enabled, rule.required, states[int(result.health)],
          reasons[int(result.reason)]);
    if (r.received < 0 || r.quality == Quality::Malformed)
      j.add("null");
    else
      j.add("%lu", static_cast<unsigned long>(r.raw));
    j.add(",\"ms\":%lld,\"validAgeMs\":%lld,\"hz\":%u}", r.received,
          r.lastValid < 0 ? -1 : s.now - r.lastValid, r.hz);
  }
  j.add("]");
  if (diagnostics) {
    esp_netif_ip_info_t ip{};
    esp_netif_get_ip_info(interface, &ip);
    j.add(",\"board\":\"%s\",\"version\":\"%s\",\"git\":\"%s\",\"idf\":\"%s\","
          "\"reset\":%d,\"heap\":%lu,\"schema\":%d,\"radioPolicy\":\"Wi-Fi and "
          "BT excluded, RF unmeasured\",\"link\":%d,\"ip\":\"" IPSTR
          "\",\"listenOnly\":%d,\"controller\":%d,\"errors\":%u,\"dropped\":%u,"
          "\"total\":%u,\"extended\":%u,\"standard\":%u,\"supported\":%u,"
          "\"unsupported\":%u,\"last\":",
          board::name, esp_app_get_description()->version, GIT_REV,
          esp_get_idf_version(), int(esp_reset_reason()),
          static_cast<unsigned long>(esp_get_free_heap_size()), s.config.schema,
          esp_netif_is_netif_up(interface), IP2STR(&ip.ip), s.kbps != 0,
          s.controller, s.errors, s.dropped, b.total, b.extended,
          b.total - b.extended, b.supported, b.extended - b.supported);
    frame(j, b.latest);
    j.add(",\"eec1\":");
    frame(j, b.eec1);
    j.add(",\"observed\":[");
    bool comma = false;
    for (auto &a : b.observed)
      if (a.count) {
        j.add("%s[%u,%u,%u]", comma ? "," : "", a.pgn, a.source, a.count);
        comma = true;
      }
    j.add("],\"events\":[");
    for (unsigned i = 0; i < s.transitions && i < std::size(s.events); ++i) {
      auto &e = s.events[(s.transitions - i - 1) % std::size(s.events)];
      j.add("%s[%lld,\"%s\"]", i ? "," : "", e.ms, states[int(e.health)]);
    }
    j.add("]");
  }
  j.add("}");
}
static esp_err_t handle(httpd_req_t *r) {
  httpd_resp_set_hdr(r, "Cache-Control", "no-store");
  httpd_resp_set_hdr(r, "X-Frame-Options", "DENY");
  if (strncmp(r->uri, "/api/", 5))
    return httpd_resp_sendstr(r, page);
  httpd_resp_set_type(r, "application/json");
  static char json[configCapacity];
  static Snapshot s;
  static Json j;
  j.used = 0;
  j.failed = false;
  if (!strcmp(r->uri, "/api/parameters")) {
    j.add("[");
    for (size_t i = 1; i < signalCount; ++i) {
      const auto &p = parameters[i];
      j.add("%s{\"spn\":%u,\"name\":\"%s\",\"unit\":\"%s\",\"min\":%.5f,"
            "\"max\":%.5f,\"timeoutMs\":%d}",
            i == 1 ? "" : ",", p.spn, p.name, p.unit, p.offset, p.maximum(),
            p.timeoutMs);
    }
    j.add("]");
    return j.failed ? ESP_FAIL : httpd_resp_send(r, j.data, j.used);
  }
  if (r->method == HTTP_POST) {
    char type[32];
    if (httpd_req_get_hdr_value_str(r, "Content-Type", type, sizeof type) !=
            ESP_OK ||
        strcmp(type, "application/json") || r->content_len >= sizeof json)
      return httpd_resp_send_err(r, HTTPD_400_BAD_REQUEST,
                                 "Expected small JSON");
    size_t n = 0;
    while (n < r->content_len) {
      int got = httpd_req_recv(r, json + n, r->content_len - n);
      if (got <= 0)
        return ESP_FAIL;
      n += got;
    }
    snapshot(s);
    if (!s.maintenance)
      return httpd_resp_send_err(r, HTTPD_403_FORBIDDEN, "Hold BUT1");
    if (!strcmp(r->uri, "/api/test")) {
      if (std::string_view(json, n) != "{}" || !testRed())
        return httpd_resp_send_err(r, HTTPD_400_BAD_REQUEST,
                                   "Requires NORMAL and cooldown");
    } else {
      Config next;
      if (!parse({json, n}, next))
        return httpd_resp_send_err(r, HTTPD_400_BAD_REQUEST,
                                   "Invalid configuration");
      if (!save(next))
        return httpd_resp_send_err(r, HTTPD_500_INTERNAL_SERVER_ERROR,
                                   "Check BUT1 and NVS");
    }
    return httpd_resp_sendstr(r, "{\"ok\":true}");
  }
  snapshot(s);
  if (!strcmp(r->uri, "/api/config")) {
    if (!encode(s.config, json, sizeof json))
      return ESP_FAIL;
    return httpd_resp_sendstr(r, json);
  }

  report(j, s, !strcmp(r->uri, "/api/diagnostics"));
  if (j.failed)
    return httpd_resp_send_err(r, HTTPD_500_INTERNAL_SERVER_ERROR,
                               "Snapshot too large");
  return httpd_resp_send(r, j.data, j.used);
}
esp_err_t startNetwork(const Config &boot) {
#define CHECK(x) ESP_RETURN_ON_ERROR(x, "ETH", #x)
  CHECK(esp_netif_init());
  CHECK(esp_event_loop_create_default());
  esp_netif_config_t net = ESP_NETIF_DEFAULT_ETH();
  interface = esp_netif_new(&net);
  if (!interface)
    return ESP_ERR_NO_MEM;
  if (!boot.dhcp) {
    CHECK(esp_netif_dhcpc_stop(interface));
    esp_netif_ip_info_t ip{};
    IP4_ADDR(&ip.ip, 10, 68, 10, boot.ipLast);
    IP4_ADDR(&ip.netmask, 255, 255, 255, 0);
    CHECK(esp_netif_set_ip_info(interface, &ip));
  }
  eth_mac_config_t mac = ETH_MAC_DEFAULT_CONFIG();
  eth_phy_config_t phy = ETH_PHY_DEFAULT_CONFIG();
  phy.phy_addr = board::phyAddress;
  phy.reset_gpio_num = board::phyReset;
  eth_esp32_emac_config_t emac = ETH_ESP32_EMAC_DEFAULT_CONFIG();
  emac.smi_gpio = {board::mdc, board::mdio};
  emac.clock_config.rmii.clock_mode = EMAC_CLK_EXT_IN;
  emac.clock_config.rmii.clock_gpio =
      static_cast<emac_rmii_clock_gpio_t>(board::rmiiInput);
  auto m = esp_eth_mac_new_esp32(&emac, &mac);
  auto p = esp_eth_phy_new_lan87xx(&phy);
  if (!m || !p)
    return ESP_ERR_NO_MEM;
  esp_eth_config_t driver = ETH_DEFAULT_CONFIG(m, p);
  esp_eth_handle_t eth = nullptr;
  CHECK(esp_eth_driver_install(&driver, &eth));
  auto glue = esp_eth_new_netif_glue(eth);
  if (!glue)
    return ESP_ERR_NO_MEM;
  CHECK(esp_netif_attach(interface, glue));
  CHECK(esp_eth_start(eth));
  httpd_config_t cfg = HTTPD_DEFAULT_CONFIG();
  cfg.stack_size = 12288;
  cfg.max_uri_handlers = 9;
  cfg.lru_purge_enable = true;
  cfg.recv_wait_timeout = 2;
  httpd_handle_t server;
  CHECK(httpd_start(&server, &cfg));
  for (auto path :
       {"/", "/config", "/diagnostics", "/api/config", "/api/status",
        "/api/parameters", "/api/diagnostics", "/api/test"}) {
    httpd_uri_t route{};
    route.uri = path;
    route.handler = handle;
    route.method = HTTP_GET;
    if (!strcmp(path, "/api/test"))
      route.method = HTTP_POST;
    CHECK(httpd_register_uri_handler(server, &route));
    if (!strcmp(path, "/api/config")) {
      route.method = HTTP_POST;
      CHECK(httpd_register_uri_handler(server, &route));
    }
  }
  return ESP_OK;
#undef CHECK
}
} // namespace hpu
