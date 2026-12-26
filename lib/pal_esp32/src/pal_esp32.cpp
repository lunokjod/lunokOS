// PAL for ESP32 + Arduino.
//
// Two rules live here and nowhere else: how to queue events (FreeRTOS) and how
// to talk to the serial port (Arduino Serial). The kernel sees neither.
// **Two consoles and a single home** (0.190.90): with the Arduino core the console is `Serial`; without the core it is the peripheral the
// board has it connected to —the USB-Serial-JTAG on the T5 E-Paper S3 Pro, the UART0 on the rest— and what this file asks of it is five
// answers: write, flush, how many bytes there are, read one and start. The rest of the file does not know which of the two it has underneath
// (docs/30, docs/50).
#include <driver/uart.h>
#include <esp_intr_alloc.h>
// **The USB-Serial-JTAG only exists on the chip that has it** (0.190.166): on the ESP32 of always the console is the UART0 and the header
// of that peripheral is not there, so it is included only when the environment says the console is the USB (docs/50).
#if defined(LUNOK_CONSOLE_USB) && LUNOK_CONSOLE_USB
#include <hal/usb_serial_jtag_ll.h>
#endif
#include <esp_random.h>
#include <esp_system.h>
#include <esp_timer.h>
#include <freertos/semphr.h>
#include <stdio.h>
#include <unistd.h>

#include <bootloader_random.h>
#include <driver/gpio.h>
#include <esp_cpu.h>
#include <esp_idf_version.h>
#include <esp_attr.h>
#include <esp_heap_caps.h>
// **`esp_ptr_external_ram` is what says whether a pointer is in the PSRAM** (0.192.92): the map of the memory separates the two homes by the
// address and not by a flag, and the chip is the one that knows where its RAM ends (docs/50, docs/75).
#include <esp_memory_utils.h>
#include <esp_wifi.h>
#include <esp_log.h>
#include <esp_vfs.h>
#include <sys/stat.h>
#include <errno.h>
#include <stdarg.h>
#include <esp_rom_sys.h>
#include <esp_random.h>
#include <esp_system.h>
#include <esp_timer.h>
#include <freertos/FreeRTOS.h>
// **`xTaskCreateWithCaps` is what knows how to make a task with its stack in the PSRAM** (0.192.95): the TCB stays internal —the port demands it— and
// the stack goes where the caller says (docs/50, docs/75).
#include <freertos/idf_additions.h>
#include <freertos/queue.h>
#include <freertos/task.h>

// **And the log, which belongs to the HAL and not to this house**: the wire's thread says whether it starts or not, and this side already speaks of it from the
// terminal (0.190.243, and `console_line.cpp` in this same library does the same) (docs/50).
#include "hal/log.h"
#include "esp32/stack.h"  // where a task's stack can live, according to the chip (0.200.35)
#include <hal/uart_ll.h>
// **`sdkconfig.h` explicit**: in a library of the project it does not arrive on its own, and what is down here is an `#if` about a symbol of its own
// (docs/45). **The console's**, which says whether this side speaks through the UART or through the USB-Serial-JTAG (docs/50).
#include "sdkconfig.h"

#include "esp32/console_line.h"
#include "pal/pal.h"

// **The IDF's colour and this system's colour are two things, and the guardian of before is no longer there** (0.190.227). Until yesterday there was an
// `#error` here that stopped the compilation if `CONFIG_LOG_COLORS` was on (the owner: *«I asked you to disable the ANSI of the esp_idf
// configuration… can you find it and remove it?»*), because a line of the IDF with codes arrived at the port with nobody able to remove them. **Since
// 0.190.226 this system's colour goes through a filter** (`shell::filter_ansi`, `ansi on|off`) and the owner has turned `CONFIG_LOG_COLORS`
// on in every side with a `-D` in `platformio.ini`: what is left of the guardian is this note, because **what the IDF writes itself does not
// go through the filter** —they are its lines, not this house's log's— and whoever turns this symbol on in a session with no terminal will see
// the codes written. The `# CONFIG_LOG_COLORS is not set` of the `sdkconfig.defaults` stays there: it is the board's default, and the `-D` is the
// session's choice (docs/50, docs/80, docs/85).

// **The board's console when there is no Arduino core** (0.190.90): the five answers this file asks for, on the
// peripheral the board has. The bytes that arrive are kept in a small ring so that `available()` and `read()` —which is how this
// file reads— ask without losing anything (docs/30, docs/50).
// The console is the USB when the environment asks for it (`LUNOK_CONSOLE_USB`) and it is the UART0 in all the other cases (docs/50).
// **And since 0.190.176 there is no other voice**: `ARDUINO_USB_CDC_ON_BOOT` was the Arduino core's, which this project no longer
// compiles (docs/50).
#if defined(LUNOK_CONSOLE_USB) && LUNOK_CONSOLE_USB
#define LUNOK_HAVE_USB_CONSOLE 1
#else
#define LUNOK_HAVE_USB_CONSOLE 0
#endif

// **The UART's event queue** (0.190.190): the driver's ISR leaves one event per burst of bytes there, and the PAL's reader thread
// blocks on it. It is from here and not from `EspSystem` because whoever creates it is `LunokSerial::begin` —`uart_driver_install` wants the queue in its hand— and whoever
// waits for it is the thread, so it has to live between the two (docs/50).
// **How many UART events can pile up**: the reader empties it as fast as it can and the bytes stay in the driver's ring either
// way, so eight is much more than what is needed and enough for a burst not to lose any (docs/50).
//
// **And on a board that speaks through the chip's USB there is no UART queue**: the two names were compiled everywhere and this board kept a
// pointer to nothing, which is a compilation warning on every build (0.192.97). Now they are in the branch that uses them (docs/50).
#if !LUNOK_HAVE_USB_CONSOLE
const int kUartEvents = 8;
static QueueHandle_t g_uart_events = nullptr;
#endif

// **This file's two clocks, before whoever uses them** (0.190.243): the queue of the wire waits with a ceiling and needs the
// millisecond clock and a delay, and a function declared after its reader does not exist for it (docs/45).
inline void lunok_delay_ms(uint32_t ms) { vTaskDelay(pdMS_TO_TICKS(ms > 0 ? ms : 1)); }
inline uint32_t lunok_now_ms() { return static_cast<uint32_t>(esp_timer_get_time() / 1000); }

class LunokSerial {
 public:
  // **The wire's pen, made with the object** (0.190.247): four tasks write here and asking for it later would be a lock that two of
  // them could make at once. Recursive, because whoever has the pen asks for it again when it goes down to `put_on_the_wire` (docs/50).
  LunokSerial() { pen_ = xSemaphoreCreateRecursiveMutex(); }

  // **On the USB, neither the IDF's driver nor an interrupt of its own: the FIFO is emptied when it is asked** (0.190.91, the first flash that did not
  // let you type). With the `esp_driver_usb_serial_jtag` driver the output was there and the input was not —the board spoke and did not hear—, and an
  // interrupt of its own crashes with the xtensa's linker when our `lib/` puts it in IRAM (`l32r: literal placed after use`). What
  // does fit with this house is what it does: the PAL's reader asks every **millisecond** (0.190.190), and at 115 200 baud that is
  // eleven bytes in a FIFO of sixty-four. It is emptied whole into the ring and the turn reads from there (docs/30, docs/50).
  //
  // **And on the UART, the driver's queue** (0.190.190): the peripheral's ISR leaves an event there and the reader thread blocks on it, so
  // this side asks nothing and the key does not wait for any polling (docs/50).
  bool begin(uint32_t baud) {
#if LUNOK_HAVE_USB_CONSOLE
    (void)baud;
    usb_serial_jtag_ll_disable_intr_mask(USB_SERIAL_JTAG_LL_INTR_MASK);
    usb_serial_jtag_ll_clr_intsts_mask(USB_SERIAL_JTAG_LL_INTR_MASK);
    uint8_t stale[64];
    while (usb_serial_jtag_ll_rxfifo_data_available() > 0) {
      if (usb_serial_jtag_ll_read_rxfifo(stale, sizeof(stale)) <= 0) break;
    }
    usb_serial_jtag_ll_txfifo_flush();
    (void)start_the_wire();
    return true;
#else
    uart_config_t config = {};
    config.baud_rate = static_cast<int>(baud);
    config.data_bits = UART_DATA_8_BITS;
    config.parity = UART_PARITY_DISABLE;
    config.stop_bits = UART_STOP_BITS_1;
    config.flow_ctrl = UART_HW_FLOWCTRL_DISABLE;
    // **The baud cannot come from the APB** (0.190.177, the rubbish at the ATOM's port on 21/11): the UART takes its baud from its source
    // clock, and `UART_SCLK_DEFAULT` is the **APB** — so the moment the chip's power management moved the APB the console printed
    // rubbish until it moved back (`cpu 80 to 240 MHz` and the rest of the run garbled, seen on the board). **REF_TICK** is one
    // megahertz derived from the APB and held there when the APB changes, which is exactly what a console wants, and the S3 has the
    // crystal itself. The divisor of 115 200 on 1 MHz is 8,68 and the peripheral takes it with the fractional part (docs/50, docs/60).
#if defined(CONFIG_IDF_TARGET_ESP32)
    config.source_clk = UART_SCLK_REF_TICK;
#elif defined(CONFIG_IDF_TARGET_ESP32S3)
    config.source_clk = UART_SCLK_XTAL;
#else
    config.source_clk = UART_SCLK_DEFAULT;
#endif
    // **The driver's event queue is the interrupt** (0.190.190): with a queue, the UART's ISR posts `UART_DATA` and the
    // reader thread waits on it instead of asking `available()` every few milliseconds; the bytes are not touched, because the event only says
    // that there are some and whoever reads them is the turn (docs/50).
    //
    // **And the level of this interrupt is not a detail** (0.200.65, the `Interrupt wdt timeout on CPU0` of the Paper): without a
    // level in the flags the IDF picks **any of levels 1, 2 or 3** (`ESP_INTR_FLAG_LOWMED`, `intr_alloc.c`), and level 1 of this
    // board is full —Wi-Fi, Bluetooth, SPI, the touch—, so the serial port fell to **level 2/3**. Two things go with
    // that and both are bad: an interrupt of level 2/3 **mutes the tick** (level 1) while it runs, and `portYIELD_FROM_ISR`
    // stops being legal in a handler that is not level 1. With the tick muted for eight hundred milliseconds the interrupt watchdog
    // kills the board, and the trace shows precisely the vector of levels 2/3 (`_xt_medint2`) with the serial port on top (docs/50, docs/95).
    // **Level 1, then, and in the IRAM if the build allows it**: the serial port's handler has to be able to run even if the flash's cache
    // is off, which is what a write to the disc or a big paint does.
#if CONFIG_UART_ISR_IN_IRAM
    const int wire_flags = ESP_INTR_FLAG_LEVEL1 | ESP_INTR_FLAG_IRAM;
#else
    // **The IRAM flag is only said if the build can meet it**: with `CONFIG_UART_ISR_IN_IRAM` off the IDF removes it and
    // warns about it on the console, and a warning the build already knew about is a line that says nothing (docs/50).
    const int wire_flags = ESP_INTR_FLAG_LEVEL1;
#endif
    // **And if level 1 is full, the console rules** (0.200.65): an interrupt of level 2/3 can make the tick fall again, but a
    // board with no serial port cannot even be diagnosed. Level 1 is tried and, if there is no room, whatever there is stays —the usual
    // path— and what is left is said when the log can already write to it (docs/50, docs/95).
    esp_err_t wired_up = uart_driver_install(UART_NUM_0, 1024, 0, kUartEvents, &g_uart_events, wire_flags);
    const bool at_level_one = (wired_up == ESP_OK);
    if (!at_level_one) {
      wired_up = uart_driver_install(UART_NUM_0, 1024, 0, kUartEvents, &g_uart_events, 0);
    }
    if (wired_up != ESP_OK) return false;
    if (!at_level_one) {
      hal::logf(pal::kLogWarn, "CONSOLE",
                "the wire has no level-1 interrupt of its own: it keeps the first free one, which mutes the tick while it runs");
    }
    if (uart_param_config(UART_NUM_0, &config) != ESP_OK) return false;
    // **And the wire's thread, here** (0.190.243): the terminal has to be up and waiting before the first line of the system, and a
    // serial that did not come up writes from the caller as it always did (docs/50).
    (void)start_the_wire();
    return true;
#endif
  }

