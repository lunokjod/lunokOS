// **The phone as a launcher: the apps it has and the home screen** (26/12/2026, the owner: *«add a HOME intent to the
// android board. To be able to act as a launcher, list apps, run them...»*).
//
// It is a device of the model that is a phone and of no other board. What it gives is what Android's
// `PackageManager` gives —the list of the apps that have a launcher entry, its label, and the door to start one— and
// the two things that make this app a home screen: saying whether it already is the home of the phone and opening the
// switch where the person chooses it (docs/30, docs/50, docs/85).
#ifndef LUNOK_HAL_LAUNCHER_H
#define LUNOK_HAL_LAUNCHER_H

#include <stdint.h>

namespace hal {

// **One app of the phone**: the name its package has (`com.android.settings`) and the words the phone calls it, which
// are the ones a launcher draws under the icon. The name is what `launch()` takes (docs/30, docs/50).
struct LauncherApp {
  char id[64] = {0};
  char label[64] = {0};
};

// **What the phone says of its launcher**: whether the board has it, whether this app is already the home screen of the
// phone —the person may have accepted the HOME intent— and how many apps it has (docs/30, docs/50).
struct LauncherCaps {
  bool present = false;
  bool is_home = false;
  uint32_t count = 0;
};

class ILauncher {
 public:
  virtual ~ILauncher() {}
  virtual LauncherCaps caps() const = 0;
  // **The apps, copied into `out`** —up to `cap`— and the number of them that were copied. It is a list and not a
  // stream because it is asked to draw a grid and not to walk a queue (docs/30, docs/50).
  virtual int list(LauncherApp* out, int cap) = 0;
  // **The picture of one app of the phone** (26/12/2026): the PNG the phone gave for its icon, copied into `out` —up to
  // `cap` bytes— and the answer is how many bytes the picture has, which is zero when the phone has no picture for that
  // app. With `cap` zero the question is how many bytes it has and nothing is copied, which is how a caller that does not
  // know the size asks it before bringing the whole picture into a block of its own (docs/30, docs/50).
  virtual int icon(const char* id, uint8_t* out, int cap) = 0;
  // **Starting an app of the phone** by its package name, and the door back to the home screen of the phone.
  virtual bool launch(const char* id) = 0;
  virtual bool home() = 0;
  // **The switch where the person chooses which app is the home**, which is a page of Android's settings and not
  // something this board can decide by itself (docs/85).
  virtual bool ask_home() = 0;
  virtual const char* last_error() const = 0;
};

}  // namespace hal

#endif  // LUNOK_HAL_LAUNCHER_H
