// **The entry of the system** (0.190.90, and the only one since 0.190.176): `app_main`, which is the point where the IDF lets an application start.
//
// The body is the one of the old `setup()`/`loop()` of the Arduino path and not a copy with ideas of its own: the board's current first, the
// PAL (console and queue) and the kernel, and then the kernel's turn forever. **This file belongs to every board band and not to one**
// (docs/50).
//
// **And the turn is no longer this task** (0.192.96, the owner: *«Do it, move it to psram with a new task in app_main. and make app_main
// have the minimum ram needed»*): here the kernel's task is created, the kernel boots and turns there, and this function **returns**. When
// `app_main` returns, `main_task` does `vTaskDelete(NULL)` and its kilobytes go back to the internal heap: what is left down here only has
// to cover the current, the PAL and the birth of the task, and that is why `CONFIG_ESP_MAIN_TASK_STACK_SIZE` goes down to the IDF's default value
// (3 584 B, docs/50, docs/75). The stack of this task **cannot go to the PSRAM** —the why is in `kTurnStack`— and what is needed is that it
// be asked for **before anything else**, and that is also in `kTurnStack`.
//
// **`ESP_PLATFORM` and nothing else**: this file must not enter the native builds —the emulator and the tests have their
// `main` in `lib/hal_emulator/` and have no FreeRTOS—, and what says so is the IDF platform (docs/50, docs/85).
#if defined(ESP_PLATFORM)

#include <stdio.h>

#include <esp_heap_caps.h>
#include <esp_rom_sys.h>
#include <freertos/FreeRTOS.h>
#include <freertos/idf_additions.h>
#include <freertos/semphr.h>
#include <freertos/task.h>

#include "hal/hal.h"
#include "kernel/kernel.h"
#include "pal/pal.h"

// **And the IDF pieces that our code includes** (0.190.90): a PlatformIO library is not an IDF component, so its
// dependency finder does not know that we use LittleFS, USB-Serial-JTAG or the chip's clock; citing them here is what makes them
// enter the build and what puts their headers within reach of `lib/` (docs/50, docs/80). **The old ADC is not there on purpose**: its
// header itself shouts that it is deprecated and the component enters anyway through `battery.cpp`, which is the one that uses it (docs/50).
#include <driver/uart.h>
#include <driver/usb_serial_jtag.h>
#include <esp_littlefs.h>
#include <esp_log.h>
#include <esp_timer.h>
#include <nvs.h>
#include <soc/rtc.h>

namespace {

// **The stack of the turn is in the chip's RAM, and not for pleasure** (0.192.97, 0.192.96 tried it in the PSRAM and the board said so at the first
// boot): `spi_flash_disable_interrupts_caches_and_other_cpu` **asserts** that the stack pointer of the current is in the DRAM
// (`cache_utils.c:154`, `esp_task_stack_is_sane_cache_disabled`), because writing or erasing the flash turns the cache off and a stack in the PSRAM
// would be a page that cannot be read in the middle of the operation. **And the turn is exactly the task that touches the flash**: the sessions, `/cfg`,
// the apps' files, a capture. With the stack in the PSRAM what comes out is:
//
//     assert failed: spi_flash_disable_interrupts_caches_and_other_cpu cache_utils.c:154 (esp_task_stack_is_sane_cache_disabled())
//
// **And `xTaskCreate` cannot give it the PSRAM even if it wanted to**: in IDF 5.1 FreeRTOS's `pvPortMalloc` is
// `heap_caps_malloc(size, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT)` (`freertos/heap_idf.c:71`), so the stack of **any** task
// that is not created through the capabilities door comes from the chip's RAM, always.
//
// **What does count is WHEN those sixteen kilobytes are asked for** (0.192.98). The IDF task asked for them at the boot of the
// system, with the heap still whole; 0.192.96 moved them to be asked for at the end of `app_main`, and what a `malloc` of sixteen
// kilobytes in an already populated heap does is **split in half the biggest hole there was**. The result is not that there is less memory: it is
// that the **biggest hole** goes down, and the radio needs a single one of thirty kilobytes and scalar to turn on. On the board it was seen
// like this —`free heap 79.3 KB` and `largest block 31.0 KB`, and `wifi connect` answering `ESP_ERR_NO_MEM; 53623 B free, largest 26612 B`—,
// with the radio having worked before the change. That is why the task is created **up here, before the PAL and before anything else
// of this file**, which is exactly the point where the IDF created it (docs/50, docs/75).
const uint32_t kTurnStack = 16 * 1024;
// **The priority and the core of the turn are the ones the IDF task had** (`ESP_TASK_MAIN_PRIO` = 1 and `CONFIG_ESP_MAIN_TASK_AFFINITY` =
// CPU0): the turn is what has to give way to everything —the glass, the keys, the radio— and not the other way round (docs/30, docs/50).
const uint8_t kTurnPriority = 1;
const BaseType_t kTurnCore = 0;

// **A mark that cannot be lost** (0.200.69): the ROM's own door and a wait for the wire, because a line written and left in
// the FIFO when `pal::init` installs the console driver half a line later is a line that never arrives — measured on the board
// with the 0.200.69: `the board is taking me` and then the console's own line, with the rest gone (docs/50).
void say(const char* text) {
  esp_rom_printf("%s", text);
  // Five milliseconds are fifty-seven bytes at 115 200: more than the whole line, FIFO and shift register included.
  vTaskDelay(pdMS_TO_TICKS(5));
}

// **The margin of the task from here**, said before leaving: the water mark of the stack that is about to be given back, that is the number with
// which it is decided whether the 3 584 B of `CONFIG_ESP_MAIN_TASK_STACK_SIZE` are the ones needed or whether some are still left over (docs/50, docs/75).
void say_the_stack_of_this_task() {
  const UBaseType_t words = uxTaskGetStackHighWaterMark(nullptr);
  esp_rom_printf("the boot needed %u B of the main task's stack, of %u\r\n",
           static_cast<unsigned>(words * sizeof(StackType_t)),
           static_cast<unsigned>(CONFIG_ESP_MAIN_TASK_STACK_SIZE));
}

// **The kernel, and its turn forever**: what there was before in the body of `app_main` after the PAL (docs/30, docs/50). **It waits for a
// signal before doing anything**: this task is born before the console exists —that is the price of asking for its stack with the heap still
// whole— and without the signal a clock tick between the creation and `pal::init` would leave it calling `kernel::boot` on a PAL that is not
// there yet. The signal arrives by parameter and not through a shared variable, which is what makes sure there is no moment in which someone has
// to read it while the other erases it (docs/50).
void the_turn(void* gate) {
  const SemaphoreHandle_t the_pal_is_up = static_cast<SemaphoreHandle_t>(gate);
  xSemaphoreTake(the_pal_is_up, portMAX_DELAY);
  vSemaphoreDelete(the_pal_is_up);
  kernel::boot(hal::platform());
  for (;;) {
    kernel::poll();
  }
}

}  // namespace

