// **The sky, read and believed** (0.192.63): the why is in the header; here is the turn that reads the receiver, the counter
// of what it costs and the two decisions that are not the driver's —when it must be read and whether the sky's time rules— (docs/30, docs/50).
#include "kernel/gps.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "hal/civil.h"
#include "hal/log.h"
#include "kernel/cfg.h"
#include "kernel/vfs.h"
#include "kernel/meter.h"
#include "pal/pal.h"

#include "luabind/luabind.h"

namespace kernel {
namespace gps {
namespace {

// **The watchdog of the wire** (0.192.90, the owner: *«Does the GPS app do anything when it finds no signal? for example, retry at every
// step with an alarm or the turn? or does the system already take care of listening?»*). What the system already does is **listen at every turn**:
// `poll` reads whatever the UART has and waits for nobody. What it did not do was **tie the wire again**: if the module did not answer
// when it was switched on —the rail was still rising, the baud was the other one, the wire had moved—, `g_on` stayed false forever and the
// page said «the receiver is off» until a restart; and if it answered and then went quiet (a drop of the rail, a reset of the module), the
// UART stayed empty and nobody noticed.
//
// Now: if no sentence has arrived for `kSilentMs` and the module is wanted, the UART is closed and probed again; and if the module is not there,
// it is retried with a wait that doubles, so as not to pay a probe of two and a half seconds every ten seconds on a board without a receiver
// (docs/30, docs/50).
const int64_t kSilentMs = 8000;
const int64_t kRetryFirstMs = 30000;
const int64_t kRetryMaxMs = 480000;

hal::IGps* g_gps = nullptr;
// **What was read last time**, and whether the module is on (0.192.63). The capping is remembered here and not in the driver because
// it is a decision of the system: the module can be turned off when the page leaves and the driver must not know who is looking at it (docs/50).
hal::GpsFix g_fix;
bool g_on = false;
bool g_begun = false;
// **The last time that was believed and how much the clock moved** (docs/30): `-1` means never.
int64_t g_sync_ms = -1;
// **When a position was seen last** (0.192.63): it is what lets a page say «it is twenty seconds since it
// has one» instead of showing the last one it saw as if it were now (docs/30).
int64_t g_last_fix_ms = -1;
int64_t g_shift_ms = 0;
// **When someone looked at the sky last** (1.0.15, the owner: *«the GPS icon in the bar only when the GPS is in use»*): the
// doors that hand a position or the sky out stamp this, and it is what makes the icon of the band say **who is using it** and not
// just that the module has current. `-1` means nobody has looked at it in this boot (docs/30, docs/50).
int64_t g_asked_ms = -1;
// **And how long counts as «in use»**: a page asks for the position every second and for the one of the sky every six, so five seconds
// cover a page that is there and make the icon turn itself off half a second after closing it (docs/30, docs/50).
const int64_t kUseWindowMs = 5000;
// **And how long counts as «the sky is talking»**: the receiver talks once a second when it is fine and the watchdog gives it up for dead
// at eight seconds, so four seconds are four sentences in a row and not a single one from a module that has gone quiet (docs/30, docs/50).
const int64_t kHeardWindowMs = 4000;
// **The watchdog** (0.192.90): when a sentence was heard last, when it is time to try again and with what wait, and whether anyone
// wants the module (a page has asked for it or the clock believes in it). `wanted` is not touched by the watchdog: turning it off is a decision of a
// persona i tornar-lo a encendre sol seria desfer-la (docs/30, docs/50).
bool g_wanted = false;
int64_t g_heard_ms = -1;
uint32_t g_heard_sentences = 0;
int64_t g_next_try_ms = 0;
int64_t g_retry_ms = kRetryFirstMs;
// **One sync per minute at most** (0.192.63): the sky says the time every second and the clock only needs to be told
// once; a `set_epoch` is a write to the chip's RTC and to the wall clock, and doing it sixty times a minute would be gastar el
// clock for nothing (docs/50, docs/60).
const int64_t kSyncEveryMs = 60000;
// **And what the clock must have drifted to believe it**: a fix that says the same second as the clock is not news. Two seconds is
// the resolution of the sentences (docs/50).
const int64_t kSyncThresholdMs = 2000;

int64_t mono_ms() { return static_cast<int64_t>(pal::system().millis()); }

// **The offset the sky proposes**: the longitude is the solar time, and fifteen degrees are one hour. A receiver does not say the time
// zone —NMEA carries none—, so what can be done is to round the longitude to the nearest hour, which is right in almost
// all the world and is not right in the zones a country invents (India, China, Argentina). **That is why it is said in the log**: the
// person must know that the zone it has is the sun's and not the one of its government (docs/30, docs/60).
int32_t the_offset_of_the_sun(int32_t lon_e7) {
  const double degrees = static_cast<double>(lon_e7) / 10000000.0;
  int32_t hours = static_cast<int32_t>(lround(degrees / 15.0));
  if (hours > 14) hours = 14;
  if (hours < -14) hours = -14;
  return hours * 60;
}

// **Believing the sky** (0.192.63, the owner: *«If the GPS is enabled, the clock will be synced, both internal and the RTC»*). What
// is written is the clock's epoch, which is the same as the one of the chip's RTC —the HAL saves it there—, and the offset of the zone
// when the person has asked that the sky say it too. Both things are said in the log with the number they have moved, because
// a board that jumps two minutes every minute is something that must be visible (docs/30, docs/60).
void believe_the_sky(const hal::GpsFix& fix) {
  if (!fix.time.valid || fix.time.year < 2024) return;
  hal::IClock* clock = hal::platform().clock();
  if (clock == nullptr) return;
  const int64_t mono = mono_ms();
  if (g_sync_ms >= 0 && mono - g_sync_ms < kSyncEveryMs) return;

  const int64_t epoch = hal::civil_to_epoch_ms(fix.time.year, fix.time.month, fix.time.day, fix.time.hour, fix.time.minute,
                                              fix.time.second);
  if (epoch <= 0) return;
  const int64_t now = clock->epoch_ms();
  const int64_t shift = now - epoch;
  // **A difference that is not worth it is not touched**: the hundredths and the second of the sentence mean that the clock and the sky are never
  // equal to the millisecond, and writing the RTC for half a second is wearing it out for nothing (docs/50, docs/60).
  if (now > 0 && shift < kSyncThresholdMs && shift > -kSyncThresholdMs) {
    g_sync_ms = mono;
    g_shift_ms = 0;
    return;
  }
  if (!clock->set_epoch_ms(epoch + static_cast<int64_t>(fix.time.hundredths) * 10)) {
    hal::logf(pal::kLogWarn, "GPS", "the sky says %04u-%02u-%02u %02u:%02u:%02u and the clock did not take it", fix.time.year,
         fix.time.month, fix.time.day, fix.time.hour, fix.time.minute, fix.time.second);
    return;
  }
  g_sync_ms = mono;
  g_shift_ms = (now > 0) ? shift : 0;
  hal::logf(pal::kLogInfo, "GPS", "the clock is the sky's: %04u-%02u-%02u %02u:%02u:%02u UTC (%+lld ms)", fix.time.year,
       fix.time.month, fix.time.day, fix.time.hour, fix.time.minute, fix.time.second,
       static_cast<long long>(g_shift_ms));

  // **And the zone, which the sky does not say**: NMEA carries no time zone, so what is done is the sun's —the longitude
  // rounded to the hour— and it is said that this is it and not what a government has decided (docs/30, docs/60).
  if (!fix.valid) return;
  const int32_t minutes = the_offset_of_the_sun(fix.lon_e7);
  if (minutes == cfg::tz_minutes()) return;
  if (cfg::set_tz_minutes(minutes)) {
    hal::logf(pal::kLogInfo, "GPS", "and the hour of the person is the sun's: longitude %0.4f° is UTC%+d:%02d",
         static_cast<double>(fix.lon_e7) / 10000000.0, static_cast<int>(minutes / 60),
         static_cast<int>((minutes < 0) ? -minutes % 60 : minutes % 60));
  }
}

// **The watchdog, at every turn** (0.192.90): what the system already does is listen —this `poll` reads whatever the UART has and waits
// for nobody—, and what was missing was tying the wire again when there is nothing to listen to. Two ways of not having it tied: the module did not
// answer when it was switched on, or it answered and then went quiet (docs/30, docs/50).
void watch_the_wire() {
  const int64_t now = mono_ms();
  if (g_on) {
    if (g_heard_ms < 0) g_heard_ms = now;
    // **A module that talks every second and has been quiet for eight is not talking**: the UART is closed and probed again, and it is said once because
    // a line every eight seconds on a dead receiver is the log the owner does not want (docs/50).
    if (now - g_heard_ms >= kSilentMs) {
      hal::logf(pal::kLogWarn, "GPS", "the receiver has said nothing for %d ms: looking for it again",
                static_cast<int>(now - g_heard_ms));
      (void)the_wire_gone();
      g_next_try_ms = now;
    }
    return;
  }
  if (!g_wanted) return;
  if (now < g_next_try_ms) return;
  // **Trying it again**: if it is not there, the wait doubles up to eight minutes, because a board without a receiver must not pay a probe of
  // dos segons i mig cada mig minut (docs/50).
  if (turn_on()) return;
  g_next_try_ms = now + g_retry_ms;
  g_retry_ms = (g_retry_ms * 2 > kRetryMaxMs) ? kRetryMaxMs : g_retry_ms * 2;
}

}  // namespace

bool available() { return g_gps != nullptr; }

bool powered() { return g_on; }

// **«In use» means the sky is talking or someone is looking at it** (1.0.15 and 1.0.16, the owner: *«the GPS icon in the bar only when the GPS
// is in use»* and *«When the system reads nmea to save history YES it is shown (while lines are being received, it is an active use)»*):
// the icon of the strip is not a sign that the module has current —the clock of the sky turns it on at the boot and keeps it on—, it is
// a sign that the receiver is **working for someone**:
//
//   · **the sentences that arrive**: while the wire hears NMEA the receiver is doing its job, and that is what the owner wants to see in the
//     band, whether what reads them is a page or the log of the card;
//   · **a page that has asked for the position or the sky less than five seconds ago**: the service is being used even if the sky is
//     quiet, which is what a person who has just opened the page must see (docs/30, docs/50).
//
// **And the key of the panel rules over all this** (1.0.16): with the firewall closed the mark is dark even if the module has current for the
// clock of the sky and the sentences keep arriving —the clock is the system's and is not the service the key opens, and an icon lit with
// the key off would be the same lie the owner saw with the rubble of Bluetooth (docs/30, docs/50).
bool in_use() {
  if (!g_on || !cfg::gps_on()) return false;
  if (g_asked_ms >= 0 && (mono_ms() - g_asked_ms) <= kUseWindowMs) return true;
  return g_heard_ms >= 0 && (mono_ms() - g_heard_ms) <= kHeardWindowMs;
}

bool turn_on() {
  if (g_gps == nullptr) return false;
  g_wanted = true;
  if (!g_begun) {
    meter::Scope scope(meter::kGpsOn);
    g_begun = g_gps->on();
    if (!g_begun) {
      hal::logf(pal::kLogWarn, "GPS", "the receiver does not answer: %s", g_gps->last_error());
      return false;
    }
  }
  if (!g_on) {
    g_on = true;
    g_heard_ms = mono_ms();
    g_heard_sentences = 0;
    g_retry_ms = kRetryFirstMs;
    g_next_try_ms = 0;
    const hal::GpsCaps caps = g_gps->caps();
    hal::logf(pal::kLogInfo, "GPS", "the receiver is on: %s at %u bauds", caps.chip, static_cast<unsigned>(caps.baud));
  }
  return true;
}

// **A person has turned it off** (0.192.90): `turn_off` is the door of Lua and of the switch, so the watchdog does not turn it back
// on; the close the watchdog makes is `the_wire_gone`, which leaves `wanted` as it was (docs/30, docs/50).
bool turn_off() {
  if (g_gps == nullptr) return false;
  g_wanted = false;
  return the_wire_gone();
}

// **Closing the wire and trying it again later**: what the watchdog does when the module goes quiet, without saying the person has turned it off
// (docs/50).
bool the_wire_gone() {
  if (g_gps == nullptr) return false;
  const bool was = g_on;
  g_on = false;
  g_begun = false;
  (void)g_gps->off();
  if (was) hal::logf(pal::kLogInfo, "GPS", "the receiver is off: it draws nothing from the rail");
  return was;
}

// **The log of the position** (1.0.9): the line that goes to the card is written below, and the turn makes it too when the receiver is on
// i no hi ha cap app preguntant (1.0.12, docs/30, docs/50).
void note_the_position(const hal::GpsFix& fix);

// **The turn**: read whatever there is and believe the time if the person has asked for it. **It waits for nothing from the sky** —if there is no new
// sentence, what stays is what was already known— and it says nothing in the log at every round, because a receiver that talks every second
// would fill the log with two thousand lines an hour (docs/30, docs/50).
void poll() {
  if (g_gps == nullptr) return;
  watch_the_wire();
  if (!g_on) return;
  meter::Scope scope(meter::kGpsPoll);
  hal::GpsFix fresh = g_fix;
  if (g_gps->poll(fresh)) {
    // **The sentences and the errors are counted by the driver** (0.192.63): who reads the wire is who knows what has arrived and what has been
    // lost, and the kernel only adds what it knows —how long since the last position (docs/30, docs/50).
    g_fix = fresh;
    // **A sentence that has arrived is the wire tied**: the counter is kept by the sentences and not by the questions, so if it grows it is that
    // the module speaks (0.192.90, docs/50).
    if (fresh.sentences != g_heard_sentences) {
      g_heard_sentences = fresh.sentences;
      g_heard_ms = mono_ms();
    }
    if (cfg::gps_sync()) believe_the_sky(g_fix);
  }
  if (g_fix.valid) {
    g_fix.ms_since_a_fix = 0;
    g_last_fix_ms = mono_ms();
  } else if (g_last_fix_ms >= 0) {
    g_fix.ms_since_a_fix = static_cast<uint32_t>(mono_ms() - g_last_fix_ms);
  }
  // **And the card is written here, with the module on and nobody asking** (1.0.12, the owner: *«Make the GPS be able to keep working in
  // the background (the system receiving nmea lines and saving it to the SD)»*): the log was the door of an app and now it is the system's, so
  // a board that runs with the map open records the path just the same; the duplicate is removed by the function itself (docs/30, docs/50, docs/70).
  note_the_position(g_fix);
}

// **The log of the position, which is the system's and not an app's** (1.0.9, the owner: *«The coordinates obtained by the GPS have to
// be saved to the SD with the time. The system has to do this, not an app. It is passive, it makes no calls to the GPS, when any app asks for the
// GPS the system takes the chance to obtain the position and save it together with the time in a text log on the SD, before sending it to the app
// lua»*): the line is written here —in the one door every app asks through— and **before the answer leaves**, so what
// an app reads and what the card has cannot disagree. **One line per position and not one per question**: the same place asked
// twice is the same place, and a log that grows with the clock instead of with the journey is a log nobody can read (docs/30,
// docs/50, docs/70).
const char kThePositionLog[] = "/sd/logs/gps.log";
// **A position that has not moved is not a new position** (1.0.17, the owner: *«the gps log cannot have repeated entries, if it has not
// moved the position is not logged, it is only saved when the coordinate changes»*). Exact equality was not enough: the
// receiver has its own noise —centimetres in the open air, metres in a street, and the board still the same— and every rounding gives a
// different `*_e7`, so a quiet afternoon left seven hundred lines of the same place (measured on the emulator: 739 lines for 207
// positions). What is compared is **the distance and not the equality**: thousandths of a thousandth of a degree, which are about eleven metres from
// north to south and about eight from east to west around here, is the noise floor that does not deserve a line (docs/30, docs/50, docs/70).
const int32_t kMovedE7 = 1000;
// The last one saved, in memory and not on disk: the file is only read when the board boots, and what is compared is
// what has been written in this boot (docs/75).
bool g_position_saved = false;
int32_t g_position_lat_e7 = 0;
int32_t g_position_lon_e7 = 0;

// **The last line of the log, read once at boot** (1.0.9): after a restart the first fix of a place is the same place
// the card already ends with, and a line that was already there is not put there again. The last ninety-six bytes are read and not the file:
// a log of months must not be read whole for one line (docs/70, docs/75).
void read_the_last_position(hal::IStorage* storage, const char* rel) {
  hal::Stat info;
  if (!storage->stat(rel, info) || info.size == 0) return;
  const uint32_t want = 96;
  const uint32_t from = (info.size > want) ? (info.size - want) : 0;
  hal::FileSlot slot;
  if (!storage->open(rel, hal::OpenMode::kRead, slot)) return;
  char buf[96];
  int32_t got = 0;
  if (storage->seek(slot, from)) got = storage->read(slot, buf, sizeof(buf));
  (void)storage->close(slot);
  if (got <= 0) return;
  size_t end = static_cast<size_t>(got);
  while (end > 0 && (buf[end - 1] == '\n' || buf[end - 1] == '\r')) --end;
  size_t start = end;
  while (start > 0 && buf[start - 1] != '\n') --start;
  char text[96];
  const size_t n = end - start;
  if (n == 0 || n >= sizeof(text)) return;
  memcpy(text, buf + start, n);
  text[n] = '\0';
  // The line is `<hora> <latitud> <longitud> <satellits>`: what is compared are the two numbers in the middle.
  char* first = strchr(text, ' ');
  if (first == nullptr) return;
  char* after_lat = nullptr;
  char* after_lon = nullptr;
  const double lat = strtod(first + 1, &after_lat);
  if (after_lat == nullptr || after_lat == first + 1) return;
  const double lon = strtod(after_lat, &after_lon);
  if (after_lon == nullptr || after_lon == after_lat) return;
  g_position_lat_e7 = static_cast<int32_t>(llround(lat * 10000000.0));
  g_position_lon_e7 = static_cast<int32_t>(llround(lon * 10000000.0));
  g_position_saved = true;
}

void note_the_position(const hal::GpsFix& fix) {
  if (!fix.valid) return;
  if (g_position_saved && abs(fix.lat_e7 - g_position_lat_e7) < kMovedE7 &&
      abs(fix.lon_e7 - g_position_lon_e7) < kMovedE7)
    return;
  hal::IStorage* storage = nullptr;
  char dir[96];
  if (!vfs::resolve("/sd/logs", storage, dir, sizeof(dir)) || storage == nullptr) return;
  (void)storage->mkdir(dir);
  char rel[96];
  if (!vfs::resolve(kThePositionLog, storage, rel, sizeof(rel)) || storage == nullptr) return;
  hal::FileSlot slot;
  if (!storage->open(rel, hal::OpenMode::kAppend, slot)) return;
  // **The time is the board's**, which is the one the sky has set if the person asked for it: a line with the epoch in seconds that
  // `time.date` of an app converts, and a board without a time says a dash rather than a zero that looks like 1970 (docs/30, docs/60).
  int64_t epoch_s = 0;
  if (hal::IClock* clock = hal::platform().clock()) epoch_s = clock->epoch_ms() / 1000;
  char when[24];
  if (epoch_s > 0) {
    snprintf(when, sizeof(when), "%lld", static_cast<long long>(epoch_s));
  } else {
    snprintf(when, sizeof(when), "-");
  }
  // **The degrees with seven decimals**, which is the precision with which the receiver gives them: `41.3874000 2.1700500`. **The sign goes
  // with the degrees and the absolute value is taken once**: `int32_t` is a `long` on this chip, so the format is named with
  // what it is and not with what it looks like (docs/50, docs/80).
  const int32_t lat = (fix.lat_e7 < 0) ? -fix.lat_e7 : fix.lat_e7;
  const int32_t lon = (fix.lon_e7 < 0) ? -fix.lon_e7 : fix.lon_e7;
  char line[96];
  const int made = snprintf(line, sizeof(line), "%s %s%ld.%07ld %s%ld.%07ld %u\n", when, (fix.lat_e7 < 0) ? "-" : "",
                            static_cast<long>(lat / 10000000), static_cast<long>(lat % 10000000),
                            (fix.lon_e7 < 0) ? "-" : "", static_cast<long>(lon / 10000000),
                            static_cast<long>(lon % 10000000), static_cast<unsigned>(fix.satellites_used));
  if (made > 0 && static_cast<size_t>(made) < sizeof(line)) {
    if (storage->write(slot, line, static_cast<uint32_t>(made)) > 0) {
      g_position_saved = true;
      g_position_lat_e7 = fix.lat_e7;
      g_position_lon_e7 = fix.lon_e7;
    }
  }
  (void)storage->close(slot);
}

bool fix(hal::GpsFix& out) {
  // **The firewall of the panel** (1.0.16, the owner: *«These buttons are firewalls, if they are not ON, no app can use the services»*):
  // with the receiver's key off, no page reads the sky —not even when the module is powered for the clock of the sky—, and the answer is
  // «there is nothing» and not a position from before (docs/30, docs/50).
  if (!cfg::gps_on()) {
    out = hal::GpsFix{};
    return false;
  }
  // **Before the answer and not after** (1.0.9): the card has the position the moment the app does, and an app that reads the
  // log straight away finds it up to date (docs/30, docs/50). **And it is left said that someone is looking at the sky** (1.0.15): this is the door that
  // every app uses, so it is the moment to say it (docs/30, docs/50).
  g_asked_ms = mono_ms();
  note_the_position(g_fix);
  out = g_fix;
  return g_fix.valid;
}

const hal::GpsSatellite* satellites(uint8_t& count) {
  count = 0;
  // **The firewall, just as in `fix`** (1.0.16): the sky map is a reading of the receiver and not something a page can do with the
  // key off (docs/30, docs/50).
  if (!cfg::gps_on()) return nullptr;
  // **The sky map is also looking at it** (1.0.15): the GPS page asks for the satellites even if the position does not change, so
  // this door counts the same as the one of `fix` (docs/30, docs/50).
  g_asked_ms = mono_ms();
  if (g_gps == nullptr) return nullptr;
  return g_gps->satellites(count);
}

bool caps(hal::GpsCaps& out) {
  if (g_gps == nullptr) return false;
  out = g_gps->caps();
  // **What a page must know is whether the service is open to it** (1.0.16): with the key of the panel off, `powered` is false even if
  // the module has current for the clock of the sky, because what the page reads is the firewall and not the rail (docs/30, docs/50).
  out.powered = g_on && cfg::gps_on();
  return true;
}

const char* last_error() { return (g_gps != nullptr) ? g_gps->last_error() : "this board does not look at the sky"; }

// **How long ago, and not when**: the number a page shows is an age —«twenty seconds ago»— and what the system has at hand is a mark of the
// uptime clock, so the subtraction is done here and the page must not know when the board booted (docs/30, docs/60).
int64_t last_sync_ms() { return (g_sync_ms < 0) ? -1 : (mono_ms() - g_sync_ms); }

int64_t last_shift_ms() { return g_shift_ms; }

// **The two doors of Lua that the firewall opens and closes** (1.0.16): they are `cfg::set_gps_on`, that is, the same saved switch as the
// app's button, the key of the panel and `cfg gps on|off` —a single door to turn the service on—, and they answer what is left (docs/30, docs/50).
bool open_the_service() { return cfg::set_gps_on(true); }
bool close_the_service() { return cfg::set_gps_on(false); }

bool boot(hal::IPlatform& platform) {
  g_gps = platform.gps();
  // **What Lua can see**: the doors and nothing else, and the table absent when the board has no receiver —a call that is not there is not
  // a call that lies (docs/30).
  luabind::GpsOps ops = {};
  if (g_gps != nullptr) {
    ops.available = &available;
    // **`gps.on` and `gps.off` are the firewall and not the rail** (1.0.16): a page cannot turn the receiver on below the key of the
    // panel —that was the hole through which the GPS app turned the module on by itself—, so these two doors are `cfg::set_gps_on`
    // like the button and like the command, and what they answer is what is left (docs/30, docs/50).
    ops.on = &open_the_service;
    ops.off = &close_the_service;
    ops.powered = &powered;
    ops.fix = &fix;
    ops.satellites = &satellites;
    ops.caps = &caps;
    ops.last_sync = &last_sync_ms;
    ops.last_shift = &last_shift_ms;
    ops.last_error = &last_error;
  }
  luabind::set_gps_ops(ops);
  if (g_gps == nullptr) return false;
  // **And what the card already has is read now and not at every question** (1.0.9, the owner: *«Do not save duplicated information. If the position
  // from before is the same as now, do not save it»*): the last line of the log is the place the board left, so the first
  // position of this boot is not written again if it is the same (docs/50, docs/70).
  {
    hal::IStorage* storage = nullptr;
    char rel[96];
    if (vfs::resolve(kThePositionLog, storage, rel, sizeof(rel)) && storage != nullptr) {
      read_the_last_position(storage, rel);
    }
  }
  // **And if the person said the clock believes the sky, the module is turned on at boot** (0.192.63): a board that has to
  // ask the time must not wait for someone to open a page (docs/30, docs/60). **And the same if the switch of the receiver is
  // on** (1.0.12): the sky works in the background from the first turn and not from when an app opens the page (docs/30, docs/50).
  if (cfg::gps_sync() || cfg::gps_on()) (void)turn_on();
  return true;
}

}  // namespace gps
}  // namespace kernel
