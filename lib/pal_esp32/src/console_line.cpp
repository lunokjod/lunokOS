// **The wire's line editor** (0.190.222, the owner: *«I want a complete migration of the shell to this serial terminal. Being able to move the
// cursor, do effects, and colors gives a lot of life»*). This file is the only part of the system that knows the terminal is the IDF's `console`:
// `linenoise` to edit the line, `esp_console` to know which names the tab completes, and a FreeRTOS queue to carry
// the finished lines to the kernel's turn, which is who executes them (docs/30, docs/50).
//
// **And why a task and not a call**: `linenoise()` does not return until a person presses Enter, and this kernel is a cooperative turn that
// also has to paint the glass, move an app's cursor and attend the touch. So whoever waits for the line is a task and what
// waits for the turn is the queue (docs/30, docs/50).
#include "esp32/console_line.h"
#include "esp32/stack.h"  // where a task's stack can live, according to the chip (0.200.35)

#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#include "freertos/FreeRTOS.h"
// **`xTaskCreateWithCaps`** (0.192.95): the door that puts a task's stack in the extra memory, with the TCB where the port demands it.
#include "freertos/idf_additions.h"
#include "freertos/queue.h"
#include "freertos/semphr.h"
#include "freertos/task.h"

#include "esp_console.h"
#include "esp_err.h"
#include "esp_vfs_dev.h"
#include "linenoise/linenoise.h"

#include "hal/log.h"
#include "pal/pal.h"

// **The console is the USB or the UART0 according to the board** (docs/50): the T5 E-Paper S3 Pro has no serial bridge and speaks through the USB-Serial-JTAG, and the
// rest of the bands through the UART0. The terminal is the same on both sides; what changes is who provides the bytes, and that is said by
// `pal_esp32.cpp` with this same macro since 0.190.90.
#if defined(LUNOK_CONSOLE_USB) && LUNOK_CONSOLE_USB
#include "driver/usb_serial_jtag.h"
#include "esp_vfs_usb_serial_jtag.h"
#define LUNOK_LINE_CONSOLE_USB 1
#else
#include "driver/uart.h"
#define LUNOK_LINE_CONSOLE_USB 0
#endif