  void setDebugOutput(bool) {}

  // **The wire has its own thread** (0.190.243, the owner: *«the serial terminal has to be multitasking. The terminal has to be initialised and
  // stay waiting. It will go to a system task so it can keep serving the user even if the screen is stealing a lot of
  // turn time»*).
  //
  // **What happened without this**: `write()` put the bytes into the UART *from the turn*, and this house's driver has no output ring
  // —`uart_driver_install(…, 1024, 0, …)`—, so a log line, a `help` table or the drawing of the login **waited for
  // the wire inside the turn**: a thousand one hundred bytes at 115 200 baud are ninety milliseconds in which the kernel can look at neither the touch nor the
  // panel. With the wire's thread, the turn only **leaves the bytes in the queue** and comes back at once; whoever waits for the line is a task.
  //
  // **And it is a queue and not a direct write when there is an editor**: the drawing of the prompt and `linenoise`'s echo go through `::write(1)`
  // —they are the component's and cannot be intercepted without putting a VFS driver of their own there—, so before touching the wire through
  // this side the queue is emptied (`flush`), and the turn cannot leave anything in the middle of a redraw (docs/30, docs/50).
  //
  // **The size is two kilobytes and comes from the heap**: a fixed queue of these is DRAM the Paper does not have (docs/75) and a `malloc` from this
  // heap ends up in the PSRAM when there is one. If the heap does not give it, `write` is still the usual one and it says so in the log: a board without
  // the wire's thread has to write anyway.
  static const size_t kWireBytes = 2048;
  // **What one that writes waits per place in the queue, and since 1.0.0 a lot more** (the owner: *«on the m5-atom strange things happen with
  // the serial»*): the old ceiling was two hundred milliseconds, and the drawing of the login is **1 991 bytes of ANSI —173 ms at
  // 115 200 bauds— that arrive in thirty small writes**, so what was left half-queued was abandoned in silence and the
  // terminal received a drawing without its codes (`\x1b[58D` lost is the drawing shifted to the right, `\x1b[0;34m` cut is the
  // `4m` printed in the middle). **Now the queue is not thrown away**: whoever writes waits for the wire until it fits, with the cable as the only
  // limit and the counter below for the rest (docs/30, docs/50, docs/75).
  static const uint32_t kFullMostMs = 2000;

  bool start_the_wire() {
    if (wire_on_) return true;
    if (wire_ == nullptr) wire_ = static_cast<uint8_t*>(malloc(kWireBytes));
    if (wire_lock_ == nullptr) wire_lock_ = xSemaphoreCreateMutex();
    if (wire_wake_ == nullptr) wire_wake_ = xSemaphoreCreateBinary();
    if (wire_ == nullptr || wire_lock_ == nullptr || wire_wake_ == nullptr) {
      hal::logf(pal::kLogWarn, "CONSOLE", "no memory for the queue of the wire: the console writes from the caller as it always did");
      return false;
    }
    // **And the cable's two tasks, too** (0.192.95): three and two kilobytes that the chip's RAM does not have to pay, because they are not code or
    // anything a DMA has to read; if the PSRAM has no room, they are made from the usual one (docs/50, docs/75).
    // **And only where the chip allows it** (0.200.35): on the ESP32 `CONFIG_SPIRAM_ALLOW_STACK_EXTERNAL_MEMORY` is `n` by default and
    // `xTaskCreateStaticPinnedToCore` calls `abort()` if the stack is not internal —the Paper did not boot because of that very thing, with this
    // task in the trace—; on the S3 it is `y` and the stack goes to the extra memory as always (docs/50, docs/75).
    bool wired = false;
    if (hal::the_stack_can_be_in_the_extra()) {
      wired = xTaskCreateWithCaps(&LunokSerial::wire_trampoline, "pal_tx", kWireStack, this, kWirePriority, nullptr,
                                  MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT) == pdPASS;
    }
    const bool in_the_extra = wired;
    if (!wired) {
      wired = xTaskCreate(&LunokSerial::wire_trampoline, "pal_tx", kWireStack, this, kWirePriority, nullptr) == pdPASS;
    }
    if (!wired) {
      hal::logf(pal::kLogWarn, "CONSOLE", "the task of the wire did not start: the console writes from the caller as it always did");
      return false;
    }
    wire_on_ = true;
    hal::logf(pal::kLogInfo, "CONSOLE", "the wire is its own task (%u bytes of queue)", static_cast<unsigned>(kWireBytes));
    // **And where its stack lives, always said** (0.192.98): the same reason as the line editor's — a silent fallback is a save that never
    // happened and nobody knows (docs/50, docs/75).
    hal::logf(in_the_extra ? pal::kLogInfo : pal::kLogWarn, "CONSOLE", "the wire's %u B of stack are %s",
              static_cast<unsigned>(kWireStack), in_the_extra ? "in the extra memory" : "in the board's RAM (the extra memory said no)");
    return true;
  }

  // **The mirror, at the door and before the queue** (0.196.0): the bytes a person reads on the wire are the bytes a second reader gets, and
  // what is not done is waiting for it —a mirror that blocked the console would be a second thing the board has to wait for— nor
  // calling it with the pen in hand, because the mirror can write to the log and the log writes here (docs/50).
  void mirror(pal::IConsole::Mirror sink) { mirror_ = sink; }

  size_t write(const uint8_t* data, size_t len) {
    if (data == nullptr || len == 0) return 0;
    if (mirror_ != nullptr && !in_the_mirror_) {
      in_the_mirror_ = true;
      mirror_(data, len);
      in_the_mirror_ = false;
    }
    if (!wire_on_) return put_on_the_wire(data, len);

    // **The turn leaves the bytes and goes away**: what makes this a queue and not a wait is that only a full queue makes the caller wait,
    // and then with a ceiling. A line of the log is forty bytes and a screen is a couple of thousand, so the ceiling is the wire and
    // not the queue.
    //
    // **And every write is whole or is not** (0.190.247): the piece this call leaves in the queue is copied with the pen in hand, so
    // two writes from different tasks never mix inside the queue. **The pen is not waited for with the queue full**: whoever empties it is
    // `pal_tx`, and if whoever waits had the pen, the wire would never advance — what is done is letting it go, waiting a millisecond and
    // trying again, which is exactly what this queue has always done (docs/50).
    size_t done = 0;
    const uint32_t started = lunok_now_ms();
    while (done < len) {
      const size_t piece = put_in_the_queue(data + done, len - done);
      done += piece;
      if (done < len) {
        // **And the ceiling is not time but the wire**: it is only abandoned if the thread is not there (a queue with no task would never
        // be emptied), which is the only thing that justifies throwing anything away. The time looked at is the cable's: 11 520 bytes per second (docs/50).
        if (!wire_on_ || lunok_now_ms() - started >= kFullMostMs) break;
        lunok_delay_ms(1);
      }
    }
    // **Outside the `+=`** (0.190.248 and 1.0.0): `left_behind_bytes_` is `volatile` because `mem` reads it without the lock, and a
    // compound assignment on a `volatile` is a compiler warning —and with this house's `-Werror`, an error— (docs/75).
    if (done < len) left_behind_bytes_ = left_behind_bytes_ + static_cast<uint32_t>(len - done);
    return done;
  }

  // **The bytes that have not reached the wire** (1.0.0): what a console that gives up has to be able to say. Outside the queue
  // there is nothing to count, so the number is the whole life of the board's and `mem` can show it (docs/30, docs/75).
  uint32_t the_bytes_left_behind() const { return left_behind_bytes_; }

  // **The piece left in the queue, with the pen in hand** (0.190.247): what fits goes in whole and nothing else can be written between its
  // first and its last byte. When the whole write does not fit, what fits goes in anyway —a big write is written in pieces and what cannot
  // happen is that they get mixed *inside*— and what is left waits for the wire to empty (docs/50).
  size_t put_in_the_queue(const uint8_t* data, size_t len) {
    Pen pen(pen_);
    size_t piece = 0;
    (void)xSemaphoreTake(wire_lock_, portMAX_DELAY);
    const size_t room = kWireBytes - wire_used_;
    if (room > 0) {
      piece = (len < room) ? len : room;
      for (size_t i = 0; i < piece; ++i) {
        wire_[(wire_head_ + i) % kWireBytes] = data[i];
      }
      wire_head_ = (wire_head_ + piece) % kWireBytes;
      wire_used_ = wire_used_ + piece;
    }
    (void)xSemaphoreGive(wire_lock_);
    if (piece > 0) (void)xSemaphoreGive(wire_wake_);
    return piece;
  }

  // **And the flush waits for the queue before the peripheral's register**: what a caller wants from `flush` is that the words are on the
  // wire, and they are not while the queue still holds them (docs/50, docs/60). **The pen is not held while the queue is waited for** (0.190.247):
  // whoever empties it is `pal_tx` and a lock in the hand of whoever waits would be a dead lock; it is taken afterwards, to wait for the peripheral, which is the last
  // stretch of the path.
  void flush() {
    if (wire_on_) {
      // **The ceiling is the cable's and not a hundred milliseconds** (1.0.0): two kilobytes at 11 520 bytes per second are a hundred and
      // seventy-eight milliseconds, so the hundred's ceiling ate the drawing of the login and left the editor writing the
      // prompt on top of a drawing that was still coming out. What is waited for is the queue **and** the piece that the wire task has
      // already taken but not yet put down — without that, an empty queue does not mean a quiet wire— (docs/30, docs/50, docs/75).
      const uint32_t started = lunok_now_ms();
      while (true) {
        (void)xSemaphoreTake(wire_lock_, portMAX_DELAY);
        const bool quiet = (wire_used_ == 0) && (wire_in_flight_ == 0);
        (void)xSemaphoreGive(wire_lock_);
        if (quiet) break;
        if (lunok_now_ms() - started >= kFlushMostMs) break;
        lunok_delay_ms(1);
      }
    }
    Pen pen(pen_);
    wait_the_wire();
  }
  void flush(bool) { flush(); }

 private:
  // **A single pen on the wire** (0.190.247, the owner: *«writing to the serial port has to be exclusive (shell, vs all the rest of the code)»*):
  // the guard takes the lock at the door and gives it back on every way out, so what does not get mixed is the whole write and not
  // the piece. It is recursive because `write` holds it and goes down to `put_on_the_wire` (docs/30, docs/50).
  struct Pen {
    explicit Pen(SemaphoreHandle_t lock) : pen(lock) {
      if (pen != nullptr) (void)xSemaphoreTakeRecursive(pen, portMAX_DELAY);
    }
    ~Pen() {
      if (pen != nullptr) (void)xSemaphoreGiveRecursive(pen);
    }
    Pen(const Pen&) = delete;
    Pen& operator=(const Pen&) = delete;
    SemaphoreHandle_t pen;
  };

  SemaphoreHandle_t pen_ = nullptr;
  static const size_t kWireStack = 3072;
  static const uint8_t kWirePriority = 2;   // above the turn and the reader, below the radios
  // **The ceiling of a flush, and what two kilobytes cost on the cable**: 2 048 bytes at 115 200 8N1 are 178 ms, and what is looked at
  // here is emptying them, not waiting for a thread that does not end —one second is five times the worst case of a full queue and short enough for
  // a stuck cable not to eat the system— (docs/50).
  static const uint32_t kFlushMostMs = 1000;

  static void wire_trampoline(void* self) {
    static_cast<LunokSerial*>(self)->wire_loop();
  }

