// M0 tests: the shell answers what it says it answers, and it says so out loud.
//
// These run on the host build with a fake board (lib/hal_emulator) and the host
// PAL, so they exercise the same code the emulator runs.
#include <fcntl.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include <termios.h>
#include <unistd.h>
#include <stdlib.h>
#include <sys/stat.h>

#include <unity.h>

#include "emu/ink.h"
#include "emu/surface.h"
#include "emu/options.h"
#include "hal/gather.h"
#include "kernel/power.h"
#include "hal/hal.h"
#include "hal/log.h"
#include "kernel/apps.h"
#include "kernel/bluetooth.h"
#include "kernel/cfg.h"
#include "kernel/display.h"
#include "kernel/kernel.h"
#include "kernel/log.h"
#include "kernel/meter.h"
#include "kernel/repository.h"
#include "kernel/serial.h"
#include "kernel/session.h"
#include "kernel/version.h"
#include "kernel/orders.h"
#include "kernel/shell.h"
#include "kernel/usage.h"
#include "kernel/vfs.h"
#include "luabind/luabind.h"
#include "pal/pal.h"

// The meters and the test file are in different namespaces: one line and the rest reads the same as in
// the kernel (docs/30).
namespace meter = kernel::meter;
namespace power = kernel::power;

namespace {

// **The console of the test, while a capture holds it** (docs/80): the descriptors live here and not inside the
// function that takes the console away, because a failing assertion leaves through Unity's `longjmp` and never reaches
// the line that gives it back —and then the failure and the rest of the run are written into the file of the capture,
// which is a run that shows nothing at all— (found the 4/11).
int g_console_saved = -1;
int g_console_sink = -1;
const char* const kConsolePath = "/tmp/lunok-shell-out.txt";

// **The room this file gives the listing of the sessions** (0.189.36): the system has no ceiling any more —a session is a
// node of a list and it is made while the memory has room—, so the eight rows here are the array of the test and nothing
// else. It is bigger than any case of this file holds, which is what makes `entries` answer the count the case expects
// (docs/30, docs/75).
const uint32_t kSessionRows = 8;

// The captured console, said again on the console of the test: a failure is the one time it is worth reading.
void console_replay() {
  fflush(stdout);
  FILE* file = fopen(kConsolePath, "rb");
  if (file == nullptr) return;
  char line[256];
  size_t got = 0;
  printf("--- the console of the test while it was captured ---\n");
  while ((got = fread(line, 1, sizeof(line), file)) > 0) fwrite(line, 1, got, stdout);
  printf("--- end of the captured console ---\n");
  fclose(file);
  fflush(stdout);
}

void console_give_back(bool replay) {
  fflush(stdout);
  if (g_console_saved >= 0) {
    dup2(g_console_saved, STDOUT_FILENO);
    close(g_console_saved);
    g_console_saved = -1;
  }
  if (g_console_sink >= 0) {
    close(g_console_sink);
    g_console_sink = -1;
  }
  if (replay) console_replay();
}

bool console_take_away() {
  if (g_console_saved >= 0) return true;
  fflush(stdout);
  g_console_saved = dup(STDOUT_FILENO);
  g_console_sink = open(kConsolePath, O_WRONLY | O_CREAT | O_TRUNC, 0600);
  if (g_console_saved < 0 || g_console_sink < 0) {
    console_give_back(false);
    return false;
  }
  dup2(g_console_sink, STDOUT_FILENO);
  return true;
}

}  // namespace

namespace {

// **The writer of the cases of the apps**: it is defined with the rest of the helpers, further down, and the cases
// that start an app ask for it from here (docs/85).
bool write_text(hal::IStorage* storage, const char* path, const char* text);

}  // namespace

void setUp(void) {}

void tearDown(void) {
  // **The console comes back before anything else**, whatever the test did: Unity calls this for every test, passed,
  // failed or blown up, and a capture left open is a run with no output (docs/80).
  console_give_back(Unity.CurrentTestFailed != 0);
}

namespace {

bool g_booted = false;

// **The filesystem is counted per unit and per door**, so a test that asks "was it asked" adds the four
// units of that door: the fake board has the flash and the key-value store, and a card that a test
// mounts would be one more (docs/30, docs/70).
uint32_t storage_calls(meter::Op op) {
  uint32_t total = 0;
  for (uint8_t unit = 0; unit < meter::kUnitCount; ++unit) {
    total += meter::calls(meter::storage_id(op, unit));
  }
  return total;
}

// **The disk of this suite, and only of this suite** (4/11): a directory of its own that the run makes and
// wipes, because these tests write apps and files and then ask the shell to find them. They used to write
// into whatever disk the options happened to name —`data/` and then the build's— which is why four of them
// were red for days and why one default elsewhere in the emulator could turn them green without touching them:
// a test that writes in the repository is not testing the repository (docs/85).
char g_root[96];

// Every directory on the way, because the volume has to exist before the boot looks for it: a backend that
// finds no directory is a board with no disk (docs/85).
void make_dirs(const char* path) {
  char partial[256];
  const size_t len = strlen(path);
  if (len >= sizeof(partial)) return;
  memcpy(partial, path, len + 1);
  for (size_t i = 1; i <= len; ++i) {
    if (partial[i] == '/' || partial[i] == '\0') {
      const char saved = partial[i];
      partial[i] = '\0';
      ::mkdir(partial, 0777);  // already there is not an error
      partial[i] = saved;
    }
  }
}

void ensure_booted() {
  if (g_booted) return;
  snprintf(g_root, sizeof(g_root), "/tmp/lunok-shell-XXXXXX");
  if (mkdtemp(g_root) == nullptr) g_root[0] = '\0';  // no disk: the tests that need one say so
  char volume[128];
  snprintf(volume, sizeof(volume), "%s/littlefs", g_root);
  make_dirs(volume);
  emu::Options opts{};
  opts.fs_dir = g_root;
  emu::set_options(opts);
  pal::init();
  // **The three doors of a disk that has just been formatted**: an empty volume has no `/apps`, `/res` or
  // `/data`, and the shell's paths are those, so the suite makes them once for every test in it. **`/apps` is not made
  // here on purpose** (0.88.19): `vfs::init` creates it, because the door of the apps has to be there on a disk that
  // never had one —the emulator carries no app at all, and `repo install` writes the first one—. A suite that made the
  // folder itself would not ask the question, and the question was a real bug: the install worked and `run` said
  // `cannot read: /apps/<id>/<entry>` (docs/70, docs/85).
  if (hal::IStorage* storage = hal::platform().storage("/littlefs")) {
    storage->mkdir("/res");
    storage->mkdir("/data");
  }
  kernel::boot(hal::platform());
  g_booted = true;
}

// **What the console said, captured the way a person's terminal would read it**: the host console is
// stdout, so a file around the call is the whole of it.
void capture_begin() { console_take_away(); }

void capture_end(char* out, size_t cap) {
  console_give_back(false);
  if (out == nullptr || cap == 0) return;
  out[0] = '\0';
  FILE* file = fopen(kConsolePath, "rb");
  if (file == nullptr) return;
  const size_t got = fread(out, 1, cap - 1, file);
  out[got] = '\0';
  fclose(file);
}

}  // namespace

void test_version_command_is_known(void) {
  ensure_booted();
  TEST_ASSERT_TRUE(kernel::execute("version"));
}

void test_help_command_is_known(void) {
  ensure_booted();
  TEST_ASSERT_TRUE(kernel::execute("help"));
}

// **`help` with a command is the lines of that command** (0.88.1): `help repo` is the three lines of `repo` and no
// other, `help repo install` is the one line of that syntax, a word that is only the beginning of a command is not the
// command, and a word that answers to nothing is said instead of swallowed (docs/30).
void test_help_with_a_command_is_the_lines_of_that_command(void) {
  ensure_booted();
  static char said[4096];

  capture_begin();
  TEST_ASSERT_TRUE(kernel::execute("help repo"));
  capture_end(said, sizeof(said));
  TEST_ASSERT_NOT_NULL_MESSAGE(strstr(said, "repo [owner/repo] [dir]"), said);
  TEST_ASSERT_NOT_NULL_MESSAGE(strstr(said, "repo info <app>"), said);
  TEST_ASSERT_NOT_NULL_MESSAGE(strstr(said, "repo install <app>"), said);
  // Nothing of the other commands: not the one that starts with the same letters, not the list itself.
  TEST_ASSERT_NULL_MESSAGE(strstr(said, "power"), said);
  TEST_ASSERT_NULL_MESSAGE(strstr(said, "version"), said);

  capture_begin();
  TEST_ASSERT_TRUE(kernel::execute("help repo install"));
  capture_end(said, sizeof(said));
  TEST_ASSERT_NOT_NULL_MESSAGE(strstr(said, "repo install <app>"), said);
  TEST_ASSERT_NULL_MESSAGE(strstr(said, "repo info"), said);

  // **The beginning of a command is not the command**: `pow` is not `power`, and what the board says is that it does
  // not know it and where the whole list is.
  capture_begin();
  TEST_ASSERT_TRUE(kernel::execute("help pow"));
  capture_end(said, sizeof(said));
  TEST_ASSERT_NOT_NULL_MESSAGE(strstr(said, "no such command: pow"), said);
  TEST_ASSERT_NOT_NULL_MESSAGE(strstr(said, "`help` lists them all"), said);
}

void test_caps_command_is_known(void) {
  ensure_booted();
  TEST_ASSERT_TRUE(kernel::execute("caps"));
}

// **`mem blocks` and the books of the memory** (0.190.0, the owner: *«could we make a list of pointer, size and who has asked for it?»*): the
// command is a person's door to the table —the rows of the boot are already there, because the system asks for its canvases and its
// caches before the prompt— and what it answers has to carry the three things that were asked for: the pointer, the size and the owner (docs/30,
// docs/75).
void test_mem_blocks_lists_the_pointers_the_sizes_and_the_owners(void) {
  ensure_booted();
  static char said[4096];
  capture_begin();
  TEST_ASSERT_TRUE(kernel::execute("mem blocks"));
  capture_end(said, sizeof(said));
  TEST_ASSERT_NOT_NULL_MESSAGE(strstr(said, "block(s) written down in"), said);
  TEST_ASSERT_NOT_NULL_MESSAGE(strstr(said, "who                 blocks        bytes"), said);
  // **The three things**: a row is a number of bytes, a pointer and a word of an owner (docs/75).
  TEST_ASSERT_NOT_NULL_MESSAGE(strstr(said, "the blocks, the biggest first:"), said);
  TEST_ASSERT_NOT_NULL_MESSAGE(strstr(said, " B  0x"), said);
  // **And `mem` says they are there**, or a person would not know that the door exists.
  capture_begin();
  TEST_ASSERT_TRUE(kernel::execute("mem"));
  capture_end(said, sizeof(said));
  TEST_ASSERT_NOT_NULL_MESSAGE(strstr(said, "memory books"), said);
}

void test_mem_command_is_known(void) {  ensure_booted();
  TEST_ASSERT_TRUE(kernel::execute("mem"));
}

// **`mem` says what the free ones are free of** (0.192.92, the owner: *«Are we sure we are getting the real used memory?»*): a
// `free heap` alone does not say whether the board is healthy or drowning —158 KB free are a lot in a heap of 380 and are nothing in one of 8 000—, and the
// row that says it is the taken against the total of the heap of that home (docs/30, docs/75).
// **The UUID of an iBeacon, there and back** (0.194.0): the identity of a beacon is thirty-two hexadecimal digits that a person
// types at the prompt, and a parser that accepts more or less makes what it announces be another thing than the one asked for —and that is
// not seen anywhere until a phone complains—. The two doors are the kernel's and not the radio's, so they can be tried here (docs/30,
// docs/50).
void test_a_beacon_uuid_goes_in_and_comes_back(void) {
  uint8_t uuid[16] = {};
  TEST_ASSERT_TRUE(kernel::bt::beacon_uuid_from_text(kernel::bt::kBeaconUuid, uuid));
  TEST_ASSERT_EQUAL_HEX8(0x6c, uuid[0]);   // 'l'
  TEST_ASSERT_EQUAL_HEX8(0x75, uuid[1]);   // 'u'
  TEST_ASSERT_EQUAL_HEX8(0x21, uuid[7]);   // '!'
  TEST_ASSERT_EQUAL_HEX8(0x01, uuid[15]);
  // **And the text that comes back is the same that went in**: the dashes come back where a person expects them, which is what makes the
  // line of `bt dev beacon` a thing a person can copy and paste into the next command.
  TEST_ASSERT_EQUAL_STRING(kernel::bt::kBeaconUuid, kernel::bt::beacon_uuid_text(uuid));
  // **The thirty-two digits in a row are the same UUID**: the dashes are free, and a value pasted out of a scanner arrives without them.
  uint8_t plain[16] = {};
  TEST_ASSERT_TRUE(kernel::bt::beacon_uuid_from_text("6c756e6f6b4f53210000000000000001", plain));
  TEST_ASSERT_EQUAL_UINT8_ARRAY(uuid, plain, 16);
  // **And what is not a UUID is said not to be one**: a short one, a letter past `f` and a byte too many are the three ways a person gets it
  // wrong, and none of them may reach the radio.
  uint8_t kept[16] = {};
  TEST_ASSERT_FALSE(kernel::bt::beacon_uuid_from_text("6c756e6f", kept));
  TEST_ASSERT_FALSE(kernel::bt::beacon_uuid_from_text("6c756e6f-6b4f-5321-0000-00000000000g", kept));
  TEST_ASSERT_FALSE(kernel::bt::beacon_uuid_from_text("6c756e6f-6b4f-5321-0000-00000000000101", kept));
  // **And that the memory of what was tried has not been touched** when the answer is no: the refusals leave the caller's buffer as it was,
  // or a typo would be an announced UUID nobody chose.
  TEST_ASSERT_EQUAL_HEX8(0x00, kept[0]);
  TEST_ASSERT_EQUAL_HEX8(0x00, kept[15]);
}

// **The two services that can be opened with one word** (0.196.0, the owner: *«Add to bt dev battery on/off to notify the battery»* and
// *«bt dev console on/off to expose the shell of the system»*): the radio of the emulator keeps the two switches —which is what the board does with
// `ble_gatts`— so what is tried here is the whole path of the command, and what cannot be tried without a board is that a phone does it
// vegi (docs/30, docs/50).
void test_the_battery_and_the_console_open_and_close(void) {
  ensure_booted();
  // **The key of the Bluetooth is the door** (1.0.16): with the firewall closed no service on the device side opens, so
  // this case opens the key first, which is what a person does in the panel before asking for anything (docs/30, docs/50).
  TEST_ASSERT_TRUE(kernel::execute("cfg bt on"));
  TEST_ASSERT_TRUE(kernel::cfg::bt_on());
  TEST_ASSERT_TRUE(kernel::execute("bt dev battery on"));
  TEST_ASSERT_TRUE(kernel::bt::battery_on_now());
  // **And the line of the state says them**, which is how a person knows what this board is offering (docs/30).
  static char said[2048];
  capture_begin();
  TEST_ASSERT_TRUE(kernel::execute("bt status"));
  capture_end(said, sizeof said);
  // **Three lines and not the one of «services»** (0.200.14, the owner: *«I want a bt dev that says which ones are active and which are not»*): the
  // status names the beacon, the battery and the console each with its on or its off, so what this case asks is
  // the line of the battery on and the one of the console off (docs/30, docs/50).
  TEST_ASSERT_NOT_NULL_MESSAGE(strstr(said, "battery: on (0x180F, the level is readable and notified)"), said);
  TEST_ASSERT_NOT_NULL_MESSAGE(strstr(said, "console: off"), said);
  TEST_ASSERT_TRUE(kernel::execute("bt dev battery off"));
  TEST_ASSERT_FALSE(kernel::bt::battery_on_now());
  // **The console is the same drawing**: opening it is what makes the mirror of the serial exist, and closing it takes it away (docs/50).
  TEST_ASSERT_TRUE(kernel::execute("bt dev console on"));
  TEST_ASSERT_TRUE(kernel::bt::console_on_now());
  TEST_ASSERT_TRUE(kernel::execute("bt dev console off"));
  TEST_ASSERT_FALSE(kernel::bt::console_on_now());
}

void test_mem_says_how_big_the_heap_is(void) {
  ensure_booted();
  // **A heap with a ceiling and something inside**: the emulator is given a home of its own for this case, and a block is taken from it, so
  // the row has a total to be read against and something taken from it (docs/85).
  pal::set_memory_bytes(65536, 65536);
  void* block = pal::extra_memory().allocate(4096, false);
  TEST_ASSERT_NOT_NULL(block);
  static char said[2048];
  capture_begin();
  TEST_ASSERT_TRUE(kernel::execute("mem"));
  capture_end(said, sizeof(said));
  TEST_ASSERT_NOT_NULL_MESSAGE(strstr(said, "ram in use"), said);
  // **I el total i el tant per cent, al costat del pres**: `4.0 KB of 64.0 KB (6 %)`.
  TEST_ASSERT_NOT_NULL_MESSAGE(strstr(said, " of 64.0 KB ("), said);
  TEST_ASSERT_NOT_NULL_MESSAGE(strstr(said, " %)"), said);
  pal::extra_memory().release(block);
  pal::set_memory_bytes(0, 0);
}

