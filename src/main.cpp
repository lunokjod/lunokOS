// **This file is no longer an entry point** (0.190.176): the system boots in `src/main_idf.cpp` (`app_main`), and what there was
// here was the `setup()`/`loop()` of the Arduino build, which left with its environments (0.190.171). **The file and its
// symbol** stay because `src/` must not be left empty —PlatformIO refuses to build an environment whose `src/` is empty— and to
// not delete anything that someone may want to look at (docs/50, docs/80).
extern "C" void lunok_board_entry_stub() {}