namespace pal {
namespace {

// **The longest line the terminal accepts**, and the same one this system's prompt has always had: the shell's line
// block is 128 bytes and a line that does not fit is a line that would be said by halves (`line_editor.h`, docs/30, docs/75).
const size_t kLineBytes = 128;
// **How many lines can wait for the turn**: four is more than a person writes without the kernel passing (the turn is
// milliseconds), and a longer queue would only be memory nobody reads (docs/75).
const uint8_t kPendingLines = 4;
// **The terminal's history**: sixteen commands is what is walked with the fingers without looking, and the memory is a block of sixteen pointers
// —`linenoise` reserves it on the heap— (docs/30, docs/75).
const uint32_t kHistory = 16;
// **The stack of the waiting task, and this is what crashed** (0.190.225): this task is not only `linenoise`. In the same stack live
// the editor's state (`struct linenoiseState`, which is where the prompt, the buffer and **the terminal's width** are), the refresh buffers, the
// newlib `snprintf` that copies the line to the queue, and the `console` calls that the tab and the hints make. With four kilobytes
// —what Espressif's REPL asks for, and here it was not enough— the stack filled up and what was seen was `pal_line` stuck with the second core's `IDLE`
// not eating: the editor's state trodden means a width of zero, and `refreshMultiLine` divides by it and
// `refreshSingleLine` goes round it with a `size_t` that goes down (the owner saw it on the board: *«It got stuck and I could not move the
// cursor»*). Eight kilobytes are double, and the high-water mark said in the log after the first line says how much of it has really been
// spent (docs/50, docs/75).
const uint32_t kTaskStack = 8192;
const uint8_t kTaskPriority = 1;
// **How long the shell's prompt is waited for before drawing it anyway** (0.190.222): the prompt must come out **after** what the
// command has written —that is how a terminal looks—, and whoever changes it is the shell when it is done. But a long command (a wifi scan, a network
// that does not answer) cannot leave the line without an editor, and `log follow` stops **by writing a line**: so the wait has a short
// ceiling, and once spent the prompt that there is gets drawn and the person can type (docs/30, docs/50).
const uint32_t kPromptGraceMs = 250;
// **The colour of the hints**: the mid grey of the glass, which is what this house uses for «this is not what you type»
// (`panel.cpp`, docs/30, docs/92).
const int kHintColour = 90;
// **The smallest width that is believed**: a real terminal has eighty and a narrow window can go down to forty; twenty is the minimum that
// is still a line, and below that what there is at the other end is not a terminal or has not answered well, and it is better not to leave the line to
// the editor (0.190.225, docs/50, docs/85).
const int kFewestColumns = 20;
// **How many characters each question takes** (0.190.231, and since 0.190.233 `ask` itself counts them): `ESC [ 5 n` (the terminal's state),
// `ESC [ 6 n` (where the cursor is), `ESC [ 9 9 9 C` (to the right margin) and `ESC [ 1 8 t` (the size of the view). The screen wash put
// as many as had been written, and that is why it is not a constant but the counter `g_asked_chars`: every question that goes out says what it wrote
// (docs/50, docs/85).
const size_t kProbeBytes = 4;
// **The three size questions** (0.190.233): the real one (`ESC [ 1 8 t`, which answers rows and columns at once) and the two of
// `linenoise`'s method (`ESC [ 6 n` and `ESC [ 9 9 9 C`), which only tell the width (docs/50, docs/85).
const char kAskSize[] = "\x1b[18t";
const char kAskCursor[] = "\x1b[6n";
const char kToTheEdge[] = "\x1b[999C";

bool g_on = false;
// **It is no longer a lock but a question that can be repeated** (0.190.230): whoever asks it is the kernel at boot and, later, the
// `terminal` command, which is the only way to turn the editor on when the monitor appears later than the board (docs/50, docs/85).

// **What the probe answered about the terminal at the other end** (0.190.223): if it answers the escape codes question it means it
// understands the cursor, the colour and the screen erase, and that is not the same as «there is an editor» —the editor may also not start, if the USB
// driver does not install—. It is saved once, it is asked with `the_terminal_speaks_ansi`, and the kernel says it in the log when it turns on
// (docs/30, docs/50).
//
// **It is born `false` and not `true`** (0.190.228): what nobody has answered is a terminal that is not one, and a path that does not get to ask
// —the queue that could not be made, the task that did not start— cannot leave this house believing it speaks with a terminal. With `true` by
// default, a `clear` sent codes to a monitor that does not understand them (docs/50, docs/85).
bool g_ansi = false;
bool g_said_the_stack = false;
// **How many characters have been written asking who is at the other end** (0.190.233): the probe's wash has to cover them all, and the
// questions are five depending on the path (the probe, the real size, or the size by the cursor's method) (docs/50, docs/85).
size_t g_asked_chars = 0;
// **The width the terminal has answered** (0.190.225): it is asked once and said in the log; what is not done is letting it decide anything more
// than whether there is a terminal, because whoever uses it is `linenoise` and a width of zero hangs it (docs/50, docs/85).
int g_columns = 0;
// **And the rows** (0.190.233): the terminal says them with `ESC [ 1 8 t` and may never say them —one that does not understand this question—, and then
// this number is **zero, which means «it has not said»** and not «zero rows» (docs/50, docs/85).
int g_rows = 0;
// **The prompt is said by the shell and before it is said there is none** (0.190.222): on the wire, the session starts closed and an Enter is asked for, and a
// prompt that is there without a session is a prompt that asks for something that cannot be done. The shell puts it at the first `prompt()` (docs/30).
//
// **And they are two blocks and not one** (0.190.222): `linenoise` keeps the prompt's pointer while it edits the line and re-reads it at every
// redraw, so changing the text under it would make it draw half of one word and half of the other. The shell writes in the block that
// nobody is reading and swaps it by turn (`g_prompt_now`) (docs/30, docs/50).
char g_prompt[2][kLineBytes] = {"", ""};
uint8_t g_prompt_now = 0;
QueueHandle_t g_lines = nullptr;
// **The signal that says «the shell has already said what the prompt is»**: `set_the_line_prompt` gives it and the editor's task takes it before asking for the
// next line, which is what makes the prompt come out below the answer and with the word it should (docs/30, docs/50).
SemaphoreHandle_t g_ready = nullptr;
TaskHandle_t g_task = nullptr;

// **The byte path while the terminal edits**: the shell writes through the same `stdin`/`stdout` as the editor, not through the peripheral's
// FIFO, because two pens on the same paper tread on each other. What the kernel writes —the log, a table, a warning— and what draws
// the line's cursor must come out in order (docs/30, docs/50).
void post_a_line(const char* text) {
  if (g_lines == nullptr) return;
  char block[kLineBytes];
  snprintf(block, sizeof block, "%s", text);
  // **If the queue is full the oldest line is lost**, and not the new one: a person who writes quickly prefers the command they have just
  // pressed Enter on to be the one that gets done (docs/30).
  if (xQueueSend(g_lines, block, 0) != pdPASS) {
    char thrown[kLineBytes];
    (void)xQueueReceive(g_lines, thrown, 0);
    (void)xQueueSend(g_lines, block, 0);
  }
  // **And the turn is woken**: the line must not wait for the kernel's next tick to be done. The event is the same as the console's,
  // because for the kernel it is the same fact: there is something to read (docs/50).
  Event ev = {};
  ev.type = kEventConsoleRx;
  IQueue* queue = system().queue();
  if (queue != nullptr) (void)queue->push(ev, 0);
}

// **Before touching the wire on this side, the wire's queue is drained** (0.190.243): the console's writes are a queue drained by a
// task of the PAL, and `linenoise` —and the probe, and the wash— write to the descriptor themselves because they are the component's.
// A question written in front of what is still queued would arrive at the terminal before the text it follows, and the prompt would be drawn
// over a line that is not there yet (docs/30, docs/50).
void flush_the_wire() {
  pal::IConsole* console = system().console();
  if (console != nullptr) console->flush();
}

// **The probe's question is washed off the screen** (0.190.224, the owner: *«And the ansi support? I see no colour anywhere»*). On a real terminal the
// probe is not seen —it is a question, not a letter—, but on a monitor that is not one it stays written as four characters and is the
// first thing a person reads when the board boots. A carriage return, eight spaces and another return cover it with whatever was
// underneath, and on a real terminal nothing at all is seen (docs/50, docs/85).
// **And exactly what has been written is washed** (0.190.231, the owner: *«8 spaces?»*): eight was the worst case —the two questions, `ESC [ 5 n` and
// `ESC [ 6 n`, four characters each— and when only one of them had been made, the four extra spaces stayed on the screen as a blank
// line. Each path says how many characters it has written and the wash puts as many as needed (docs/50, docs/85).
void wash_the_probe() {
  flush_the_wire();
  char wash[40];
  size_t chars = g_asked_chars;
  g_asked_chars = 0;
  if (chars + 2 > sizeof wash) chars = sizeof wash - 2;
  wash[0] = '\r';
  for (size_t i = 0; i < chars; ++i) wash[1 + i] = ' ';
  wash[1 + chars] = '\r';
  (void)::write(STDOUT_FILENO, wash, chars + 2);
}

// **What is not a question but an order** (0.190.233): `ESC [ 9 9 9 C` moves the cursor to the right margin and answers nothing, so it
// is written and counted, and the question that comes next is the one that listens (docs/50).
void ask_only(const char* order, size_t length) {
  (void)::write(STDOUT_FILENO, order, length);
  g_asked_chars += length;
}

// **A question and its answer**: it writes the question's bytes, counts them for the wash and reads until the character that closes the
// answer (`R` for the cursor's, `t` for the size's). False means nobody has answered within the time —which is what a monitor
// that is not a terminal does— or that what has arrived does not have the shape of an answer (docs/50, docs/85).
bool ask_and_listen(const char* question, size_t length, char final_char, char* answer, size_t capacity) {
  // **The question goes out before waiting for the answer** (1.0.1): the output descriptor is this PAL's wire queue, so
  // what is written there is not on the wire until `pal_tx` takes it out, and waiting for the answer with the question still in the queue is waiting a hundred and
  // fifty milliseconds for nothing. The drain goes after writing and not before (docs/50).
  ask_only(question, length);
  flush_the_wire();
  answer[0] = '\0';
  const int fd = fileno(stdin);
  const int flags = fcntl(fd, F_GETFL);
  if (flags < 0) return false;
  (void)fcntl(fd, F_SETFL, flags | O_NONBLOCK);
  size_t used = 0;
  bool answered = false;
  // **A hundred and fifty milliseconds and that is it**: the same time that is given to the probe, in steps of five, and a terminal that answers does it in
  // microseconds (docs/50).
  for (int waited_ms = 0; waited_ms < 150; ++waited_ms) {
    char c = 0;
    const int got = read(fd, &c, 1);
    if (got == 1) {
      if (used + 1 < capacity) {
        answer[used++] = c;
        answer[used] = '\0';
      }
      if (c == final_char) {
        answered = true;
        break;
      }
      continue;
    }
    // **Any other thing is «not yet»**: the wire's VFS answers zero when there is nothing and the IDF's can answer -1; both mean
    // the same and what is needed is to wait, not to fold (docs/50).
    vTaskDelay(pdMS_TO_TICKS(5));
  }
  (void)fcntl(fd, F_SETFL, flags);
  return answered && used >= 5 && answer[0] == '\x1b' && answer[1] == '[';
}

// **The second question: what size the view has** (0.190.225, and 0.190.233 with both data and well). The owner: *«being an ansi session, you can
// get the size of the view, right?»*. It can, but **it is not a single question nor the one this module made**:
//
//   - **`ESC [ 1 8 t`**, and what it says is the xterm reference (*Control Sequences*, `CSI Ps t`, `Ps = 18`): **«Report the size of the text
//     area in characters. Result is `CSI 8 ; height ; width t`»** — both things at once, **the row first** and without moving the cursor. It is the
//     one made first. **It is not standard**: it is an xterm extension that xterm.js implements (`InputHandler.ts`, case 18 of
//     `windowOptions`) and that **is off by default** there —VS Code turns it on with `getWinSizeChars` (`xtermTerminal.ts`)—, so
//     whoever does not answer it just stays silent.
//   - **`ESC [ 6 n` with the cursor stuck to the right margin** (`ESC [ 9 9 9 C`): it is `linenoise`'s method (`getColumns`, `linenoise.c`) and gives
//     **only the width**, because the number it returns is the column where the terminal has left the cursor. The xterm reference says the same
//     —`CSI Ps n`, `Ps = 6`: **«Report Cursor Position (CPR) [row;column]. Result is `CSI r ; c R`»**— and warns of something that matters: **a
//     function key with modifiers also sends an answer with that shape** (`CSI 1 ; 2 R`, F3 with capitals). That is why the
//     first read only says where the cursor was and the one that rules is **the second**, after `ESC[999C`: a key that slips in cannot
//     do anything but move the cursor back. Afterwards the cursor is put back where it was with `ESC [ n D`, or the prompt would come out on the right
//     (docs/50).
//
// **And what it did until 0.190.232 was to ask `ESC [ 6 n` alone and keep the column as if it were the width**: it passed the threshold of twenty
// columns by chance —the IDF's log ends in `\n`, which goes down a line without returning the carriage, and the column was the length of
// the last line— and the log's number was not the size of anything. A measurement that is not the one believed is the same trap that hung
// `pal_line` in 0.190.225 (docs/50, docs/85).
//
// **Why the measurement is needed**: `linenoise` measures its own width and, if the answer does not reach it well, it stays with a width that can
// be **zero** — and then `refreshMultiLine` **divides by zero** (and on this chip, which has no division in hardware, the library routine
// goes round forever) and `refreshSingleLine` brings a `size_t` down until it wraps. Both things are the same the owner saw:
// `pal_line` stuck and the second core's `IDLE` not eating, that is the board dead. If here a real terminal's width does not come out,
// this band says no and the shell stays with its plain text editor (docs/50, docs/85).
bool ask_the_size() {
  char answer[24] = {};
  // **1. The real question**: one answer, both data, the cursor still.
  if (ask_and_listen(kAskSize, sizeof kAskSize - 1, 't', answer, sizeof answer)) {
    int rows = 0;
    int cols = 0;
    if (sscanf(answer + 2, "8;%d;%d", &rows, &cols) == 2 && rows > 0 && cols > 0) {
      g_rows = rows;
      g_columns = cols;
      return true;
    }
  }
  // **2. And if it stays silent, the cursor's method**: the right margin is the width, and the cursor goes back where it was.
  int at_col = 0;
  if (!ask_and_listen(kAskCursor, sizeof kAskCursor - 1, 'R', answer, sizeof answer)) return false;
  if (sscanf(answer + 2, "%*d;%d", &at_col) != 1 || at_col < 1) return false;
  ask_only(kToTheEdge, sizeof kToTheEdge - 1);
  int rows = 0;
  int cols = 0;
  if (!ask_and_listen(kAskCursor, sizeof kAskCursor - 1, 'R', answer, sizeof answer)) return false;
  if (sscanf(answer + 2, "%d;%d", &rows, &cols) != 2 || cols < 1) return false;
  if (cols > at_col) {
    char back[12];
    const int written = snprintf(back, sizeof back, "\x1b[%dD", cols - at_col);
    if (written > 0) (void)::write(STDOUT_FILENO, back, static_cast<size_t>(written));
  }
  g_columns = cols;
  // **This question says nothing about the rows**, and that is why `g_rows` stays at zero: zero is «it has not said» (docs/50).
  g_rows = 0;
  return true;
}

// **The editor's task**: it waits for a line, saves it and waits again. What is not done there is executing anything: that is the turn's.
void line_loop(void*) {
  for (;;) {
    // **And the prompt comes out behind what the turn has left in the queue** (0.190.243): the editor writes to the descriptor itself, so the
    // queue of the wire has to be empty before it draws or the prompt would land in the middle of a line of the log.
    flush_the_wire();
    char* line = linenoise(g_prompt[g_prompt_now]);
    if (line == nullptr) {
      // **A line that could not be read is not a dead task**: the memory has run out for a moment and it is tried again; a task
      // that leaves the loop would leave the prompt without an editor for ever and nobody would know (docs/50).
      vTaskDelay(pdMS_TO_TICKS(50));
      continue;
    }
    // **The history is carried by the terminal and not by the shell's `line_editor`**: an empty line does not go in, as it did not go in before
    // (docs/30).
    // **The first line says how much stack has been spent** (0.190.225): it is the only measurement that says whether the eight kilobytes are the ones needed or whether it
    // still wobbles, and it is taken when the editor has already gone through the deepest point it knows how to go through (docs/50, docs/75).
    if (!g_said_the_stack) {
      g_said_the_stack = true;
      const uint32_t left = static_cast<uint32_t>(uxTaskGetStackHighWaterMark(nullptr)) * sizeof(StackType_t);
      hal::logf(pal::kLogInfo, "CONSOLE", "the line editor has %u byte(s) of stack left of %u", static_cast<unsigned>(left),
                static_cast<unsigned>(kTaskStack));
    }
    if (line[0] != '\0') (void)linenoiseHistoryAdd(line);
    post_a_line(line);
    linenoiseFree(line);
    // **And the prompt is drawn when the shell is done** (0.190.222): `set_the_line_prompt` gives it, and with the ceiling in front a command
    // that takes long does not leave the line orphaned (docs/30, docs/50).
    if (g_ready != nullptr) (void)xSemaphoreTake(g_ready, pdMS_TO_TICKS(kPromptGraceMs));
  }
}

void line_trampoline(void* self) { line_loop(self); }

// **The console ready for somebody to wait on it**: the driver behind `stdin`, the line jump of a terminal and `stdin` without intermediate
// memory. The log is still plain text: the colour of the IDF's lines is `CONFIG_LOG_COLORS` and it is not touched (docs/50).
// **Why it could not be turned on** (0.190.233): three different things look the same from the prompt —there is no terminal, the terminal is there
// but does not tell the size, or the console cannot wait— and whoever reads the log with the board in hand has to be able to tell them apart. Until now the
// size path said «no terminal» when the terminal had answered the probe perfectly (docs/30, docs/50, docs/85).
enum class Why { kReady, kNoTerminal, kNoSize, kNoVfs };

Why set_up_the_console_side() {
  // **The probe** (0.190.222): `linenoise` measures the prompt and the width by asking the terminal (`␛ [ 6 n`) and **reads the answer from
  // `stdin` waiting for it**; in a pipe that is not a terminal —the monitor of `pio`, `cat`, a pipe— there is no answer, and what
  // would happen is that the first character of every line would eat the probe and rubbish would come out. `linenoiseProbe()` asks the same with
  // a time limit (half a second, without blocking) and answers whether there is a terminal at the other end; if there is not, this side says no and the
  // shell keeps its own editor, which is better than an editor that eats keys (docs/30, docs/50, docs/85).
  //
  // **And when it is asked is not the same on both sides, and it is the detail that makes this portable** (0.190.222): on the USB the probe goes
  // **before** installing the driver, because the driver would take the peripheral from the byte path and a failed probe would leave the board with a
  // driver that nobody would read over its usual reading. On the UART it goes **after** attaching the driver to the VFS, because
  // `read(0)` without a driver reads the peripheral's FIFO and the driver has already taken the bytes to its ring: the answer would be there and the
  // probe would never see it (docs/50).
#if LUNOK_LINE_CONSOLE_USB
  // **And the probe's answer is not thrown away**: that the other end answers means it understands the codes, and that is said (0.190.223).
  flush_the_wire();
  g_asked_chars += kProbeBytes;
  g_ansi = (linenoiseProbe() == 0);
  if (!g_ansi) {
    wash_the_probe();
    return Why::kNoTerminal;
  }
  // **And the size, which is what can hang the editor** (0.190.225, and both data since 0.190.233): with no real width, what is
  // at the other end is not a terminal and `linenoise` would stay stuck there (docs/50, docs/85).
  if (!ask_the_size() || g_columns < kFewestColumns) {
    wash_the_probe();
    g_ansi = false;
    return Why::kNoSize;
  }
  // **The USB-Serial-JTAG driver, which is what `linenoise` needs to read** (0.190.222): this side did not have one since
  // 0.190.91 —it reads the FIFO with the low-level calls— and the terminal asks for one, because `read(0)` has to be able to wait. If it does not
  // start, the terminal does not turn on and the shell keeps its own editor (docs/50).
  // **Field by field and not with the IDF's macro**: `USB_SERIAL_JTAG_DRIVER_CONFIG_DEFAULT` is an initializer with designators, which is C and
  // which this build —`gnu++11`— only accepts as an extension. Three lines and no argument with the compiler (docs/45).
  usb_serial_jtag_driver_config_t config = {};
  config.tx_buffer_size = 256;
  config.rx_buffer_size = 256;
  if (usb_serial_jtag_driver_install(&config) != ESP_OK) return Why::kNoVfs;
  esp_vfs_usb_serial_jtag_use_driver();
  // **The terminal's line jump** (0.190.222, and what it really means since 0.190.237): what the terminal sends when Enter is pressed
  // is **CR** —the IDF's documentation says so, *Console → Configuring UART*— and what the terminal needs to go down a line is **CR LF**,
  // and what this system writes to the console is CRLF written by hand. `ESP_LINE_ENDINGS_LF` on the way down **does not mean «remove the CR»**: it means
  // **that nothing is touched** (`vfs_uart.c`, the branch that only inserts the CR when the mode is not LF), so our `\r\n` come out
  // whole and it is exactly what the monitor expects. The manufacturer's CRLF mode (`esp_console_repl.c`) does the same from the other side:
  // its code writes `\n` and the driver puts the CR there. The way up does get converted —a lone CR becomes the jump— or every line would have
  // two (docs/30, docs/50).
  esp_vfs_dev_usb_serial_jtag_set_rx_line_endings(ESP_LINE_ENDINGS_CR);
  esp_vfs_dev_usb_serial_jtag_set_tx_line_endings(ESP_LINE_ENDINGS_LF);
#else
  // **And the UART, with the driver the PAL has already installed for the console** (0.190.190): `use_driver` puts it behind `read(0)`, which
  // is what the terminal asks for, and the PAL's reader stops reading while the editor is there (docs/50).
  esp_vfs_dev_uart_use_driver(UART_NUM_0);
  // **The same as the USB side, and well looked at**: the terminal sends CR, the way down is not touched (the house's `\r\n` come out whole) and
  // the keyboard's `Enter` is converted to a single jump (docs/30, docs/50).
  esp_vfs_dev_uart_port_set_rx_line_endings(UART_NUM_0, ESP_LINE_ENDINGS_CR);
  esp_vfs_dev_uart_port_set_tx_line_endings(UART_NUM_0, ESP_LINE_ENDINGS_LF);
  flush_the_wire();
  g_asked_chars += kProbeBytes;
  g_ansi = (linenoiseProbe() == 0);
  if (!g_ansi) {
    wash_the_probe();
    return Why::kNoTerminal;
  }
  // **And the size, which is what can hang the editor** (0.190.225, and both data since 0.190.233): with no real width, what is
  // at the other end is not a terminal and `linenoise` would stay stuck there (docs/50, docs/85).
  if (!ask_the_size() || g_columns < kFewestColumns) {
    wash_the_probe();
    g_ansi = false;
    return Why::kNoSize;
  }
#endif
  // **`stdin` with no intermediate memory**: with newlib's, a `read(0)` of one byte would wait for a whole line and the cursor of the
  // line would not move until the person presses Enter, which is exactly what the terminal has to be able to do (docs/50).
  setvbuf(stdin, nullptr, _IONBF, 0);
  (void)fcntl(fileno(stdin), F_SETFL, 0);
  return Why::kReady;
}

// **The table the tab completes**: the shell's names, without help or hints. What this house has for each command —the sentence
// of `help` and its arguments— lives in the kernel and is not copied here; the terminal only has to know which names exist to offer them
// when the tab is pressed (docs/30, docs/45).
void register_the_names(const char* const* names, uint8_t count) {
  // **Just like the USB driver**: Espressif's macro is an initializer with designators and that is `gnu++11`. The four fields are
  // these and what is put in them is what this system needs: the line of one hundred and twenty-eight bytes, sixteen arguments, and the hints with
  // the house's grey (docs/30, docs/45).
  esp_console_config_t config = {};
  config.max_cmdline_length = kLineBytes;
  // **Eight arguments**: a line of this system, split, does not go further; it is a number that only limits the tab and that does not
  // cut anything that can be written (docs/30).
  config.max_cmdline_args = 16;
  config.hint_color = kHintColour;
  config.hint_bold = 0;
  if (esp_console_init(&config) != ESP_OK) return;
  for (uint8_t i = 0; i < count; ++i) {
    if (names == nullptr || names[i] == nullptr || names[i][0] == '\0') continue;
    esp_console_cmd_t cmd = {};
    cmd.command = names[i];
    // **`help` and `hint` empty and `func` null**: the terminal executes nothing —that is the shell's— and its `help` is not this house's, which
    // is longer and more its own. What is used of it is the list, which is what `esp_console_get_completion` walks (docs/30, docs/45).
    cmd.help = nullptr;
    cmd.hint = nullptr;
    cmd.func = nullptr;
    (void)esp_console_cmd_register(&cmd);
  }
  // **What makes this a terminal and not a `fgets`**: the tab completes with the list above, and the history keeps what
  // has been written. The hints stay on with the same path the documentation dictates (`linenoiseSetHintsCallback` wants the return
  // without `const` and that is why the cast), which today says nothing because the table carries no texts and tomorrow will say the arguments of each command
  // (docs/30, docs/45).
  linenoiseSetCompletionCallback(&esp_console_get_completion);
  linenoiseSetHintsCallback(reinterpret_cast<linenoiseHintsCallback*>(&esp_console_get_hint));
  // **Long lines fold instead of scrolling inside a single one** (0.190.222): a command of this system can have one hundred
  // and twenty-seven characters and with a single line what is written leaves the screen on the left; the several-row mode is what makes
  // the cursor move to another row when it has to (docs/30, docs/50).
  linenoiseSetMultiLine(1);
  // **And an empty line is a line** (0.190.222): Enter with nothing opens the wire's session and stops a `log follow`, so the
  // terminal cannot answer «no line»; Espressif's value is already this one, and it is said anyway because it does not depend on a defect (docs/30).
  linenoiseAllowEmpty(true);
  (void)linenoiseHistorySetMaxLen(static_cast<int>(kHistory));
  (void)linenoiseSetMaxLineLen(kLineBytes - 1);
}

}  // namespace

bool start_the_line_editor(const char* const* names, uint8_t count) {
  // **A terminal that failed can be tried again** (0.190.230, the owner with the log in his hand: *«the other end of the cable does not
  // answer escape codes (no terminal)»*, and the monitor opened inside VS Code): **the probe is asked once, at the second the board
  // boots**, and if at that moment the monitor was not there yet —or its terminal had not answered— the whole session stayed without an
  // editor. So this is not a latch: if the editor is already there, yes; if the task has never been created, it is asked again (docs/30, docs/50).
  if (g_on) return true;
  if (g_task != nullptr) return false;
  // **The queue of the lines, before anything**: a task that starts with no queue has nowhere to leave what it reads (docs/50).
  g_lines = xQueueCreate(kPendingLines, kLineBytes);
  if (g_lines == nullptr) return false;
  g_ready = xSemaphoreCreateBinary();
  if (g_ready == nullptr) {
    vQueueDelete(g_lines);
    g_lines = nullptr;
    return false;
  }
  // **And if the console cannot be put behind the VFS, there is no terminal**: `linenoise` reads from descriptor zero, and a descriptor
  // that does not block would return an empty line on every pass —a loop that eats the turn and waits for nobody— so better
  // say no and keep the shell's editor (docs/50).
  const Why why = set_up_the_console_side();
  if (why != Why::kReady) {
    vSemaphoreDelete(g_ready);
    g_ready = nullptr;
    vQueueDelete(g_lines);
    g_lines = nullptr;
    // **And it says why** (0.190.223, and the real reason since 0.190.233): a terminal that is not there, one that is there and does not say the size, and a
    // console that cannot wait look the same from the prompt, and they are three different things for whoever reads the log with the board in
    // hand. The size path said «no terminal» when the terminal had answered the probe, which is what made an afternoon be lost (docs/30,
    // docs/50, docs/85).
    if (why == Why::kNoSize) {
      hal::logf(pal::kLogWarn, "CONSOLE",
                "the terminal answers the escape codes but not its size (%d column(s), %d row(s)): the shell keeps its own line editor",
                g_columns, g_rows);
    } else if (why == Why::kNoVfs) {
      hal::logf(pal::kLogWarn, "CONSOLE", "the console cannot go through the VFS; the shell keeps its own line editor");
    } else {
      // **And the list of monitors that are worth it is not this house's** (0.190.235): it is the one the IDF 5.1 documentation gives at *Console →
      // Line editing* —*«Programs which are known to work are GNU screen, minicom, and esp-idf-monitor (which can be invoked using
      // `idf.py monitor` from project directory)»*— and it says the same as what we have learnt on the board: a monitor that only shows the raw bytes
      // of the port cannot coexist with the line editor, and what is seen is `[6n` instead of the commands (docs/50, docs/85).
      hal::logf(pal::kLogWarn, "CONSOLE",
                "the other end of the cable does not answer escape codes (no terminal): the shell keeps its own line editor; "
                "a terminal of truth answers -- GNU screen, minicom, or the IDF's own monitor (`esp-idf-monitor`, `idf.py monitor`) -- "
                "and `terminal` at the prompt asks it again");
    }
    return false;
  }
  register_the_names(names, count);
  // **And the editor's stack, in the extra memory** (0.192.95, the owner: *«in pal_line can the linenoise editor not be assigned to another ram?»*): yes
  // it can, and it is what is most worth it in this file, because it is eight kilobytes. A task's stack is not code or anything a peripheral
  // reads by DMA: what matters —that the TCB is internal— the IDF does by itself.
  //
  // **But only where the chip allows it** (0.200.35): on the S3 `CONFIG_SPIRAM_ALLOW_STACK_EXTERNAL_MEMORY` is `y` and the stack goes there; on the ESP32 it is
  // `n` and `xTaskCreateStaticPinnedToCore` calls `abort()` if the stack is not internal, so asking it there is the board that does not boot
  // (measured on the Paper, with `pal_tx` in the trace). **If the PSRAM has no room —or it cannot— the usual one is used**: the editor cannot stop
  // existing because the big home was full, and then what is said in the log is that the stack is in the chip's RAM (docs/50, docs/75).
  bool lined = false;
  if (hal::the_stack_can_be_in_the_extra()) {
    lined = xTaskCreateWithCaps(&line_trampoline, "pal_line", kTaskStack, nullptr, kTaskPriority, &g_task,
                                MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT) == pdPASS;
  }
  const bool in_the_extra = lined;
  if (!lined) {
    lined = xTaskCreate(&line_trampoline, "pal_line", kTaskStack, nullptr, kTaskPriority, &g_task) == pdPASS;
  }
  // **And it says where it ended up** (0.192.98): the fallback above was silent, so a board that had not been able to ask for the PSRAM
  // was a board that **showed no sign** of not having been able to go there, and the stacks that had to move all stayed in the chip's
  // RAM looking as if they had moved (docs/50, docs/75).
  if (lined) {
    hal::logf(in_the_extra ? pal::kLogInfo : pal::kLogWarn, "CONSOLE", "the line editor's %u B of stack are %s",
              static_cast<unsigned>(kTaskStack), in_the_extra ? "in the extra memory" : "in the board's RAM (the extra memory said no)");
  }
  if (!lined) {
    vSemaphoreDelete(g_ready);
    g_ready = nullptr;
    vQueueDelete(g_lines);
    g_lines = nullptr;
    return false;
  }
  g_on = true;
  // **And the terminal introduces itself**: that it answers the codes is the difference between a prompt with a cursor and colours and one that only has letters,
  // and it is something whoever looks at the log has to be able to know without guessing it (0.190.223, docs/30, docs/50).
  // **And the size it has answered, whole** (0.190.233): the width is what the editor needs and the rows are the ones the terminal has said;
  // when it does not say them, it is said that way and not a zero that looks like a measurement (docs/50, docs/85).
  if (g_rows > 0) {
    hal::logf(pal::kLogInfo, "CONSOLE",
              "the terminal is up and speaks ANSI (cursor, colour, history) on %d column(s) and %d row(s): the line is edited by the console "
              "component (%u command(s) to complete)",
              g_columns, g_rows, static_cast<unsigned>(count));
  } else {
    hal::logf(pal::kLogInfo, "CONSOLE",
              "the terminal is up and speaks ANSI (cursor, colour, history) on %d column(s) (it does not say how many rows): the line is "
              "edited by the console component (%u command(s) to complete)",
              g_columns, static_cast<unsigned>(count));
  }
  return true;
}

bool the_line_editor_is_on() { return g_on; }

bool the_terminal_speaks_ansi() { return g_ansi; }

bool the_line_editor_owns_the_console() { return g_on; }

void set_the_line_prompt(const char* text) {
  if (text == nullptr) return;
  const uint8_t spare = static_cast<uint8_t>(g_prompt_now ^ 1);
  snprintf(g_prompt[spare], kLineBytes, "%s", text);
  g_prompt_now = spare;
  // **And the shell has spoken**: the next line can already be drawn with the word it should (docs/30, docs/50).
  if (g_ready != nullptr) (void)xSemaphoreGive(g_ready);
}

bool load_the_line_history(const char* path) {
  if (!g_on || path == nullptr || path[0] == '\0') return false;
  return linenoiseHistoryLoad(path) == 0;
}

bool keep_the_line_history(const char* path) {
  if (!g_on || path == nullptr || path[0] == '\0') return false;
  return linenoiseHistorySave(path) == 0;
}

bool the_terminal_size(int& rows, int& columns) {
  if (!g_on || g_columns < 1) return false;
  rows = g_rows;
  columns = g_columns;
  return true;
}

bool take_a_finished_line(char* out, size_t capacity) {
  return take_a_finished_line(out, capacity, 0);
}

// **And the same one, waiting for it** (0.190.244): the shell is a task of its own and cannot spin for a line, so the editor's queue is where it
// sleeps. A time of zero is what does not wait and that is it, which is what the turn asks for when it looks whether there is one (docs/30, docs/50).
bool take_a_finished_line(char* out, size_t capacity, int32_t timeout_ms) {
  if (g_lines == nullptr || out == nullptr || capacity == 0) return false;
  char block[kLineBytes];
  const TickType_t ticks = (timeout_ms <= 0) ? 0 : pdMS_TO_TICKS(static_cast<uint32_t>(timeout_ms));
  if (xQueueReceive(g_lines, block, ticks) != pdPASS) return false;
  snprintf(out, capacity, "%s", block);
  return true;
}

}  // namespace pal