// **The ceilings of the two homes are the board's and the books are exact** (docs/75, docs/85): the
// emulator hands out the board's own RAM and its extra memory from the machine's heap, and a block that
// does not fit either home is refused here, before the board would have refused it. The bytes that come
// back are the bytes that went out, a block that has to move keeps what it held, and a home that is
// asked for and full is not the other home's refusal.
static void test_a_block_that_does_not_fit_the_ceilings_is_refused() {
  ensure_booted();
  // **The books start here and not at boot**: the blocks the boot took were handed out by an emulator with no
  // ceiling, and counting them now would make this test's arithmetic the boot's (docs/85).
  // **The home of this case is the floor plus four kilobytes** and not four kilobytes: a block goes to the
  // chip's own RAM only while sixty-four kilobytes are left after it (0.151.20, `pal::kHomeReserveBytes`), so a
  // home of 4096 B would send every block of this case to the extra memory and the case would be measuring the
  // floor the whole way instead of the block.
  const uint32_t kHome = static_cast<uint32_t>(pal::kHomeReserveBytes) + 4096;
  pal::set_memory_bytes(kHome, 8192);
  pal::IExtraMemory& memory = pal::extra_memory();

  const pal::MemoryLeft home_before = pal::memory_left(false);
  TEST_ASSERT_TRUE_MESSAGE(home_before.counted, "the home has no ceiling");
  TEST_ASSERT_EQUAL_UINT32(kHome, home_before.free_bytes);
  TEST_ASSERT_EQUAL_UINT32(8192, pal::memory_left(true).free_bytes);

  // **The block carries its own sixteen bytes of bookkeeping**, and one that leaves the home above its floor goes
  // to the chip's RAM: 4000 B of block are 4016 B of heap and eighty bytes are left over the floor, not ninety-six.
  char* first = static_cast<char*>(memory.allocate(4000, false));
  TEST_ASSERT_NOT_NULL(first);
  TEST_ASSERT_EQUAL_UINT32(pal::kHomeReserveBytes + 80, pal::memory_left(false).free_bytes);
  TEST_ASSERT_EQUAL_UINT32(8192, pal::memory_left(true).free_bytes);
  memset(first, 'a', 4000);

  // **The next one would take the home under its floor**, so the rule sends it to the extra memory and the home
  // does not move a byte: the floor is the home's and not the caller's (0.151.20).
  char* second = static_cast<char*>(memory.allocate(2000, false));
  TEST_ASSERT_NOT_NULL(second);
  TEST_ASSERT_EQUAL_UINT32(pal::kHomeReserveBytes + 80, pal::memory_left(false).free_bytes);
  TEST_ASSERT_EQUAL_UINT32(8192 - 2016, pal::memory_left(true).free_bytes);

  // **The floor says where a block goes first and not whether it goes**: a block of eight kilobytes would leave
  // the home under its floor, so the extra memory is asked first, and when that one cannot hold it the home still
  // does —a block is a block and an app does not have to know where it lives— (0.151.20, docs/75). What is refused
  // is the block that fits nowhere: sixty-six kilobytes against 65 616 B of home and 6 176 B of extra memory.
  void* under_the_floor = memory.allocate(8000, false);
  TEST_ASSERT_NOT_NULL(under_the_floor);
  TEST_ASSERT_EQUAL_UINT32(kHome - 4016 - 8016, pal::memory_left(false).free_bytes);
  memory.release(under_the_floor);
  TEST_ASSERT_EQUAL_UINT32(pal::kHomeReserveBytes + 80, pal::memory_left(false).free_bytes);
  TEST_ASSERT_NULL(memory.allocate(66000, false));

  // **A block that shrinks and moves to the extra memory**: 3000 B still do not leave the home above its floor,
  // so the resize takes the block where it can live, the bytes it held go with it, and the home it left is whole
  // again.
  first = static_cast<char*>(memory.resize(first, 3000, false));
  TEST_ASSERT_NOT_NULL(first);
  TEST_ASSERT_EQUAL_MEMORY("aaaa", first, 4);
  TEST_ASSERT_EQUAL_UINT32(kHome, pal::memory_left(false).free_bytes);
  TEST_ASSERT_EQUAL_UINT32(8192 - 2016 - 3016, pal::memory_left(true).free_bytes);

  // **And a block that grows where it is**: five thousand and sixteen bytes of the extra memory, which has them.
  first = static_cast<char*>(memory.resize(first, 5000, false));
  TEST_ASSERT_NOT_NULL(first);
  TEST_ASSERT_EQUAL_MEMORY("aaaa", first, 4);
  TEST_ASSERT_EQUAL_UINT32(kHome, pal::memory_left(false).free_bytes);
  TEST_ASSERT_EQUAL_UINT32(8192 - 2016 - 5016, pal::memory_left(true).free_bytes);

  memory.release(first);
  memory.release(second);
  TEST_ASSERT_EQUAL_UINT32(kHome, pal::memory_left(false).free_bytes);
  TEST_ASSERT_EQUAL_UINT32(8192, pal::memory_left(true).free_bytes);
  // The least that was left is the mark of the run and it does not go back up: `mem` prints it as the
  // `min free heap` of the board (docs/75). It is the moment the block of eight kilobytes was in the home, under
  // the floor, because the floor says the order and not the refusal.
  TEST_ASSERT_EQUAL_UINT32(kHome - 4016 - 8016, pal::memory_left(false).lowest_free_bytes);

  // **And an emulator with no model is an emulator with no ceiling**, which is what every other test of this
  // suite is and what the PC's own heap is (docs/85).
  pal::set_memory_bytes(0, 0);
  TEST_ASSERT_FALSE(pal::memory_left(false).counted);
  TEST_ASSERT_FALSE(pal::memory_left(true).counted);
  void* free_block = memory.allocate(1024 * 1024, true);
  TEST_ASSERT_NOT_NULL(free_block);
  memory.release(free_block);
}

// **The heap is a heap and not a counter**: a block takes a piece of a region, the piece it does not use
// comes back when it goes, and a hundred blocks of sizes that do not line up give every byte back when
// they are let go. A heap that leaked a header here and a slack there would still pass the test of one
// block and would slowly strangle an app (docs/75).
static void test_the_heap_gives_every_byte_back_when_the_blocks_go() {
  ensure_booted();
  pal::set_memory_bytes(32768, 131072);
  pal::IExtraMemory& memory = pal::extra_memory();
  enum { kBlocks = 64 };
  void* blocks[kBlocks] = {nullptr};
  for (int i = 0; i < kBlocks; ++i) {
    blocks[i] = memory.allocate(static_cast<size_t>(24 + i * 13), (i % 2) == 0);
    TEST_ASSERT_NOT_NULL(blocks[i]);
  }
  // Half of them go first and the other half after: the order is part of what a heap has to survive.
  for (int i = 0; i < kBlocks; i += 2) memory.release(blocks[i]);
  for (int i = 1; i < kBlocks; i += 2) memory.release(blocks[i]);
  TEST_ASSERT_EQUAL_UINT32(32768, pal::memory_left(false).free_bytes);
  TEST_ASSERT_EQUAL_UINT32(131072, pal::memory_left(true).free_bytes);
  pal::set_memory_bytes(0, 0);
}

// **Fragmentation is the truth of a heap and not a bug** (docs/75): a home with room for a page in pieces
// cannot give the page, and the number that says so is the largest free block and not the free total.
static void test_a_page_does_not_fit_a_home_that_has_it_in_pieces() {
  ensure_booted();
  pal::set_memory_bytes(4096, 65536);
  pal::IExtraMemory& memory = pal::extra_memory();
  // **Sixteen blocks of 4080 fill the 64 KB home exactly**, a chunk of 4096 each, and every other one is
  // let go: the heap has the room in eight pieces and not one of them takes a page (docs/75).
  enum { kSmall = 16 };
  void* small[kSmall] = {nullptr};
  for (int i = 0; i < kSmall; ++i) {
    small[i] = memory.allocate(4080, true);
    TEST_ASSERT_NOT_NULL(small[i]);
  }
  for (int i = 0; i < kSmall; i += 2) memory.release(small[i]);
  TEST_ASSERT_TRUE(pal::memory_left(true).free_bytes >= 8 * 4096);
  // Neither home can take it: the board's RAM is smaller than the block and the PSRAM has the room in
  // pieces (docs/75).
  TEST_ASSERT_NULL(memory.allocate(6000, true));
  // And it says yes to what fits in a piece, which is what a heap does.
  void* fits = memory.allocate(4000, true);
  TEST_ASSERT_NOT_NULL(fits);
  memory.release(fits);
  for (int i = 1; i < kSmall; i += 2) memory.release(small[i]);
  TEST_ASSERT_EQUAL_UINT32(65536, pal::memory_left(true).free_bytes);
  pal::set_memory_bytes(0, 0);
}

// mounts says what is mounted and how much room is left, which is where two of
// the numbers of M4 come from (docs/90).
void test_mounts_command_lists_the_mounts(void) {  ensure_booted();
  TEST_ASSERT_TRUE(kernel::execute("mounts"));
}

// `cfg` is the command that says where the apps' settings are kept, and it refuses a unit
// that is not mounted instead of pretending (docs/70). The fake board has no card, so the
// unit is the flash and asking for the card is an error.
void test_cfg_command_says_the_unit_and_refuses_a_missing_card(void) {
  ensure_booted();
  TEST_ASSERT_TRUE(kernel::execute("cfg"));
  TEST_ASSERT_FALSE(kernel::execute("cfg sd"));
  TEST_ASSERT_TRUE(kernel::execute("cfg littlefs"));
  TEST_ASSERT_FALSE(kernel::execute("cfg diskette"));
}

// **The memory ceiling of the interpreter** (0.192.94): the interpreter of Lua lives only in the extra memory, and that ceiling is what separates an
// app that grows from the system that has to keep painting —the canvases of the page are in the same home—. What this case defends is that
// the number that rules is the one the command leaves, that `auto` puts it back to half of what the board gives, and that **a thing that is not a
// ceiling is not saved**: below sixty-four kilobytes not even the interpreter fits, and above what the chip has it is not a ceiling but an
// promesa (docs/20, docs/30, docs/75).
void test_cfg_mem_sets_the_ceiling_of_the_interpreter(void) {
  ensure_booted();
  const uint32_t board_kb = hal::platform().heap_limit_kb();
  // **By default, `auto`**, which is zero and means half of what the board gives.
  TEST_ASSERT_TRUE(kernel::execute("cfg mem auto"));
  TEST_ASSERT_EQUAL_UINT32(0, kernel::cfg::interpreter_mem_kb());
  // **And the number that is written is the one that rules**, even when there is no store to save it in (this test board has none, and the command
  // says so and the value stays all the same for this run) (docs/70).
  TEST_ASSERT_TRUE(kernel::execute("cfg mem 2048"));
  TEST_ASSERT_EQUAL_UINT32(2048, kernel::cfg::interpreter_mem_kb());
  TEST_ASSERT_TRUE(kernel::execute("cfg mem"));
  // **A thing that is not a ceiling is not saved**: thirty-two kilobytes do not fit there, and the number that was there does not move.
  TEST_ASSERT_FALSE(kernel::execute("cfg mem 32"));
  TEST_ASSERT_EQUAL_UINT32(2048, kernel::cfg::interpreter_mem_kb());
  TEST_ASSERT_FALSE(kernel::execute("cfg mem quaranta"));
  TEST_ASSERT_EQUAL_UINT32(2048, kernel::cfg::interpreter_mem_kb());
  // **And nothing above what the chip has**: with a board that says how much it has, one kilobyte more is not a ceiling.
  if (board_kb > 0) {
    char above[32];
    snprintf(above, sizeof above, "cfg mem %u", static_cast<unsigned>(board_kb + 1));
    TEST_ASSERT_FALSE(kernel::execute(above));
    TEST_ASSERT_EQUAL_UINT32(2048, kernel::cfg::interpreter_mem_kb());
    // **And what does fit, does fit**: the board's own number is a ceiling like any other.
    char fits[32];
    snprintf(fits, sizeof fits, "cfg mem %u", static_cast<unsigned>(board_kb));
    TEST_ASSERT_TRUE(kernel::execute(fits));
    TEST_ASSERT_EQUAL_UINT32(board_kb, kernel::cfg::interpreter_mem_kb());
  }
  // **And it goes back to `auto`**, which is what this case found and what it has to leave for the cases after it.
  TEST_ASSERT_TRUE(kernel::execute("cfg mem auto"));
  TEST_ASSERT_EQUAL_UINT32(0, kernel::cfg::interpreter_mem_kb());
}

void test_unknown_command_fails(void) {
  ensure_booted();
  TEST_ASSERT_FALSE(kernel::execute("no_existeix"));
}

// **`cfg sort` is the switch of the launcher** (0.189.13, docs/40): a switch takes **six** words —`on`, `true` and `yes` are
// one and the same and `off`, `false` and `no` are the other—, and the setting is the same one whichever of the three a person
// writes. A word that is not one of the six is refused and **the setting does not move**: an app reads this number to decide
// how to draw its grid, so a typo has to leave the page as it was and not half-changed (docs/30).
void test_cfg_sort_takes_the_six_words_of_a_switch(void) {
  ensure_booted();
  TEST_ASSERT_FALSE(kernel::cfg::sort_by_usage());
  TEST_ASSERT_TRUE(kernel::execute("cfg sort on"));
  TEST_ASSERT_TRUE(kernel::cfg::sort_by_usage());
  TEST_ASSERT_TRUE(kernel::execute("cfg sort yes"));
  TEST_ASSERT_TRUE(kernel::cfg::sort_by_usage());
  TEST_ASSERT_TRUE(kernel::execute("cfg sort true"));
  TEST_ASSERT_TRUE(kernel::cfg::sort_by_usage());
  TEST_ASSERT_TRUE(kernel::execute("cfg sort off"));
  TEST_ASSERT_FALSE(kernel::cfg::sort_by_usage());
  TEST_ASSERT_TRUE(kernel::execute("cfg sort no"));
  TEST_ASSERT_FALSE(kernel::cfg::sort_by_usage());
  TEST_ASSERT_TRUE(kernel::execute("cfg sort false"));
  TEST_ASSERT_FALSE(kernel::cfg::sort_by_usage());
  // **And the word that is not any of the six moves nothing**: says `cfg: sort apps by usage is on or off` and the answer is the
  // word it had.
  TEST_ASSERT_TRUE(kernel::execute("cfg sort on"));
  TEST_ASSERT_FALSE(kernel::execute("cfg sort maybe"));
  TEST_ASSERT_TRUE(kernel::cfg::sort_by_usage());
  // **And with nothing it says it**, like the rest of the switches of this prompt.
  TEST_ASSERT_TRUE(kernel::execute("cfg sort"));
  TEST_ASSERT_TRUE(kernel::execute("cfg sort off"));
  TEST_ASSERT_FALSE(kernel::cfg::sort_by_usage());
}

// **The blink of the cursor is a preference and not a constant** (0.189.34, the owner: *«Create a new cfg option called
// "cursor delay" Make the blink of the cursor longer to 850milis. This value is common to all the cursors of the system»*): the
// option is two words and a number, the number is the one **every** cursor of the system blinks at —it lives in `luabind`,
// which is the module that owns the clock of the caret— and a number that is not a blink is refused with the two ends of the
// range and leaves the one in force alone (docs/30, docs/90).
void test_cfg_cursor_delay_is_one_blink_for_every_cursor(void) {
  ensure_booted();
  // **Eight hundred and fifty is what this build carries**, and the door says so without being asked for any number.
  TEST_ASSERT_EQUAL_INT32(850, kernel::cfg::cursor_delay_default());
  TEST_ASSERT_EQUAL_INT32(850, static_cast<int32_t>(luabind::caret_blink_ms()));
  TEST_ASSERT_TRUE(kernel::execute("cfg cursor delay"));
  // **And it is written with two words and a number**, which is the number the cursor's clock uses from that moment on.
  TEST_ASSERT_TRUE(kernel::execute("cfg cursor delay 1200"));
  TEST_ASSERT_EQUAL_INT32(1200, kernel::cfg::cursor_delay());
  TEST_ASSERT_EQUAL_INT32(1200, static_cast<int32_t>(luabind::caret_blink_ms()));
  // **A number that is not a blink moves nothing**: ten milliseconds is a page painted for nobody and a minute is a cursor
  // that looks dead, and the one in force stays where it was.
  TEST_ASSERT_FALSE(kernel::execute("cfg cursor delay 10"));
  TEST_ASSERT_FALSE(kernel::execute("cfg cursor delay 90000"));
  TEST_ASSERT_FALSE(kernel::execute("cfg cursor delay fast"));
  TEST_ASSERT_EQUAL_INT32(1200, kernel::cfg::cursor_delay());
  // **And the second word has to be `delay`**: `cfg cursor` alone is what says it, and `cfg cursor speed 300` is not an
  // option of this prompt.
  TEST_ASSERT_TRUE(kernel::execute("cfg cursor"));
  TEST_ASSERT_FALSE(kernel::execute("cfg cursor speed 300"));
  TEST_ASSERT_EQUAL_INT32(1200, kernel::cfg::cursor_delay());
  // And it goes back to what the build carries, so that the test after it finds the system as it left it.
  TEST_ASSERT_TRUE(kernel::execute("cfg cursor delay 850"));
  TEST_ASSERT_EQUAL_INT32(850, kernel::cfg::cursor_delay());
}

// **The serial port given away: while it is, the prompt writes nothing to it** (0.189.20): `serial claim` gives the wire to the person
// —or to an app— and the system stops writing to it: no answer, no version, no error; `serial release` gives it back and the
// answer is read because the line is written **after** the port has come home. The second claim is refused, because two
// owners of one wire is what this door exists to avoid (docs/30, docs/50).
void test_the_serial_port_is_ceded_and_the_system_goes_quiet(void) {
  ensure_booted();
  static char said[4096];

  // **The port belongs to the system of the output** and it says so.
  TEST_ASSERT_FALSE(kernel::serial::claimed());
  capture_begin();
  TEST_ASSERT_TRUE(kernel::execute("serial"));
  capture_end(said, sizeof(said));
  TEST_ASSERT_NOT_NULL_MESSAGE(strstr(said, "the system's"), said);

  // **It is given away and the confirmation is read** (it is written before closing it).
  capture_begin();
  TEST_ASSERT_TRUE(kernel::execute("serial claim"));
  capture_end(said, sizeof(said));
  TEST_ASSERT_NOT_NULL_MESSAGE(strstr(said, "the port is the prompt's"), said);
  TEST_ASSERT_TRUE(kernel::serial::claimed());
  TEST_ASSERT_EQUAL_STRING("the prompt", kernel::serial::owner());
  // **And the port of the system is no longer there**, which is what all the file descriptors of the kernel use.
  TEST_ASSERT_NULL(kernel::serial::console());
  TEST_ASSERT_NOT_NULL(pal::system().console());

  // **While it is given away, `version` says nothing.**
  capture_begin();
  TEST_ASSERT_TRUE(kernel::execute("version"));
  capture_end(said, sizeof(said));
  TEST_ASSERT_EQUAL_STRING("", said);
  // **And a second claim is refused** with its line, which cannot be read either.
  TEST_ASSERT_FALSE(kernel::execute("serial claim"));

  // **It is given back, and the answer is read** because the port already belongs to the system when it is written.
  capture_begin();
  TEST_ASSERT_TRUE(kernel::execute("serial release"));
  capture_end(said, sizeof(said));
  TEST_ASSERT_NOT_NULL_MESSAGE(strstr(said, "the system's again"), said);
  TEST_ASSERT_FALSE(kernel::serial::claimed());
  TEST_ASSERT_NOT_NULL(kernel::serial::console());

  // **And the prompt speaks again.**
  capture_begin();
  TEST_ASSERT_TRUE(kernel::execute("version"));
  capture_end(said, sizeof(said));
  TEST_ASSERT_NOT_NULL_MESSAGE(strstr(said, "lunokOS"), said);
}

void test_empty_line_is_not_an_error(void) {
  ensure_booted();
  TEST_ASSERT_TRUE(kernel::execute(""));
}


