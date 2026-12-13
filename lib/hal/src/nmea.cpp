// **The sentences of the sky, understood** (0.192.90): the why is in the header; here are the seal, the fields and the five sentences that a
// receiver gives from the factory (docs/50).
#include "hal/nmea.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

namespace hal {
namespace nmea {
namespace {

const size_t kLineBytes = sizeof(State::line);

// **The next field of a sentence** (NMEA 0183: commas and an asterisk before the seal): it returns the piece and leaves the pointer at the next one, or
// `nullptr` when the sentence has ended. Empty fields are empty strings and not a skip, because a GGA without an altitude is an empty field and
// not a shorter sentence (docs/50).
char* next_field(char*& at) {
  if (at == nullptr) return nullptr;
  char* start = at;
  char* comma = strchr(start, ',');
  if (comma == nullptr) {
    char* star = strchr(start, '*');
    if (star != nullptr) *star = '\0';
    at = nullptr;
    return start;
  }
  *comma = '\0';
  at = comma + 1;
  return start;
}

// **The seal of the sentence**: the XOR of everything between the `$` and the asterisk, in hexadecimal. A sentence that does not add up is not
// read: a character lost in a long cable gives a number that looks like a latitude (docs/50).
bool checksum_ok(const char* sentence) {
  const char* star = strrchr(sentence, '*');
  if (star == nullptr || star[1] == '\0' || star[2] == '\0') return false;
  uint8_t sum = 0;
  for (const char* at = sentence + 1; at < star; ++at) sum ^= static_cast<uint8_t>(*at);
  char hex[3] = {star[1], star[2], '\0'};
  return static_cast<uint8_t>(strtoul(hex, nullptr, 16)) == sum;
}

// **An NMEA coordinate** (`ddmm.mmmm` or `dddmm.mmmm`) to degrees per ten million, with its quadrant.
int32_t degrees_e7(const char* text, char hemi) {
  if (text == nullptr || text[0] == '\0') return 0;
  const double raw = atof(text);
  const int degrees = static_cast<int>(raw / 100.0);
  const double minutes = raw - degrees * 100.0;
  double value = degrees + minutes / 60.0;
  if (hemi == 'S' || hemi == 'W') value = -value;
  return static_cast<int32_t>(value * 10000000.0 + ((value < 0) ? -0.5 : 0.5));
}

// **The time of a sentence** (`hhmmss.ss`) and the date (`ddmmyy`), which go in different sentences: the RMC carries both and the GGA only
// the time (docs/50).
void read_time(const char* text, GpsTime& time) {
  if (text == nullptr || text[0] == '\0') return;
  const int value = atoi(text);
  time.hour = static_cast<uint8_t>(value / 10000);
  time.minute = static_cast<uint8_t>((value / 100) % 100);
  time.second = static_cast<uint8_t>(value % 100);
  const char* dot = strchr(text, '.');
  time.hundredths = (dot != nullptr) ? static_cast<uint8_t>(atoi(dot + 1)) : 0;
}

void read_date(const char* text, GpsTime& time) {
  if (text == nullptr || strlen(text) < 6) return;
  for (int i = 0; i < 6; ++i) {
    if (text[i] < '0' || text[i] > '9') return;
  }
  time.day = static_cast<uint8_t>((text[0] - '0') * 10 + (text[1] - '0'));
  time.month = static_cast<uint8_t>((text[2] - '0') * 10 + (text[3] - '0'));
  // **The century, which the receiver does not say** (0.192.90): NMEA carries two digits of the year and the convention of everybody —the one of the `TinyGPS++` that the
  // manufacturer carries in its example and the one of any NMEA reader— is that from eighty up it is the last century. Without this a
  // date of 1994 was read as 2094 and the clock of the board would have been set a century ahead (docs/50, docs/60).
  const int year = (text[4] - '0') * 10 + (text[5] - '0');
  time.year = static_cast<uint16_t>((year >= 80) ? (1900 + year) : (2000 + year));
}

// The tenths of a textual number (`0.9` → 9), which is how the receiver gives the dilution and the force of the signal.
uint16_t tenths_of(const char* text) {
  if (text == nullptr || text[0] == '\0') return 0;
  const double value = atof(text);
  return static_cast<uint16_t>(value * 10.0 + 0.5);
}

// **If this satellite number is one of those the position uses**: the GSA and the GSV arrive at different moments of the cycle and the
// one that counts them is the GSA (docs/50).
bool is_a_used_id(const State& state, uint8_t id) {
  for (uint8_t i = 0; i < state.used_count; ++i) {
    if (state.used_ids[i] == id) return true;
  }
  return false;
}

void mark_used(State& state, uint8_t id) {
  if (id == 0 || is_a_used_id(state, id)) return;
  if (state.used_count >= sizeof(state.used_ids)) return;
  state.used_ids[state.used_count++] = id;
  for (uint8_t i = 0; i < state.sky_count; ++i) {
    if (state.sky[i].id == id) state.sky[i].used = true;
  }
}

bool parse_rmc(State& state, const char* body) {
  char work[kLineBytes];
  snprintf(work, sizeof(work), "%s", body);
  char* at = work;
  // The first field is the type (`GNRMC`) and the second the time.
  (void)next_field(at);
  char* time = next_field(at);
  char* status = next_field(at);
  char* lat = next_field(at);
  char* north = next_field(at);
  char* lon = next_field(at);
  char* east = next_field(at);
  char* knots = next_field(at);
  char* course = next_field(at);
  char* date = next_field(at);
  if (status == nullptr) return false;
  read_time(time, state.fix.time);
  read_date(date, state.fix.time);
  // **The status is what says if the position serves**: `A` means valid and `V` that the receiver does not have it yet (docs/50).
  const bool ok = (status[0] == 'A');
  state.fix.valid = ok;
  // **The time is valid if the sentence carries it**, and whether it is of this century is decided by whoever believes it: the kernel does not set the clock with a
  // date before 2024 (`believe_the_sky`), and a page that shows what the receiver says has to be able to show an old date
  // from a simulator without the parser calling it a lie (0.192.90, docs/30, docs/60).
  state.fix.time.valid = ok && state.fix.time.year != 0;
  if (!ok) return true;
  state.fix.lat_e7 = degrees_e7(lat, (north != nullptr && north[0] != '\0') ? north[0] : 'N');
  state.fix.lon_e7 = degrees_e7(lon, (east != nullptr && east[0] != '\0') ? east[0] : 'E');
  // **The knots to centimetres per second**: a knot is 51,444 cm/s, and the receiver gives the knots with one decimal (docs/50).
  if (knots != nullptr && knots[0] != '\0') state.fix.speed_cm_s = static_cast<int32_t>(atof(knots) * 51.444 + 0.5);
  if (course != nullptr && course[0] != '\0') state.fix.course_deg10 = static_cast<int32_t>(atof(course) * 10.0 + 0.5);
  return true;
}

bool parse_gga(State& state, const char* body) {
  char work[kLineBytes];
  snprintf(work, sizeof(work), "%s", body);
  char* at = work;
  (void)next_field(at);  // el tipus
  char* time = next_field(at);
  char* lat = next_field(at);
  char* north = next_field(at);
  char* lon = next_field(at);
  char* east = next_field(at);
  char* quality = next_field(at);
  char* sats = next_field(at);
  char* hdop = next_field(at);
  char* altitude = next_field(at);
  (void)next_field(at);  // the letter of the altitude (`M`)
  char* geoid = next_field(at);
  if (quality == nullptr) return false;
  read_time(time, state.fix.time);
  state.fix.quality = static_cast<uint8_t>(atoi(quality));
  if (sats != nullptr && sats[0] != '\0') state.fix.satellites_used = static_cast<uint8_t>(atoi(sats));
  state.fix.hdop_x10 = tenths_of(hdop);
  if (altitude != nullptr && altitude[0] != '\0') state.fix.altitude_cm = static_cast<int32_t>(atof(altitude) * 100.0);
  if (geoid != nullptr && geoid[0] != '\0') state.fix.geoid_cm = static_cast<int32_t>(atof(geoid) * 100.0);
  // **A GGA with quality zero is not a position**: the receiver puts there the latitude and the longitude of the last one it had, that is,
  // believing it would be showing a place where the board is not (docs/50).
  if (state.fix.quality == 0) return true;
  if (lat != nullptr && lat[0] != '\0') {
    state.fix.lat_e7 = degrees_e7(lat, (north != nullptr && north[0] != '\0') ? north[0] : 'N');
    state.fix.lon_e7 = degrees_e7(lon, (east != nullptr && east[0] != '\0') ? east[0] : 'E');
  }
  return true;
}

bool parse_gsa(State& state, const char* body) {
  char work[kLineBytes];
  snprintf(work, sizeof(work), "%s", body);
  char* at = work;
  (void)next_field(at);  // the type
  (void)next_field(at);  // the mode (`A` automatic or `M` manual)
  char* fixtype = next_field(at);
  if (fixtype != nullptr && fixtype[0] != '\0') {
    // **The type of position** (1 none, 2 two-dimensional, 3 three-dimensional): the 1 is not a position and the 2 and the 3 are
    // —the 2 has no altitude and the latitude and the longitude are as good as the ones of the 3—. Before, this said that the 2 and the 3 **were not** a
    // position, that is, a receiver with three satellites showed «no position yet» with the position in hand, and since the GSA arrives
    // after the RMC and the GGA inside the same cycle, what the page showed depended on the moment of the cycle in which it was read
    // (0.192.90, docs/50).
    const int type = atoi(fixtype);
    if (type <= 1) state.fix.valid = false;
  }
  // **The satellites that this position uses**, which is what marks the sky: a new list for each GSA (docs/50).
  state.used_count = 0;
  uint8_t used = 0;
  for (int i = 0; i < 12; ++i) {
    char* prn = next_field(at);
    if (prn == nullptr) break;
    if (prn[0] == '\0') continue;
    ++used;
    const uint8_t id = static_cast<uint8_t>(atoi(prn));
    if (id != 0) mark_used(state, id);
  }
  state.fix.satellites_used = used;
  char* pdop = next_field(at);
  char* hdop = next_field(at);
  char* vdop = next_field(at);
  if (pdop != nullptr) state.fix.pdop_x10 = tenths_of(pdop);
  if (hdop != nullptr) state.fix.hdop_x10 = tenths_of(hdop);
  if (vdop != nullptr) state.fix.vdop_x10 = tenths_of(vdop);
  return true;
}

bool parse_gsv(State& state, const char* body) {
  char work[kLineBytes];
  snprintf(work, sizeof(work), "%s", body);
  char* at = work;
  (void)next_field(at);  // the type
  char* messages = next_field(at);
  char* number = next_field(at);
  char* in_view = next_field(at);
  if (messages == nullptr || number == nullptr) return false;
  const int total = atoi(messages);
  const int which = atoi(number);
  // **How many the receiver sees**: the number of the sentence and not the one of a list that grows and never goes down, that is, when a satellite
  // goes away the number goes down (docs/50).
  if (in_view != nullptr && in_view[0] != '\0') state.fix.satellites_seen = static_cast<uint8_t>(atoi(in_view));
  // **The first sentence of a batch sweeps the sky**: the GSV come in groups of up to four satellites and the first one says how many there
  // are in total. What **is not** swept is the mark of the ones the position counts, which is of the GSA and has to be put back on each
  // satellite (before it was erased with the list and the sky map never showed which ones count) (0.192.90, docs/50).
  if (which <= 1 || which > total) {
    state.sky_count = 0;
    state.filling = 0;
  }
  for (int slot = 0; slot < 4; ++slot) {
    char* prn = next_field(at);
    char* elevation = next_field(at);
    char* azimuth = next_field(at);
    char* snr = next_field(at);
    if (prn == nullptr || prn[0] == '\0') break;
    if (state.filling >= sizeof(state.sky) / sizeof(state.sky[0])) break;
    GpsSatellite& sat = state.sky[state.filling];
    sat.id = static_cast<uint8_t>(atoi(prn));
    sat.elevation = (elevation != nullptr) ? static_cast<uint8_t>(atoi(elevation)) : 0;
    sat.azimuth = (azimuth != nullptr) ? static_cast<uint16_t>(atoi(azimuth)) : 0;
    sat.snr = (snr != nullptr) ? static_cast<uint8_t>(atoi(snr)) : 0;
    sat.used = is_a_used_id(state, sat.id);
    ++state.filling;
    if (state.filling > state.sky_count) state.sky_count = state.filling;
  }
  return true;
}

bool parse_vtg(State& state, const char* body) {
  char work[kLineBytes];
  snprintf(work, sizeof(work), "%s", body);
  char* at = work;
  (void)next_field(at);  // the type
  char* course = next_field(at);
  (void)next_field(at);  // the letter of the course (`T` true, `M` magnetic)
  (void)next_field(at);
  (void)next_field(at);  // the letter of the magnetic course
  char* knots = next_field(at);
  (void)next_field(at);
  char* kmh = next_field(at);
  if (course != nullptr && course[0] != '\0') state.fix.course_deg10 = static_cast<int32_t>(atof(course) * 10.0 + 0.5);
  if (kmh != nullptr && kmh[0] != '\0') {
    state.fix.speed_cm_s = static_cast<int32_t>(atof(kmh) * 27.778 + 0.5);
  } else if (knots != nullptr && knots[0] != '\0') {
    state.fix.speed_cm_s = static_cast<int32_t>(atof(knots) * 51.444 + 0.5);
  }
  return true;
}

}  // namespace

void reset(State& state) { state = State(); }

bool take(State& state, const char* sentence, size_t length) {
  // **From the `$` to the end and nothing else**: what arrives before the `$` is what was left of a broken sentence or what the module says when
  // it starts (docs/50).
  if (sentence == nullptr || length == 0) return false;
  const char* dollar = static_cast<const char*>(memchr(sentence, '$', length));
  if (dollar == nullptr) return false;
  const size_t skip = static_cast<size_t>(dollar - sentence);
  if (length <= skip) return false;
  ++state.sentences;
  if (!checksum_ok(dollar)) {
    ++state.bad;
    state.fix.sentences = state.sentences;
    state.fix.bad_sentences = state.bad;
    return true;
  }
  ++state.good;
  const char* body = dollar + 1;
  // **Which sentence it is**: the two letters of the type go after the talker (`GNRMC`, `GPRMC`, `GLGGA`…), that is, what counts
  // are the three last letters before the comma (docs/50).
  if (strlen(body) < 5) return false;
  char kind[4] = {0};
  kind[0] = body[2];
  kind[1] = body[3];
  kind[2] = body[4];
  if (strcmp(kind, "RMC") == 0) {
    parse_rmc(state, body);
  } else if (strcmp(kind, "GGA") == 0) {
    parse_gga(state, body);
  } else if (strcmp(kind, "GSA") == 0) {
    parse_gsa(state, body);
  } else if (strcmp(kind, "GSV") == 0) {
    parse_gsv(state, body);
  } else if (strcmp(kind, "VTG") == 0) {
    parse_vtg(state, body);
  }
  state.fix.sentences = state.sentences;
  state.fix.bad_sentences = state.bad;
  return true;
}

bool feed(State& state, char byte) {
  if (byte == '\n' || byte == '\r') {
    if (state.used == 0) return false;
    state.line[state.used] = '\0';
    const bool examined = take(state, state.line, state.used);
    state.used = 0;
    return examined;
  }
  // **A sentence that does not fit is a sentence that is thrown away whole** and is counted, because a broken line that sticks to the next one is
  // a seal that fails and a position that never arrives without anyone knowing why (docs/50).
  if (state.used + 1 >= sizeof(state.line)) {
    state.used = 0;
    ++state.bad;
    state.fix.bad_sentences = state.bad;
    return false;
  }
  state.line[state.used++] = byte;
  return false;
}

bool heard_a_sentence(const State& state) { return state.good > 0; }

}  // namespace nmea
}  // namespace hal
