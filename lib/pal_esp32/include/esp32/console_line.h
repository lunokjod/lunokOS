#ifndef LUNOK_PAL_ESP32_CONSOLE_LINE_H
#define LUNOK_PAL_ESP32_CONSOLE_LINE_H

#include <stddef.h>
#include <stdint.h>

// **The wire's terminal, with the IDF's `console`** (0.190.222, the owner: *«I want a complete migration of the shell to this serial
// terminal. Being able to move the cursor, do effects, and colors gives a lot of life»*). What this door turns on is **the line editor**: the
// cursor, the arrows, the history, the tab and the hints are carried by `linenoise` —what the Espressif documentation calls *line
// editing*—, and what the line says when it is finished goes to the usual `shell`, which is still this system's virtual terminal
// (docs/30, docs/50).
//
// **This file is the bottom part**: what knows about the IDF and FreeRTOS and nothing about the shell. The command table arrives as a list
// of names so the `console` can complete them, and the lines leave through a queue that the kernel's turn drains (docs/20, docs/45).
namespace pal {

// Turns the terminal on with the names the tab must complete. False if this board cannot have it: the console driver
// does not start, or it was already there. **A false is not an error**: the shell has its own editor and the board stays as it was (docs/50).
bool start_the_line_editor(const char* const* names, uint8_t count);

bool the_line_editor_is_on();

// **Whether the terminal at the other end understands the escape codes** —cursor, color, clearing the screen— (0.190.223): the probe answers it, a
// single time and at boot, and **it is not the same as «there is an editor»**: the USB driver may not install and the terminal be there all the same.
// What decides to write codes asks here; what decides who draws the line asks `the_line_editor_is_on`
// (docs/30, docs/50).
bool the_terminal_speaks_ansi();

// **The prompt is said by the shell and drawn by the terminal**: whoever edits the line is whoever knows where the cursor is, so the text is left
// here and the next `linenoise()` puts it (docs/30).
void set_the_line_prompt(const char* text);

// A finished line, without the newline and without blocking. False when there is none waiting.
bool take_a_finished_line(char* out, size_t capacity);
// **And the same line waited for up to `timeout_ms`** (0.190.244): zero means do not wait (docs/30).
bool take_a_finished_line(char* out, size_t capacity, int32_t timeout_ms);

// **Whether the terminal has the console**: while it does, the kernel's byte path must not read, or it would steal the keys from the editor
// (docs/50).
bool the_line_editor_owns_the_console();

// **The session's history, saved to a file of the VFS** (0.190.236): the lists are kept by `linenoise` in memory and what these two do
// is what the component already knows how to do —`linenoiseHistoryLoad` and `linenoiseHistorySave`, which go with `fopen` and therefore understand both `/littlefs`
// and `/sd`, which are the two disks the IDF has mounted on the VFS—. The path is not chosen by this module: it is chosen by the kernel, which is who knows which
// disk the person prefers (docs/30, docs/50, docs/70).
bool load_the_line_history(const char* path);
bool keep_the_line_history(const char* path);

// **The size the terminal has answered** (0.190.234, the owner: *«being an ansi session, you can get the size of the view, right?»*): rows and
// columns, asked a single time when the editor turns on. **Zero rows means «it has not said»** —the real question is an xterm extension
// and whoever does not know it stays silent—, and false means this band has no terminal and has no size to tell (docs/50, docs/85).
bool the_terminal_size(int& rows, int& columns);

}  // namespace pal

#endif  // LUNOK_PAL_ESP32_CONSOLE_LINE_H