// **The count of uses that the prompt reads is the one of the page that counts them** (0.189.14, docs/30, docs/40, docs/75): the
// count is a session named `usage` that the page writes —one `id<TAB>count` an app—, and this reads it from the same door: the
// order is the most opened first and the name breaks a tie, and an app the count does not name comes after the ones it does.
void test_the_count_of_the_uses_comes_back_in_the_order_of_the_page(void) {
  ensure_booted();
  size_t got = 0;
  void* block = kernel::session::acquire("page", "usage", 256, got);
  TEST_ASSERT_NOT_NULL(block);
  TEST_ASSERT_EQUAL_UINT32(256, static_cast<uint32_t>(got));
  memset(block, 0, got);
  const char kUses[] = "beta\t3\nalpha\t7\ngamma\t3\n";
  memcpy(block, kUses, sizeof(kUses) - 1);

  kernel::usage::Table table;
  TEST_ASSERT_EQUAL_UINT8(3, kernel::usage::read(table));
  TEST_ASSERT_EQUAL_STRING("alpha", table.ids[0]);
  TEST_ASSERT_EQUAL_UINT32(7, table.count[0]);
  TEST_ASSERT_EQUAL_STRING("beta", table.ids[1]);
  TEST_ASSERT_EQUAL_UINT32(3, table.count[1]);
  TEST_ASSERT_EQUAL_STRING("gamma", table.ids[2]);
  TEST_ASSERT_EQUAL_UINT32(3, table.count[2]);
  // **An app the count does not name is zero times** and not an error, which is what makes a new app come out in the
  // list all the same (docs/40).
  TEST_ASSERT_EQUAL_UINT32(0, kernel::usage::count_of(table, "delta"));
  TEST_ASSERT_EQUAL_UINT32(7, kernel::usage::count_of(table, "alpha"));

  TEST_ASSERT_TRUE(kernel::session::release("page", "usage"));
}

// **`apps` in the order of the uses** (0.189.14, docs/30, docs/40): with `cfg sort on` the text list shows the apps the person has
// opened from the most to the least and then the ones nobody has opened yet —a new app has no count and it belongs on the list—,
// and with the switch off the list is the door's, which is what it always was. The apps are written on the disk of the test and
// the count in a session, so what is read here is the same pair of numbers the board reads.
void test_apps_lists_the_apps_in_the_order_of_the_uses(void) {
  ensure_booted();
  hal::IStorage* storage = hal::platform().storage("/littlefs");
  TEST_ASSERT_NOT_NULL(storage);

  const char kManifest[] =
      "{\"title\":\"Lunok sorted\",\"version\":\"0.1.0\",\"entry\":\"app.lua\",\"boards\":[\"esp32\"],\"permissions\":[\"console\",\"sys\"]}";
  const char* names[] = {"aaa", "mmm", "zzz"};
  char path[96];
  for (uint8_t i = 0; i < 3; ++i) {
    snprintf(path, sizeof(path), "/apps/%s", names[i]);
    storage->mkdir(path);
    snprintf(path, sizeof(path), "/apps/%s/manifest.json", names[i]);
    TEST_ASSERT_TRUE(write_text(storage, path, kManifest));
    snprintf(path, sizeof(path), "/apps/%s/app.lua", names[i]);
    TEST_ASSERT_TRUE(write_text(storage, path, "console.print('hi')"));
  }

  // `zzz` has been opened twice, `aaa` once, and `mmm` not at all: the count says nothing about it.
  size_t got = 0;
  void* block = kernel::session::acquire("page", "usage", 256, got);
  TEST_ASSERT_NOT_NULL(block);
  memset(block, 0, got);
  const char kUses[] = "zzz\t2\naaa\t1\n";
  memcpy(block, kUses, sizeof(kUses) - 1);

  static char said[4096];
  TEST_ASSERT_TRUE(kernel::execute("cfg sort on"));
  capture_begin();
  TEST_ASSERT_TRUE(kernel::execute("apps"));
  capture_end(said, sizeof(said));
  const char* used_most = strstr(said, "zzz");
  const char* used_once = strstr(said, "aaa");
  const char* never = strstr(said, "mmm");
  TEST_ASSERT_NOT_NULL(used_most);
  TEST_ASSERT_NOT_NULL(used_once);
  TEST_ASSERT_NOT_NULL(never);
  TEST_ASSERT_TRUE(used_most < used_once);
  TEST_ASSERT_TRUE(used_once < never);

  // **And with the setting off the order of the door rules** (0.189.43): the order without the switch is the door's —a flash and a
  // card are read in the order the storage gives their folders, which on a host disk is not the name— so the case asks
  // the door for its order and compares the positions, instead of assuming an alphabetical sort nobody promised
  // (docs/40, docs/70).
  TEST_ASSERT_TRUE(kernel::execute("cfg sort off"));
  capture_begin();
  TEST_ASSERT_TRUE(kernel::execute("apps"));
  capture_end(said, sizeof(said));

  struct DoorSink : public hal::ListSink {
    // **The names are copied and not pointed at**: `entry.name` is the storage's buffer and it is the next entry's by the
    // time this one is compared with the listing (docs/70).
    char names[3][8] = {};
    const char* order[3] = {nullptr, nullptr, nullptr};
    uint32_t count = 0;
    bool on_entry(const hal::ListEntry& entry) override {
      if (entry.type != hal::NodeType::kDir || entry.name == nullptr || count >= 3) return true;
      const bool mine = strcmp(entry.name, "aaa") == 0 || strcmp(entry.name, "mmm") == 0 ||
                        strcmp(entry.name, "zzz") == 0;
      if (!mine) return true;
      snprintf(names[count], sizeof(names[count]), "%s", entry.name);
      order[count] = names[count];
      ++count;
      return true;
    }
  } door;
  TEST_ASSERT_TRUE(kernel::vfs::list("/apps", door));
  TEST_ASSERT_EQUAL_UINT32(3, door.count);
  const char* previous = nullptr;
  for (uint32_t i = 0; i < door.count; ++i) {
    const char* at = strstr(said, door.order[i]);
    TEST_ASSERT_NOT_NULL(at);
    if (previous != nullptr) TEST_ASSERT_TRUE(previous < at);
    previous = at;
  }

  TEST_ASSERT_TRUE(kernel::session::release("page", "usage"));
  for (uint8_t i = 0; i < 3; ++i) {
    snprintf(path, sizeof(path), "/apps/%s/app.lua", names[i]);
    storage->remove(path);
    snprintf(path, sizeof(path), "/apps/%s/manifest.json", names[i]);
    storage->remove(path);
    snprintf(path, sizeof(path), "/apps/%s", names[i]);
    storage->remove(path);
  }
}

// **`sessions destroy` has three shapes and a single word** (0.189.17): the verb is `destroy` and that is it —`destroy` all, `destroy
// <id>` all of one app, and `destroy <id> <key>` a single one— because two commands that do the same are two commands that
// have to be remembered separately. The list of `sessions` shows the id of the app **and** the key, and on 14/11 a word that was on the
// screen answered `0 block(s)`: that is why the shape of a single word tries first as an app and, if there is no app with that
// name, as a key. What is measured is the consequence: how many blocks are left in the memory, and that what had not to be touched is
// still there (docs/30, docs/75).
void test_sessions_destroy_takes_all_an_app_or_one_session(void) {
  ensure_booted();
  const uint32_t before = kernel::session::count();
  size_t got = 0;

  // Two sessions of one app and one of another: `apps` and `usage`, like the launcher.
  TEST_ASSERT_NOT_NULL(kernel::session::acquire("page", "apps", 256, got));
  TEST_ASSERT_NOT_NULL(kernel::session::acquire("page", "usage", 128, got));
  TEST_ASSERT_NOT_NULL(kernel::session::acquire("other", "apps", 64, got));
  TEST_ASSERT_EQUAL_UINT32(before + 3, kernel::session::count());

  // **`destroy <id>` is all the sessions of that app** and only of that one.
  TEST_ASSERT_TRUE(kernel::execute("sessions destroy page"));
  TEST_ASSERT_EQUAL_UINT32(before + 1, kernel::session::count());
  kernel::session::Entry rows[kSessionRows];
  TEST_ASSERT_EQUAL_UINT32(before + 1, kernel::session::entries(rows, kSessionRows));
  TEST_ASSERT_EQUAL_STRING("other", rows[before].app);

  // **`destroy <id> <key>` is the exact pair** and leaves the neighbour of the same app.
  TEST_ASSERT_NOT_NULL(kernel::session::acquire("page", "apps", 256, got));
  TEST_ASSERT_NOT_NULL(kernel::session::acquire("page", "usage", 128, got));
  TEST_ASSERT_TRUE(kernel::execute("sessions destroy page usage"));
  TEST_ASSERT_EQUAL_UINT32(before + 2, kernel::session::count());

  // **`destroy <key>` is the name that comes out in the list** when it is no app: the session of that name falls and not the others.
  // The `usage` of `page` is asked for again so that it is there and the fall can be measured.
  TEST_ASSERT_NOT_NULL(kernel::session::acquire("page", "usage", 128, got));
  TEST_ASSERT_EQUAL_UINT32(before + 3, kernel::session::count());
  TEST_ASSERT_TRUE(kernel::execute("sessions destroy usage"));
  TEST_ASSERT_EQUAL_UINT32(before + 2, kernel::session::count());
  const uint32_t after_key = kernel::session::entries(rows, kSessionRows);
  for (uint32_t i = 0; i < after_key; ++i) {
    TEST_ASSERT_TRUE_MESSAGE(strcmp(rows[i].key, "usage") != 0, "the session named 'usage' is still there");
  }

  // **`destroy` on its own takes everything away**, the memory and the disk.
  TEST_ASSERT_TRUE(kernel::execute("sessions destroy"));
  TEST_ASSERT_EQUAL_UINT32(0, kernel::session::count());
  TEST_ASSERT_EQUAL_UINT8(0, kernel::session::entries(rows, kSessionRows));

  // **And a word that is nothing is said and does not crash**, instead of answering zeros on its own; a pair that is not there either.
  TEST_ASSERT_TRUE(kernel::execute("sessions destroy nosuchthing"));
  TEST_ASSERT_TRUE(kernel::execute("sessions destroy page nosuchkey"));
  TEST_ASSERT_EQUAL_UINT32(0, kernel::session::count());

  // **And a verb that is not `destroy` is the usage line**, not a session erased by accident.
  TEST_ASSERT_FALSE(kernel::execute("sessions forget page"));
  TEST_ASSERT_FALSE(kernel::execute("sessions destroy a b c"));
}

// **An app makes as many sessions as it wants** (0.189.36, the owner: *«the number... we had already talked that I do not want artificial
// limits. The apps have to be able to make all the sessions they want. until the ram or the disk bursts!»*): the limit of
// eight blocks per board was a table of rows and not a memory, so a gallery that asks for one block per face answered
// `and the table of 8 is full` with megabytes free. What this case measures is the consequence and not the field: **twenty
// one sessions at once**, all of them alive, the last one keeping what was written into it, the listing saying twenty-one
// and the board going back to zero when each app gives its own back (docs/30, docs/75).
void test_the_sessions_of_a_board_are_as_many_as_the_memory_gives(void) {
  ensure_booted();
  const uint32_t kAsks = 21;  // one more than three times the eight rows the old table had
  size_t got = 0;

  void* blocks[kAsks];
  for (uint32_t i = 0; i < kAsks; ++i) {
    char key[kernel::session::kNameBytes];
    snprintf(key, sizeof(key), "face%02u", static_cast<unsigned>(i));
    blocks[i] = kernel::session::acquire("gallery", key, 256, got);
    TEST_ASSERT_NOT_NULL_MESSAGE(blocks[i], "a session of an app is not refused by a table");
    TEST_ASSERT_EQUAL_UINT32(256, static_cast<uint32_t>(got));
    snprintf(static_cast<char*>(blocks[i]), 256, "the face %02u", static_cast<unsigned>(i));
  }

  // **The count of the board is what was asked for**, which is what `mem` and the header of `sessions` print.
  TEST_ASSERT_EQUAL_UINT32(kAsks, kernel::session::count());
  TEST_ASSERT_EQUAL_UINT32(kAsks * 256, static_cast<uint32_t>(kernel::session::bytes_held()));

  // **And the twenty-first session has what was written in it**: a block that is there is a block and not a row that says it is.
  // **The answer is the bytes copied and not the length of the text**: the block is 256 and the room of the caller is 32,
  // so what comes back is those 32 bytes —the line and the zeroes after it— which is what `copy` promises (docs/30, docs/75).
  char text[32];
  TEST_ASSERT_EQUAL_UINT32(sizeof(text),
                           static_cast<uint32_t>(kernel::session::copy("gallery", "face20", text, sizeof(text))));
  TEST_ASSERT_EQUAL_STRING_LEN("the face 20", text, 11);

  // **The listing says all of them**: the answer of `each` is the number of rows the board has, and the rows a caller asked
  // for are the rows a caller gets —the ceiling was never the system's—.
  TEST_ASSERT_EQUAL_UINT32(kAsks, kernel::session::each(nullptr, nullptr));

  // **I each app gives its own back**: the count goes to zero, which is the memory and not a table that keeps its rows.
  for (uint32_t i = 0; i < kAsks; ++i) {
    char key[kernel::session::kNameBytes];
    snprintf(key, sizeof(key), "face%02u", static_cast<unsigned>(i));
    TEST_ASSERT_TRUE(kernel::session::release("gallery", key));
  }
  TEST_ASSERT_EQUAL_UINT32(0, kernel::session::count());
  TEST_ASSERT_EQUAL_UINT32(0, static_cast<uint32_t>(kernel::session::bytes_held()));
  // The card keeps the twenty-one caches of that run, and a person who does not want them says so once.
  TEST_ASSERT_TRUE(kernel::execute("sessions destroy gallery"));
}

// **`&` sends an app to the background** (0.160.0, as the owner asked): the line starts the app and **gives the prompt
// back at once** —its stdin, its stdout and its stderr are detached from this console— so the shell keeps working
// while the app runs. **There is no thread and no second task**: the app is polled by the same turn of the kernel as
// always, one thing at a time, which is the whole point of doing it without one (docs/30, docs/50).
void test_an_ampersand_runs_an_app_in_the_background(void) {
  ensure_booted();
  static char said[4096];
  hal::IStorage* storage = hal::platform().storage("/littlefs");
  TEST_ASSERT_NOT_NULL(storage);
  const char kManifest[] =
      "{\"title\":\"Background\",\"version\":\"0.1.0\",\"entry\":\"app.lua\",\"boards\":[\"esp32\"],\"permissions\":[\"console\",\"sys\"]}";
  storage->mkdir("/apps/lunok-bg");
  TEST_ASSERT_TRUE(write_text(storage, "/apps/lunok-bg/manifest.json", kManifest));
  // An app that says one line and then waits: it is alive while it waits, which is the state this case measures.
  TEST_ASSERT_TRUE(write_text(storage, "/apps/lunok-bg/app.lua",
                              "console.print('bg started')\nwhile true do sys.delay(20):await() end\n"));

  // **The mirror of the log is turned off for this case** (0.169.2): a detached app's console is the log, and the log is
  // echoed to the console by default —so its lines do reach this wire, prefixed and one at a time—. What `&` promises is
  // that the app does not *own* the console, and that is what is measured here: the mirror is a thing of the system and a
  // session that leaves it on prints every line of it, its own or an app's (docs/30, docs/50).
  kernel::log_echo(false);
  capture_begin();
  TEST_ASSERT_TRUE(kernel::execute("run lunok-bg &"));
  capture_end(said, sizeof(said));
  // **The app is alive and its words are not on this wire**: a detached app's console is the log, because two writers
  // on one prompt is the mess `&` exists to avoid.
  TEST_ASSERT_TRUE_MESSAGE(kernel::app_running(), "the app is alive");
  TEST_ASSERT_NULL_MESSAGE(strstr(said, "bg started"), said);

  // **And the prompt is the shell's**: a line typed now runs in the shell and not in the app. **The line is made by the turn**
  // (0.190.245): `feed` reads the line and echoes it, and the command goes to the queue of commands that the turn empties, so the
  // case has to let the queue run before looking at what it has said (docs/30, docs/50).
  capture_begin();
  kernel::shell::feed("version\r", 9);
  kernel::shell::carry_out_the_orders();
  capture_end(said, sizeof(said));
  TEST_ASSERT_NOT_NULL_MESSAGE(strstr(said, "lunokOS "), said);
  TEST_ASSERT_NOT_NULL_MESSAGE(strstr(said, "lunok> "), said);  // the prompt came back

  // **`&` is only for an app**: every other command is over before a person could type the next one, and the shell
  // says so instead of obeying in silence.
  capture_begin();
  TEST_ASSERT_FALSE(kernel::execute("version &"));
  capture_end(said, sizeof(said));
  TEST_ASSERT_NOT_NULL_MESSAGE(strstr(said, "only an app goes to the background"), said);

  // The emulator is left as it was found: the app in the background is closed, with its goodbye hooks.
  kernel::shell::close_app();
  TEST_ASSERT_FALSE_MESSAGE(kernel::app_running(), "the app is closed");
  storage->remove("/apps/lunok-bg/app.lua");
  storage->remove("/apps/lunok-bg/manifest.json");
  storage->remove("/apps/lunok-bg");
  kernel::log_echo(true);
}