  // **The wire's task**: waits for the turn to leave something and puts it on the wire, chunk by chunk. What it takes out of the
  // queue is contiguous —a ring gives a run up to its end— and a write of a run is one `put_on_the_wire`, so two lines of
  // log never mix even if they come from different tasks.
  void wire_loop() {
    static const size_t kChunk = 512;   // a run at a time: the stack of this task is three kilobytes and not eight
    uint8_t chunk[kChunk];
    for (;;) {
      (void)xSemaphoreTake(wire_wake_, portMAX_DELAY);
      while (true) {
        size_t took = 0;
        (void)xSemaphoreTake(wire_lock_, portMAX_DELAY);
        if (wire_used_ > 0) {
          const size_t tail = (wire_head_ + kWireBytes - wire_used_) % kWireBytes;
          took = (kWireBytes - tail < wire_used_) ? (kWireBytes - tail) : wire_used_;
          if (took > kChunk) took = kChunk;
          for (size_t i = 0; i < took; ++i) chunk[i] = wire_[tail + i];
          // **Outside the `-=`** (0.190.248): `wire_used_` is `volatile` because `flush` reads it without the lock, and a compound assignment on a
          // `volatile` is discouraged by the compiler —and with this house's `-Werror`, that is an error— (docs/50).
          wire_used_ = wire_used_ - took;
        }
        // **The piece that leaves the queue is not on the cable yet** (1.0.0): `wire_used_` goes down before writing, and a `flush` that
        // only looked at the queue would think the wire is empty while this piece is still going out. It is the hole that made the editor
        // start drawing the prompt on top of the login's drawing (docs/50).
        if (took > 0) wire_in_flight_ = wire_in_flight_ + took;
        (void)xSemaphoreGive(wire_lock_);
        if (took == 0) break;
        (void)put_on_the_wire(chunk, took);
        (void)xSemaphoreTake(wire_lock_, portMAX_DELAY);
        wire_in_flight_ = wire_in_flight_ - took;
        (void)xSemaphoreGive(wire_lock_);
      }
    }
  }

  // **The one that puts the bytes on the peripheral**, and the usual one: the terminal's single pen, the USB's FIFO or `uart_write_bytes`.
  size_t put_on_the_wire(const uint8_t* data, size_t len) {
    if (data == nullptr || len == 0) return 0;
    Pen pen(pen_);
#if LUNOK_HAVE_USB_CONSOLE
    // **The special path that is left, and it is only for this side** (1.0.1): on the USB-Serial-JTAG the wire is the IDF driver's —it has
    // its own lock, its buffer and its interrupts—, and what this house can do is write to it through the descriptor as the editor does
    // when the terminal is up. **On the UART it is not there**: there the descriptor is this file's queue (`wire_write_from_the_descriptor`)
    // and the `::write(1)` would open again the second door we had closed (docs/50).
    if (pal::the_line_editor_owns_the_console()) {
      size_t done = 0;
      while (done < len) {
        const int wrote = static_cast<int>(::write(STDOUT_FILENO, data + done, len - done));
        if (wrote <= 0) break;
        done += static_cast<size_t>(wrote);
      }
      return done;
    }
#endif
#if LUNOK_HAVE_USB_CONSOLE
    // The peripheral's FIFO is sixty-four bytes and the chip empties it by itself; what fits is written and the turn is waited for. **The ceiling of
    // passes is the same criterion as the flush's**: a lost line is worse than nothing, but the board cannot stay here (docs/50).
    size_t done = 0;
    while (done < len) {
      int spins = 0;
      while (!usb_serial_jtag_ll_txfifo_writable()) {
        if (++spins > 200000) return done;
      }
      const uint32_t room = (len - done > 64) ? 64u : static_cast<uint32_t>(len - done);
      const int sent = usb_serial_jtag_ll_write_txfifo(data + done, room);
      if (sent <= 0) break;
      done += static_cast<size_t>(sent);
      usb_serial_jtag_ll_txfifo_flush();
    }
    return done;
#else
    // **And until it all fits** (1.0.0): `uart_write_bytes` answers how many bytes it took and the caller had already
    // taken them out of the queue, so a piece that did not fit was a piece lost for ever — half a colour sequence or
    // half a UTF-8 character, which is what was seen at the ATOM's port. The loop is the USB path's and for the same reason (docs/50).
    size_t done = 0;
    while (done < len) {
      const int sent = uart_write_bytes(UART_NUM_0, data + done, len - done);
      if (sent <= 0) break;
      done += static_cast<size_t>(sent);
    }
    return done;
#endif
  }

  // **The hundred-millisecond ceiling is the usual one** (0.190.69): a board that has to cut the power cannot wait for a thread that does not
  // end; what is lost if the thread does not end is half a line of the log and what was lost without the ceiling was the board. **And since
  // 0.190.243 this is the second step of the flush**: first the thread's queue and then the peripheral's register, or what stayed in the
  // queue would never arrive (docs/50, docs/60).
  void wait_the_wire() {
#if LUNOK_HAVE_USB_CONSOLE
    // **With the terminal, the FIFO is not ours** (0.190.222): the USB-Serial-JTAG driver has the peripheral and its ring, and pushing
    // the FIFO with the low-level calls would be putting a hand in it half way —what has been written through the VFS already goes out on its own—. The
    // same millisecond as always is let pass and that is it (docs/50).
    if (pal::the_line_editor_owns_the_console()) {
      vTaskDelay(pdMS_TO_TICKS(1));
      return;
    }
    // **What is in the FIFO comes out now** (0.190.91): the peripheral has no shift register to wait for, and what is left to
    // send is carried by the USB line; this pushes out what is already inside (docs/50).
    usb_serial_jtag_ll_txfifo_flush();
    vTaskDelay(pdMS_TO_TICKS(1));
#else
    (void)uart_wait_tx_done(UART_NUM_0, pdMS_TO_TICKS(100));
#endif
  }

 public:

  int available() {
#if LUNOK_HAVE_USB_CONSOLE
    take_what_the_fifo_has();
    return static_cast<int>(count_);
#else
    size_t waiting = 0;
    (void)uart_get_buffered_data_len(UART_NUM_0, &waiting);
    return static_cast<int>(waiting);
#endif
  }

  int read() {
#if LUNOK_HAVE_USB_CONSOLE
    if (count_ == 0) return -1;
    const int byte = ring_[head_];
    head_ = static_cast<uint16_t>((head_ + 1) % sizeof(ring_));
    --count_;
    return byte;
#else
    uint8_t byte = 0;
    return (uart_read_bytes(UART_NUM_0, &byte, 1, 0) == 1) ? byte : -1;
#endif
  }

 private:
  // **The wire's queue and its task** (0.190.243): the bytes the turn has handed over and the task that puts them on the wire. The
  // ring is a `malloc` of two kilobytes —DRAM is what the Paper does not have— and the two semaphores are the lock of the ring and the
  // shout that says there is work.
  uint8_t* wire_ = nullptr;
  size_t wire_head_ = 0;            // where the next byte of the queue goes
  volatile size_t wire_used_ = 0;   // how many are waiting, and read by `flush` without the lock
  // **The piece that has already left the queue and is still going to the cable** (1.0.0), and **what has been left along the way**: the first is what
  // makes a flush honest —a queue with zero in it is not a quiet wire— and the second is what a console that gives up owes a
  // person, which is what `mem` shows (docs/30, docs/50).
  volatile size_t wire_in_flight_ = 0;
  volatile uint32_t left_behind_bytes_ = 0;
  SemaphoreHandle_t wire_lock_ = nullptr;
  SemaphoreHandle_t wire_wake_ = nullptr;
  volatile bool wire_on_ = false;
  // **The second mouth** (0.196.0): the mirror of the console and whether it is already inside, which is what stops a line of the
  // log written by the mirror from going back to the mirror (docs/50).
  pal::IConsole::Mirror mirror_ = nullptr;
  bool in_the_mirror_ = false;

#if LUNOK_HAVE_USB_CONSOLE
  // **What the peripheral has, towards the ring** (0.190.91): the FIFO is sixty-four bytes and the ring two hundred and fifty-six, so
  // a short burst fits whole and the kernel's turn reads it. A full ring drops the byte, which is the same as what the
  // chip's FIFO does when nobody empties it (docs/50).
  void take_what_the_fifo_has() {
    uint8_t chunk[64];
    while (count_ < sizeof(ring_) && usb_serial_jtag_ll_rxfifo_data_available() > 0) {
      const int got = usb_serial_jtag_ll_read_rxfifo(chunk, sizeof(chunk));
      if (got <= 0) return;
      for (int i = 0; i < got; ++i) {
        ring_[tail_] = chunk[i];
        tail_ = static_cast<uint16_t>((tail_ + 1) % sizeof(ring_));
        ++count_;
      }
    }
  }

  uint8_t ring_[256];
  uint16_t head_ = 0;
  uint16_t tail_ = 0;
  uint16_t count_ = 0;
#endif
};

LunokSerial g_lunok_serial;
#define LUNOK_SERIAL g_lunok_serial
inline void lunok_reboot() { esp_restart(); }
inline bool lunok_serial_begin() { return g_lunok_serial.begin(115200); }

// **The output descriptor is ours** (1.0.1, the owner: *«will it not be a matter of sending time? … ansi codes get broken or
// the prompt appears in the middle of a command»*). **It was not the time: it was two descriptors.** `linenoise` draws the prompt and the echo with
// `fwrite(stdout)` —it is the component's code and it cannot be told to write anywhere else—, and until now fd 1 went to the IDF's
// `_write`, which is **another way to the same UART** as this file's queue: two tasks, no order between them and no way
// to wait for them. With this VFS, fd 1 and 2 are the wire's queue —the same pen, the same order and the same `flush`—, and the
// prompt can never fall in the middle of a command because the command and the prompt are in the same queue, one after the other (docs/30, docs/50).
//
// **And the size of the bytes written through the descriptor is the queue's**: `fwrite` of one line of the editor is one whole write
// here, which is what makes the prompt impossible to split (docs/75).
ssize_t wire_write_from_the_descriptor(int fd, const void* data, size_t size) {
  (void)fd;
  return static_cast<ssize_t>(LUNOK_SERIAL.write(static_cast<const uint8_t*>(data), size));
}

// **A character terminal, and that is it**: `isatty(1)` has to say yes —`linenoise` and `newlib` ask it— and what newlib must not do
// is keep a line because the descriptor «is not interactive» (docs/50).
int wire_stat_from_the_descriptor(int fd, struct stat* info) {
  (void)fd;
  if (info == nullptr) {
    errno = EINVAL;
    return -1;
  }
  memset(info, 0, sizeof(*info));
  info->st_mode = S_IFCHR;
  return 0;
}