extern "C" void app_main() {
  // **Three markers for the IDF's log, and not for the system's** (0.190.90): the first flash of this environment went mute after
  // the bootloader's `entry` and there was no way to know whether what there was was a hang, a crash or a badly placed console. These
  // three lines go through the same port as the bootloader and say where the board is at every moment: before the current, after the current and
  // after the PAL. When `pal::init` fails it is said and no mute loop is made, which is the worst a board can do (docs/50, docs/85).
  // **The markers go through the ROM's door and not through the IDF's log** (0.200.69): the Paper keeps the IDF at WARN so
  // that its own lines do not fall into the log a person reads (`CONFIG_LOG_DEFAULT_LEVEL_WARN`, docs/50), and with
  // `ESP_LOGI` these three markers —the ones that say where a board that went mute got to— were dropped on exactly the
  // band that had a mute boot. **And `esp_rom_printf` and not `printf`**, because these lines come out before the console
  // exists: written with `stdout`, what `uart_driver_install` does half a line later goes away with the buffer and the marker
  // arrives cut («the board is taking me»), which is exactly what these three lines must not do (seen on the
  // board with 0.200.69, docs/50).
  say("the board is taking its power\r\n");
  hal::platform().hold_the_power();
  say("the kernel, in a task of its own\r\n");
  // **The turn, and this is the first thing that asks for memory** (0.192.98): its stack is in the DRAM because the flash demands it (see
  // `kTurnStack`), and what is chosen is **when**: here, with the heap as the IDF left it, and not at the end of `app_main`, where
  // sixteen kilobytes split in half the hole the radio needs whole (docs/50, docs/75). The task is born stopped at `gate`.
  const SemaphoreHandle_t gate = xSemaphoreCreateBinary();
  const bool born = gate != nullptr && xTaskCreatePinnedToCore(&the_turn, "lunok_turn", kTurnStack, static_cast<void*>(gate),
                                                              kTurnPriority, nullptr, kTurnCore) == pdPASS;
  if (!born) {
    ESP_LOGW("LUNOK", "the task of the turn did not start: the kernel runs on this task's stack, which is the boot's size");
    if (gate != nullptr) vSemaphoreDelete(gate);
  }
  say("the PAL: the console and the queue\r\n");
  if (!pal::init()) {
    ESP_LOGE("LUNOK", "the PAL did not come up: there is no console and no queue to run on");
    for (;;) {
      vTaskDelay(pdMS_TO_TICKS(1000));
    }
  }
  say_the_stack_of_this_task();
  if (!born) {
    // **There is no task and the kernel stays here**: `the_turn` is not called with a signal that no longer exists (docs/50).
    kernel::boot(hal::platform());
    for (;;) {
      kernel::poll();
    }
  }
  // **And the kernel can start, and this task ends here**: `main_task` does `vTaskDelete(NULL)` and its kilobytes go back to the heap
  // internal (docs/50, docs/75). The signal is the last thing this task does, and from here there is nothing that looks at it again.
  xSemaphoreGive(gate);
}

#endif  // ESP_PLATFORM
