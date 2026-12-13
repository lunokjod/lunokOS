// **The handwriting, and the model that learns this person's** (docs/30, docs/90): the two models of the handwriting
// keyboard —one for the letters and one for the numbers and symbols—, the glyph the interpreter fills when an app (or the band)
// draws one, and the file both of them leave on the volume.
//
// **Why two models and not one** (0.192.71): the letter zone and the symbol zone are two surfaces a finger draws on and two
// alphabets that never mix; a model of its own learns twice as fast with the same examples, and a person can train the letters
// without teaching the digits again.
//
// **The model lives here and not in the app** because the keyboard is the kernel's: the band that writes over the page is not an app, and what
// classifies has to be the same code that the training app uses, or the day one changes the other will not be there (docs/30,
// docs/75).
#ifndef LUNOK_KERNEL_HAND_H
#define LUNOK_KERNEL_HAND_H

#include <stdint.h>

#include "ink/ink.h"

namespace kernel {
namespace hand {

const uint8_t kZones = 2;
const uint8_t kLetters = 0;
const uint8_t kSymbols = 1;

// **How many samples fit in a zone**: 192 × 162 bytes are **thirty kilobytes per zone** —the hundred and forty-four cells of the
// grid of twelve and what the cells do not say, with the direction of the six strokes—, and they live in the extra memory when the first
// letter is written and not before (docs/75). With two zones it is sixty, so a model that has not been trained costs nothing; in the
// file 53 bytes go per sample, which is what the disk pays (docs/70).
const uint16_t kCapacity = 192;

// **The height of the surface the band draws on** (12/12, and it is the number that makes the model work): the model measures **where**
// the drawing falls and **how much of it it takes up** in eighths of the height of the field, so the trainer's paper and the band's zone have to
// be the same height or the same fractions mean two things. It is the band minus the top line, the foot and the strip of the
// system: 372 − 44 − 80 − 20 = 228 (`HandwriteKeyboard::kBandH`, `kLineH`, `kFootH` and `bar::strip_rows()`, docs/93). The number
// was written by hand with the strip at twenty-four and the real surface is four pixels more, so the trainer was measuring the
// letters with one ruler and the band was reading them with another; the case `test_the_band_reads_the_letter_that_the_trainer_taught` compares
// the two heights so that they do not separate again (docs/30, docs/90).
const uint16_t kZoneHeight = 228;

// The name of a zone as the interpreter and the file say it: `letters` and `symbols`.
bool zone_from_name(const char* name, uint8_t& out);
const char* zone_name(uint8_t zone);

// **The glyph being looked at**: the door of the interpreter fills this one and the service reads it, because the drawing of a
// letter cannot live on the turn's stack —it is three kilobytes and the turn has eight— and there is only one at a time (docs/75).
ink::Glyph& glyph();

// **What the service does with the glyph**: record it as a sample of a character, ask which character it is, and the two doors of the
// file. `add` refuses what is already there and what does not fit; `guess` returns the three candidates and whether the first is sure enough. **And the field
// where it was drawn** (0.195.0) goes in: it is the paper of the training app or the zone of the band, and what says where the ink falls and
// how much of it it takes up —an unknown field leaves the grid as it was— (docs/30, docs/90).
bool add(uint8_t zone, char text, const ink::Field& where);
ink::Answer guess(uint8_t zone, const ink::Field& where);
uint16_t examples(uint8_t zone);
uint16_t examples_of(uint8_t zone, char text);

// **The file**, in `/data/handwrite/letters` and `/data/handwrite/symbols` (docs/70): the app of the training writes them —its own
// folder, which is the only one it may write— and the band reads them. `load` is called by itself the first time a zone is
// asked for something, so a model saved by the app is what the band uses with no rebirth.
bool save(uint8_t zone);
bool load(uint8_t zone);
void forget(uint8_t zone);
// The examples of one character, and how many went (0.192.86).
uint16_t forget_of(uint8_t zone, char text);

// **The service's doors for the interpreter**: same shape as the other services of the system (docs/30).
struct HandOps {
  bool (*available)();
  ink::Glyph* (*glyph)();
  // **The field where it was drawn, if the app knows it** (0.195.0): an unknown field —a width or a height of zero— means «I do not know» and the
  // grid is made as always (docs/30, docs/90).
  bool (*add)(uint8_t zone, char text, const ink::Field& where);
  ink::Answer (*guess)(uint8_t zone, const ink::Field& where);
  bool (*save)(uint8_t zone);
  bool (*load)(uint8_t zone);
  uint16_t (*examples)(uint8_t zone);
  uint16_t (*examples_of)(uint8_t zone, char text);
  void (*forget)(uint8_t zone);
  uint16_t (*forget_of)(uint8_t zone, char text);
  uint16_t (*capacity)();
  // **The height of the band's zone** (12/12): the trainer builds its paper this tall, because the place and the size of a drawing are
  // counted in eighths of it and two papers of two heights cannot be compared (docs/30, docs/90).
  uint16_t (*zone_height)();
};

void install();

}  // namespace hand
}  // namespace kernel

#endif  // LUNOK_KERNEL_HAND_H
