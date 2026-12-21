#include "board_config.hpp"
#include "esp_log.h"
#include "esp_task_wdt.h"
#include "esp_timer.h"
#include "esp_twai.h"
#include "esp_twai_onchip.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/semphr.h"
#include "nvs_flash.h"
#include "runtime.hpp"
#include <atomic>
#include <cstring>
namespace hpu {
static Snapshot state;
// Publish readings together with the decisions made from them at 50 Hz.
static Bus incoming;
static SemaphoreHandle_t mutex;
static QueueHandle_t frames;
static twai_node_handle_t node;
static std::atomic<unsigned> dropped{0};
static nvs_handle_t store;
// Only startup and the serialized HTTP writer touch this cache.
static char stored[configCapacity];
static Monitor monitor;
static bool fault = false;
static Time testEnd = 0, sourceChanged = -1;
static Time now() { return esp_timer_get_time() / 1000; }
struct Lock {
  Lock() { xSemaphoreTake(mutex, portMAX_DELAY); }
  ~Lock() { xSemaphoreGive(mutex); }
};
void snapshot(Snapshot &out) {
  Lock lock;
  out = state;
}
static bool held() { return gpio_get_level(board::button) == 0; }
bool testRed() {
  Lock lock;
  if (!held() || state.output.health != Health::Normal ||
      now() < testEnd + 10000)
    return false;
  testEnd = now() + 3000;
  return true;
}
bool save(const Config &config) {
  static char json[configCapacity];
  if (!store || !encode(config, json, sizeof json) || !held())
    return false;
  if (!strcmp(json, stored))
    return true;
  // The HTTP task is the sole writer. Never hold the state mutex across flash
  // I/O.
  if (nvs_set_str(store, "limits", json) != ESP_OK ||
      nvs_commit(store) != ESP_OK)
    return false;
  strcpy(stored, json);
  Lock lock;
  if (config.source != state.config.source) {
    sourceChanged = now();
    incoming = Bus{};
    state.bus = incoming;
  }
  state.config = config;
  state.storage = true;
  monitor = {};
  testEnd = 0;
  return true;
}
static void load() {
  if (nvs_flash_init() != ESP_OK ||
      nvs_open("hpu", NVS_READWRITE, &store) != ESP_OK) {
    fault = true;
    return;
  }
  size_t size = sizeof stored;
  auto result = nvs_get_str(store, "limits", stored, &size);
  if (result == ESP_OK && size > 0)
    state.storage = parse({stored, size - 1}, state.config, true);
  else if (result != ESP_ERR_NVS_NOT_FOUND &&
           result != ESP_ERR_NVS_INVALID_LENGTH)
    fault = true;
  if (!state.storage) {
    stored[0] = 0;
    ESP_LOGW("HPU", "Missing or incompatible settings. Commissioning required");
  }
}
static bool received(twai_node_handle_t handle,
                     const twai_rx_done_event_data_t *, void *) {
  Frame f{};
  f.ms = now();
  twai_frame_t rx{};
  rx.buffer = f.data;
  rx.buffer_len = sizeof f.data;
  BaseType_t wake = pdFALSE;
  if (twai_node_receive_from_isr(handle, &rx) == ESP_OK) {
    f.id = rx.header.id;
    f.extended = rx.header.ide;
    f.remote = rx.header.rtr;
    f.length = rx.header.dlc;
    if (xQueueSendFromISR(frames, &f, &wake) != pdTRUE)
      ++dropped;
  } else
    ++dropped;
  return wake == pdTRUE;
}
static void receiver(void *) {
  Frame f;
  for (;;) {
    if (xQueueReceive(frames, &f, portMAX_DELAY)) {
      Lock lock;
      if (f.ms > sourceChanged)
        incoming.receive(f, state.config.source);
    }
  }
}
static bool listen(int kbps) {
  frames = xQueueCreate(64, sizeof(Frame));
  if (!frames)
    return false;
  twai_onchip_node_config_t cfg{};
  cfg.io_cfg = {GPIO_NUM_NC, board::canRx, GPIO_NUM_NC, GPIO_NUM_NC};
  cfg.bit_timing.bitrate = kbps * 1000;
  cfg.flags.enable_listen_only = true;
  twai_event_callbacks_t callbacks{};
  callbacks.on_rx_done = received;
  return twai_new_node_onchip(&cfg, &node) == ESP_OK &&
         twai_node_register_event_callbacks(node, &callbacks, nullptr) ==
             ESP_OK &&
         xTaskCreate(receiver, "CAN", 4096, nullptr, 12, nullptr) == pdPASS &&
         twai_node_enable(node) == ESP_OK;
}
static void outputs(bool green, bool red) {
  static bool previousGreen = false, previousRed = true;
  if (green != previousGreen) {
    ESP_ERROR_CHECK(gpio_set_level(board::relayGreen, green));
    previousGreen = green;
  }
  if (red != previousRed) {
    ESP_ERROR_CHECK(gpio_set_level(board::relayRedNC, !red));
    previousRed = red;
  }
}
static void evaluate(void *) {
  ESP_ERROR_CHECK(esp_task_wdt_add(nullptr));
  TickType_t tick = xTaskGetTickCount();
  Time lastRate = 0;
  unsigned total = 0, counts[std::size(parameters)] = {};
  int source = -1;
  for (;;) {
    bool log = false;
    double rpm = 0;
    {
      Lock lock;
      auto t = state.now = now();
      auto &b = incoming;
      if (source != state.config.source) {
        source = state.config.source;
        total = 0;
        memset(counts, 0, sizeof counts);
        lastRate = t;
      }
      state.maintenance = held();
      state.dropped = dropped.load();
      if (t - lastRate >= 1000) {
        b.fps = (b.total - total) * 1000 / (t - lastRate);
        total = b.total;
        for (size_t i = 0; i < std::size(parameters); ++i) {
          auto &r = b.readings[i];
          r.hz = (r.count - counts[i]) * 1000 / (t - lastRate);
          counts[i] = r.count;
        }
        lastRate = t;
        twai_node_status_t status{};
        twai_node_record_t record{};
        if (node && twai_node_get_info(node, &status, &record) == ESP_OK) {
          state.controller = int(status.state);
          state.errors = record.bus_err_num;
        } else
          fault = true;
        log = true;
        rpm = b.readings[0].value;
      }
      auto next = monitor.update(state.config, b, t, fault);
      if (next.health != state.output.health || !state.transitions) {
        state.events[state.transitions++ % std::size(state.events)] = {
            t, next.health};
      }
      if (next.health != Health::Normal)
        testEnd = 0;
      state.testing = t < testEnd;
      if (state.testing) {
        next.green = false;
        next.red = true;
      }
      state.bus = b;
      state.output = next;
      outputs(next.green, next.red);
      log = log && next.quality == Quality::Valid;
    }
    if (log)
      ESP_LOGI("HPU", "RPM %.3f", rpm);
    ESP_ERROR_CHECK(esp_task_wdt_reset());
    vTaskDelayUntil(&tick, pdMS_TO_TICKS(20));
  }
}
static void outputPin(gpio_num_t pin, int level) {
  ESP_ERROR_CHECK(gpio_set_level(pin, level));
  gpio_config_t cfg{};
  cfg.pin_bit_mask = 1ULL << pin;
  cfg.mode = GPIO_MODE_OUTPUT;
  ESP_ERROR_CHECK(gpio_config(&cfg));
}
} // namespace hpu
extern "C" void app_main() {
  using namespace hpu;
  outputPin(board::canTx, 1);
  outputPin(board::irTx, 0);
  outputPin(board::relayGreen, 0);
  outputPin(board::relayRedNC, 0);
  gpio_config_t input{};
  input.pin_bit_mask = 1ULL << board::button;
  input.mode = GPIO_MODE_INPUT;
  ESP_ERROR_CHECK(gpio_config(&input));
  mutex = xSemaphoreCreateMutex();
  ESP_ERROR_CHECK(mutex ? ESP_OK : ESP_ERR_NO_MEM);
  load();
  static Config boot;
  boot = state.config;
  if (held()) {
    boot.dhcp = 0;
    boot.ipLast = defaultHost;
    ESP_LOGW("HPU", "BUT1 network recovery 10.68.10.200");
  }
  if (listen(boot.kbps)) {
    state.kbps = boot.kbps;
    ESP_LOGI("HPU", "%s %s CAN listen-only %d kbps TX detached. Wi-Fi / BT off",
             board::name, GIT_REV, boot.kbps);
  } else {
    fault = true;
    ESP_LOGE("HPU", "CAN failed");
  }
  ESP_ERROR_CHECK(
      xTaskCreate(evaluate, "monitor", 5120, nullptr, 14, nullptr) == pdPASS
          ? ESP_OK
          : ESP_ERR_NO_MEM);
  ESP_ERROR_CHECK_WITHOUT_ABORT(startNetwork(boot));
}
