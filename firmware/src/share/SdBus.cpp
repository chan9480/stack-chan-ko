#include <Arduino.h>
#include <soc/gpio_reg.h>
#include <soc/gpio_sig_map.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include "SdBus.h"

// Avatar.cpp(namespace m5avatar)が定義。描画ループはこのフラグを見てループ境界で
// 描画を止める(vTaskSuspend のように描画途中で止めないのでデッドロックしない)。
namespace m5avatar { extern volatile bool g_avatar_sd_pause; extern volatile bool g_avatar_sd_paused; }
using m5avatar::g_avatar_sd_pause;
using m5avatar::g_avatar_sd_paused;

// SD access now also happens on background tasks (e.g. the external-data
// refresh task reading SC_SecConfig.yaml) while the loop task may be streaming
// an MP3. A recursive mutex serializes those users; the depth counter (touched
// only by the owning task) makes nested lock/unlock on one task safe, so the
// avatar pause is lifted only by the outermost unlock.
static SemaphoreHandle_t s_sdMux = NULL;
static int s_depth = 0;

static void ensure_mux() {
  // First call happens during setup() on the loop task, before other tasks use SD.
  if (s_sdMux == NULL) s_sdMux = xSemaphoreCreateRecursiveMutex();
}

void sd_bus_lock() {
  ensure_mux();
  xSemaphoreTakeRecursive(s_sdMux, portMAX_DELAY);
  if (++s_depth > 1) return;   // already paused by this task
#if defined(ARDUINO_M5STACK_CORES3)
  g_avatar_sd_pause = true;   // LCD 描画タスクにループ境界での一時停止を要求
  // draw() がループ境界に到達して ACK を返すまで待つ(進行中の draw() を分断しない)。
  uint32_t t0 = millis();
  while (!g_avatar_sd_paused && (millis() - t0 < 300)) delay(2);

  // Panel_M5StackCoreS3::cs_control(true) と同じ操作で GPIO35 を FSPI MISO 入力に固定。
  // 描画タスクが止まっている間 GPIO35 は SD の MISO として機能し続ける。
  *(volatile uint32_t*)GPIO_FUNC35_OUT_SEL_CFG_REG = FSPIQ_OUT_IDX;
  *(volatile uint32_t*)GPIO_ENABLE1_W1TC_REG = 1u << (GPIO_NUM_35 & 31);
#endif
}

void sd_bus_unlock() {
  if (s_sdMux == NULL || s_depth <= 0) return;   // unbalanced unlock: ignore
  if (--s_depth == 0) {
#if defined(ARDUINO_M5STACK_CORES3)
    g_avatar_sd_pause = false;   // 描画再開。次の draw() の cs_control が GPIO35 を D/C に戻す
#endif
  }
  xSemaphoreGiveRecursive(s_sdMux);
}