// **The shell is the system's and not the wire's** (0.159.0): anybody can ask for a session —an app asks for it with
// `sys.shell()`— and it is **the same shell** the console talks to, with three pipes instead of a terminal. The lines
// go in on `session_write`, the answers come out of `session_read` and the complaints out of `session_read_error`,
// with **no prompt and no echo**, because a pipe is not a terminal. What this case measures is that door: a command
// that answers, a command that is not a command (and the pipe it lands on), the second session that says no instead
// of waiting, `exit` that closes it from the inside, and the same thing again through Lua —which is the road an app
// has— (docs/30, docs/75).
void test_a_session_of_the_shell_is_a_shell_with_three_pipes(void) {
  ensure_booted();
  static char said[1200];

  char why[96] = {0};
  const uint8_t id = kernel::shell::open_session(why, sizeof(why));
  TEST_ASSERT_TRUE_MESSAGE(id > 0, why);

  // **The answer of a command**, and no prompt in it: a session reads what the command printed and nothing else.
  TEST_ASSERT_TRUE(kernel::shell::session_write(id, "version\n", 8));
  const size_t answered = kernel::shell::session_read(id, said, sizeof(said));
  TEST_ASSERT_TRUE_MESSAGE(answered > 0, said);
  TEST_ASSERT_NOT_NULL_MESSAGE(strstr(said, "lunokOS "), said);
  TEST_ASSERT_NULL_MESSAGE(strstr(said, "lunok> "), said);

  // **What went wrong is on its own pipe**: a word that is not a command answers nothing and complains once.
  TEST_ASSERT_TRUE(kernel::shell::session_write(id, "no_existeix\n", 12));
  TEST_ASSERT_EQUAL_UINT32_MESSAGE(0, static_cast<uint32_t>(kernel::shell::session_read(id, said, sizeof(said))),
                                   said);
  TEST_ASSERT_TRUE_MESSAGE(kernel::shell::session_read_error(id, said, sizeof(said)) > 0, said);
  TEST_ASSERT_NOT_NULL_MESSAGE(strstr(said, "unknown command: no_existeix"), said);

  // **Three at once, and the fourth is told no** (0.192.42, the owner: *«kMaxSessions = 3»*): the door was written when one session
  // filled the board, and what the sentence the fourth one gets says is how many fit —a session that waits for another that may not
  // come is what the door does not do (docs/30, docs/75).
  const uint8_t second = kernel::shell::open_session(why, sizeof(why));
  TEST_ASSERT_TRUE_MESSAGE(second > 0, why);
  TEST_ASSERT_TRUE_MESSAGE(second != id, "the second session is the first one");
  const uint8_t third = kernel::shell::open_session(why, sizeof(why));
  TEST_ASSERT_TRUE_MESSAGE(third > 0, why);
  TEST_ASSERT_EQUAL_UINT8_MESSAGE(0, kernel::shell::open_session(why, sizeof(why)), why);
  TEST_ASSERT_NOT_NULL_MESSAGE(strstr(why, "sessions at a time"), why);
  kernel::shell::close_session(second);
  kernel::shell::close_session(third);

  // **`exit` closes the session from the inside**, which is how a shell is left, and the pipes go with it.
  TEST_ASSERT_TRUE(kernel::shell::session_write(id, "exit\n", 5));
  TEST_ASSERT_FALSE_MESSAGE(kernel::shell::session_open(id), "the session is closed");

  // **And an app asks for the same one**, with the three pipes of `sys.shell()`: what it prints goes to the console
  // of the app —another road, and it must not land in the session— (docs/30).
  luabind::Boot boot;
  boot.board = "test";
  boot.version = "0.1.0";
  boot.emulator = true;
  TEST_ASSERT_TRUE_MESSAGE(luabind::start(boot, 131072), "the interpreter starts");
  static const char kScript[] =
      "local s = sys.shell()\n"
      "if s == nil then print('no session') return end\n"
      "s.stdin:write('version\\n')\n"
      "local said = s.stdout:read()\n"
      "print(said ~= nil and said ~= '' and 'session answered' or 'session silent')\n"
      "s.stdin:write('no_existeix\\n')\n"
      "local why = s.stderr:read()\n"
      "print(why ~= nil and why ~= '' and 'complaint read' or 'no complaint')\n"
      "s:close()\n"
      "print('session closed')\n";
  capture_begin();
  TEST_ASSERT_TRUE(luabind::eval(kScript, sizeof(kScript) - 1));
  capture_end(said, sizeof(said));
  TEST_ASSERT_NOT_NULL_MESSAGE(strstr(said, "session answered"), said);   // the shell's own line came back
  TEST_ASSERT_NOT_NULL_MESSAGE(strstr(said, "complaint read"), said);     // and the complaint on its pipe
  TEST_ASSERT_NOT_NULL_MESSAGE(strstr(said, "session closed"), said);
  TEST_ASSERT_NULL_MESSAGE(strstr(said, "no session"), said);
  luabind::stop();
}

// **A console that can be hung up and a console that cannot** (0.158.0, as the owner asked): `exit`, `logout` and
// Ctrl+D ask for a closed session, and **what closing means is the console's business** (`IConsole::virtual_terminal`).
// On a **serial port** nobody is at the other end to close the wire and it is the only way into a board with no
// glass, so the session is not closed at all: the board says so, nothing that arrives is a line, and the **Enter** of
// the terminal opens a new one. On a **virtual terminal** —the console of the emulator, a program on a PC that somebody
// **A command of the system opens no session** (0.190.251): the page of the start is asked at a boot with a line in the queue, and on the cable the
// session starts **closed** (0.190.184) —the chip has to be able to take naps—. If the queue did not tell apart who asks for the line, the first `home` of
// boot would be eaten by the `login` and the page of the system would never come out: it is exactly what happened on the T5S3 and not on the emulator,
// because there the console is not the cable (docs/30, docs/50).
void test_an_order_of_the_system_runs_with_the_session_closed(void) {
  ensure_booted();
  static char said[4096];
  pal::set_virtual_terminal(false);

  capture_begin();
  TEST_ASSERT_TRUE(kernel::execute("logout"));
  capture_end(said, sizeof(said));
  TEST_ASSERT_NOT_NULL_MESSAGE(strstr(said, "press Enter to open a new one"), said);

  // **The line of a person closes the open session and that is it**: it does not run. **And the version is read from the kernel and not written by hand**
  // (0.192.92): the case had `lunokOS 0.190` written in it, so it started to fail the day the kernel went up in version and
  // what it said was not that `version` had not been run but that the number had changed (docs/85).
  char the_version[32];
  snprintf(the_version, sizeof the_version, "lunokOS %s", kernel::kVersion);
  TEST_ASSERT_TRUE(kernel::orders::post_a_line("version"));
  capture_begin();
  kernel::shell::carry_out_the_orders();
  capture_end(said, sizeof(said));
  TEST_ASSERT_NOT_NULL_MESSAGE(strstr(said, "login: a new session"), said);
  TEST_ASSERT_NULL_MESSAGE(strstr(said, the_version), said);  // `version` did not run

  // **And the one of the system does run, with the session as it is**: this is the one that starts the home page.
  capture_begin();
  TEST_ASSERT_TRUE(kernel::execute("logout"));
  capture_end(said, sizeof(said));
  TEST_ASSERT_TRUE(kernel::orders::post_a_line("version", kernel::orders::kTheSystem));
  capture_begin();
  kernel::shell::carry_out_the_orders();
  capture_end(said, sizeof(said));
  TEST_ASSERT_NOT_NULL_MESSAGE(strstr(said, the_version), said);
  TEST_ASSERT_NULL_MESSAGE(strstr(said, "login: a new session"), said);

  // **And the console comes back the way it was**, or the cases after this one would be on a closed wire (docs/85).
  kernel::shell::feed("\r", 1);
  pal::set_virtual_terminal(true);
}

// started— the session really closes and the run stops, which is what `poweroff` does on the emulator (docs/30, docs/50,
// docs/85).
void test_the_session_of_the_console_closes_and_opens_again(void) {
  ensure_booted();
  static char said[4096];

  // The console of this half of the case is the **serial port of a board**, which is the default of a test's PAL:
  // nobody is at the other end to hang it up (docs/30, docs/85).
  pal::set_virtual_terminal(false);

  capture_begin();
  TEST_ASSERT_TRUE(kernel::execute("logout"));
  capture_end(said, sizeof(said));
  TEST_ASSERT_NOT_NULL_MESSAGE(strstr(said, "logout: the session is closed; press Enter to open a new one"), said);
  // **A closed session does not ask**: the prompt is the sign of a session that is listening, and it is not there.
  TEST_ASSERT_NULL_MESSAGE(strstr(said, "lunok> "), said);

  // **A letter is neither a line nor a key**: while the session is closed nothing runs and nothing opens it.
  capture_begin();
  kernel::shell::feed("help", 4);
  capture_end(said, sizeof(said));
  TEST_ASSERT_NULL_MESSAGE(strstr(said, "login:"), said);
  TEST_ASSERT_NULL_MESSAGE(strstr(said, "lunok> "), said);

  // **The Enter opens it**, and the line that arrives after it runs.
  // **The line is read here and run on the turn** (0.190.245): `feed` leaves the command in the queue of commands, and the case
  // empties it because what it measures is what the console says —the prompt of the new session and the help (docs/30, docs/50).
  capture_begin();
  kernel::shell::feed("\r", 1);
  kernel::shell::feed("help\r", 5);
  kernel::shell::carry_out_the_orders();
  capture_end(said, sizeof(said));
  TEST_ASSERT_NOT_NULL_MESSAGE(strstr(said, "login: a new session"), said);
  TEST_ASSERT_NOT_NULL_MESSAGE(strstr(said, "lunok> "), said);        // the prompt of the new session
  TEST_ASSERT_NOT_NULL_MESSAGE(strstr(said, "help [command]"), said);  // the line ran
  TEST_ASSERT_NULL_MESSAGE(strstr(said, "unknown command"), said);

  // `exit` is the other name of the same verb.
  capture_begin();
  TEST_ASSERT_TRUE(kernel::execute("exit"));
  capture_end(said, sizeof(said));
  TEST_ASSERT_NOT_NULL_MESSAGE(strstr(said, "press Enter to open a new one"), said);

  // **Ctrl+D is `exit`**, and the line of the moment goes with the session instead of running.
  capture_begin();
  kernel::shell::feed("\r", 1);       // the Enter that opens it again
  kernel::shell::feed("version", 7);  // a line that must not run
  kernel::shell::feed("\x04", 1);     // Ctrl+D
  capture_end(said, sizeof(said));
  TEST_ASSERT_NOT_NULL_MESSAGE(strstr(said, "logout: the session is closed"), said);
  TEST_ASSERT_NULL_MESSAGE(strstr(said, "lunokOS "), said);  // `version` was not run

  // **And the console of the emulator is a virtual terminal**: `logout` closes the session for real and the run stops.
  // The case boots again so that the ones after it find the emulator running with its console open (docs/85).
  kernel::shell::feed("\r", 1);
  pal::set_virtual_terminal(true);
  capture_begin();
  TEST_ASSERT_TRUE(kernel::execute("logout"));
  capture_end(said, sizeof(said));
  TEST_ASSERT_NOT_NULL_MESSAGE(strstr(said, "logout: the session is closed"), said);
  TEST_ASSERT_FALSE_MESSAGE(kernel::running(), said);
  kernel::boot(hal::platform());
  TEST_ASSERT_TRUE_MESSAGE(kernel::running(), "the emulator is running again");

  // **`help` answers each of the two names**: they are two lines of the list and not one with a comma, because a
  // word of the list has to be the whole command —`help pow` is not `power`— (docs/30).
  capture_begin();
  TEST_ASSERT_TRUE(kernel::execute("help logout"));
  capture_end(said, sizeof(said));
  TEST_ASSERT_NOT_NULL_MESSAGE(strstr(said, "the same as exit"), said);

  // The emulator is left as it was found: a console that cannot be hung up, which is what the cases after this one have.
  pal::set_virtual_terminal(false);
}

// **A line that arrives from the terminal of the cable is a line of this same shell** (0.190.222, the owner: *«I want a complete migration of the
// shell to this serial terminal»*): what changes is **who has drawn the line** —the editor of the `console`, with the cursor and the colours— and what
// is checked here is that nothing of it is lost: the line runs, the session opens with an Enter like on the cable, and **the line is not written again**,
// because it is already on the screen (docs/30, docs/50, docs/80).
void test_a_line_from_the_terminal_runs_and_is_not_written_twice(void) {
  ensure_booted();
  static char said[4096];
  pal::set_virtual_terminal(false);
  kernel::execute("logout");

  capture_begin();
  kernel::shell::take_a_line("");         // the Enter that opens a closed session
  kernel::shell::take_a_line("version");  // and a line, the way the editor hands it over
  capture_end(said, sizeof(said));
  TEST_ASSERT_NOT_NULL_MESSAGE(strstr(said, "login: a new session"), said);
  TEST_ASSERT_NOT_NULL_MESSAGE(strstr(said, "lunokOS "), said);   // the line ran
  TEST_ASSERT_NULL_MESSAGE(strstr(said, "version\r\n"), said);    // and it was not echoed: the editor wrote it

  pal::set_virtual_terminal(false);
}

// **And the console of this band does not edit lines, and it says so** (0.190.222): the four doors of the terminal are born answering no, and it is what
// makes the emulator —and the console of the screen— keep having a prompt without any terminal at the other end. A band that said yes there
// without having it would leave the kernel waiting for lines that never arrive (docs/45, docs/50, docs/85).
void test_a_console_without_a_terminal_keeps_the_byte_path(void) {
  ensure_booted();
  pal::IConsole* console = pal::system().console();
  TEST_ASSERT_NOT_NULL(console);
  const char* const names[] = {"help", "version"};
  TEST_ASSERT_FALSE(console->start_the_terminal(names, 2));
  TEST_ASSERT_FALSE(console->has_a_line_editor());
  // **And it does not speak in codes**: it is what makes the tests read plain text, and what the prompt and the `clear` ask before writing any
  // (0.190.223, docs/50, docs/85).
  TEST_ASSERT_FALSE(console->speaks_ansi());
  char line[32];
  TEST_ASSERT_FALSE(console->take_a_line(line, sizeof(line)));
}

// **The colour is a switch and the filter is what enforces it** (0.190.226, the owner: *«all the outputs have ansi, but with this option it is
// filtered before sending it to the line»*): with `ansi on` the text goes through with its codes and with `ansi off` every sequence leaves whole. It is the
// function the kernel calls at the only door it has towards the console, so what is tried here is what reaches the line
// (docs/30, docs/50, docs/80).
void test_ansi_on_keeps_the_codes_and_off_strips_them(void) {
  ensure_booted();
  // **The start has set it to `off` on its own** (0.190.226): the console of this band does not answer like a terminal, and what a person
  // chose is not touched —what is lost is the colour of this session, not the preference.
  static char said[4096];
  capture_begin();
  TEST_ASSERT_TRUE(kernel::execute("ansi"));
  capture_end(said, sizeof(said));
  TEST_ASSERT_NOT_NULL_MESSAGE(strstr(said, "ansi: off"), said);

  char out[64];
  const char coloured[] = "\033[1;36mhi\033[0m!";
  size_t used = kernel::shell::filter_ansi(coloured, sizeof(coloured) - 1, out, sizeof(out));
  TEST_ASSERT_EQUAL_STRING_MESSAGE("hi!", out, out);
  TEST_ASSERT_EQUAL_size_t(3, used);

  TEST_ASSERT_TRUE(kernel::execute("ansi on"));
  used = kernel::shell::filter_ansi(coloured, sizeof(coloured) - 1, out, sizeof(out));
  TEST_ASSERT_EQUAL_STRING_MESSAGE(coloured, out, out);
  TEST_ASSERT_EQUAL_size_t(sizeof(coloured) - 1, used);

  // **And an `ESC [` that does not end leaves no half sequence on the screen**: the rest is taken (docs/30).
  TEST_ASSERT_TRUE(kernel::execute("ansi off"));
  used = kernel::shell::filter_ansi("a\033[1;3", 6, out, sizeof(out));
  TEST_ASSERT_EQUAL_STRING_MESSAGE("a", out, out);
  TEST_ASSERT_EQUAL_size_t(1, used);

  // **The switch stays as it was**: the tests that come after read plain text (docs/80).
  TEST_ASSERT_TRUE(kernel::execute("ansi off"));
  capture_begin();
  TEST_ASSERT_TRUE(kernel::execute("ansi"));
  capture_end(said, sizeof(said));
  TEST_ASSERT_NOT_NULL_MESSAGE(strstr(said, "ansi: off"), said);
}

// **The two ATOMs do not scale the clock and the rest do** (0.190.227, the owner: *«Disable the Dynamic Frequency Scaling for the M5 Atom Lite and
// the M5 Atom Matrix. Only for these two models. May they always go at 240MHz»*). What is kept here is the difference between the two
// bands with the same binary: on the ATOM the range is a single value, the switch of the page does nothing and one step lower is refused; on the
// Paper the DFS is the one of always. **And light sleep has nothing to do with it** (docs/50, docs/60, docs/85).
void test_a_board_without_dfs_runs_at_the_top_and_the_paper_still_scales(void) {
  emu::Options opts = emu::options();
  opts.board = "m5stack-atom";
  emu::set_options(opts);
  kernel::boot(hal::platform());

  TEST_ASSERT_FALSE_MESSAGE(power::scales_the_clock(), "the ATOM scales its clock");
  TEST_ASSERT_FALSE_MESSAGE(power::cpu_auto(), "the ATOM has a policy it cannot use");
  TEST_ASSERT_EQUAL_UINT32_MESSAGE(240, power::cpu_mhz(), "the ATOM is not at its top");
  // **And what the page asks for changes nothing**, which is what the command says.
  static char said[4096];
  capture_begin();
  TEST_ASSERT_TRUE(kernel::execute("power auto on"));
  capture_end(said, sizeof(said));
  TEST_ASSERT_NOT_NULL_MESSAGE(strstr(said, "does not scale its clock"), said);
  TEST_ASSERT_FALSE_MESSAGE(power::cpu_auto(), "the switch moved on a board with no scaling");
  TEST_ASSERT_EQUAL_UINT32(240, power::cpu_mhz());
  TEST_ASSERT_FALSE_MESSAGE(power::set_cpu_mhz(80), "a step was taken on a board with no scaling");
  TEST_ASSERT_EQUAL_UINT32(240, power::cpu_mhz());
  capture_begin();
  TEST_ASSERT_FALSE(kernel::execute("power cpu 160"));
  capture_end(said, sizeof(said));
  TEST_ASSERT_NOT_NULL_MESSAGE(strstr(said, "runs at 240 always"), said);

  // **And the Paper, which is the same binary with another model, scales as always.**
  opts = emu::options();
  opts.board = "m5stack-paper";
  opts.display = true;
  emu::set_options(opts);
  kernel::boot(hal::platform());
  TEST_ASSERT_TRUE_MESSAGE(power::scales_the_clock(), "the Paper stopped scaling");
  TEST_ASSERT_TRUE_MESSAGE(power::cpu_auto(), "the Paper lost its policy");

  // **And the emulator goes back to being as this suite found it** (docs/85).
  opts = emu::options();
  opts.board = nullptr;
  opts.display = false;
  emu::set_options(opts);
  kernel::boot(hal::platform());
}