namespace pal {
namespace {
// **As many rows as tasks this board can have** (0.200.51): the turn, the three of the console, the IDF's event loop,
// the timer, the two of the IPC, lwIP, the host of NimBLE and the few the radio makes for itself, with room to spare. A task
// that does not fit is not lost in silence: `mem stacks` says how many there are and how many have been able to be written (docs/50, docs/75).
constexpr uint8_t kStackRowsMost = 24;


const uint16_t kQueueLength = 16;
// **What is left of polling** (0.190.190): the UART side has none any more (the driver's queue wakes it up), and the USB-Serial-JTAG's
// —which is read by hand— looks at the FIFO one by one. Five milliseconds were a quarter of a tenth of a second of latency per key that was not needed.
const uint32_t kReaderPeriodMs = 1;

// **The noise of this boot, taken once** (0.174.8). The chip's hardware RNG is a true one only while the radio is on
// —on this family the number is read out of the Wi-Fi peripheral's register, `WDEV_RND_REG`, and the entropy is the RF
// noise (docs/50)— and this system keeps the radio off until something asks for it, so at boot a `esp_random()` can hand
// back the same word every time. The chip's own answer for that case is `bootloader_random_enable()`: it mixes the SAR
// ADC's internal noise into the generator, is documented for use from the app early in the run, and **has to be let go
// before anything else touches the ADC** (the battery gauge of the Paper is an ADC pin, docs/50). So this is the whole
// window: enable, take eight bytes, disable — before the first widget of the system exists.
//
// **And what is mixed with it** is the microsecond count since the reset, because two boots of the same board are two
// different moments even when the amplifier of the ADC says the same thing twice.
//
// **Whether the radio of the chip is up** (0.178.6), which is the one question that decides whether the chip's generator
// is a true one: `esp_random()` is documented as true random **while Wi-Fi or Bluetooth is enabled**, because the entropy
// is the RF noise of the peripheral (docs/50). The driver answers `ESP_ERR_WIFI_NOT_INIT` when nobody has brought it up,
// and the mode is null while it is not started, so this is "the radio is on" and not "somebody asked for Wi-Fi once".
bool radio_is_up() {
  wifi_mode_t mode = WIFI_MODE_NULL;
  return esp_wifi_get_mode(&mode) == ESP_OK && mode != WIFI_MODE_NULL;
}

uint32_t mix32(uint32_t x) {
  x += 0x9E3779B9u;
  x = (x ^ (x >> 16)) * 0x21F0AAADu;
  x = (x ^ (x >> 15)) * 0x735A2D97u;
  return x ^ (x >> 15);
}

// **The last word this board drew, kept where a reset does not reach it** (0.178.8). The RTC memory of the chip is the
// one place that survives a reset, a panic and a deep sleep without touching the flash —which wears— and it is where
// the hour of `/rtc` lives too (docs/50, docs/70). **It does not survive the power going away**, and that is said in
// the docs: a board that has been unplugged starts from the noise of its own boot, which is exactly the case the ADC
// window exists for. With the last word mixed into the seed, **two runs of the same board cannot share a sequence**
// even if the entropy source hands back the same bytes twice, which was the fault this is here to close (docs/20).
//
// `RTC_NOINIT_ATTR` and not `RTC_DATA_ATTR`: an initialised variable is written on every boot and would erase what the
// boot before it left. The block is read as garbage the first time the power comes on, so it carries a magic and a
// check and a block that does not pass them is not mixed —it is not trusted, and it does not stop the boot either—.
struct Kept {
  uint32_t magic;
  uint32_t state;
  uint32_t serial;
  uint32_t check;
};
RTC_NOINIT_ATTR Kept g_kept;
const uint32_t kKeptMagic = 0x524E4721u;  // "RNG!"

uint32_t kept_check(uint32_t state, uint32_t serial) { return mix32(state ^ mix32(serial ^ kKeptMagic)); }

bool kept_is_sound() { return g_kept.magic == kKeptMagic && g_kept.check == kept_check(g_kept.state, g_kept.serial); }

void kept_write(uint32_t state, uint32_t serial) {
  g_kept.state = state;
  g_kept.serial = serial;
  g_kept.check = kept_check(state, serial);
  g_kept.magic = kKeptMagic;
}

struct Random {
  bool seeded = false;
  uint32_t state = 0;

  void seed() {
    if (seeded) return;
    seeded = true;
    uint32_t noise[2] = {0, 0};
    bootloader_random_enable();
    esp_fill_random(noise, sizeof(noise));
    bootloader_random_disable();
    const uint32_t us = static_cast<uint32_t>(esp_timer_get_time());
    // **And the word the run before left in the RTC memory**, if it left one: a reset is not a new world, and a board
    // whose entropy source says the same thing twice still gets two different sequences because the second boot knows
    // what the first one drew (docs/50).
    const uint32_t before = kept_is_sound() ? g_kept.state : 0;
    const uint32_t serial = kept_is_sound() ? (g_kept.serial + 1u) : 1u;
    // A zero state is a mixer that answers zero for ever, and `mix32` of anything is not zero.
    state = mix32(noise[0] ^ mix32(noise[1] ^ us ^ mix32(before ^ serial))) | 1u;
    kept_write(state, serial);
  }

  // **With the radio up the number is the chip's** (0.178.6): while the radio is on, `esp_random()` is a true random
  // word —the noise of the RF stage, docs/50— and that is what an app gets, so a session with Wi-Fi is not a session of
  // xorshift32. **And each of those words stirs the state of the mixer**, so that the sequence that answers when the
  // radio goes back down is not the one seeded at the boot any more. With the radio off this is the xorshift32 of the
  // boot, as it always was, because asking the chip then is asking a register that does not refresh (docs/20, docs/50).
  uint32_t next() {
    seed();
    if (radio_is_up()) {
      const uint32_t word = esp_random();
      state ^= mix32(word);
      if (state == 0) state = 1u;
      // **The word of the chip is the one the next boot should know**: it is the last thing this board said, and it is
      // written where a reset does not reach (a write to the RTC memory, not to the flash) (docs/50).
      kept_write(word, g_kept.serial);
      return word;
    }
    state ^= state << 13;
    state ^= state >> 17;
    state ^= state << 5;
    kept_write(state, g_kept.serial);
    return state;
  }
};
Random g_random;

class EspSystem : public ISystem, public IQueue, public IConsole {
 public:
  bool bring_up() {
    q_ = xQueueCreate(kQueueLength, sizeof(Event));
    if (q_ == nullptr) return false;
    // The reader only looks at how many bytes are waiting and posts an event.
    // It never reads them: only the kernel reads the console.
    // **And the reader, through the same door** (0.200.35): two of a single type of task with the same defect would be two ways of not
    // starting, so the question is the same (docs/50, docs/75).
    bool reading = false;
    if (hal::the_stack_can_be_in_the_extra()) {
      reading = xTaskCreateWithCaps(&EspSystem::reader_trampoline, "pal_rx", 2048, this, 1, nullptr,
                                    MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT) == pdPASS;
    }
    const bool in_the_extra = reading;
    if (!reading) {
      reading = xTaskCreate(&EspSystem::reader_trampoline, "pal_rx", 2048, this, 1, nullptr) == pdPASS;
    }
    if (reading) {
      hal::logf(in_the_extra ? pal::kLogInfo : pal::kLogWarn, "CONSOLE", "the reader's %u B of stack are %s",
                static_cast<unsigned>(2048), in_the_extra ? "in the extra memory" : "in the board's RAM (the extra memory said no)");
    }
    if (!reading) {
      return false;
    }
    return true;
  }

  // ISystem -----------------------------------------------------------------

  IQueue* queue() override { return this; }
  IConsole* console() override { return this; }

  int64_t millis() const override {
    return static_cast<int64_t>(esp_timer_get_time() / 1000);
  }

  int64_t micros() const override { return esp_timer_get_time(); }

  void reboot() override { lunok_reboot(); }
  bool reboot_requested() const override { return false; }

  uint32_t random() override { return g_random.next(); }

  // **And the bytes that have to be good for a secret** (0.190.258). The chip's generator is a true one only while the radio
  // is up —the entropy is the noise of the RF stage— and this system keeps the radio off until something asks for it, so
  // the other case is the documented one: **open the chip's internal source for the bytes and close it again**. What the
  // documentation says about that window is why it is a window and not a switch: it is the SAR ADC's noise, so it has to
  // be let go before anything else touches the ADC —the battery gauge of the Paper is an ADC pin— and it must not be used
  // while Wi-Fi or Bluetooth are running. Hence the two paths: **the radio's word when the radio is up, the window when it
  // is not**, and never both at once (docs/30, docs/50).
  //
  // **It is not the mixer above on purpose**: a salt or a nonce has to be unguessable, and a xorshift read twice can be
  // followed from the two words it answered. The word that comes out of here is the chip's own, and the meter of the RTC
  // memory is stirred with it as well so that the next boot does not start from the same place.
  bool random_bytes(uint8_t* out, uint32_t len) override {
    if (out == nullptr || len == 0) return false;
    g_random.seed();
    if (radio_is_up()) {
      esp_fill_random(out, len);
    } else {
      bootloader_random_enable();
      esp_fill_random(out, len);
      bootloader_random_disable();
    }
    // The last eight bytes are what the next boot of this board will know it drew (docs/50).
    uint32_t tail = 0;
    for (uint32_t i = 0; i < len; ++i) tail = (tail << 8) | out[i];
    kept_write(tail ^ mix32(g_kept.state), g_kept.serial);
    return true;
  }

