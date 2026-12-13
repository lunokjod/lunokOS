// **The sentences of the sky, read** (0.192.90): the NMEA parser lives in `lib/hal/src/nmea.cpp` and **it does not know what a UART is**, so
// it can be tried here with real sentences —the ones of the NMEA manual and the ones of the receiver of this board— without a cable or a satellite
// (docs/50, docs/85).
//
// What is looked at here is what a page shows and what it does not: that a two-dimensional position **is** a position, that the GSA and the
// GSV arrive at different moments of the cycle and do not erase each other's work, that a sentence with a bad checksum is not believed, and that what
// says «this rate is the good one» is **a whole sentence** and not any old byte (docs/50).
#include <string.h>

#include <unity.h>

#include "hal/nmea.h"

void setUp(void) {}

void tearDown(void) {}

namespace {

// The sentences of a real receiver, with their XOR checksum worked out: the GGA and the RMC of a cycle, the GSA that says which satellites
// count, the two halves of the GSV of the sky and the VTG of the movement (NMEA 0183 v4, docs/50).
const char* const kRmc = "$GNRMC,123519,A,4807.038,N,01131.000,E,022.4,084.4,230394,003.1,W*74";
const char* const kGga = "$GNGGA,123519,4807.038,N,01131.000,E,1,08,0.9,545.4,M,46.9,M,,*59";
const char* const kGsa3d = "$GNGSA,A,3,04,05,,09,12,,,24,,,,,2.5,1.3,2.1*27";
const char* const kGsaNoFix = "$GPGSA,A,1,,,,,,,,,,,,,,,*1E";
const char* const kGsvOne = "$GPGSV,2,1,08,01,40,083,46,02,17,308,41,12,07,344,39,14,22,228,45*75";
const char* const kGsvTwo = "$GPGSV,2,2,08,15,15,011,40,16,20,060,43,18,30,300,42,21,10,100,30*7E";
const char* const kVtg = "$GPVTG,084.4,T,,M,022.4,N,041.5,K,A*01";

void say(hal::nmea::State& state, const char* sentence) {
  (void)hal::nmea::take(state, sentence, strlen(sentence));
}

}  // namespace

// **A whole position**: what the receiver says of a cycle —where it is, with which quality, at what height, where it goes and at what time—
// comes out of what the parser has read, with the coordinates in degrees per ten million and the centimetres as it gives them (docs/50).
static void test_a_couple_of_sentences_make_a_fix() {
  hal::nmea::State state;
  hal::nmea::reset(state);
  say(state, kGga);
  say(state, kRmc);
  say(state, kVtg);
  const hal::GpsFix& fix = state.fix;
  // 48° 07.038′ N are 48.1173° and 011° 31.000′ E are 11.5166°.
  TEST_ASSERT_EQUAL_INT32(481173000, fix.lat_e7);
  TEST_ASSERT_EQUAL_INT32(115166667, fix.lon_e7);
  TEST_ASSERT_EQUAL_UINT8(1, fix.quality);
  TEST_ASSERT_EQUAL_UINT8(8, fix.satellites_used);
  TEST_ASSERT_EQUAL_UINT16(9, fix.hdop_x10);
  TEST_ASSERT_EQUAL_INT32(54540, fix.altitude_cm);
  TEST_ASSERT_EQUAL_INT32(4690, fix.geoid_cm);
  // 22.4 knots are 1 152 cm/s and the VTG says 41.5 km/h, which are 1 153: what rules is the last one that has spoken.
  TEST_ASSERT_EQUAL_INT32(1153, fix.speed_cm_s);
  TEST_ASSERT_EQUAL_INT32(844, fix.course_deg10);
  // The hour of the RMC: 23 March 1994 at 12:35:19, and the century is what the receiver does not say (docs/50).
  TEST_ASSERT_TRUE(fix.time.valid);
  TEST_ASSERT_EQUAL_UINT16(1994, fix.time.year);
  TEST_ASSERT_EQUAL_UINT8(3, fix.time.month);
  TEST_ASSERT_EQUAL_UINT8(23, fix.time.day);
  TEST_ASSERT_EQUAL_UINT8(12, fix.time.hour);
  TEST_ASSERT_EQUAL_UINT8(35, fix.time.minute);
  TEST_ASSERT_EQUAL_UINT8(19, fix.time.second);
  TEST_ASSERT_EQUAL_UINT32(3, state.good);
  TEST_ASSERT_EQUAL_UINT32(0, state.bad);
  TEST_ASSERT_TRUE(hal::nmea::heard_a_sentence(state));
}

// **A sentence with a bad checksum is not believed**: a character lost in a long cable gives a number that looks like a latitude, so
// the sentence counts as bad and what was known stays as it was (docs/50).
static void test_a_sentence_with_a_broken_checksum_is_not_believed() {
  hal::nmea::State state;
  hal::nmea::reset(state);
  say(state, kGga);
  const int32_t lat = state.fix.lat_e7;
  // The same sentence with the checksum changed: the sentence is read and not believed.
  say(state, "$GNGGA,123519,4807.038,N,01131.000,E,1,08,0.9,545.4,M,46.9,M,,*58");
  TEST_ASSERT_EQUAL_UINT32(2, state.sentences);
  TEST_ASSERT_EQUAL_UINT32(1, state.good);
  TEST_ASSERT_EQUAL_UINT32(1, state.bad);
  TEST_ASSERT_EQUAL_INT32(lat, state.fix.lat_e7);
}