// **El cartell del reinici en silenci** (0.200.70): `shell::say_in_middle` is the only thing a person sees of a board that starts again
// because a radio did not fit in the memory, and what this test fixes is what the screen has to have afterwards: **a box in the middle, with
// a frame and a line of ink, and the page underneath untouched** —not a whole wash, which would erase what the person had in front— (docs/30,
// docs/50, docs/75).
void test_the_sign_of_a_silent_restart_is_a_box_in_the_middle(void) {
  ensure_booted();
  emu::Options opts = emu::options();
  opts.board = "m5stack-paper";
  opts.display = true;
  emu::set_options(opts);
  kernel::boot(hal::platform());
  hal::ISurface* glass = hal::platform().display();
  TEST_ASSERT_NOT_NULL(glass);
  emu::MemorySurface* surface = emu::memory_surface();
  TEST_ASSERT_NOT_NULL(surface);
  // **A page with a mark far from the middle**: the box must not wash what is under it, so a black pixel of the corner has to be black
  // after the sign.
  glass->clear(15);
  glass->fill_rect(4, 4, 8, 8, 0);
  TEST_ASSERT_TRUE(glass->flush(hal::UpdateMode::kDu));
  const uint16_t w = glass->width();
  const uint16_t h = glass->height();

  TEST_ASSERT_TRUE_MESSAGE(kernel::shell::say_in_the_middle("Please wait"), "the sign of the wait did not take");
  const uint16_t bw = surface->last_w();
  const uint16_t bh = surface->last_h();
  TEST_ASSERT_TRUE_MESSAGE(bw > 0 && bh > 0, "the sign painted nothing");
  TEST_ASSERT_TRUE_MESSAGE(bw < w / 2 && bh < h / 8, "a sign is a box, not a page");
  TEST_ASSERT_INT_WITHIN_MESSAGE(2, w / 2, surface->last_x() + bw / 2, "the sign is not in the middle across");
  TEST_ASSERT_INT_WITHIN_MESSAGE(2, h / 2, surface->last_y() + bh / 2, "the sign is not in the middle down");

  // **El marc i el paper**: two black lines across the top and the bottom of the box, and paper inside them.
  const uint16_t x = surface->last_x();
  const uint16_t y = surface->last_y();
  TEST_ASSERT_EQUAL_UINT8_MESSAGE(0, surface->level_at(static_cast<uint16_t>(x + 10), y), "no frame on top");
  TEST_ASSERT_EQUAL_UINT8_MESSAGE(0, surface->level_at(static_cast<uint16_t>(x + 10), static_cast<uint16_t>(y + bh - 1)),
                                  "no frame at the bottom");
  TEST_ASSERT_EQUAL_UINT8_MESSAGE(15, surface->level_at(static_cast<uint16_t>(x + 2), static_cast<uint16_t>(y + 2)),
                                  "the inside of the sign is paper");
  // **And the page underneath is all there**: the corner is where it was and the ink of the words is not the whole box.
  TEST_ASSERT_EQUAL_UINT8_MESSAGE(0, surface->level_at(6, 6), "the sign washed the page under it");
  uint16_t ink = 0;
  for (uint16_t row = y; row < static_cast<uint16_t>(y + bh); ++row) {
    for (uint16_t column = x; column < static_cast<uint16_t>(x + bw); ++column) {
      if (surface->level_at(column, row) == 0) ++ink;
    }
  }
  TEST_ASSERT_TRUE_MESSAGE(ink > bw && ink < static_cast<uint32_t>(bw) * bh / 4, "the sign is all ink or none");

  // **And a board with no screen has no sign, and it says so**: the answer is the whole of what the caller needs to know.
  opts = emu::options();
  opts.board = nullptr;
  opts.display = false;
  emu::set_options(opts);
  kernel::boot(hal::platform());
  TEST_ASSERT_FALSE_MESSAGE(kernel::shell::say_in_the_middle("Please wait"), "a board with no glass said it had a sign");
  opts = emu::options();
  opts.board = nullptr;
  opts.display = false;
  emu::set_options(opts);
  kernel::boot(hal::platform());
}

void test_overlong_line_is_cut_not_crashed(void) {
  ensure_booted();
  // 300 bytes of junk: the kernel copies at most its buffer and still answers.
  char line[301];
  for (size_t i = 0; i < sizeof(line) - 1; ++i) line[i] = 'x';
  line[sizeof(line) - 1] = '\0';
  TEST_ASSERT_FALSE(kernel::execute(line));
}

void test_board_has_a_console(void) {
  ensure_booted();
  const hal::Caps& caps = kernel::platform().caps();
  TEST_ASSERT_TRUE(caps.has(hal::kCapConsole));
}

void test_kernel_is_running(void) {
  ensure_booted();
  TEST_ASSERT_TRUE(kernel::running());
}

namespace {

const char kTestAppDir[] = "/apps/lunok-test";

bool write_text(hal::IStorage* storage, const char* path, const char* text) {
  hal::FileSlot slot;
  if (!storage->open(path, hal::OpenMode::kWrite, slot)) return false;
  const bool ok = storage->write(slot, text, static_cast<uint32_t>(strlen(text))) > 0;
  storage->close(slot);
  return ok;
}

bool saw_app(const kernel::apps::Entry& entry, void* context) {
  (void)entry;
  *static_cast<bool*>(context) = true;
  return false;
}

bool app_is_listed() {
  bool seen = false;
  kernel::apps::for_each("lunok-test", &saw_app, &seen);
  return seen;
}

}  // namespace

// A manifest alone is not an app: without the entry file it must not be listed,
// because it could not be run (docs/40).
void test_an_app_without_its_entry_file_is_not_listed(void) {
  ensure_booted();
  hal::IStorage* storage = hal::platform().storage("/littlefs");
  TEST_ASSERT_NOT_NULL(storage);
  // A run that was cut short leaves this directory behind on the emulator's disk,
  // and with a stale entry file in it the case cannot be seen at all.
  storage->remove("/apps/lunok-test/app.lua");
  storage->remove("/apps/lunok-test/manifest.json");
  storage->mkdir(kTestAppDir);
  TEST_ASSERT_TRUE(write_text(storage, "/apps/lunok-test/manifest.json",
                              "{\"title\":\"Lunok test\",\"version\":\"0.1.0\","
                              "\"entry\":\"app.lua\",\"boards\":[\"esp32\"]}"));
  TEST_ASSERT_FALSE(app_is_listed());

  TEST_ASSERT_TRUE(write_text(storage, "/apps/lunok-test/app.lua", "console.print('x')"));
  TEST_ASSERT_TRUE(app_is_listed());

  storage->remove("/apps/lunok-test/app.lua");
  storage->remove("/apps/lunok-test/manifest.json");
  storage->remove(kTestAppDir);
  TEST_ASSERT_FALSE(app_is_listed());
}

// Two apps may declare the same extension: the finder has to say how many there
// are, so the shell can be honest about which one it uses (docs/40).
void test_the_extension_finder_counts_every_app_that_opens_it(void) {
  ensure_booted();
  hal::IStorage* storage = hal::platform().storage("/littlefs");
  TEST_ASSERT_NOT_NULL(storage);

  const char kManifest[] =
      "{\"title\":\"Lunok handler\",\"version\":\"0.1.0\",\"entry\":\"app.lua\","
      "\"opens\":\".LUNOK\",\"boards\":[\"esp32\"],\"permissions\":[\"console\",\"sys\"]}";
  storage->mkdir("/apps/lunok-one");
  storage->mkdir("/apps/lunok-two");
  TEST_ASSERT_TRUE(write_text(storage, "/apps/lunok-one/manifest.json", kManifest));
  TEST_ASSERT_TRUE(write_text(storage, "/apps/lunok-one/app.lua", "console.print('one')"));
  TEST_ASSERT_TRUE(write_text(storage, "/apps/lunok-two/manifest.json", kManifest));
  TEST_ASSERT_TRUE(write_text(storage, "/apps/lunok-two/app.lua", "console.print('two')"));

  kernel::apps::Entry found;
  uint32_t matches = 0;
  TEST_ASSERT_TRUE(kernel::apps::find_for_extension("lunok", found, matches));
  TEST_ASSERT_EQUAL_UINT32(2, matches);
  // The extension of a manifest arrives as a list of one since 0.120.0, and `.LUNOK` is `lunok` (docs/40).
  TEST_ASSERT_EQUAL_UINT32(1, found.opens_count);
  TEST_ASSERT_EQUAL_STRING("lunok", found.opens[0]);

  // An extension nobody declares is not found, and says zero.
  TEST_ASSERT_FALSE(kernel::apps::find_for_extension("nadie", found, matches));
  TEST_ASSERT_EQUAL_UINT32(0, matches);

  storage->remove("/apps/lunok-one/app.lua");
  storage->remove("/apps/lunok-one/manifest.json");
  storage->remove("/apps/lunok-one");
  storage->remove("/apps/lunok-two/app.lua");
  storage->remove("/apps/lunok-two/manifest.json");
  storage->remove("/apps/lunok-two");
}

// **`mkdir`, `cp` and `mv`** (0.197.3, the owner: *«implement "mv" and "cp" in the shell so I can carry files around»* and right after *«and the
// mkdir»*): the three words a person needs to put a file where they want it, and the case walks what they are for —a folder and
// the folders on the way to it, a copy of a file, a copy of a folder with `-r`, a rename, and the two refusals that matter (a
// disk of only reading and a source that cannot be taken away)— and looks at **what is left on the disk** and not only what the line says
// (docs/30, docs/70).
void test_mkdir_cp_and_mv_take_a_file_and_a_folder_where_they_are_asked(void) {
  ensure_booted();
  hal::IStorage* storage = hal::platform().storage("/littlefs");
  TEST_ASSERT_NOT_NULL(storage);
  kernel::vfs::Dropped gone;
  kernel::vfs::drop_tree("/littlefs/tragina", gone);
  kernel::vfs::drop_tree("/littlefs/tragina2", gone);

  static char said[4096];
  capture_begin();
  const bool made = kernel::execute("mkdir /littlefs/tragina/una/dins");
  capture_end(said, sizeof(said));
  TEST_ASSERT_TRUE_MESSAGE(made, said);
  TEST_ASSERT_NOT_NULL_MESSAGE(strstr(said, "mkdir: /littlefs/tragina/una/dins"), said);
  hal::Stat about;
  TEST_ASSERT_TRUE(kernel::vfs::stat("/littlefs/tragina/una/dins", about));
  TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(hal::NodeType::kDir), static_cast<uint8_t>(about.type));

  // **A folder that is already there is a refusal and not an empty folder**: making it twice says so instead of pretending.
  TEST_ASSERT_FALSE(kernel::execute("mkdir /littlefs/tragina/una/dins"));

  TEST_ASSERT_TRUE(write_text(storage, "/tragina/una/dins/nota.txt", "the note that travels"));
  capture_begin();
  const bool copied = kernel::execute("cp /littlefs/tragina/una/dins/nota.txt /littlefs/tragina/una/copia.txt");
  capture_end(said, sizeof(said));
  TEST_ASSERT_TRUE_MESSAGE(copied, said);
  TEST_ASSERT_NOT_NULL_MESSAGE(strstr(said, " to /littlefs/tragina/una/copia.txt"), said);
  TEST_ASSERT_TRUE(kernel::vfs::stat("/littlefs/tragina/una/copia.txt", about));
  TEST_ASSERT_EQUAL_UINT32(21, about.size);

  // **Una carpeta demana `-r`**, and the refusal says the word that would do it.
  capture_begin();
  const bool refused = kernel::execute("cp /littlefs/tragina /littlefs/tragina2");
  capture_end(said, sizeof(said));
  TEST_ASSERT_FALSE(refused);
  TEST_ASSERT_NOT_NULL_MESSAGE(strstr(said, "cp -r"), said);

  capture_begin();
  const bool walked = kernel::execute("cp -r /littlefs/tragina /littlefs/tragina2");
  capture_end(said, sizeof(said));
  TEST_ASSERT_TRUE_MESSAGE(walked, said);
  TEST_ASSERT_NOT_NULL_MESSAGE(strstr(said, "folder(s) and"), said);
  // **The tree, a whole one**: the folder of the way and the file at the bottom of it.
  TEST_ASSERT_TRUE(kernel::vfs::stat("/littlefs/tragina2/una/dins/nota.txt", about));
  TEST_ASSERT_EQUAL_UINT32(21, about.size);

  // **A move inside the same disk is a rename** and the old name is gone.
  capture_begin();
  const bool moved = kernel::execute("mv /littlefs/tragina2/una/dins/nota.txt /littlefs/tragina2/una/moguda.txt");
  capture_end(said, sizeof(said));
  TEST_ASSERT_TRUE_MESSAGE(moved, said);
  TEST_ASSERT_TRUE(kernel::vfs::stat("/littlefs/tragina2/una/moguda.txt", about));
  TEST_ASSERT_FALSE(kernel::vfs::stat("/littlefs/tragina2/una/dins/nota.txt", about));

  // **And what cannot be written says so**: `/apps` is a mount of only reading.
  capture_begin();
  TEST_ASSERT_FALSE(kernel::execute("mkdir /apps/una-carpeta"));
  capture_end(said, sizeof(said));
  TEST_ASSERT_NOT_NULL_MESSAGE(strstr(said, "read only"), said);

  // **And a destination that does not write is refused before copying anything**: the file stays where it was, which is the half of a move
  // that a person can check by looking at the disk.
  capture_begin();
  TEST_ASSERT_FALSE(kernel::execute("mv /littlefs/tragina2/una/moguda.txt /apps/moguda.txt"));
  capture_end(said, sizeof(said));
  TEST_ASSERT_NOT_NULL_MESSAGE(strstr(said, "read only"), said);
  TEST_ASSERT_TRUE(kernel::vfs::stat("/littlefs/tragina2/una/moguda.txt", about));
  TEST_ASSERT_FALSE(kernel::vfs::stat("/apps/moguda.txt", about));

  // **`rmdir` demana una carpeta buida i una carpeta demana `-r`**: the two refusals that keep a person from emptying the
  // wrong thing, and then the two words that do it.
  capture_begin();
  TEST_ASSERT_FALSE(kernel::execute("rmdir /littlefs/tragina"));
  capture_end(said, sizeof(said));
  TEST_ASSERT_NOT_NULL_MESSAGE(strstr(said, "not empty"), said);

  capture_begin();
  TEST_ASSERT_FALSE(kernel::execute("rm /littlefs/tragina"));
  capture_end(said, sizeof(said));
  TEST_ASSERT_NOT_NULL_MESSAGE(strstr(said, "rm -r"), said);
  TEST_ASSERT_TRUE(kernel::vfs::stat("/littlefs/tragina/una", about));

  TEST_ASSERT_TRUE(kernel::execute("rmdir /littlefs/tragina2/una/dins"));
  TEST_ASSERT_FALSE(kernel::vfs::stat("/littlefs/tragina2/una/dins", about));

  capture_begin();
  TEST_ASSERT_TRUE(kernel::execute("rm -r /littlefs/tragina"));
  capture_end(said, sizeof(said));
  TEST_ASSERT_NOT_NULL_MESSAGE(strstr(said, "file(s) and"), said);
  TEST_ASSERT_FALSE(kernel::vfs::stat("/littlefs/tragina", about));

  capture_begin();
  TEST_ASSERT_TRUE(kernel::execute("rm /littlefs/tragina2/una/moguda.txt"));
  capture_end(said, sizeof(said));
  TEST_ASSERT_NOT_NULL_MESSAGE(strstr(said, "rm: /littlefs/tragina2/una/moguda.txt"), said);
  TEST_ASSERT_FALSE(kernel::vfs::stat("/littlefs/tragina2/una/moguda.txt", about));

  kernel::vfs::drop_tree("/littlefs/tragina", gone);
  kernel::vfs::drop_tree("/littlefs/tragina2", gone);
}

// **`cat` prints the whole file and not its first screen** (0.82.2): it read one window of 1 024 B with
// `vfs::read_file` and printed it without saying anything, so a page of `http` stopped after a screen and a half and
// looked like a cut file. The test writes 4 KB with a mark on the last line and looks for it; what a big `cat` costs is
// the wire and not a ceiling (docs/30, docs/70).
void test_cat_prints_the_whole_file_and_not_its_first_screen(void) {
  ensure_booted();
  hal::IStorage* storage = hal::platform().storage("/littlefs");
  TEST_ASSERT_NOT_NULL(storage);

  static char text[4096];
  size_t used = 0;
  for (int i = 1; i <= 80; ++i) {
    used += static_cast<size_t>(snprintf(text + used, sizeof(text) - used, "linia %02d of the file\n", i));
  }
  used += static_cast<size_t>(snprintf(text + used, sizeof(text) - used, "the last line is here\n"));
  TEST_ASSERT_TRUE(write_text(storage, "/long.txt", text));
  // The file is longer than the 1 024 B window `cat` used to read, which is the whole point of the case.
  TEST_ASSERT_GREATER_THAN(1024, static_cast<int>(used));

  static char said[8192];
  capture_begin();
  const bool ok = kernel::execute("cat /littlefs/long.txt");
  capture_end(said, sizeof(said));
  TEST_ASSERT_TRUE(ok);
  TEST_ASSERT_NOT_NULL_MESSAGE(strstr(said, "linia 01 of the file"), said);
  TEST_ASSERT_NOT_NULL_MESSAGE(strstr(said, "linia 80 of the file"), said);
  TEST_ASSERT_NOT_NULL_MESSAGE(strstr(said, "the last line is here"), said);

  // And a file that does not end with a newline gets one, or the prompt would be glued to the last letter.
  TEST_ASSERT_TRUE(write_text(storage, "/nonl.txt", "sense salt"));
  capture_begin();
  TEST_ASSERT_TRUE(kernel::execute("cat /littlefs/nonl.txt"));
  capture_end(said, sizeof(said));
  TEST_ASSERT_NOT_NULL_MESSAGE(strstr(said, "sense salt\r\n"), said);

  storage->remove("/long.txt");
  storage->remove("/nonl.txt");
}

// **`serial send` puts the file on the cable and nothing else** (0.192.61, the owner: *«Create a subcommand in serial called "send"
// "serial [send] [/path/filename]" that allows sending a file over the serial port, using the serial lock to avoid
// noise.»*): the port is given away while the file goes through, so what arrives at the other end is the whole file and no
// line of the system in between, **byte by byte and without the filter of the codes** —a `0x1b` inside gets there, which is what separates
// sending a file from painting a page—, and the port goes back to the system on its own when it has finished (docs/30, docs/50).
void test_serial_send_puts_the_file_on_the_wire_raw(void) {
  ensure_booted();
  hal::IStorage* storage = hal::platform().storage("/littlefs");
  TEST_ASSERT_NOT_NULL(storage);
  // The console of this band does not speak in codes (`speaks_ansi` is false), so a `0x1b` that reaches the capture is a
  // `0x1b` that nobody has filtered.
  const char kBytes[] = "hello\033[1mRAW\033[0m end\nsecond line\n";
  TEST_ASSERT_TRUE(write_text(storage, "/send-me.txt", kBytes));

  static char said[4096];
  capture_begin();
  TEST_ASSERT_TRUE(kernel::execute("serial send /littlefs/send-me.txt"));
  capture_end(said, sizeof(said));
  TEST_ASSERT_NOT_NULL_MESSAGE(strstr(said, kBytes), said);
  // **And the lock was this command's and is not left set**.
  TEST_ASSERT_FALSE(kernel::serial::claimed());
  TEST_ASSERT_EQUAL_STRING("", kernel::serial::owner());

  storage->remove("/send-me.txt");
}

