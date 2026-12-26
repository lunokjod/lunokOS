// **The invented sky** (0.192.63): the why is in the header; here there are the path, the sky and the time, which are data of this file
// and of nobody else (docs/85).
#include "emu/gps.h"

#include <stdio.h>
#include "emu/model.h"
#include "pal/pal.h"
#include "hal/nmea.h"
#if defined(__ANDROID__)
#include "emu/hostgps.h"
#endif

namespace emu {
namespace {

// **The place it walks around**: the square of Catalunya in Barcelona —41.387 °N and 2.170 °E—, which is a place that exists and is a
// stone's throw from home. It is nobody's measurement: it is a number of this file, like the name of the nodes of the invented air (docs/85).
const int32_t kStartLatE7 = 413870000;
const int32_t kStartLonE7 = 21700000;
// **How long it takes to have a position**: a cold M10Q has one in some thirty seconds and a warmed one in one or two. The one of the model is **six
// seconds**, which is the minimum that makes a test see both faces —the page with the sky and without a position yet, and the page
// with position— without waiting half an hour (docs/85).
const uint32_t kWakeUpMs = 6000;
// **And how it walks**: a metre and a half per second, so a walk, and a course that turns slowly. What a
// page has to be able to see is that the numbers move and that they move coherently (docs/85).
const int32_t kStepCmPerSecond = 140;
// The time of the sky: the model starts at midday of a day that exists and counts with the clock of the board.
const uint16_t kYear = 2026;
const uint8_t kMonth = 11;
const uint8_t kDay = 26;
const uint8_t kHour = 13;
const uint8_t kMinute = 30;

// A sky of ten satellites with spread elevations and azimuths, which is what a receiver sees when it has an open sky. The SNR rises when the
// satellite is up and falls when it is near the horizon, which is what makes the list make sense and not be an invented number
// a row (docs/50, docs/85).
struct SkyEntry {
  uint8_t id;
  uint8_t elevation;
  uint16_t azimuth;
  uint8_t snr;
};

const SkyEntry kSky[] = {
    {2, 61, 118, 44}, {5, 43, 253, 39}, {12, 34, 76, 35}, {15, 27, 187, 31}, {19, 19, 311, 27},
    {23, 14, 44, 22},  {24, 9, 143, 17}, {25, 6, 226, 12}, {29, 4, 337, 9},  {31, 2, 95, 6},
};

}  // namespace

hal::GpsCaps FakeGps::caps() const {
  hal::GpsCaps out;
  out.present = powered_;
  // **The name of the real module**, which is the one the board carries (docs/pinmap.md): a page that says which chip it is gives a
  // hint of why it talks at 38 400 bauds (docs/50). **On the phone the receiver is the phone's** (26/12/2026): Android does
  // not name the GNSS hardware it has, and there is no baud on an internal receiver (docs/85).
  if (emu::model_is("android-device")) {
    out.chip = powered_ ? "the phone's GNSS" : "unknown";
    out.baud = 0;
    out.powered = powered_;
    return out;
  }
  out.chip = powered_ ? "MIA-M10Q" : "unknown";
  out.baud = 38400;
  out.powered = powered_;
  return out;
}

bool FakeGps::on() {
  if (powered_) return true;
#if defined(__ANDROID__)
  // **The receiver of the phone is asked for its sentences** (26/12/2026): without the location
  // permission, or with the location switch of the phone off, there is no receiver to switch on, and
  // the page says that instead of showing an empty sky forever (docs/85).
  if (emu::model_is("android-device")) {
    if (!emu::gps_start()) {
      error_ = "the phone did not give its receiver: the location permission or the switch is off";
      return false;
    }
    powered_ = true;
    error_ = "";
    hal::nmea::reset(nmea_);
    return true;
  }
#endif
  powered_ = true;
  on_ms_ = pal::system().millis();
  spoken_ = 0;
  fix_ = hal::GpsFix();
  for (uint8_t i = 0; i < 12; ++i) sky_[i] = hal::GpsSatellite();
  sky_count_ = 0;
  error_ = "";
  return true;
}

bool FakeGps::off() {
#if defined(__ANDROID__)
  if (emu::model_is("android-device")) {
    emu::gps_stop();
    powered_ = false;
    error_ = "";
    return true;
  }
#endif
  powered_ = false;
  spoken_ = 0;
  return true;
}

void FakeGps::wake_up_if_needed() {
  const uint32_t ms = pal::system().millis();
  if (spoken_ == 0) spoken_ = ms;
  const uint32_t awake = ms - on_ms_;
  // **The sky is there from the first moment** (a cold receiver already sees satellites before having a position), and the position arrives when
  // the model has passed its time switched on. That is the difference a page has to know how to show (docs/30, docs/85).
  const uint8_t count = static_cast<uint8_t>(sizeof(kSky) / sizeof(kSky[0]));
  for (uint8_t i = 0; i < count; ++i) {
    sky_[i].id = kSky[i].id;
    sky_[i].elevation = kSky[i].elevation;
    sky_[i].azimuth = kSky[i].azimuth;
    // **The first second the receiver does not measure yet**: an SNR of zero is what a module just switched on gives (docs/50).
    sky_[i].snr = (awake > 1000) ? kSky[i].snr : 0;
    // **And the ones that count for the position** are the ones with sky: when the receiver has finished searching, everything above
    // ten degrees goes in. This is recomputed at every turn because a receiver takes time to choose them (docs/50, docs/85).
    sky_[i].used = (awake > kWakeUpMs) && (kSky[i].elevation > 10);
  }
  sky_count_ = count;
}

void FakeGps::walk_to(uint32_t ms) {
  // **The path**: a metre and a half per second towards the north-east, which is what makes latitude and longitude both move and
  // the speed and the course have a true number. The centimetres move with the time switched on and not with the clock, so
  // two runs of the same session give the same path (docs/85).
  const uint32_t awake = (ms > on_ms_) ? (ms - on_ms_) : 0;
  const int32_t done_cm = static_cast<int32_t>(awake) * kStepCmPerSecond / 1000;
  // A degree of latitude is 111 320 m and one of longitude, at this latitude, some 83 600 m: what is needed to turn the centimetres
  // of the path into **seven figures** of a degree, which are the ones of the `*_e7` field and not some tenths (docs/50). With ten thousand the walk went
  // a hundred times slower than the comment above says, and a board that does not move from the table looked still when
  // it had to do seven metres every five seconds (docs/85).
  const int32_t lat_e7 = kStartLatE7 + static_cast<int32_t>(static_cast<int64_t>(done_cm) * 10000000 / 11132000);
  const int32_t lon_e7 = kStartLonE7 + static_cast<int32_t>(static_cast<int64_t>(done_cm) * 10000000 / 8360000);
  fix_.lat_e7 = lat_e7;
  fix_.lon_e7 = lon_e7;
  // The height of the square, which is what a map gives: 12 m above the sea level, and the geoid of this zone, 51 m.
  fix_.altitude_cm = 1200;
  fix_.geoid_cm = 5100;
  fix_.speed_cm_s = kStepCmPerSecond;
  // The course of the path: 45 degrees, which is towards the north-east.
  fix_.course_deg10 = 450;
  fix_.hdop_x10 = 9;
  fix_.vdop_x10 = 12;
  fix_.pdop_x10 = 15;
  fix_.quality = 1;  // GPS
  fix_.satellites_seen = sky_count_;
  uint8_t used = 0;
  for (uint8_t i = 0; i < sky_count_; ++i) {
    if (sky_[i].used) ++used;
  }
  fix_.satellites_used = used;
  fix_.valid = (awake > kWakeUpMs) && (used >= 4);
  if (fix_.valid) fix_.ms_since_a_fix = 0;
  // **The time of the sky**: the one of the model, which counts with the clock of the board and goes in UTC. The receiver gives it with hundredths, and the
  // minute and the hour **turn as they really turn**: a sky that always said the same minute is no sky, and the clock of the board
  // that trusted it went backwards on every turn it resynchronised (docs/85).
  const uint32_t secs = awake / 1000;
  fix_.time.valid = fix_.valid;
  fix_.time.year = kYear;
  fix_.time.month = kMonth;
  fix_.time.day = kDay;
  fix_.time.hour = static_cast<uint8_t>((kHour + (kMinute + secs / 60) / 60) % 24);
  fix_.time.minute = static_cast<uint8_t>((kMinute + secs / 60) % 60);
  fix_.time.second = static_cast<uint8_t>(secs % 60);
  fix_.time.hundredths = static_cast<uint8_t>((awake / 10) % 100);
}

bool FakeGps::poll(hal::GpsFix& out) {
  if (!powered_) {
    error_ = "the receiver is off";
    return false;
  }
#if defined(__ANDROID__)
  // **The sentences of the phone, into the parser of the kernel** (26/12/2026): the same `hal::nmea`
  // that reads the cable of the MIA-M10Q, so the fix, the sky and the time of the sky come out of the
  // same code and mean the same thing (docs/85).
  if (emu::model_is("android-device")) {
    char bytes[256];
    for (;;) {
      const size_t got = emu::gps_take(bytes, sizeof(bytes));
      if (got == 0) break;
      for (size_t i = 0; i < got; ++i) (void)hal::nmea::feed(nmea_, bytes[i]);
    }
    out = nmea_.fix;
    return true;
  }
#endif
  wake_up_if_needed();
  const uint32_t ms = pal::system().millis();
  // **One sentence and that is it at every turn**: what the real driver does is read whatever the UART has; here what is counted are the
  // questions, because a page that calls twelve times a second must not believe that the cable talks twelve times (docs/50, docs/85).
  ++fix_.sentences;
  ++spoken_;
  walk_to(ms);
  out = fix_;
  return true;
}

const hal::GpsSatellite* FakeGps::satellites(uint8_t& count) const {
#if defined(__ANDROID__)
  if (emu::model_is("android-device")) {
    count = nmea_.sky_count;
    return (nmea_.sky_count > 0) ? nmea_.sky : nullptr;
  }
#endif
  count = sky_count_;
  return (sky_count_ > 0) ? sky_ : nullptr;
}

FakeGps* emu_gps() {
  if (!emu::model().gps) return nullptr;
  static FakeGps the_one;
  return &the_one;
}

}  // namespace emu