  HeapInfo heap() const override {
    HeapInfo info;
    info.valid = true;
    // Asked by capability and not with `ESP.getFreeHeap()`, which is one number for a board that now
    // has two kinds of memory: this is the board's own RAM, which is what the system and the drivers
    // need. What the PSRAM has left is the board's answer, in `IPlatform::extra_memory` (docs/75).
    info.free_bytes =
        static_cast<uint32_t>(heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT));
    info.min_free_bytes =
        static_cast<uint32_t>(heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT));
    // **What a page could still take**: the pieces do not add up, and the board has the number of the
    // biggest one (docs/75). **This walk is the internal heap** —a quarter of a megabyte and a few hundred
    // blocks— and it is paid; the same question over the eight megabytes of PSRAM is not answered this way
    // (`memory_left` and `memory_can_give` below, docs/95).
    info.largest_free_bytes =
        static_cast<uint32_t>(heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT));
    // **And what this home can give when it has nothing inside** (0.192.92): the total of the same capability the two numbers above
    // are read from, so `free` has something to be read against —a block of 160 KB is a lot of a heap of 380 and half of one of
    // 320, and the board is the only one that knows which of the two it has— (docs/75).
    info.total_bytes = static_cast<uint32_t>(heap_caps_get_total_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT));
    return info;
  }

  // **What is left of the stack of this task, at its lowest point**: FreeRTOS counts the words nobody has
  // touched since the task started, and a task whose stack overflows does not report it — it corrupts a
  // backtrace and reboots (measured on the Paper with `run buttons`, 2/11, docs/75).
  int32_t stack_free() const override {
    const UBaseType_t words = uxTaskGetStackHighWaterMark(nullptr);
    return static_cast<int32_t>(words * sizeof(StackType_t));
  }

  // **Every task and each one's hole** (0.200.51, the owner: *«I have the feeling that there is a huge wasted hole»*):
  // `uxTaskGetSystemState` is the door that gives the whole list —ours and the IDF's, the radio and NimBLE—, and what
  // comes out for each one is what it has been given (`ulStackDepth`) and what it has never touched
  // (`uxTaskGetStackHighWaterMark`). **Without that only the task that asks can be asked about**, which is what `mem` does, and
  // deciding which stack is spare by looking at one alone is guessing (docs/50, docs/75).
  //
  // **The table does not live on the stack** (and measuring stacks with the stack would be a reproach): the rows are a scratch of the
  // extra memory, which is where a diagnostic of a few hundred bytes can live without taking anything from the board.
  uint8_t stack_rows(StackRow* out, uint8_t cap) const override {
    if (out == nullptr || cap == 0) return 0;
    const uint8_t most = (cap < kStackRowsMost) ? cap : kStackRowsMost;
    pal::Scratch table(static_cast<size_t>(most) * sizeof(TaskStatus_t), pal::kMemoryOther, true);
    if (!table) return 0;
    TaskStatus_t* rows = static_cast<TaskStatus_t*>(table.get());
    const UBaseType_t count = uxTaskGetSystemState(rows, most, nullptr);
    uint8_t written = 0;
    for (UBaseType_t i = 0; i < count; ++i) {
      if (rows[i].pxStackBase == nullptr) continue;
      StackRow& one = out[written];
      snprintf(one.name, sizeof(one.name), "%s", (rows[i].pcTaskName != nullptr) ? rows[i].pcTaskName : "?");
      // **What the task costs, and not what it has been asked for** (0.200.51): this IDF's FreeRTOS does not say the depth of the stack
      // in `TaskStatus_t` (`ulStackDepth` is not there), so the number is asked to the heap: the stack and its control block are
      // asked for **together** (`prvAllocateTCBAndStack`), and `heap_caps_get_allocated_size` of the start of the block gives both. It is the
      // honest number for this table's question —what a task costs— and it is a bit bigger than the stack alone (docs/50, docs/75).
      one.allocated = static_cast<uint32_t>(heap_caps_get_allocated_size(rows[i].pxStackBase));
      if (one.allocated == 0) continue;
      const UBaseType_t left = uxTaskGetStackHighWaterMark(rows[i].xHandle);
      one.free_bytes = static_cast<uint32_t>(left) * static_cast<uint32_t>(sizeof(StackType_t));
      if (one.free_bytes > one.allocated) one.free_bytes = one.allocated;
      ++written;
    }
    return written;
  }

  // **The board's stacks added up** (0.200.68): the same `uxTaskGetSystemState` walk as the table above, adding up what each
  // task costs and what none of them has touched. It is what a page that paints the memory wants —how much of the RAM taken is
  // stacks— and it needs no names, so the table it walks lives in the extra memory and nobody lends it a kilobyte of a stack
  // to measure the stack (docs/50, docs/75).
  StackTotals stack_totals() const override {
    StackTotals totals;
    pal::Scratch table(static_cast<size_t>(kStackRowsMost) * sizeof(TaskStatus_t), pal::kMemoryOther, true);
    if (!table) return totals;
    TaskStatus_t* rows = static_cast<TaskStatus_t*>(table.get());
    const UBaseType_t count = uxTaskGetSystemState(rows, kStackRowsMost, nullptr);
    for (UBaseType_t i = 0; i < count; ++i) {
      if (rows[i].pxStackBase == nullptr) continue;
      const uint32_t allocated = static_cast<uint32_t>(heap_caps_get_allocated_size(rows[i].pxStackBase));
      if (allocated == 0) continue;
      uint32_t left = static_cast<uint32_t>(uxTaskGetStackHighWaterMark(rows[i].xHandle)) *
                      static_cast<uint32_t>(sizeof(StackType_t));
      if (left > allocated) left = allocated;
      totals.allocated += allocated;
      totals.free_bytes += left;
      ++totals.tasks;
    }
    return totals;
  }

  // IQueue ------------------------------------------------------------------

  bool push(const Event& ev, uint32_t timeout_ms) override {
    if (q_ == nullptr) return false;
    return xQueueSend(q_, &ev, pdMS_TO_TICKS(timeout_ms)) == pdTRUE;
  }

  // **An interrupt's push, and this one is a real interrupt** (0.190.206): all of it in IRAM —the object is reached
  // through the global and not through a virtual table, and what is left (`xQueueSendFromISR`, `xTaskGetSchedulerState`) is already
  // there in this IDF. **No virtual calls and no flash**: the touch handler is in the IRAM because it can arrive while the flash's
  // cache is off, and a call to the flash at that moment does not wait — it runs rubbish, and the chip ends in an
  // `Interrupt wdt timeout` with the trace inside this very path (docs/50, docs/95).
  IRAM_ATTR bool wake_from_isr() override { return wake_an_isr_here(); }

  // Non-virtual on purpose: the door below calls this one, so no table and no thunk can be reached from an interrupt (0.190.206).
  IRAM_ATTR bool wake_an_isr_here() {
    if (q_ == nullptr) return false;
    Event ev = {};
    ev.type = kEventTouch;
    BaseType_t woken = pdFALSE;
    const bool ok = xQueueSendFromISR(q_, &ev, &woken) == pdTRUE;
    // **And the hand-over only if the scheduler can take it**: a write to the flash suspends the scheduler and right after closes the
    // interrupts that are not in the IRAM, and asking it for a context change is asking for it inside a critical section. Nothing is lost: the
    // task is already ready inside the queue and `xTaskResumeAll` makes the change it should.
    if (woken == pdTRUE && xTaskGetSchedulerState() != taskSCHEDULER_SUSPENDED) portYIELD_FROM_ISR();
    return ok;
  }

  // **The old door, which is the tests' and the one of whoever is not an interrupt**: does the same and goes through the table, which is
  // exactly what an interrupt must not do (docs/50).
  bool push_from_isr(const Event& ev) override {
    (void)ev;
    return wake_from_isr();
  }

  bool pop(Event& out, int32_t timeout_ms) override {
    if (q_ == nullptr) return false;
    const TickType_t ticks = (timeout_ms < 0) ? portMAX_DELAY : pdMS_TO_TICKS(timeout_ms);
    return xQueueReceive(q_, &out, ticks) == pdTRUE;
  }

  uint16_t size() const override {
    if (q_ == nullptr) return 0;
    return static_cast<uint16_t>(uxQueueMessagesWaiting(q_));
  }

  uint16_t capacity() const override { return kQueueLength; }

  // IConsole ----------------------------------------------------------------

  size_t write(const void* data, size_t len) override {
    return LUNOK_SERIAL.write(static_cast<const uint8_t*>(data), len);
  }

  // **What the wire has left behind** (1.0.0): the number is carried by the port and `mem` asks for it (docs/50, docs/75).
  uint32_t the_bytes_left_behind() const override { return LUNOK_SERIAL.the_bytes_left_behind(); }

  // **The wire's second mouth** (0.196.0): the board's console is the wire and its mirror is what the radio sends, so
  // the door is here and the mirror lives where the write lives (docs/50).
  void mirror(Mirror sink) override { LUNOK_SERIAL.mirror(sink); }

  // The UART keeps a FIFO and a shift register after write() returns, and both stop when
  // the chip sleeps: without this wait the last line before a sleep arrives cut in half
  // (docs/50, docs/60).
  //
  // **And with a ceiling, because a board that has to go to sleep cannot stay waiting for a thread** (0.190.69): `Serial.flush()` waits
  // for the UART's FSM to be idle in a loop with no time limit, and on the night of 20/11 the board hung exactly here
  // —no console, no touch and no going to sleep, because the way down never comes back and the turn does not advance—. What
  // is lost if the thread does not end is half a line of the log; what was lost without the ceiling was the board (docs/50, docs/60).
  void flush() override {
#if LUNOK_HAVE_USB_CONSOLE
    // **With the console on the USB there is no chip UART to wait for** (0.190.30): the bytes go out through the USB peripheral and its
    // own stack, so the bound below is about a wire this board does not have —and UART0 here is the GPS of that board and the
    // interrupt line of its touch (docs/50).
    LUNOK_SERIAL.flush();
#else
    // **A hundred milliseconds is the ceiling of this wait**: at 115200 baud a line of the log is nine milliseconds, and a board that
    // has to cut the power cannot wait for more than that for a line of text. It is a ceiling and not a wait: a healthy UART meets it
    // in microseconds (docs/50, docs/60).
    const uint32_t kFlushMostMs = 100;
    const uint32_t started = lunok_now_ms();
    while (!uart_ll_is_tx_idle(UART_LL_GET_HW(0))) {
      if (lunok_now_ms() - started >= kFlushMostMs) return;
      lunok_delay_ms(1);
    }
#endif
  }

  // **The wire's terminal** (0.190.222): while it edits the line, this console does not read or write through the usual paths —the editor
  // has `stdin`/`stdout` and what arrives is a whole line, not bytes—, and the kernel asks it before touching anything (docs/30, docs/50).
  bool has_a_line_editor() const override { return pal::the_line_editor_is_on(); }

  // **Who knows it is the probe, and that is it** (0.200.14, the owner: *«ansi seems to have broken, make ansi off by default unless the sensor
  // detects ansi»*): since 0.190.231 this door said **always yes**, reasoning that a cable can carry codes even if the
  // monitor does not answer —the `pio` one paints and eats the answers—, and that left the board sending colours and erases to anything
  // that was at the other end. Now it answers what `ESC [ 6n` answered to the terminal's model (`the_terminal_speaks_ansi`, which is born false), and whoever
  // wants the codes on a monitor that says nothing says it with `ansi on`, which is a command and not a guess (docs/30, docs/50, docs/85).
  bool speaks_ansi() const override { return the_terminal_speaks_ansi(); }

  // **And the size of the view** (0.190.234): the question is asked by the terminal's module a single time, when it turns on, and here only what it has
  // answered is said. A terminal that has not said it answers no, and whoever draws then cannot align anything to the right (docs/50, docs/85).
  bool the_size(int& rows, int& columns) const override { return pal::the_terminal_size(rows, columns); }

  bool start_the_terminal(const char* const* names, uint8_t count) override {
    return pal::start_the_line_editor(names, count);
  }

  void set_the_prompt(const char* text) override { pal::set_the_line_prompt(text); }

  bool take_a_line(char* out, size_t capacity) override { return pal::take_a_finished_line(out, capacity); }
  bool wait_for_a_line(char* out, size_t capacity, int32_t timeout_ms) override {
    return pal::take_a_finished_line(out, capacity, timeout_ms);
  }

  // **And the history, which can survive the reboot** (0.190.236): `linenoise` has it in memory and saves it in a VFS file; which disc
  // is the one that rules has been decided by the kernel before calling here (docs/30, docs/50, docs/70).
  bool load_the_history(const char* path) override { return pal::load_the_line_history(path); }
  bool save_the_history(const char* path) override { return pal::keep_the_line_history(path); }

  size_t read(void* data, size_t len) override {
    // **With the editor on top, it is the one that reads**: a second reader would eat the keys the person writes (docs/50).
    if (pal::the_line_editor_owns_the_console()) return 0;
    uint8_t* out = static_cast<uint8_t*>(data);
    size_t n = 0;
    while (n < len && LUNOK_SERIAL.available() > 0) {
      const int c = LUNOK_SERIAL.read();
      if (c < 0) break;
      out[n++] = static_cast<uint8_t>(c);
    }
    return n;
  }

  // **The line says when it has gone quiet** (0.190.21): the UART counts the edges of its RX pin, shows the level of
  // the line and holds the bytes that have not been read; a byte in flight is an edge, a break is a low line,
  // and a byte in the FIFO or in the driver's ring is a byte. The chip's RX timeout is this same fact
  // (`UART_RXFIFO_TOUT_INT`, at most 126 symbols, ~12 ms at 115200); reading the counter here costs no event
  // task and no second consumer of UART0 (docs/50).
  bool wait_quiet(uint32_t quiet_ms, uint32_t cap_ms) override {
    // **With the console on the USB there is no line to watch** (0.190.30): a board whose chip puts its console on the
    // USB CDC —the T5 E-Paper S3 Pro does, it has no bridge chip— has no UART to watch, and reading UART0 anyway is
    // doubly wrong there: its RX pin is somebody else's (the GPS of that board) and the pull-up this used to put on
    // GPIO3 is the interrupt line of its touch controller. The bytes of a CDC arrive when the host writes them and
    // there is no line to settle, so the honest answer is that it has already gone quiet (docs/50).
#if LUNOK_HAVE_USB_CONSOLE
    (void)quiet_ms;
    (void)cap_ms;
    return true;
#else
    uart_dev_t* hw = UART_LL_GET_HW(0);
    // On a battery boot the bridge at the other end has no power and the pin floats; the pull-up is what makes
    // "high and still" mean "nobody is talking" instead of "the wire is picking up the room" (docs/50).
    gpio_pullup_en(GPIO_NUM_3);
    // Whatever arrived while the system was not looking is dropped, as the boot did with its first bytes.
    LUNOK_SERIAL.flush(false);
    if (quiet_ms == 0) quiet_ms = 1;

    const uint32_t started = lunok_now_ms();
    uint32_t edges = uart_ll_get_rxd_edge_cnt(hw);
    uint32_t still_since = started;
    for (;;) {
      while (LUNOK_SERIAL.available() > 0) LUNOK_SERIAL.read();
      const uint32_t now = lunok_now_ms();
      const uint32_t seen = uart_ll_get_rxd_edge_cnt(hw);
      const bool high = hw->status.rxd != 0;
      const bool bytes = uart_ll_get_rxfifo_len(hw) > 0;
      if (!high || bytes || seen != edges) {
        edges = seen;
        still_since = now;
      } else if ((now - still_since) >= quiet_ms) {
        return true;
      }
      if ((now - started) >= cap_ms) return false;
      vTaskDelay(pdMS_TO_TICKS(1));
    }
#endif  // LUNOK_HAVE_USB_CONSOLE
  }

 private:
  static void reader_trampoline(void* self) {
    static_cast<EspSystem*>(self)->reader_loop();
  }

  // **The thread that warns there is a key** (0.190.190): it never reads a byte —the turn does—, it only says that there is something
  // waiting. On the UART that means blocking on the driver's queue, which an interrupt fills; on the USB side, which has none, it looks at the
  // FIFO every millisecond (docs/50).
  void reader_loop() {
    for (;;) {
      // **The polling, which is the usual one** (0.190.225, the owner: *«do you remember that I told you to go back to polling? … well then, let us try it (do not
      // delete the current interrupt code, comment it out)»*): this thread looks at the port every millisecond and tells the turn what there is. It is the
      // path this house had before 0.190.190, when the driver's queue replaced the polling.
      //
      // **And the driver's queue is emptied on every pass, all of it**: with the polling nobody else reads it, and a full queue makes the
      // UART's ISR call from the interrupt (`event queue full`), which is a fault in the log that is no fault and that is paid for with wire
      // time inside an ISR (docs/50).
      drain_the_events();
      vTaskDelay(pdMS_TO_TICKS(kReaderPeriodMs));
      // **With the terminal up this thread has no more work**: whoever waits for the keys is the editor, and waking the turn to tell it that there are
      // bytes it will not read would be spending the turn twice (docs/30, docs/50).
      if (pal::the_line_editor_owns_the_console()) continue;
      const int waiting = LUNOK_SERIAL.available();
      if (waiting <= 0) continue;
      Event ev;
      ev.type = kEventConsoleRx;
      ev.a = 0;
      ev.b = static_cast<int32_t>(waiting);
      push(ev, 0);
    }
  }