// **And if the port is an app's, the file does not go through** (0.192.61): two things on the same cable is exactly what the
// lock exists to prevent, so `serial send` sends nothing, does not take the port and does not take it from whoever has it: the
// cable receives not one byte of the file and the owner is who it was (docs/30, docs/50).
void test_serial_send_refuses_a_port_that_is_not_the_prompts(void) {
  ensure_booted();
  hal::IStorage* storage = hal::platform().storage("/littlefs");
  TEST_ASSERT_NOT_NULL(storage);
  TEST_ASSERT_TRUE(write_text(storage, "/send-me.txt", "hello there\n"));

  TEST_ASSERT_TRUE(kernel::serial::claim("anapp", "a test says so"));
  static char said[1024];
  capture_begin();
  TEST_ASSERT_FALSE(kernel::execute("serial send /littlefs/send-me.txt"));
  capture_end(said, sizeof(said));
  TEST_ASSERT_NULL_MESSAGE(strstr(said, "hello there"), said);
  TEST_ASSERT_TRUE(kernel::serial::claimed());
  TEST_ASSERT_EQUAL_STRING("anapp", kernel::serial::owner());

  kernel::serial::release("the test is done");
  storage->remove("/send-me.txt");
}

// **A path that is not there says why and where the one that is there lives** (0.86.1): `ls /sd/app/timers` with an
// `apps` next to it is what finds the letter that is missing, and a path that is a file is listed with its name and its
// size instead of saying it is not a folder. It is the same for `cat`, which already said "no such file" and now also
// says where the piece that exists is (docs/30, docs/70).
void test_a_path_that_is_not_there_says_where_the_rest_is(void) {
  ensure_booted();
  hal::IStorage* storage = hal::platform().storage("/littlefs");
  TEST_ASSERT_NOT_NULL(storage);
  storage->mkdir("/apps");
  storage->mkdir("/apps/listed");
  TEST_ASSERT_TRUE(write_text(storage, "/apps/listed/one.lua", "x\n"));
  // **The hint is what the door presents** (0.88.20): `/apps` is the one entry point of the apps and a folder that
  // carries no `manifest.json` is not an app, so `listed` says it is one —the point of this test is the letter that is
  // missing in `/apps/listd`, and the name offered has to be a name the door would really list (docs/40, docs/70).
  TEST_ASSERT_TRUE(write_text(storage, "/apps/listed/manifest.json",
                              "{\"title\":\"Listed\",\"version\":\"0.1.0\",\"entry\":\"one.lua\","
                              "\"boards\":[\"esp32\"]}\n"));

  // A directory lists its entries, with the kind and the size.
  capture_begin();
  TEST_ASSERT_TRUE(kernel::execute("ls /apps/listed"));
  static char said[2048];
  capture_end(said, sizeof(said));
  TEST_ASSERT_NOT_NULL_MESSAGE(strstr(said, "one.lua"), said);
  TEST_ASSERT_NOT_NULL_MESSAGE(strstr(said, "file"), said);

  // **A file is listed as one entry**, which is what a person asking for a path wants to know (docs/30).
  capture_begin();
  TEST_ASSERT_TRUE(kernel::execute("ls /apps/listed/one.lua"));
  capture_end(said, sizeof(said));
  TEST_ASSERT_NOT_NULL_MESSAGE(strstr(said, "one.lua"), said);
  TEST_ASSERT_NULL_MESSAGE(strstr(said, "no such directory"), said);

  // **The piece that is there, and what it holds**: `/apps/listd` is not there and what is next to it is `listed`.
  capture_begin();
  TEST_ASSERT_TRUE(kernel::execute("ls /apps/listd/one.lua"));
  capture_end(said, sizeof(said));
  TEST_ASSERT_NOT_NULL_MESSAGE(strstr(said, "no such directory: /apps/listd/one.lua"), said);
  TEST_ASSERT_NOT_NULL_MESSAGE(strstr(said, "/apps has:"), said);
  TEST_ASSERT_NOT_NULL_MESSAGE(strstr(said, "listed"), said);

  // And `cat` says where it is all the same, which is the same path typed by hand.
  capture_begin();
  TEST_ASSERT_FALSE(kernel::execute("cat /apps/listd/one.lua"));
  capture_end(said, sizeof(said));
  TEST_ASSERT_NOT_NULL_MESSAGE(strstr(said, "no such file: /apps/listd/one.lua"), said);
  TEST_ASSERT_NOT_NULL_MESSAGE(strstr(said, "/apps has:"), said);

  // A path whose nothing exists still names the root and what it holds, instead of a "cannot list" with no subject.
  capture_begin();
  TEST_ASSERT_TRUE(kernel::execute("ls /nowhere/deeper/x"));
  capture_end(said, sizeof(said));
  TEST_ASSERT_NOT_NULL_MESSAGE(strstr(said, "no such directory: /nowhere/deeper/x"), said);
  TEST_ASSERT_NOT_NULL_MESSAGE(strstr(said, "the root has:"), said);

  // **`/apps` is not removed**: it is the folder the other tests of this file use, and the `remove` of a folder is
  // this backend's and not a rule of the test (docs/70).
  storage->remove("/apps/listed/one.lua");
  storage->remove("/apps/listed");
}

// **The listing of a directory of GitHub, without holding it whole** (0.82.0): the `repository` command downloads the
// JSON of the contents API and takes the folders out of it with a window of two kilobytes. The document of the test is
// bigger than the window on purpose, and one object falls right in the middle to check that half an object is kept for
// the piece after (docs/70, docs/75).
void test_the_listing_of_a_repository_is_read_in_chunks(void) {
  ensure_booted();
  hal::IStorage* storage = hal::platform().storage("/littlefs");
  TEST_ASSERT_NOT_NULL(storage);

  static char json[6144];
  size_t used = 0;
  used += static_cast<size_t>(snprintf(json + used, sizeof(json) - used, "[\n"));
  // Forty objects of about a hundred bytes: 4 KB, two windows, and one of them starts inside an object.
  for (int i = 1; i <= 40; ++i) {
    used += static_cast<size_t>(snprintf(
        json + used, sizeof(json) - used,
        "  {\n    \"name\": \"app%02d\",\n    \"path\": \"apps/app%02d\",\n"
        "    \"sha\": \"0123456789abcdef0123456789abcdef01234567\",\n    \"size\": 0,\n"
        "    \"type\": \"dir\"\n  }%s\n",
        i, i, (i < 40) ? "," : ""));
  }
  used += static_cast<size_t>(snprintf(json + used, sizeof(json) - used, "]\n"));
  TEST_ASSERT_TRUE(write_text(storage, "/listing.json", json));

  kernel::repository::Listing listing;
  TEST_ASSERT_TRUE(listing.open("/littlefs/listing.json"));
  char name[48];
  int count = 0;
  char last[48] = {0};
  while (listing.next(name, sizeof(name))) {
    ++count;
    memcpy(last, name, sizeof(last));
  }
  listing.close();
  TEST_ASSERT_EQUAL_INT(40, count);
  // The last one is the last object and not a name cut by the end of the buffer.
  TEST_ASSERT_EQUAL_STRING("app40", last);

  // **A file that says it is a listing and is not turns around and does not hang**: what is not recognised is not a
  // folder (docs/30).
  TEST_ASSERT_TRUE(write_text(storage, "/broken.json", "{\"name\": \"x\""));
  kernel::repository::Listing broken;
  TEST_ASSERT_TRUE(broken.open("/littlefs/broken.json"));
  TEST_ASSERT_FALSE(broken.next(name, sizeof(name)));
  broken.close();
  TEST_ASSERT_FALSE(broken.open("/littlefs/nowhere.json"));

  storage->remove("/listing.json");
  storage->remove("/broken.json");
}

// **The entries of a listing, with their type and their address** (0.86.0): `repo install` downloads the whole
// directory of an app, and that is why it wants the files (with the raw address to download them from) and the folders
// (to ask for their listing). The address is the only string of the document that is not a name, and the test wants it
// whole: the buffer of a name cut it at forty-eight bytes and the file came back as a 404 (docs/30, docs/70).
void test_the_entries_of_a_listing_come_with_their_address(void) {
  ensure_booted();
  hal::IStorage* storage = hal::platform().storage("/littlefs");
  TEST_ASSERT_NOT_NULL(storage);
  static const char json[] =
      "[\n"
      "  {\n    \"name\": \"manifest.json\",\n"
      "    \"download_url\": \"https://raw.githubusercontent.com/lunokjod/lunokOS/main/apps/images/manifest.json\",\n"
      "    \"type\": \"file\"\n  },\n"
      "  {\n    \"name\": \"res\",\n    \"download_url\": null,\n    \"type\": \"dir\"\n  },\n"
      "  {\n    \"name\": \"images.lua\",\n"
      "    \"download_url\": \"https://raw.githubusercontent.com/lunokjod/lunokOS/main/apps/images/images.lua\",\n"
      "    \"type\": \"file\"\n  }\n"
      "]\n";
  TEST_ASSERT_TRUE(write_text(storage, "/files.json", json));

  kernel::repository::Kind kind = kernel::repository::Kind::kDir;
  char name[48];
  char url[148];
  TEST_ASSERT_TRUE(kernel::repository::entry_at("/littlefs/files.json", 0, kind, name, sizeof(name), url, sizeof(url)));
  TEST_ASSERT_EQUAL(kernel::repository::Kind::kFile, kind);
  TEST_ASSERT_EQUAL_STRING("manifest.json", name);
  TEST_ASSERT_EQUAL_STRING(
      "https://raw.githubusercontent.com/lunokjod/lunokOS/main/apps/images/manifest.json", url);
  // **A folder has no address**, and it is not an empty address that decides it: it is the `type` (docs/30).
  TEST_ASSERT_TRUE(kernel::repository::entry_at("/littlefs/files.json", 1, kind, name, sizeof(name), url, sizeof(url)));
  TEST_ASSERT_EQUAL(kernel::repository::Kind::kDir, kind);
  TEST_ASSERT_EQUAL_STRING("res", name);
  TEST_ASSERT_EQUAL_STRING("", url);
  TEST_ASSERT_TRUE(kernel::repository::entry_at("/littlefs/files.json", 2, kind, name, sizeof(name), url, sizeof(url)));
  TEST_ASSERT_EQUAL_STRING("images.lua", name);
  // What goes past the end is no entry, and a document that is not one has none either.
  TEST_ASSERT_FALSE(kernel::repository::entry_at("/littlefs/files.json", 3, kind, name, sizeof(name), url, sizeof(url)));
  TEST_ASSERT_FALSE(kernel::repository::entry_at("/littlefs/nowhere.json", 0, kind, name, sizeof(name), url, sizeof(url)));

  storage->remove("/files.json");
}

// **The listing is one object and not a frame of the stack** (0.88.4): it carries a window of two kilobytes, a name and
// an address —about 2 300 B—, and the stack of the loop task is sixteen with the shell, the radio and the install
// already on it; the QR of four kilobytes broke the board once with a canary watchpoint (docs/75). So the reader the
// install and the shell walk is the same object every time, **and an open that fails does not leave a state behind**:
// the next one starts from the beginning.
void test_the_listing_is_one_object_and_not_a_frame_of_the_stack(void) {
  ensure_booted();
  hal::IStorage* storage = hal::platform().storage("/littlefs");
  TEST_ASSERT_NOT_NULL(storage);
  static const char json[] = "[\n  {\"name\": \"notes\", \"type\": \"dir\"},\n"
                             "  {\"name\": \"app.lua\", \"download_url\": null, \"type\": \"file\"}\n]\n";
  // **A second listing with two folders in it**, to see which object `entry_at` walks: if it built one of its own, the
  // shared reader would still be on this file, half way through.
  static const char other[] = "[\n  {\"name\": \"photos\", \"type\": \"dir\"},\n"
                              "  {\"name\": \"music\", \"type\": \"dir\"}\n]\n";
  TEST_ASSERT_TRUE(write_text(storage, "/one.json", json));
  TEST_ASSERT_TRUE(write_text(storage, "/two.json", other));

  kernel::repository::Listing& first = kernel::repository::Listing::one();
  // Every caller gets the same object: two of them would be two windows of two kilobytes, and the point is to have
  // one of each.
  TEST_ASSERT_EQUAL_PTR(&first, &kernel::repository::Listing::one());

  // A file that is not there leaves the reader as it was: the next open starts at the first byte of the new file.
  TEST_ASSERT_TRUE(first.open("/littlefs/nowhere.json") == false);
  char name[48];
  TEST_ASSERT_FALSE(first.next(name, sizeof(name)));
  TEST_ASSERT_TRUE(first.open("/littlefs/one.json"));
  // **`next` is the short way for a list of folders** and a file in the document is not one of them (docs/30).
  TEST_ASSERT_TRUE(first.next(name, sizeof(name)));
  TEST_ASSERT_EQUAL_STRING("notes", name);
  TEST_ASSERT_FALSE(first.next(name, sizeof(name)));
  first.close();

  // And `entry_at`, which walks for a caller that asks one entry at a time, uses that same object and answers the same
  // thing after the walk above.
  kernel::repository::Kind kind = kernel::repository::Kind::kFile;
  char url[148];
  TEST_ASSERT_TRUE(kernel::repository::entry_at("/littlefs/one.json", 0, kind, name, sizeof(name), url, sizeof(url)));
  TEST_ASSERT_EQUAL_STRING("notes", name);
  TEST_ASSERT_EQUAL(kernel::repository::Kind::kDir, kind);
  TEST_ASSERT_TRUE(kernel::repository::entry_at("/littlefs/one.json", 1, kind, name, sizeof(name), url, sizeof(url)));
  TEST_ASSERT_EQUAL_STRING("app.lua", name);
  TEST_ASSERT_EQUAL(kernel::repository::Kind::kFile, kind);

  // **`entry_at` walks the shared reader and leaves it closed**: it is put on the second file and half walked, and an
  // `entry_at` on the first one takes the object away from it —which is what a frame of its own would not do—, so the
  // next name of the first walk is not there any more.
  TEST_ASSERT_TRUE(first.open("/littlefs/two.json"));
  TEST_ASSERT_TRUE(first.next(name, sizeof(name)));
  TEST_ASSERT_EQUAL_STRING("photos", name);
  TEST_ASSERT_TRUE(kernel::repository::entry_at("/littlefs/one.json", 0, kind, name, sizeof(name), url, sizeof(url)));
  TEST_ASSERT_EQUAL_STRING("notes", name);
  TEST_ASSERT_FALSE(first.next(name, sizeof(name)));

  storage->remove("/one.json");
  storage->remove("/two.json");
}

// **A listing is walked once and not once per entry** (0.88.5): `entry_at` answers an index by reading the document from
// its first byte, so asking it for the twenty files of an app was twenty opens and twenty passes over forty-four
// kilobytes of JSON. `start` / `next` / `stop` walk it in order —one open, one pass— and give the same entries, which is
// what an install asks for. The two ways are measured here on a document of forty entries: the numbers are of the emulator
// and not of the board, but the ratio is the point (docs/75).
void test_a_listing_is_walked_once_and_not_once_per_entry(void) {
  ensure_booted();
  hal::IStorage* storage = hal::platform().storage("/littlefs");
  TEST_ASSERT_NOT_NULL(storage);

  // Forty entries of about a hundred bytes, like the real answer of the contents API.
  static char json[6144];
  size_t used = 0;
  used += static_cast<size_t>(snprintf(json + used, sizeof(json) - used, "[\n"));
  for (int i = 1; i <= 40; ++i) {
    used += static_cast<size_t>(snprintf(
        json + used, sizeof(json) - used,
        "  {\n    \"name\": \"app%02d\",\n    \"path\": \"apps/app%02d\",\n"
        "    \"sha\": \"0123456789abcdef0123456789abcdef01234567\",\n    \"size\": 0,\n"
        "    \"type\": \"dir\"\n  }%s\n",
        i, i, (i < 40) ? "," : ""));
  }
  used += static_cast<size_t>(snprintf(json + used, sizeof(json) - used, "]\n"));
  TEST_ASSERT_TRUE(write_text(storage, "/walk.json", json));

  // The way of before: one call per entry, each of them from the first byte of the document.
  char name[48];
  char url[148];
  kernel::repository::Kind kind = kernel::repository::Kind::kFile;
  const uint32_t indexed_from = meter::now_us();
  uint32_t indexed = 0;
  for (uint32_t i = 0; i < 40; ++i) {
    if (!kernel::repository::entry_at("/littlefs/walk.json", i, kind, name, sizeof(name), url, sizeof(url))) break;
    ++indexed;
  }
  const uint32_t indexed_us = meter::now_us() - indexed_from;
  TEST_ASSERT_EQUAL_UINT32(40, indexed);

  // The way of now: the document is opened once and the entries come out one behind the other.
  TEST_ASSERT_TRUE(kernel::repository::start("/littlefs/walk.json"));
  const uint32_t walked_from = meter::now_us();
  uint32_t walked = 0;
  char first[48] = {0};
  char last[48] = {0};
  while (kernel::repository::next(kind, name, sizeof(name), url, sizeof(url))) {
    if (walked == 0) memcpy(first, name, sizeof(first));
    memcpy(last, name, sizeof(last));
    ++walked;
  }
  const uint32_t walked_us = meter::now_us() - walked_from;
  // **The reader has to be given back**: every entry, the same ones, and the next question after `stop` says there is
  // no more, which is a reader that closed its file.
  kernel::repository::stop();
  TEST_ASSERT_EQUAL_UINT32(40, walked);
  TEST_ASSERT_EQUAL_STRING("app01", first);
  TEST_ASSERT_EQUAL_STRING("app40", last);
  TEST_ASSERT_FALSE(kernel::repository::next(kind, name, sizeof(name), url, sizeof(url)));
  TEST_ASSERT_FALSE(kernel::repository::start("/littlefs/nowhere.json"));

  printf("listing: 40 entries, %u us with one call each, %u us in one walk\n",
         static_cast<unsigned>(indexed_us), static_cast<unsigned>(walked_us));

  storage->remove("/walk.json");
}

// **A document deeper than a signed byte does not invent an entry** (0.88.7): the depth of the two walkers was a `char`,
// and a listing with a hundred and thirty objects one inside the other took it past `CHAR_MAX` and into negative
// numbers —signed overflow, which is undefined behaviour—. With a negative depth the reset of the name at the end of an
// object never comes (`depth == 0` is never true), so the `name` of one object is answered as the entry of a later
// `type` that has no name of its own: an entry that is not in the answer, and a file an install would download for
// nobody (docs/30, docs/70).
void test_a_listing_deeper_than_a_signed_byte_does_not_invent_an_entry(void) {
  ensure_booted();
  hal::IStorage* storage = hal::platform().storage("/littlefs");
  TEST_ASSERT_NOT_NULL(storage);
  static char json[2048];
  size_t used = 0;
  used += static_cast<size_t>(snprintf(json + used, sizeof(json) - used, "[\n  {\n"));
  // A hundred and thirty objects one inside the other, with a name in the deepest one and no type of its own.
  for (int i = 0; i < 130; ++i) used += static_cast<size_t>(snprintf(json + used, sizeof(json) - used, "{\n"));
  used += static_cast<size_t>(snprintf(json + used, sizeof(json) - used, "\"name\": \"ghost\"\n"));
  for (int i = 0; i < 130; ++i) used += static_cast<size_t>(snprintf(json + used, sizeof(json) - used, "}\n"));
  // And a second object of the answer, this one with a type and no name.
  used += static_cast<size_t>(snprintf(json + used, sizeof(json) - used, "  },\n  {\n    \"type\": \"dir\"\n  }\n]\n"));
  TEST_ASSERT_TRUE(write_text(storage, "/deep.json", json));

  kernel::repository::Kind kind = kernel::repository::Kind::kFile;
  char name[48];
  char url[148];
  TEST_ASSERT_TRUE(kernel::repository::start("/littlefs/deep.json"));
  // **No entry at all**: the deep object has a name and no type, and the one that has a type has no name.
  TEST_ASSERT_FALSE(kernel::repository::next(kind, name, sizeof(name), url, sizeof(url)));
  kernel::repository::stop();

  // **The walker of folders carries the same counter and the same fix**: a hundred and thirty objects one inside the
  // other with a name at the bottom is not a folder of anybody (docs/30).
  kernel::repository::Listing& folders = kernel::repository::Listing::one();
  TEST_ASSERT_TRUE(folders.open("/littlefs/deep.json"));
  TEST_ASSERT_FALSE(folders.next(name, sizeof(name)));
  folders.close();

  storage->remove("/deep.json");
}

