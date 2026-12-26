// Log ring. Lives in RAM, never on flash: writing logs to a littlefs partition
// wears it out for nothing (docs/70).
#ifndef LUNOK_KERNEL_LOG_H
#define LUNOK_KERNEL_LOG_H

#include <stddef.h>

#include "pal/pal.h"

namespace hal {
class IPlatform;
}

namespace kernel {

void log_init();
void log_echo(bool on);
bool log_echo_enabled();
size_t log_bytes();

// **The board, so that a line can say when it happened** (26/12/2026, the owner: *«els logs no tenen data i hora amb milisegons ?»*):
// the hour is the platform's clock plus the zone of the settings, and the kernel gives it here because the log is older than the
// platform and a line of the boot has to be stamped too (docs/30, docs/50).
void log_set_platform(hal::IPlatform* platform);

// printf-style, **with the tag of whoever writes it**: the line comes out as `[I][FS] text`, the same
// shape the drivers use, so a log can be read and grepped as one thing (docs/30, docs/50).
void log_printf(pal::LogLevel level, const char* tag, const char* fmt, ...)
#if defined(__GNUC__)
    __attribute__((format(printf, 3, 4)))
#endif
    ;

// **A line that a person asked for and that is not filtered** (0.190.114, the owner: *«Why don't I see NVS messages in the log, especially at
// settings?»*). The level of the log is a person's choice about **traces**; it is not a choice about the answer to something that person has
// just done. A setting that is saved is that answer, so its line —`[I][NVS] cfg/sort = on`— **does not go through the filter** and is seen
// at any level, like the phrases of `log_say` but with the shape of the traces so that the key can be searched (docs/30, docs/70).
void log_markf(const char* tag, const char* fmt, ...)
#if defined(__GNUC__)
    __attribute__((format(printf, 2, 3)))
#endif
    ;

// **A line from the start, on the wire even if the mirror is closed** (0.190.292): the mirror that a wire no longer gets since
// 0.190.185 is the right rule for a session —a line of the log in the middle of what a person writes is noise—, and not for a moment that
// happens once: when a person writes `log`, the two-kilobyte ring has already thrown away what the start said. The line goes to
// the ring like all of them and comes out on the wire if the mirror has not carried it there (docs/30, docs/75).
void log_bootf(pal::LogLevel level, const char* tag, const char* fmt, ...)
#if defined(__GNUC__)
    __attribute__((format(printf, 3, 4)))
#endif
    ;

// **A line of the system that is a sentence and not a record** (0.179.55): the shape of this log is `[I][TAG] text`, and a
// handful of lines of this tree are written for a person and not for a reader of tags —`button: three taps, closing the
// app`, `power: woke on the timer, +2 ms from the hour it was given`—. **They go to the ring like everything else**,
// because the serial port is a copy of the ring and a line that is only on the copy is a line the `log` command cannot
// show; they keep their words, which is what a person reads. The shell and the apps are the ones that do not come here:
// they use the port, and what they print is theirs (docs/30, docs/50).
void log_say(const char* text);

// **The log threshold** (0.190.89, the owner: *«Add "Log level" to Settings->System With the log levels, by default Debug (like the
// log command)»*). A line below the threshold **does not exist**: it does not reach the ring or the serial port mirror, because what a person
// chooses with this row is how many lines they want to see and not which ones they want to exist. The default is `Debug`, which is what the system has
// always done —everything—; `Info` leaves out the work lines (`[D]`), `Warn` the ones that say what happens and `Error` only the ones that fail. **The
// filter is at the single door of the log** (`emit`), so it is worth the same for a driver, for `log_printf` and for a phrase: the
// three paths arrive at the same place (docs/30, docs/50).
void log_set_level(pal::LogLevel level);
pal::LogLevel log_level();
// The words of the row, which are those of `nvs` and not the numbers of the code.
const char* log_level_name(pal::LogLevel level);
// **The word of the level that rules now**: what the page of the log puts in its head (docs/30).
const char* log_level_name_of();
bool log_level_from_name(const char* name, pal::LogLevel* out);

void log_dump();

// **The ring read by whoever asks** (26/12/2026, the owner: *«mira si a lunokOS hi ha cap visor del log de sistema … si no,
// fer una app on es pugui veure el log del sistema»*): `log_rewind` puts the walk at the oldest line the ring still
// keeps and `log_next` gives the next one without its line break, until it answers false. A line that does not fit in
// `cap` is cut. There is one walk and it is the kernel's: an app calls `log.lines()` and the walk runs to the end inside
// that call, before any other turn (docs/30).
void log_rewind();
bool log_next(char* out, size_t cap);

// **The four words of the threshold and the bytes the ring holds**: what a page of the log says in its head (docs/30).
// `log_level()` and `log_level_name()` are above.

// **The lua table `log`** (26/12/2026): installed once at the boot, next to the other doors of the system.
void log_install_ops();

}  // namespace kernel

#endif  // LUNOK_KERNEL_LOG_H