#if 0  // **The interrupt, switched off by 0.190.225 — not deleted**: this is exactly what this thread did from 0.190.190 until
       // 0.190.224, when the driver's queue woke the thread instead of the polling. **To go back**: the `#if 0` is removed from here and the block of
       // `drain_the_events()` + `vTaskDelay` from the loop above, which is what does the work while this is off. **And the difference that
       // counts**: with the interrupt there is *a single* consumer of the queue —the thread that sleeps on it, per burst— and with the polling the queue
       // is emptied whole on every pass, because the ISR must never call (docs/50).
  void reader_loop_by_interrupt() {
    for (;;) {
      if (pal::the_line_editor_owns_the_console()) {
#if LUNOK_HAVE_USB_CONSOLE
        vTaskDelay(pdMS_TO_TICKS(kReaderPeriodMs));
#else
        uart_event_t stale = {};
        (void)xQueueReceive(g_uart_events, &stale, pdMS_TO_TICKS(kReaderPeriodMs));
#endif
        continue;
      }
#if LUNOK_HAVE_USB_CONSOLE
      vTaskDelay(pdMS_TO_TICKS(kReaderPeriodMs));
#else
      uart_event_t event = {};
      if (xQueueReceive(g_uart_events, &event, portMAX_DELAY) != pdTRUE) continue;
#endif
      const int waiting = LUNOK_SERIAL.available();
      if (waiting <= 0) continue;
      Event ev;
      ev.type = kEventConsoleRx;
      ev.a = 0;
      ev.b = static_cast<int32_t>(waiting);
      push(ev, 0);
    }
  }
#endif  // the interrupt

  // **Emptying the driver's event queue** (0.190.225): the ISR leaves one event per burst of bytes there and, if nobody reads it, the queue
  // fills up and the driver calls from the interrupt. It is not looked at what any event says: the polling already asks whether there are bytes, and what the queue
  // says was only useful when it woke this thread (docs/50).
  void drain_the_events() {
#if !LUNOK_HAVE_USB_CONSOLE
    if (g_uart_events == nullptr) return;
    uart_event_t stale = {};
    while (xQueueReceive(g_uart_events, &stale, 0) == pdTRUE) {
    }
#endif
  }

  QueueHandle_t q_ = nullptr;
};

EspSystem g_system;

// The two homes a block can have, as the chip names them. INTERNAL is the board's own RAM, the one
// the system and the drivers need, and SPIRAM is the PSRAM the M5Paper carries (docs/50, docs/75).
constexpr uint32_t kExtraCaps = MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT;

constexpr uint32_t kHomeCaps = MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT;

// **Where a block goes is `pal::take_from_the_extra`** (0.151.20): the floor of the board's own RAM and the rule
// that keeps it live in `pal/pal.h` so the emulator obeys the same one and a test can hold it. What is here is only
// the reading of the chip's free bytes.
// **The relief of a heap that is full** (0.179.0): the kernel's session memories go first, and the ask is tried again
// once. A pointer and not a call into the kernel, because this layer is below it (docs/30, docs/75).
void (*g_relief)(void* keep, size_t bytes) = nullptr;
bool g_relieving = false;

// **`keep` is the block the ask is about**, when it is about one: a block that is being moved must not be given back by
// the relief and then moved (0.179.6, docs/75).
void relieve(void* keep, size_t bytes) {
  if (g_relief == nullptr || g_relieving) return;
  g_relieving = true;
  g_relief(keep, bytes);
  g_relieving = false;
}

// **The canaries** (0.190.101, the owner: *«let us rather do the tests you wanted to do with the canaries and the whole catch»*): every block that leaves
// this door carries a head and a tail with a magic and the size that was asked for, so a write past what was
// asked for leaves a trace that is read **at the first `release` or `resize` of that block** —which is exactly the moment when the `tlsf`
// of the chip falls with a `StoreProhibited` and says nothing more—. The header does not touch the memory of whoever asks: the pointer that comes back is
// `raw + 32`, which is still aligned to thirty-two.
#if LUNOK_MEMORY_GUARDS
constexpr size_t kGuardHead = 32;
constexpr size_t kGuardTail = 16;
constexpr uint32_t kHeadWord = 0x474E4B4CU;   // "LKNG"
constexpr uint32_t kHeadSizeWord = 0x455A4953U;  // "SIZE"
constexpr uint32_t kTailWord = 0x44524155U;   // "UARD"
constexpr uint32_t kTailSizeWord = 0x454E4F44U;  // "DONE"

struct GuardHead {
  uint32_t magic;
  uint32_t marker;
  uint32_t bytes;
  uint32_t pad;
};

// **Which block is to be watched dying** (0.190.101): zero means none. The watchpoint goes on the first word of the tail of the block
// of that size, and only one is armed.
size_t g_watch_bytes = 0;
uint32_t g_guard_breaks = 0;

char* raw_of(void* block) { return static_cast<char*>(block) - kGuardHead; }
void* user_of(char* raw) { return raw + kGuardHead; }
// **The tail is aligned, or the chip falls for another reason** (0.190.101): Xtensa does not read a word half way without an exception, and
// Lua's blocks are of odd sizes (a string of seven characters), so the padding is not a luxury: it is what makes these
// canaries not change the address of the crash (docs/95).
size_t padded(size_t bytes) { return (bytes + 3u) & ~static_cast<size_t>(3u); }

void write_guards(char* raw, size_t bytes) {
  GuardHead* head = reinterpret_cast<GuardHead*>(raw);
  head->magic = kHeadWord;
  head->marker = kHeadSizeWord;
  head->bytes = static_cast<uint32_t>(bytes);
  head->pad = static_cast<uint32_t>(bytes) ^ kHeadWord;
  uint32_t* tail = reinterpret_cast<uint32_t*>(raw + kGuardHead + padded(bytes));
  tail[0] = kTailWord;
  tail[1] = kTailSizeWord;
  tail[2] = static_cast<uint32_t>(bytes) ^ kTailWord;
  tail[3] = ~static_cast<uint32_t>(bytes);
}

// **The tail, looked at and said** (0.190.101): returns true when the four words are the ones that were written, and says by how much and
// where the first one that is not is, because «it has been corrupted» is not an answer that serves to find who has done it.
bool the_tail_is_whole(void* block, const char* when) {
  GuardHead* head = reinterpret_cast<GuardHead*>(raw_of(block));
  if (head->magic != kHeadWord || head->marker != kHeadSizeWord) {
    ++g_guard_breaks;
    printf("\n[MEMORY] guard: a block given to %s has no head any more (what is there is 0x%08lx) — it was already given back, or "
           "the pointer was never ours\n", when, static_cast<unsigned long>(head->magic));
    return false;
  }
  const uint32_t bytes = head->bytes;
  const uint32_t* tail = reinterpret_cast<const uint32_t*>(static_cast<char*>(block) + padded(bytes));
  const uint32_t want[4] = {kTailWord, kTailSizeWord, bytes ^ kTailWord, ~bytes};
  for (int i = 0; i < 4; ++i) {
    if (tail[i] != want[i]) {
      ++g_guard_breaks;
      printf("\n[MEMORY] guard: the tail of a %lu B block at %p is broken at byte +%d (0x%08lx, wanted 0x%08lx) on %s\n",
             static_cast<unsigned long>(bytes), block, static_cast<int>(bytes + i * 4), static_cast<unsigned long>(tail[i]),
             static_cast<unsigned long>(want[i]), when);
      return false;
    }
  }
  return true;
}

// **The watchpoint's name changes from IDF 4.4 to 5** (0.190.101): 5 makes it an `enum` (`ESP_CPU_WATCHPOINT_STORE`) and 4.4 a
// `#define` (`ESP_WATCHPOINT_STORE`), and the Arduino core carries 4.4. It is one line and it serves both environments (docs/50).
esp_err_t watch_a_store(void* where) {
#if ESP_IDF_VERSION_MAJOR >= 5
  return esp_cpu_set_watchpoint(0, where, 4, ESP_CPU_WATCHPOINT_STORE);
#else
  return esp_cpu_set_watchpoint(0, where, 4, ESP_WATCHPOINT_STORE);
#endif
}

void arm_the_watchpoint(void* block, size_t bytes) {
  if (g_watch_bytes == 0 || g_watch_bytes != bytes) return;
  g_watch_bytes = 0;  // one block, one watchpoint
  void* where = static_cast<char*>(block) + padded(bytes);
  const bool ok = watch_a_store(where) == ESP_OK;
  printf("\n[MEMORY] guard: watching the tail of the %lu B block at %p (the watchpoint is on %p, %s)\n",
         static_cast<unsigned long>(bytes), block, where, ok ? "armed" : "refused");
}
#endif

class EspExtraMemory : public IExtraMemory {
 public:
  // **The books of the memory** (0.190.0): the table is a block of the **extra memory** and not a static of the binary —the Paper
  // has no sixteen bytes of its own RAM to give—, and if the board does not have it, from the RAM it has left; a board that cannot give eight
  // kilobytes is left without books and `mem` says so instead of lying (docs/75).
  void begin_the_books_once() {
    if (books_ != nullptr) return;
    void* table = heap_caps_malloc(pal::kMemoryBookBytes, kExtraCaps);
    if (table == nullptr) table = heap_caps_malloc(pal::kMemoryBookBytes, kHomeCaps);
    if (table == nullptr) return;
    pal::memory_books_begin(table, pal::kMemoryBookBytes);
    books_ = table;
  }

  void* books() const override { return books_; }

  // **A block's home, by its pointer** (0.192.92): `esp_ptr_external_ram` answers whether the address is in the PSRAM this chip
  // maps, so a block that a `resize` moved to the other home is counted where it is now and not where it was born (docs/50, docs/75).
  bool in_the_extra(const void* block) const override {
    return block != nullptr && esp_ptr_external_ram(block);
  }

  void open_the_books() override { begin_the_books_once(); }

  // **Does this board have the big home?** (0.192.94): the question the interpreter asks before choosing the door, and the answer is the
  // chip's —whether the PSRAM exists and how much it has— and not that of a setting somebody could leave wrong (docs/50, docs/75).
  bool has_the_extra() const override { return heap_caps_get_total_size(kExtraCaps) > 0; }

  size_t allocation_bytes(size_t bytes) const override {
#if LUNOK_MEMORY_GUARDS
    return kGuardHead + padded(bytes) + kGuardTail;
#else
    return bytes;
#endif
  }

  void* allocate(size_t bytes, bool prefer_extra) override {
    return take_and_book(bytes, prefer_extra, false, true);
  }
  void* try_allocate(size_t bytes, bool prefer_extra) override {
    return take_and_book(bytes, prefer_extra, false, false);
  }