// **A key that does not fit is dropped whole and never compared from its beginning** (0.88.8): the key was read into
// sixteen bytes and cut at fifteen without a word, and the lesson of the address that was cut at forty-eight and cost a
// 404 was not applied to it. A key cut in the middle can only ever fail a comparison, so what it must not do is what a
// prefix comparison would do —take the address of a field that only starts like `download_url`— and what it must not do
// either is take the real fields of the object with it (docs/30, docs/75).
void test_a_key_longer_than_the_buffer_is_dropped_and_does_not_match(void) {
  ensure_booted();
  hal::IStorage* storage = hal::platform().storage("/littlefs");
  TEST_ASSERT_NOT_NULL(storage);
  // **The long key starts with `download_url` and comes before it**: a reader that looked at the beginning of the key
  // would give the entry the address of this field, which is a file the listing never named (docs/30).
  static const char json[] =
      "[\n"
      "  {\n"
      "    \"download_url_and_this_is_not_the_one_of_the_entry\": \"https://h/a/wrong.txt\",\n"
      "    \"name\": \"right.txt\",\n"
      "    \"download_url\": \"https://h/a/right.txt\",\n"
      "    \"type\": \"file\"\n"
      "  }\n"
      "]\n";
  TEST_ASSERT_TRUE(write_text(storage, "/longkey.json", json));

  kernel::repository::Kind kind = kernel::repository::Kind::kDir;
  char name[48];
  char url[148];
  TEST_ASSERT_TRUE(
      kernel::repository::entry_at("/littlefs/longkey.json", 0, kind, name, sizeof(name), url, sizeof(url)));
  TEST_ASSERT_EQUAL(kernel::repository::Kind::kFile, kind);
  // **The name and the address of the entry and not the ones of the field of before**: the key that did not fit was
  // dropped whole, so the object is read as if it were not there (docs/30).
  TEST_ASSERT_EQUAL_STRING("right.txt", name);
  TEST_ASSERT_EQUAL_STRING("https://h/a/right.txt", url);
  // And the answer has one entry and not two.
  TEST_ASSERT_FALSE(
      kernel::repository::entry_at("/littlefs/longkey.json", 1, kind, name, sizeof(name), url, sizeof(url)));

  storage->remove("/longkey.json");
}

// **The terminal of the person who ran the suite comes back as it was, however many times the board came up**
// (0.88.17): `pal::init()` puts stdin in raw mode —a key at a time, no echo— and saves what it found to put it back at
// the end. The suites that boot the interpreter once per test call it forty-three times, and the second call saved the
// **raw** mode that the first had just put there, so the restore at the end of the process put raw mode back and the
// terminal was left with no echo until a `reset` (found the 4/11, docs/80, docs/85).
void test_the_terminal_comes_back_after_more_than_one_init(void) {
  // **No terminal, nothing to save**: the suite can run with its stdin on a file, and then this is not a thing.
  if (isatty(STDIN_FILENO) == 0) return;
  // Whatever the test before left, this starts from a terminal the emulator has given back.
  pal::shutdown();
  struct termios before;
  TEST_ASSERT_EQUAL_INT_MESSAGE(0, tcgetattr(STDIN_FILENO, &before), "the terminal cannot be read");

  // The board comes up three times, which is what a suite of forty tests does.
  pal::init();
  pal::init();
  pal::init();
  // And the raw mode is on, which is what lets a key be read without a line.
  struct termios during;
  TEST_ASSERT_EQUAL_INT(0, tcgetattr(STDIN_FILENO, &during));
  TEST_ASSERT_TRUE_MESSAGE((during.c_lflag & ECHO) == 0, "the emulator did not put stdin in raw mode");

  pal::shutdown();
  struct termios after;
  TEST_ASSERT_EQUAL_INT(0, tcgetattr(STDIN_FILENO, &after));
  // **The flags of before and not the raw ones**: a terminal with no `ECHO` and no `ICANON` after the suite is a shell
  // nobody can type into (docs/85).
  TEST_ASSERT_EQUAL_MESSAGE(before.c_lflag, after.c_lflag, "the flags of the terminal are not the ones of before");
  TEST_ASSERT_EQUAL_MESSAGE(before.c_cc[VMIN], after.c_cc[VMIN], "VMIN is not the one of before");
  TEST_ASSERT_EQUAL_MESSAGE(before.c_cc[VTIME], after.c_cc[VTIME], "VTIME is not the one of before");
}

// **The door of the apps opens on a disk that never had one** (0.88.19): `/apps` is the virtual directory that puts
// `littlefs/apps` and `sd/apps` together, and the emulator carries no app at all, so `repo install` writes the first app
// into a disk that has no `apps/`. The row was decided at boot and nothing looked again: the install worked, `apps`
// listed the app (it walks the drive) and `run` answered `cannot read: /apps/<id>/<entry>` because the door was shut
// (found on the emulator, 4/11, docs/40, docs/70).
void test_the_door_of_the_apps_opens_on_a_disk_that_had_none(void) {
  ensure_booted();
  hal::IStorage* storage = hal::platform().storage("/littlefs");
  TEST_ASSERT_NOT_NULL(storage);
  // The disk of this suite is made without `apps`, and it is `vfs::init` that makes it.
  hal::Stat info;
  TEST_ASSERT_TRUE_MESSAGE(kernel::vfs::stat("/apps", info), "the door of the apps is not there");
  TEST_ASSERT_EQUAL(hal::NodeType::kDir, info.type);

  // **And a folder that appears later is the door's**, without a second boot: the path a `repo install` writes is the
  // one `run` reads (docs/70).
  storage->mkdir("/apps/late");
  TEST_ASSERT_TRUE(write_text(storage, "/apps/late/app.lua", "late\n"));
  char text[16] = {0};
  size_t len = 0;
  TEST_ASSERT_TRUE(kernel::vfs::read_file("/apps/late/app.lua", text, sizeof(text), len));
  TEST_ASSERT_EQUAL_STRING("late\n", text);
  TEST_ASSERT_EQUAL_UINT32(5, static_cast<uint32_t>(len));

  storage->remove("/apps/late/app.lua");
  storage->remove("/apps/late");
}

// A path with spaces goes between quotes, and without them the command is
// refused instead of reading half a path (docs/70). The same splitter serves
// `cat`, `ls` and `open`, and this is the `cat` and `ls` side of it.
void test_a_path_with_spaces_goes_in_quotes(void) {
  ensure_booted();
  hal::IStorage* storage = hal::platform().storage("/littlefs");
  TEST_ASSERT_NOT_NULL(storage);
  TEST_ASSERT_TRUE(write_text(storage, "/res/el meu.txt", "spaces\n"));

  TEST_ASSERT_TRUE(kernel::execute("cat \"res/el meu.txt\""));
  TEST_ASSERT_TRUE(kernel::execute("ls \"res\""));
  // Without quotes the words are two and the shell does not guess which is which.
  TEST_ASSERT_FALSE(kernel::execute("cat res/el meu.txt"));
  TEST_ASSERT_FALSE(kernel::execute("ls res el meu"));
  // A quote left open is refused too, and nothing is read.
  TEST_ASSERT_FALSE(kernel::execute("cat \"res/el meu.txt"));

  storage->remove("/res/el meu.txt");
}

// `cat` fails when the file is not there, and it fails without asking the backend
// to open it: the ESP32 core logs an error for that even when it is a plain read
// (measured on the board, docs/70). The exit of the command is the proof that can
// be seen from here.
void test_cat_of_a_missing_file_fails(void) {
  ensure_booted();
  TEST_ASSERT_FALSE(kernel::execute("cat"));
  TEST_ASSERT_FALSE(kernel::execute("cat no-hi-es-aixo.txt"));
  TEST_ASSERT_FALSE(kernel::execute("cat /res"));
}

// `hexdump` is a command of the shell, not an app: it answers for itself, refuses a path that is not
// a file, and takes one path and no more (docs/30, docs/70).
void test_hexdump_of_a_missing_file_fails(void) {
  ensure_booted();
  TEST_ASSERT_FALSE(kernel::execute("hexdump no-hi-es-aixo.bin"));
  TEST_ASSERT_FALSE(kernel::execute("hexdump /res"));
  TEST_ASSERT_FALSE(kernel::execute("hexdump un cami de mes"));
}

// **A command that opens a file says which file** (0.164.4; the owner: *«if cat asks for <path> why does hexdump have <path>
// per defecte?»*): `hexdump` with nothing after it answered with the 7 168 B of `/rtc`, which nobody had asked for, and
// `cat` said `usage: cat <path>`. The two say the same thing now and neither reads a file the person did not name
// (docs/30, docs/70).
void test_hexdump_with_no_path_says_what_it_wants(void) {
  ensure_booted();
  static char said[1024];
  capture_begin();
  const bool ran = kernel::execute("hexdump");
  capture_end(said, sizeof(said));
  TEST_ASSERT_FALSE_MESSAGE(ran, "a command with no path is not a command that ran");
  TEST_ASSERT_NOT_NULL_MESSAGE(strstr(said, "usage: hexdump <path>"), said);
  // **And nothing of the memory is on the wire**: the failure is a usage line and not a dump of 7 168 bytes.
  TEST_ASSERT_NULL_MESSAGE(strstr(said, "0000"), said);
  // `cat` says the same, which is the point of the change.
  capture_begin();
  TEST_ASSERT_FALSE(kernel::execute("cat"));
  capture_end(said, sizeof(said));
  TEST_ASSERT_NOT_NULL_MESSAGE(strstr(said, "usage: cat <path>"), said);
}


// **What the system costs is counted at the door** (docs/30): a call through the VFS is one call in its
// meter, it carries its time, and the moment of the last one is on the table for `stats` to print.
void test_a_call_through_the_vfs_is_counted_and_timed(void) {
  ensure_booted();
  meter::reset();
  TEST_ASSERT_EQUAL_UINT32(0, storage_calls(meter::kOpStat));
  uint64_t total = 0;
  uint64_t free_bytes = 0;
  TEST_ASSERT_TRUE(kernel::vfs::space("/littlefs", total, free_bytes));
  TEST_ASSERT_TRUE(kernel::vfs::space("/littlefs", total, free_bytes));
  // Two calls of the same door of the same unit are two: the count is a count and not a flag.
  TEST_ASSERT_EQUAL_UINT32(2, storage_calls(meter::kOpStat));
  // A different door is a different meter: asking for the room is not listing a directory.
  TEST_ASSERT_EQUAL_UINT32(0, storage_calls(meter::kOpList));
  // And the time is a time: microseconds, not a number that could be negative.
  for (uint8_t unit = 0; unit < meter::kUnitCount; ++unit) {
    const uint8_t id = meter::storage_id(meter::kOpStat, unit);
    if (meter::calls(id) == 0) continue;
    TEST_ASSERT_TRUE(meter::us(id) < 10000000ULL);
    TEST_ASSERT_TRUE(meter::max_us(id) >= meter::min_us(id));
  }
}

// `stats` is a command of the prompt, and `stats reset` puts the table back to zero: a measurement is of
// a run and not of a life (docs/30, docs/95).
void test_stats_prints_the_table_and_resets_it(void) {
  ensure_booted();
  // **A directory of a unit and not the root**: the root is the mount table and answers without asking a
  // device, so listing it is not a call anybody can meter (docs/70).
  TEST_ASSERT_TRUE(kernel::execute("ls /littlefs"));
  TEST_ASSERT_TRUE(storage_calls(meter::kOpList) > 0);
  TEST_ASSERT_TRUE(kernel::execute("stats"));
  TEST_ASSERT_TRUE(kernel::execute("stats reset"));
  TEST_ASSERT_EQUAL_UINT32(0, storage_calls(meter::kOpList));
  TEST_ASSERT_EQUAL_UINT32(0, storage_calls(meter::kOpStat));
  // And the clock of the table starts again with it: the uptime is of this run.
  TEST_ASSERT_TRUE(meter::uptime_ms() < 10000);
}

// **`stats` prints every meter this build and board have, called or not** (docs/30, docs/85): a row at zero
// is a measurement —the device was not asked for anything— and a device the board does not carry is not a
// row at all. The test resets the table first, so a meter with no calls is a meter with no calls and not the
// leftover of the test before it.
static void test_stats_prints_the_meters_that_were_never_called() {
  ensure_booted();
  static char said[8192];
  TEST_ASSERT_TRUE(kernel::execute("stats reset"));
  capture_begin();
  kernel::execute("stats");
  capture_end(said, sizeof(said));
  // The processor was never asked to change its speed in this run, and it is still a thing this board can
  // do: its row is there, with a zero and dashes where the times would be.
  TEST_ASSERT_EQUAL_UINT32(0, meter::calls(meter::kCpuSet));
  const char* row = strstr(said, "power.cpu");
  TEST_ASSERT_NOT_NULL_MESSAGE(row, said);
  TEST_ASSERT_NOT_NULL_MESSAGE(strstr(row, "-"), said);
  TEST_ASSERT_NOT_NULL_MESSAGE(strstr(said, "kernel.loop"), said);
  // And the meters the board does not have are not rows: asking the platform is what makes the test true
  // on the ATOM and on the Paper without knowing which one the emulator is.
  const hal::Caps& caps = hal::platform().caps();
  TEST_ASSERT_EQUAL(caps.has(hal::kCapDisplay) ? 1 : 0, strstr(said, "glass.flush") != nullptr ? 1 : 0);
  TEST_ASSERT_EQUAL(caps.has(hal::kCapSd) ? 1 : 0, strstr(said, "sd.read") != nullptr ? 1 : 0);
  TEST_ASSERT_EQUAL(caps.has(hal::kCapEnv) ? 1 : 0, strstr(said, "env.read") != nullptr ? 1 : 0);
  TEST_ASSERT_EQUAL(caps.has(hal::kCapImu) ? 1 : 0, strstr(said, "imu.read") != nullptr ? 1 : 0);
  // **And the radio is a row only if the board has one** (0.190.199): the Bluetooth is not a `kCap` —a board can be a keyboard and not
  // a host—, so the question is asked to the HAL, which is the same door that asks `stats`.
  hal::IBluetooth* radio = hal::platform().bluetooth();
  const bool has_radio = radio != nullptr && (radio->can_bluetooth() || radio->can_host());
  const bool has_host = radio != nullptr && radio->can_host();
  TEST_ASSERT_EQUAL(has_radio ? 1 : 0, strstr(said, "radio.up") != nullptr ? 1 : 0);
  TEST_ASSERT_EQUAL(has_radio ? 1 : 0, strstr(said, "radio.tap") != nullptr ? 1 : 0);
  TEST_ASSERT_EQUAL(has_host ? 1 : 0, strstr(said, "radio.scan") != nullptr ? 1 : 0);
  TEST_ASSERT_EQUAL(has_host ? 1 : 0, strstr(said, "radio.pair") != nullptr ? 1 : 0);
  // **And opening an app is one everywhere**: the interpreter is no device.
  TEST_ASSERT_NOT_NULL_MESSAGE(strstr(said, "app.start"), said);
}

// **One shape for every line**: the level, the tag, the message, and a newline that the formatter adds so
// that a line can never be split in two (docs/30, docs/85).
void test_a_log_line_carries_its_level_and_its_tag(void) {
  char line[160];
  const size_t len = hal::format_log(line, sizeof(line), pal::kLogWarn, "PANEL", "the glass said %d", 4);
  TEST_ASSERT_EQUAL_STRING("[W][PANEL] the glass said 4\n", line);
  // What it says it wrote is what it wrote, newline included.
  TEST_ASSERT_EQUAL_UINT32(static_cast<uint32_t>(strlen(line)), static_cast<uint32_t>(len));
  // The level is a letter and never a word, and an info line has the same two brackets.
  hal::format_log(line, sizeof(line), pal::kLogInfo, "FS", "mounted");
  TEST_ASSERT_EQUAL_STRING("[I][FS] mounted\n", line);
  // A line longer than the buffer is cut, not left without an end.
  char small[24];
  hal::format_log(small, sizeof(small), pal::kLogError, "TAG", "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa");
  TEST_ASSERT_EQUAL_UINT8('\n', static_cast<uint8_t>(small[strlen(small) - 1]));
  TEST_ASSERT_TRUE(strlen(small) < sizeof(small));
}


// **The log is plain text and the level is what is read** (0.190.92, the owner: *«take the ANSI texts out of the code»*): the line goes to the port
// just as the formatter has formatted it, without any escape code, and the level is there in the second letter (`[E]`, `[W]`, `[I]`) because it is
// what a person reads and what a search finds (docs/30).
static void test_the_log_is_plain_text_and_a_level() {
  ensure_booted();
  static char said[8192];
  capture_begin();
  kernel::log_printf(pal::kLogError, "TST", "a failed line");
  kernel::log_printf(pal::kLogWarn, "TST", "a warning");
  kernel::log_printf(pal::kLogInfo, "TST", "a plain line");
  kernel::log_dump();
  capture_end(said, sizeof(said));
  TEST_ASSERT_NOT_NULL_MESSAGE(strstr(said, "[E][TST] a failed line"), said);
  TEST_ASSERT_NOT_NULL_MESSAGE(strstr(said, "[W][TST] a warning"), said);
  TEST_ASSERT_NOT_NULL_MESSAGE(strstr(said, "[I][TST] a plain line"), said);
  // **And not one escape byte in the whole output**: that is what the case keeps.
  TEST_ASSERT_NULL_MESSAGE(strstr(said, "\x1b"), said);
}