// **A two-dimensional position is a position** (0.192.90): the GSA of type 3 —the one a receiver with three satellites gives— has no
// altitude and the latitude and longitude are as good as the ones of the 3D; before, this parser said that 2 and 3 were not a position, so
// the page showed «no position yet» with the position in hand. And since the GSA arrives **after** the RMC inside the same
// cycle, what was seen depended on the moment it was read (docs/50).
static void test_a_two_dimensional_fix_is_still_a_position() {
  hal::nmea::State state;
  hal::nmea::reset(state);
  say(state, kRmc);
  TEST_ASSERT_TRUE(state.fix.valid);
  say(state, kGsa3d);
  TEST_ASSERT_TRUE_MESSAGE(state.fix.valid, "the GSA of a two dimensional fix threw the position away");
  // **And a GSA with no position does take it away**: the receiver has lost the satellites (docs/50).
  say(state, kGsaNoFix);
  TEST_ASSERT_FALSE(state.fix.valid);
  // And the position of the RMC stays in the memory: what has changed is that it is not from now.
  TEST_ASSERT_EQUAL_INT32(481173000, state.fix.lat_e7);
}

// **The sky and what counts the position** (0.192.90): the GSA and the GSV are different sentences and arrive at different moments of the cycle. The
// GSA says which numbers count, the GSV where they are; before, the GSV swept the sky and **took the marks away with it**, so the map of the sky
// never showed which satellites make the position.
static void test_the_sky_keeps_the_marks_of_the_gsa() {
  hal::nmea::State state;
  hal::nmea::reset(state);
  say(state, kGsa3d);
  say(state, kGsvOne);
  say(state, kGsvTwo);
  TEST_ASSERT_EQUAL_UINT8(8, state.sky_count);
  TEST_ASSERT_EQUAL_UINT8(8, state.fix.satellites_seen);
  // The four of the GSA (04, 05, 09, 12) are the ones that count, and 12 is in the sky of the first half of the GSV.
  uint8_t used_in_sky = 0;
  bool twelve = false;
  for (uint8_t i = 0; i < state.sky_count; ++i) {
    if (state.sky[i].used) ++used_in_sky;
    if (state.sky[i].id == 12) twelve = state.sky[i].used;
  }
  // Of the four of the GSA (04, 05, 09, 12) only 12 comes out in the sky of this GSV, so the mark that has to survive is one.
  TEST_ASSERT_EQUAL_UINT8_MESSAGE(1, used_in_sky, "the marks of the GSA did not survive the GSV");
  TEST_ASSERT_TRUE_MESSAGE(twelve, "the satellite 12 of the sky is not marked as used");
  // And the next cycle with less sky: the list goes down, which is what never happened before (it was a maximum).
  say(state, "$GPGSV,1,1,03,02,17,308,41,05,43,253,39,12,07,344,39*41");
  TEST_ASSERT_EQUAL_UINT8(3, state.sky_count);
  TEST_ASSERT_EQUAL_UINT8(3, state.fix.satellites_seen);
  TEST_ASSERT_EQUAL_UINT8(2, state.sky[0].id);
  TEST_ASSERT_TRUE(state.sky[1].used);  // the 05, which the GSA of the cycle before counted
}

// **A cable that arrives in pieces** (0.192.90): the receiver hands its bytes over as they come, and a sentence split between two
// reads is half a sentence and not two; what says something has been heard is **a sentence with a good checksum**, which is the
// signal the driver uses to say «this is the good rate» (docs/50).
static void test_bytes_one_at_a_time_are_one_sentence() {
  hal::nmea::State state;
  hal::nmea::reset(state);
  const char* sentence = kRmc;
  for (size_t i = 0; i < strlen(sentence); ++i) {
    TEST_ASSERT_FALSE(hal::nmea::heard_a_sentence(state));
    (void)hal::nmea::feed(state, sentence[i]);
  }
  (void)hal::nmea::feed(state, '\r');
  (void)hal::nmea::feed(state, '\n');
  TEST_ASSERT_TRUE(hal::nmea::heard_a_sentence(state));
  TEST_ASSERT_EQUAL_UINT32(1, state.good);
  TEST_ASSERT_TRUE(state.fix.valid);
}

// **And a cable that only makes noise has heard nothing**: at a wrong rate the UART gives bytes of a broken frame —so a byte
// means nothing— and what the driver has to know is whether there is **a sentence**; if there is none, this is not the rate of the module
// (0.192.90, docs/50).
static void test_noise_never_says_it_heard_a_sentence() {
  hal::nmea::State state;
  hal::nmea::reset(state);
  // A stream like the one a UART gives at a rate that is not the module's: high bytes and, now and then, a `$` that means nothing.
  const uint8_t noise[] = {0xFC, 0x00, 0x7F, '$', 0x13, 0x88, 0x00, '$', 0xFE, 0x01, 0xE0, 0x00};
  for (size_t i = 0; i < sizeof(noise); ++i) {
    (void)hal::nmea::feed(state, static_cast<char>(noise[i]));
  }
  (void)hal::nmea::feed(state, '\n');
  TEST_ASSERT_FALSE_MESSAGE(hal::nmea::heard_a_sentence(state), "a noise stream was taken for a sentence");
  TEST_ASSERT_EQUAL_UINT32(0, state.good);
  TEST_ASSERT_FALSE(state.fix.valid);
}

int main(int argc, char** argv) {
  (void)argc;
  (void)argv;
  UNITY_BEGIN();
  RUN_TEST(test_a_couple_of_sentences_make_a_fix);
  RUN_TEST(test_a_sentence_with_a_broken_checksum_is_not_believed);
  RUN_TEST(test_a_two_dimensional_fix_is_still_a_position);
  RUN_TEST(test_the_sky_keeps_the_marks_of_the_gsa);
  RUN_TEST(test_bytes_one_at_a_time_are_one_sentence);
  RUN_TEST(test_noise_never_says_it_heard_a_sentence);
  return UNITY_END();
}