  // **Only the extra memory** (0.192.94): same guards, same books, and no fallback to the board's RAM —a block that does not fit there
  // is a refusal, which is what the interpreter asked for (docs/75).
  void* allocate_in_the_extra(size_t bytes) override { return take_and_book(bytes, true, true, true); }
  void* try_allocate_in_the_extra(size_t bytes) override { return take_and_book(bytes, true, true, false); }

  void* resize(void* block, size_t bytes, bool prefer_extra) override {
    return resize_and_book(block, bytes, prefer_extra, false);
  }

  void* resize_in_the_extra(void* block, size_t bytes) override { return resize_and_book(block, bytes, true, true); }

  void release(void* block) override {
    if (block == nullptr) return;
    give_guarded(block);
    pal::memory_book_released(block);
  }

 private:
  // **A request and its row in the books, one way or the other** (0.192.94): the four doors above are two wishes —where the block
  // may live and whether the other home is allowed— and the books are written in one place so that no door can forget them (docs/75).
  void* take_and_book(size_t bytes, bool prefer_extra, bool only_extra, bool relieve_on_fail = true) {
    void* block = take_guarded(bytes, prefer_extra, only_extra, relieve_on_fail);
    if (block != nullptr) pal::memory_book_taken(block, bytes);
    return block;
  }

  void* resize_and_book(void* block, size_t bytes, bool prefer_extra, bool only_extra) {
    void* moved = resize_guarded(block, bytes, prefer_extra, only_extra);
    if (moved != nullptr) {
      pal::memory_book_moved(block, moved, bytes);
    } else if (block != nullptr && bytes == 0) {
      pal::memory_book_released(block);
    }
    return moved;
  }

  // **The three doors with canaries** (0.190.101): on a build without `LUNOK_MEMORY_GUARDS` the three are the usual ones, without a single extra
  // call (docs/75, docs/95).
  void* take_guarded(size_t bytes, bool prefer_extra, bool only_extra, bool relieve_on_fail = true) {
#if LUNOK_MEMORY_GUARDS
    if (bytes == 0) return nullptr;
    char* raw = static_cast<char*>(
        allocate_raw(kGuardHead + padded(bytes) + kGuardTail, prefer_extra, only_extra, relieve_on_fail));
    if (raw == nullptr) return nullptr;
    write_guards(raw, bytes);
    void* block = user_of(raw);
    arm_the_watchpoint(block, bytes);
    return block;
#else
    return allocate_raw(bytes, prefer_extra, only_extra, relieve_on_fail);
#endif
  }

  void* resize_guarded(void* block, size_t bytes, bool prefer_extra, bool only_extra) {
#if LUNOK_MEMORY_GUARDS
    if (block == nullptr) return take_guarded(bytes, prefer_extra, only_extra, true);
    if (bytes == 0) {
      give_guarded(block);
      return nullptr;
    }
    // **A block with a broken tail is not moved and is not given back** (0.190.101): moving it would die inside the `tlsf` with no explanation,
    // and giving it back would poison the heap; it is let go (the diagnostic build can afford the hole) and the log says
    // which size and where, which is what was wanted to know (docs/95).
    if (!the_tail_is_whole(block, "a resize")) return nullptr;
    const uint32_t was = reinterpret_cast<GuardHead*>(raw_of(block))->bytes;
    void* moved = take_guarded(bytes, prefer_extra, only_extra, true);
    if (moved == nullptr) return nullptr;  // the old block is untouched and still the caller's
    memcpy(moved, block, (was < bytes) ? was : bytes);
    give_guarded(block);
    return moved;
#else
    return resize_raw(block, bytes, prefer_extra, only_extra);
#endif
  }

  void give_guarded(void* block) {
#if LUNOK_MEMORY_GUARDS
    if (!the_tail_is_whole(block, "a release")) return;  // leaked on purpose: the log has the size (docs/95)
    GuardHead* head = reinterpret_cast<GuardHead*>(raw_of(block));
    head->magic = 0;
    release_raw(head);
#else
    release_raw(block);
#endif
  }

  void* allocate_raw(size_t bytes, bool prefer_extra, bool only_extra, bool relieve_on_fail = true) {
    if (bytes == 0) return nullptr;
    // **Only the big home** (0.192.94): a door that cannot fall back, and what it does when the PSRAM is full is the same as any other
    // door does when there is no room —the session memories of the apps are given once and it is tried again— and nothing more (docs/75).
    if (only_extra) {
      if (void* block = heap_caps_malloc(bytes, kExtraCaps)) return block;
      if (!relieve_on_fail) return nullptr;
      relieve(nullptr, bytes);
      return heap_caps_malloc(bytes, kExtraCaps);
    }
    // A block that asked for the extra memory goes there first and the board's RAM is the fallback; a
    // small one goes home only while the home keeps its floor, and to the PSRAM when it would lose it.
    if (take_from_the_extra(room_at_home(), bytes, prefer_extra)) {
      if (void* block = heap_caps_malloc(bytes, kExtraCaps)) return block;
    }
    if (void* block = heap_caps_malloc(bytes, kHomeCaps)) return block;
    // A board with no PSRAM has nowhere else to look and this is the answer it gives (docs/75)...
    if (void* block = heap_caps_malloc(bytes, kExtraCaps)) return block;
    if (!relieve_on_fail) return nullptr;
    // ...**unless the session memories of the apps are what is in the way** (0.179.0): they go, once, and the two
    // homes are asked again. It is a *failed* ask and not a heap that looks full: a block that fits is never paid for with
    // somebody's cache (0.179.6, docs/75).
    relieve(nullptr, bytes);
    if (take_from_the_extra(room_at_home(), bytes, prefer_extra)) {
      if (void* block = heap_caps_malloc(bytes, kExtraCaps)) return block;
    }
    if (void* block = heap_caps_malloc(bytes, kHomeCaps)) return block;
    return heap_caps_malloc(bytes, kExtraCaps);
  }

  void* resize_raw(void* block, size_t bytes, bool prefer_extra, bool only_extra) {
    if (block == nullptr) return allocate_raw(bytes, prefer_extra, only_extra, true);
    if (bytes == 0) {
      release_raw(block);
      return nullptr;
    }
    // **And growing without changing home** (0.192.94): a block of the extra memory that grows stays there, and what does not fit is a
    // refusal that leaves the block as it was (docs/75).
    if (only_extra) {
      if (void* moved = heap_caps_realloc(block, bytes, kExtraCaps)) return moved;
      relieve(block, bytes);
      return heap_caps_realloc(block, bytes, kExtraCaps);
    }
    const bool to_extra = take_from_the_extra(room_at_home(), bytes, prefer_extra);
    const uint32_t home = to_extra ? kExtraCaps : kHomeCaps;
    if (void* moved = heap_caps_realloc(block, bytes, home)) return moved;
    // The same block in the other home: `heap_caps_realloc` allocates, copies and frees, which is
    // exactly what moving a block to the other memory means. On failure the block is still the one
    // the caller gave and it is not touched (docs/75).
    if (void* moved = heap_caps_realloc(block, bytes, to_extra ? kHomeCaps : kExtraCaps)) return moved;
    // **And the session memories go before the refusal here too** (0.179.0), with the block untouched and the same
    // two homes tried again. **The block that is being moved is not given back**: it is the one the ask is about, and a
    // `realloc` of what the relief has just freed is a block used after it was given away (0.179.6, docs/75).
    relieve(block, bytes);
    if (void* moved = heap_caps_realloc(block, bytes, home)) return moved;
    return heap_caps_realloc(block, bytes, to_extra ? kHomeCaps : kExtraCaps);
  }

  void release_raw(void* block) { heap_caps_free(block); }

 private:
  // **The free bytes of the board's RAM are read every so many asks and not at every one**: the walk
  // of the heap for each of the thousands of blocks a Lua machine takes would cost more than the block
  // itself, and a floor that is read two hundred and fifty-six blocks late is still a floor.
  size_t room_at_home() {
    if (++asked_ == 0u) home_free_ = heap_caps_get_free_size(kHomeCaps);
    return home_free_;
  }

  // **A counter that only looks at the byte underneath, and that is it** (0.190.0): it reads the home heap once every 256 asks, so a byte is all
  // it needs —and those four bytes are the four of the pointer below, so the books do not make this platform's object
  // grow (docs/75).
  uint8_t asked_ = 0;
  // Nothing has been read yet: the first blocks go to the extra memory, which is the safe answer when
  // the board has one and the only answer when it does not.
  size_t home_free_ = 0;
  // **The books' table, which belongs to this platform** (0.190.0): given once, on the first block, and it lives as long as the
  // board is up (docs/75).
  void* books_ = nullptr;
};

EspExtraMemory g_extra;

}  // namespace

namespace {
// **The IDF's lines become this house's** (0.190.247, the owner: *«The epdiy repaints are seen on the serial channel!! had we not
// agreed that everything went to the kernel's circular log?»*). The components of the chip and of the libraries —`epdiy` between them— write with
// `ESP_LOGx`, and that goes by `vprintf` straight to the descriptor of the console: neither the ring of the kernel nor the rule that says the
// wire only carries errors applied to them, so a repaint of the panel went out on the port in the middle of what a person was writing. With this
// hook every one of those lines comes through `hal::say_a_line`, which is the same door as ours: the circular log, the console's mirror
// and the wire's queue with its pen (docs/30, docs/50, docs/85).
int the_line_of_the_idf(const char* fmt, va_list args) {
  char line[192];
  const int written = vsnprintf(line, sizeof(line), fmt, args);
  if (written <= 0) return written;
  size_t len = static_cast<size_t>(written);
  if (len >= sizeof(line)) len = sizeof(line) - 1;
  // The IDF puts the newline at the end and a line of this house carries its own: it is taken out and put back, so that a line of the log
  // ends in a line jump and in a single one.
  while (len > 0 && (line[len - 1] == '\n' || line[len - 1] == '\r')) --len;
  if (len == 0) return written;
  line[len++] = '\n';
  hal::say_a_line(line, len);
  return written;
}
}  // namespace

bool init() {
  // **And the hook, before anybody's first line** (0.190.247).
  esp_log_set_vprintf(&the_line_of_the_idf);
  // **The noise of this boot, taken before anything else of the board exists**: the window of `Random::seed` leaves the
  // entropy source off, and the documents of the chip are clear that it has to be off before the ADC is initialised
  // —the battery gauge of the Paper is an ADC pin— and before the radio (docs/50). Doing it here and not at the first
  // `random()` is what makes that a fact of the boot instead of a fact of whoever asks first (docs/20).
  g_random.seed();
  if (!lunok_serial_begin()) return false;
  // **And the output descriptor, which from here on is the wire's queue** (1.0.1): without that, `linenoise` and the kernel write
  // through the same UART by two different doors and the prompt falls in the middle of what is being said (docs/30, docs/50). **Only on the UART**:
  // where the wire is the IDF driver's (the USB-Serial-JTAG) the descriptor already has its path and what rules is its own.
#if !LUNOK_HAVE_USB_CONSOLE
  {
    static esp_vfs_t the_wire = {};
    the_wire.flags = ESP_VFS_FLAG_DEFAULT;
    the_wire.write = &wire_write_from_the_descriptor;
    the_wire.fstat = &wire_stat_from_the_descriptor;
    const esp_err_t taken = esp_vfs_register_fd_range(&the_wire, nullptr, STDOUT_FILENO, STDERR_FILENO + 1);
    if (taken != ESP_OK) {
      hal::logf(pal::kLogWarn, "CONSOLE",
                "the descriptor is somebody else's (0x%x): what the editor writes goes by another road and can pass a line",
                static_cast<unsigned>(taken));
    }
    // **And `stdout` with no buffer**: a line that waits in the buffer of `stdio` is a prompt that comes out late, which is exactly what
    // was seen (docs/50).
    setvbuf(stdout, nullptr, _IONBF, 0);
  }
#endif
  // Right after a reset the line carries junk for a few milliseconds. The line
  // says when it has gone quiet; the twenty milliseconds are the ceiling of a
  // bridge that never stops talking (docs/50).
  (void)g_system.wait_quiet(12, 20);
  return g_system.bring_up();
}