// **Every time of `stats` is written in a scale a person reads** (docs/30): microseconds, milliseconds,
// seconds, minutes, hours, and never a raw count of five million milliseconds.
void test_a_duration_is_written_in_the_scale_that_reads(void) {
  char out[16];
  kernel::meter::human_us(out, sizeof(out), 845);
  TEST_ASSERT_EQUAL_STRING("845us", out);
  kernel::meter::human_us(out, sizeof(out), 12340);
  TEST_ASSERT_EQUAL_STRING("12.3ms", out);
  kernel::meter::human_us(out, sizeof(out), 1985000);
  TEST_ASSERT_EQUAL_STRING("1.98s", out);
  kernel::meter::human_us(out, sizeof(out), 187000000ULL);
  TEST_ASSERT_EQUAL_STRING("3m07s", out);
  kernel::meter::human_us(out, sizeof(out), 4988744000ULL);
  TEST_ASSERT_EQUAL_STRING("1h23m", out);
}

static void test_a_burst_pays_the_wire_and_a_row_pays_the_row() {
  const uint32_t rows = emu::ink_transfer_us(64, 64, hal::FlushStyle::kRows);
  const uint32_t burst = emu::ink_transfer_us(64, 64, hal::FlushStyle::kBurst);
  const uint32_t bits = emu::ink_transfer_us(64, 64, hal::FlushStyle::kBits2);
  // A 64-wide row is thirty-two bytes, which is twenty-five microseconds of wire at the ten megahertz the bus goes at, and the
  // transaction of the row itself is **a hundred** —measured on the board on 15/11: 282 ms against 229 for the same page
  // (docs/95, E-11)—.
  TEST_ASSERT_EQUAL_UINT32(64u * 125u, rows);
  // **A burst pays the cable of the whole region and one transaction per piece** (0.189.69): 2 048 bytes at ten megahertz are
  // 1 638 µs and the region fits in one piece of the driver's, so 1 638 + 40. What the burst does not pay is the hundred of every
  // row —the 6 400 of those 8 000—, and the cable is the same both ways; the proportion is what the case
  // keeps and not a multiple of the total of the rows, which took the fall of the row from 1 100 to 100 (docs/50, docs/95).
  TEST_ASSERT_EQUAL_UINT32(1638u + 40u, burst);
  TEST_ASSERT_TRUE_MESSAGE(burst * 4u < rows, "a burst is the wire of the region and not a row per line");
  // Two bits a pixel is four pixels a byte, that is 1 024 bytes on the wire for the same frame and one stretch instead of two:
  // 819 µs of wire and 40 of the transaction, which is **half of what a burst pays** (docs/50, docs/95).
  TEST_ASSERT_EQUAL_UINT32(859u, bits);
}

static void test_the_panel_says_where_a_partial_paint_starts() {
  ensure_booted();
  static char said[1024];
  // **A glass to ask**: this suite boots without one because most of it is the shell, and `panel` is a question for a
  // board that has a panel —the emulator's takes any box and says so (docs/50, docs/85).
  emu::Options opts = emu::options();
  opts.board = "m5stack-paper";
  opts.display = true;
  emu::set_options(opts);
  kernel::boot(hal::platform());

  // The glass this suite runs on takes any box, so the answer of before is the kernel's default and not a constant.
  capture_begin();
  TEST_ASSERT_TRUE(kernel::execute("panel edge"));
  capture_end(said, sizeof(said));
  TEST_ASSERT_NOT_NULL_MESSAGE(strstr(said, "panel: edge"), said);
  TEST_ASSERT_FALSE_MESSAGE(kernel::display::partial_from_the_box(), "the edge is what the box is not");

  capture_begin();
  TEST_ASSERT_TRUE(kernel::execute("panel box"));
  capture_end(said, sizeof(said));
  TEST_ASSERT_NOT_NULL_MESSAGE(strstr(said, "panel: box"), said);
  TEST_ASSERT_TRUE_MESSAGE(kernel::display::partial_from_the_box(), "the glass took it");

  // With no word it says where it is and what it takes, which is what a person asks before typing either.
  capture_begin();
  TEST_ASSERT_TRUE(kernel::execute("panel"));
  capture_end(said, sizeof(said));
  TEST_ASSERT_NOT_NULL_MESSAGE(strstr(said, "panel: a partial paint starts at the box of the change"), said);
  // **The words of the panel grow** (0.189.66, 0.189.93): `bus` and `flush` were added after this case, and what
  // is kept here is that the answer says the two that change where a partial paint begins, not the whole list.
  TEST_ASSERT_NOT_NULL_MESSAGE(strstr(said, "panel [edge|box"), said);

  // **A third word is refused and changes nothing**: a command that guesses between two rectangles is a command that
  // paints a page nobody asked for.
  capture_begin();
  TEST_ASSERT_FALSE(kernel::execute("panel middle"));
  capture_end(said, sizeof(said));
  TEST_ASSERT_NOT_NULL_MESSAGE(strstr(said, "usage: panel [edge|box"), said);
  TEST_ASSERT_TRUE_MESSAGE(kernel::display::partial_from_the_box(), "a refused word changes nothing");

  // The emulator is left as it was found: the edge, which is the default of the system and what the board does.
  capture_begin();
  TEST_ASSERT_TRUE(kernel::execute("panel edge"));
  capture_end(said, sizeof(said));
  TEST_ASSERT_FALSE_MESSAGE(kernel::display::partial_from_the_box(), "and back to the edge");

  // **And the boot goes back to the one this suite found**: no model and no glass, which is what every other case of
  // the file boots (docs/85).
  opts = emu::options();
  opts.board = nullptr;
  opts.display = false;
  emu::set_options(opts);
  kernel::boot(hal::platform());
}

// **The three names the screen speaks** (0.189.67): `rows`, `burst` and `2bit`, and no fourth. The number of the last one is not a
// choice of style but the format the controller really has —`IT8951_2BPP`, the zero value of the pixel field— and that is why the
// old name, the one of a bit, has to be refused: accepting it would mean sending half a rectangle again with the label of a thing the
// chip does not know how to do (docs/50).
static void test_the_three_ways_are_named_and_one_bit_is_not_one_of_them() {
  ensure_booted();
  static char said[1024];
  emu::Options opts = emu::options();
  opts.board = "m5stack-paper";
  opts.display = true;
  emu::set_options(opts);
  kernel::boot(hal::platform());

  capture_begin();
  TEST_ASSERT_TRUE(kernel::execute("panel flush burst"));
  capture_end(said, sizeof(said));
  TEST_ASSERT_NOT_NULL_MESSAGE(strstr(said, "panel: burst"), said);
  TEST_ASSERT_TRUE_MESSAGE(kernel::display::flush_style() == hal::FlushStyle::kBurst, "the glass took the burst");

  capture_begin();
  TEST_ASSERT_TRUE(kernel::execute("panel flush 2bit"));
  capture_end(said, sizeof(said));
  TEST_ASSERT_NOT_NULL_MESSAGE(strstr(said, "panel: 2bit"), said);
  TEST_ASSERT_TRUE_MESSAGE(kernel::display::flush_style() == hal::FlushStyle::kBits2, "two bits a pixel");

  // **The name of a thing the controller does not have is refused**, and the style it had stays.
  capture_begin();
  TEST_ASSERT_FALSE(kernel::execute("panel flush 1bit"));
  capture_end(said, sizeof(said));
  TEST_ASSERT_NOT_NULL_MESSAGE(strstr(said, "usage: panel flush [rows|burst|2bit]"), said);
  TEST_ASSERT_TRUE_MESSAGE(kernel::display::flush_style() == hal::FlushStyle::kBits2, "a refused word changes nothing");

  // **The clock of the bus** (0.189.77): the screen of the emulator has none —the price of the cable there is a model and the clock that
  // would change it is the machine's—, and it says so instead of inventing a number or saying yes.
  capture_begin();
  TEST_ASSERT_TRUE(kernel::execute("panel bus"));
  capture_end(said, sizeof(said));
  TEST_ASSERT_NOT_NULL_MESSAGE(strstr(said, "this glass has no bus of its own"), said);
  capture_begin();
  TEST_ASSERT_FALSE(kernel::execute("panel bus 20"));
  capture_end(said, sizeof(said));
  TEST_ASSERT_NOT_NULL_MESSAGE(strstr(said, "the bus did not take that clock"), said);

  // And the ones that were there still are, which is what the three words of the usage line promise.
  capture_begin();
  TEST_ASSERT_TRUE(kernel::execute("panel flush rows"));
  capture_end(said, sizeof(said));
  TEST_ASSERT_NOT_NULL_MESSAGE(strstr(said, "panel: rows"), said);

  opts = emu::options();
  opts.board = nullptr;
  opts.display = false;
  emu::set_options(opts);
  kernel::boot(hal::platform());
}

// **A band of rows is its rows, one behind the other** (0.189.70): gathering a band reads the image in lines of the
// cache instead of a pixel at a time, and the only thing that may change with that is how long it takes — the page is the
// same page, the same bytes in the same order—. The image below has a different nibble at every pixel, so a swapped pair, a
// turned row or a band whose rows went back to front cannot pass this.
static void test_a_band_is_its_rows_one_after_another() {
  const uint16_t width = 16;
  const uint16_t height = 12;
  uint8_t image[width * height / 2];
  for (uint32_t i = 0; i < sizeof(image); ++i) {
    image[i] = static_cast<uint8_t>((i * 73u + 19u) & 0xFFu);
  }
  const int rotations[4] = {0, 90, 180, 270};
  const uint16_t kBand = 5;  // an odd band, so the last one of a page is not a whole one
  uint8_t one_by_one[height * 8];
  uint8_t banded[height * 8];
  for (int turn = 0; turn < 4; ++turn) {
    const int rotation = rotations[turn];
    const bool sideways = (rotation == 90 || rotation == 270);
    const uint16_t glass_w = sideways ? height : width;
    const uint16_t glass_h = sideways ? width : height;
    for (int narrow = 0; narrow < 2; ++narrow) {
      const bool two_bit = (narrow == 1);
      const uint16_t row_bytes = hal::band_row_bytes(glass_w, two_bit);
      memset(one_by_one, 0, sizeof(one_by_one));
      memset(banded, 0, sizeof(banded));
      for (uint16_t y = 0; y < glass_h; ++y) {
        hal::gather_band(one_by_one + static_cast<uint32_t>(y) * row_bytes, image, width, height, rotation, 0, y,
                         glass_w, 1, two_bit, 15);
      }
      for (uint16_t y = 0; y < glass_h;) {
        uint16_t band = (static_cast<uint16_t>(glass_h - y) < kBand) ? static_cast<uint16_t>(glass_h - y) : kBand;
        hal::gather_band(banded + static_cast<uint32_t>(y) * row_bytes, image, width, height, rotation, 0, y, glass_w,
                         band, two_bit, 15);
        y = static_cast<uint16_t>(y + band);
      }
      TEST_ASSERT_EQUAL_UINT8_ARRAY_MESSAGE(one_by_one, banded, static_cast<uint32_t>(glass_h) * row_bytes,
                                            "una banda ha de ser les seves files");
    }
  }
}


// **The load of a window is one word with a band** (0.189.93, docs/50, docs/60): the shell command `load` answers
// low, normal or high, and the boundaries have five points of band on each side so a board that sits on one of them does not
// move the clock of its processor at every turn. The three words are the three steps the policy will use —80, 160, 240— and
// this case holds the arithmetic and nothing about the board, because the arithmetic is what a board cannot be asked twice.
static void test_the_load_of_a_window_is_a_word_with_a_band(void) {
  // Under twenty per cent is a board that is reading and nothing else, and the nine and a half of the band under it too.
  TEST_ASSERT_TRUE(power::Load::kLow == power::load_of(0, power::Load::kNormal));
  // **I la banda, als dos costats de la frontera**: nineteen is normal from normal and from low, because it is inside the
  // five points around the twenty, and a board that is already low says normal only once it has come back over them. The
  // two numbers here were 190 and 195 —which is the same side of the boundary as the state they came from, so the case was
  // asking for a clock that moves twice on the same boundary— until 0.189.112.
  TEST_ASSERT_TRUE(power::Load::kNormal == power::load_of(190, power::Load::kNormal));
  TEST_ASSERT_TRUE(power::Load::kLow == power::load_of(149, power::Load::kNormal));
  TEST_ASSERT_TRUE(power::Load::kLow == power::load_of(240, power::Load::kLow));
  TEST_ASSERT_TRUE(power::Load::kNormal == power::load_of(250, power::Load::kLow));
  // Between the two bands is normal, and over sixty is high.
  TEST_ASSERT_TRUE(power::Load::kNormal == power::load_of(200, power::Load::kNormal));
  TEST_ASSERT_TRUE(power::Load::kNormal == power::load_of(599, power::Load::kNormal));
  TEST_ASSERT_TRUE(power::Load::kHigh == power::load_of(600, power::Load::kNormal));
  // **A high board stays high until it is well under**, which is what a band is for.
  TEST_ASSERT_TRUE(power::Load::kHigh == power::load_of(560, power::Load::kHigh));
  TEST_ASSERT_TRUE(power::Load::kNormal == power::load_of(550, power::Load::kHigh));
  TEST_ASSERT_TRUE(power::Load::kLow == power::load_of(0, power::Load::kLow));
  // The three words are the three the command prints, and nothing else.
  TEST_ASSERT_EQUAL_STRING("low", power::load_name(power::Load::kLow));
  TEST_ASSERT_EQUAL_STRING("normal", power::load_name(power::Load::kNormal));
  TEST_ASSERT_EQUAL_STRING("high", power::load_name(power::Load::kHigh));
}


int main(int argc, char** argv) {
  (void)argc;
  (void)argv;
  UNITY_BEGIN();
  RUN_TEST(test_version_command_is_known);
  RUN_TEST(test_help_command_is_known);
  RUN_TEST(test_help_with_a_command_is_the_lines_of_that_command);
  RUN_TEST(test_caps_command_is_known);
  RUN_TEST(test_mem_blocks_lists_the_pointers_the_sizes_and_the_owners);
  RUN_TEST(test_mem_command_is_known);
  RUN_TEST(test_mem_says_how_big_the_heap_is);
  RUN_TEST(test_the_battery_and_the_console_open_and_close);
  RUN_TEST(test_a_beacon_uuid_goes_in_and_comes_back);
  RUN_TEST(test_a_block_that_does_not_fit_the_ceilings_is_refused);
  RUN_TEST(test_the_heap_gives_every_byte_back_when_the_blocks_go);
  RUN_TEST(test_a_page_does_not_fit_a_home_that_has_it_in_pieces);
  RUN_TEST(test_mounts_command_lists_the_mounts);
  RUN_TEST(test_cfg_command_says_the_unit_and_refuses_a_missing_card);
  RUN_TEST(test_cfg_mem_sets_the_ceiling_of_the_interpreter);
  RUN_TEST(test_cfg_sort_takes_the_six_words_of_a_switch);
  RUN_TEST(test_cfg_cursor_delay_is_one_blink_for_every_cursor);
  RUN_TEST(test_the_count_of_the_uses_comes_back_in_the_order_of_the_page);
  RUN_TEST(test_apps_lists_the_apps_in_the_order_of_the_uses);
  RUN_TEST(test_sessions_destroy_takes_all_an_app_or_one_session);
  RUN_TEST(test_the_sessions_of_a_board_are_as_many_as_the_memory_gives);
  RUN_TEST(test_the_terminal_comes_back_after_more_than_one_init);
  RUN_TEST(test_the_door_of_the_apps_opens_on_a_disk_that_had_none);
  RUN_TEST(test_a_path_with_spaces_goes_in_quotes);
  RUN_TEST(test_the_listing_of_a_repository_is_read_in_chunks);
  RUN_TEST(test_the_entries_of_a_listing_come_with_their_address);
  RUN_TEST(test_the_listing_is_one_object_and_not_a_frame_of_the_stack);
  RUN_TEST(test_a_listing_is_walked_once_and_not_once_per_entry);
  RUN_TEST(test_a_listing_deeper_than_a_signed_byte_does_not_invent_an_entry);
  RUN_TEST(test_a_key_longer_than_the_buffer_is_dropped_and_does_not_match);
  RUN_TEST(test_mkdir_cp_and_mv_take_a_file_and_a_folder_where_they_are_asked);
  RUN_TEST(test_cat_prints_the_whole_file_and_not_its_first_screen);
  RUN_TEST(test_serial_send_puts_the_file_on_the_wire_raw);
  RUN_TEST(test_serial_send_refuses_a_port_that_is_not_the_prompts);
  RUN_TEST(test_cat_of_a_missing_file_fails);
  RUN_TEST(test_hexdump_of_a_missing_file_fails);
  RUN_TEST(test_hexdump_with_no_path_says_what_it_wants);
  RUN_TEST(test_a_path_that_is_not_there_says_where_the_rest_is);
  RUN_TEST(test_unknown_command_fails);
  RUN_TEST(test_the_serial_port_is_ceded_and_the_system_goes_quiet);
  RUN_TEST(test_empty_line_is_not_an_error);
  RUN_TEST(test_an_order_of_the_system_runs_with_the_session_closed);
  RUN_TEST(test_the_session_of_the_console_closes_and_opens_again);
  RUN_TEST(test_a_session_of_the_shell_is_a_shell_with_three_pipes);
  RUN_TEST(test_an_ampersand_runs_an_app_in_the_background);
  RUN_TEST(test_a_line_from_the_terminal_runs_and_is_not_written_twice);
  RUN_TEST(test_ansi_on_keeps_the_codes_and_off_strips_them);
  RUN_TEST(test_a_board_without_dfs_runs_at_the_top_and_the_paper_still_scales);
  RUN_TEST(test_a_console_without_a_terminal_keeps_the_byte_path);
  RUN_TEST(test_the_sign_of_a_silent_restart_is_a_box_in_the_middle);
  RUN_TEST(test_overlong_line_is_cut_not_crashed);
  RUN_TEST(test_board_has_a_console);
  RUN_TEST(test_kernel_is_running);
  RUN_TEST(test_an_app_without_its_entry_file_is_not_listed);
  RUN_TEST(test_the_extension_finder_counts_every_app_that_opens_it);
  RUN_TEST(test_a_call_through_the_vfs_is_counted_and_timed);
  RUN_TEST(test_stats_prints_the_table_and_resets_it);
  RUN_TEST(test_stats_prints_the_meters_that_were_never_called);
  RUN_TEST(test_a_log_line_carries_its_level_and_its_tag);
  RUN_TEST(test_the_log_is_plain_text_and_a_level);
  RUN_TEST(test_a_duration_is_written_in_the_scale_that_reads);
  RUN_TEST(test_a_burst_pays_the_wire_and_a_row_pays_the_row);
  RUN_TEST(test_a_band_is_its_rows_one_after_another);
  RUN_TEST(test_the_panel_says_where_a_partial_paint_starts);
  RUN_TEST(test_the_three_ways_are_named_and_one_bit_is_not_one_of_them);
  RUN_TEST(test_the_load_of_a_window_is_a_word_with_a_band);
  UNITY_END();
  return 0;
}