void shutdown() {}

// **A board has no window to look at** (0.190.3): the page of an error waits on the panel itself —the finger on the glass
// and the dial of a board with no glass— and the turn of the kernel is not what keeps it alive, so the hook exists here and
// does nothing. It is defined and not only declared because the page calls it on every board (docs/30, docs/50).
void set_pump(bool (*fn)(void*), void* ctx) {
  (void)fn;
  (void)ctx;
}

bool pump() { return false; }

// **The interrupt's door, and all of it in the IRAM** (0.190.206): `g_system` is a global —so there is no call to `system()`— and what
// is called underneath is a non-virtual method. What is between this function and `xQueueSendFromISR` does not touch the flash.
IRAM_ATTR void wake_the_kernel_from_isr() { g_system.wake_an_isr_here(); }

ISystem& system() { return g_system; }

IExtraMemory& extra_memory() { return g_extra; }

// **The memory tools, said at the prompt** (0.190.101): the diagnostic build has them, and a life build answers no and does
// nothing more (docs/95).
void debug_watch_a_block_of(size_t bytes) {
#if LUNOK_MEMORY_GUARDS
  g_watch_bytes = bytes;
  printf("\n[MEMORY] guard: the next block of %lu B will be watched\n", static_cast<unsigned long>(bytes));
#else
  (void)bytes;
#endif
}

void debug_watch_off() {
#if LUNOK_MEMORY_GUARDS
  g_watch_bytes = 0;
#if LUNOK_MEMORY_GUARDS
  (void)watch_a_store(nullptr);
#endif
#endif
}

uint32_t debug_guards_on() {
#if LUNOK_MEMORY_GUARDS
  return g_guard_breaks + 1;  // one is «on and nothing broken yet», which is not zero (docs/95)
#else
  return 0;
#endif
}

bool debug_heap_check() {
  // **The two mounds, one after the other** (0.190.101): the walk says which heap and where; the return value is what it found.
  const bool home = heap_caps_check_integrity(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT, true);
  const bool extra = heap_caps_check_integrity(MALLOC_CAP_SPIRAM, true);
  printf("\n[MEMORY] heap: home %s, extra %s\n", home ? "whole" : "BROKEN", extra ? "whole" : "BROKEN");
  return home && extra;
}

void set_dispatch_us(uint32_t us) {
  // **The tick of the chip dispatches for itself**: a board is not told how its own FreeRTOS wakes
  // (docs/85).
  (void)us;
}

void set_wait_slice_ms(uint32_t ms) {
  // **The tick of the chip wakes the system by itself**: a slice is an emulator's way of looking at a window, and
  // a board has no window (docs/85).
  (void)ms;
}

void set_heap_timing(uint32_t step_ns, uint32_t bytes_per_us) {
  // **The chip's allocator is the chip's**: a board is not told what its own malloc costs (docs/85).
  (void)step_ns;
  (void)bytes_per_us;
}

MemoryLeft memory_left(bool extra, bool with_largest) {
  // **The chip answers for itself**: the board's own RAM through `MALLOC_CAP_INTERNAL` and the PSRAM
  // through `MALLOC_CAP_SPIRAM`, which is what `mem` prints and what `sys.heap()` already reads. A board
  // with no PSRAM has no extra home and says so (docs/75).
  MemoryLeft out = {};
  if (extra && heap_caps_get_total_size(kExtraCaps) == 0) return out;
  const uint32_t caps = extra ? kExtraCaps : kHomeCaps;
  out.counted = true;
  out.free_bytes = heap_caps_get_free_size(caps);
  out.lowest_free_bytes = heap_caps_get_minimum_free_size(caps);
  // **And the largest piece is not asked here** (1.2.17, measured on the owner's T5S3 Pro): `heap_caps_get_largest_free_block`
  // walks the whole TLSF pool holding the heap's lock —a portmux critical section, with the interrupts masked— and the
  // interrupt watchdog is three hundred milliseconds; a `mem` with ninety blocks in the PSRAM spent them there and
  // panicked. `with_largest` stays in the signature because the question is the PAL's, and the answer of a board is
  // that this is not a walk it can pay: `memory_can_give` asks the allocator instead (docs/75, docs/95).
  (void)with_largest;
  return out;
}

// **The room asked to the allocator and not to a walk** (1.2.17, docs/75): a reservation of the size and its answer,
// given back at once. A pool that has no piece that big answers null in one look; one that has it pays the fill of the
// bytes and gives them back, which on the path of a failed ask is a few milliseconds.
bool memory_can_give(bool extra, size_t bytes) {
  if (bytes == 0) return true;
  if (extra && heap_caps_get_total_size(kExtraCaps) == 0) return false;
  const uint32_t caps = extra ? kExtraCaps : kHomeCaps;
  if (bytes > heap_caps_get_free_size(caps)) return false;
  void* probe = heap_caps_malloc(bytes, caps);
  if (probe == nullptr) return false;
  heap_caps_free(probe);
  return true;
}

void set_memory_bytes(uint32_t home_bytes, uint32_t extra_bytes) {
  // **A board is not told how much memory it has**: the chip answers for itself, and a ceiling here
  // would be a lie told to the firmware that runs on the glass (docs/85).
  (void)home_bytes;
  (void)extra_bytes;
}

void set_random_seed(uint32_t seed) {
  // **A board is not told its noise**: a firmware whose sequences can be made to repeat is a firmware whose keys can be
  // guessed, and the chip has a generator that nobody has to configure (docs/20, docs/85).
  (void)seed;
}

void set_memory_relief(void (*relief)(void* keep, size_t bytes)) { g_relief = relief; }

void delay_us(uint32_t us) {
  // **The chip's own busy wait**: on the board nothing asks for this —the time is the real one— and the
  // honest answer to "wait" is to wait (docs/85).
  if (us > 0) esp_rom_delay_us(us);
}

void delay_ms(uint32_t ms) {
  // **And this wait does let the right thing run** (0.190.137): it is what keeps a long command from eating the task watchdog
  // (docs/50, docs/95).
  //
  // **And it counts real milliseconds since 0.190.244**: the previous version counted ten milliseconds per tick (`(ms + 9) / 10`), which was
  // right when the tick was ten; with the one-millisecond tick this IDF has (`CONFIG_FREERTOS_HZ=1000`), a wait of a thousand
  // milliseconds made a hundred. There was no call that suffered it —the first is the shell's task—, so it is fixed with the first
  // one that depends on it and not before (docs/95). Zero is still **one** tick and not none.
  lunok_delay_ms(ms);
}

// **The real lock** (0.190.244): the queues that cross a task need one, and here it is a recursive mutex, because the shell can take the lock
// and call something that takes it again without hanging. A lock that could not be made answers null and the queue is left with no lock, which on a
// board with free memory never happens (docs/50).
pal::Lock make_lock() {
  static_assert(sizeof(SemaphoreHandle_t) <= sizeof(pal::Lock), "a lock does not fit in a pointer");
  return static_cast<pal::Lock>(xSemaphoreCreateRecursiveMutex());
}

void take_lock(pal::Lock lock) {
  if (lock != nullptr) xSemaphoreTakeRecursive(static_cast<SemaphoreHandle_t>(lock), portMAX_DELAY);
}

void give_lock(pal::Lock lock) {
  if (lock != nullptr) xSemaphoreGiveRecursive(static_cast<SemaphoreHandle_t>(lock));
}

// **This side does have tasks** (0.190.244): the shell runs in its own task here, because the glass takes turns away from everything
// else and a prompt that only reads between paints is not a terminal (docs/30, docs/50).
bool tasks_are_here() { return true; }

namespace {
// **What the task has to know when it starts** (0.190.244): FreeRTOS passes one pointer, so the entry and its argument travel together and
// the trampoline frees the parcel before letting go, so the task that never comes back leaves nothing owed.
struct Start {
  void (*entry)(void*);
  void* argument;
};

void run_a_start(void* parcel) {
  Start start = *static_cast<Start*>(parcel);
  vPortFree(parcel);
  start.entry(start.argument);
  vTaskDelete(nullptr);
}
}  // namespace

bool start_a_task(const char* name, uint32_t stack_bytes, uint8_t priority, void (*entry)(void*), void* argument) {
  if (entry == nullptr) return false;
  // **And a stack with no number does not have one** (0.190.244): a FreeRTOS task with zero bytes is a task with the idle stack, so the
  // honest minimum is asked for and the decision is not left to a zero (docs/50).
  const uint32_t bytes = (stack_bytes == 0) ? 4096u : stack_bytes;
  Start* parcel = static_cast<Start*>(pvPortMalloc(sizeof(Start)));
  if (parcel == nullptr) return false;
  parcel->entry = entry;
  parcel->argument = argument;
  // **And the stack goes in bytes and not in words** (0.190.244): this IDF counts the depth of the stack in bytes (`StackType_t` is a
  // `uint8_t`), unlike the FreeRTOS of always, so the number the kernel asks for arrives as it is (docs/50).
  static_assert(sizeof(StackType_t) == 1, "this IDF counts the stack in bytes");
  // **And the stack, in the chip's RAM** (0.192.97): this door is used by the shell's task, which **can end up running an app's code**
  // (`feed` → `luabind::feed_console` → a promise that is settled → the app's `then`), and an app can write a file. Writing to the
  // flash turns the cache off and the IDF **asserts** that the current stack is in the DRAM (`cache_utils.c:154`), so a stack in the PSRAM here
  // is an `assert failed` on the day a key ends in an `fs.write`. The stacks that can live in the big home are the ones that do not
  // run anybody's code: the line editor (`console_line.cpp`), `pal_tx` and `pal_rx` (docs/50, docs/75).
  const BaseType_t made = xTaskCreate(&run_a_start, (name == nullptr) ? "lunok" : name, bytes, parcel, priority, nullptr);
  if (made != pdPASS) {
    vPortFree(parcel);
    return false;
  }
  return true;
}

// **The IDF's two heap hooks** (0.200.72): `CONFIG_HEAP_USE_HOOKS` makes `heap_caps_malloc`/`calloc`/`realloc`/
// `aligned_alloc` and `heap_caps_free` call these two functions after every good operation, **before** there is any table of the
// books and from the first reservation of the boot —they are `weak` and are resolved at the link, nothing is installed—. The whole path
// goes through them: newlib's `malloc` → `_malloc_r` → `heap_caps_malloc_default` → `heap_caps_malloc`, so the reservations
// of mbedTLS, of epdiy, of the IT8951, of NVS and the stacks and queues of FreeRTOS are seen too.
//
// **They live here and not in a file of their own** for a linking reason that is worth having written down: the IDF's call is a **weak**
// reference (`CALL_HOOK` looks whether the pointer is NULL), and a weak reference **does not pull any object out of a file** —so a
// `pal_heap_hooks.cpp` inside `libpal_esp32.a` was compiled and the linker threw it away, and the counters stayed at zero without saying
// anything—. This file is always there, because `pal::init` lives in it (docs/75, docs/80).
//
// **No logs and no locks in here**, as the IDF's documentation says: two atomic additions and back. The body is in the flash because
// `pal::note_an_allocation` is there, and that is no worse than `heap_caps_malloc` itself, which is there too: a reservation with the flash's
// cache off is already an error before arriving here (docs/75).
#if defined(CONFIG_HEAP_USE_HOOKS)
extern "C" void esp_heap_trace_alloc_hook(void* ptr, size_t size, uint32_t caps) {
  if (ptr == nullptr) return;
  pal::note_an_allocation(static_cast<uint32_t>(size), ((caps & MALLOC_CAP_SPIRAM) != 0u) ? 1u : 0u);
}

extern "C" void esp_heap_trace_free_hook(void* ptr) {
  if (ptr == nullptr) return;
  pal::note_a_release();
}
#endif  // CONFIG_HEAP_USE_HOOKS

}  // namespace pal
