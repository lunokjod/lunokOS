// **The accessibility service of the phone** (26/12/2026, the owner: *«pots implementar AccessibilityService.takeScreenshot()
// accesible a Lua ?»*).
//
// A phone opens one door to the screen of the whole device and it is not a permission of an app: it is an
// `AccessibilityService`, which the person turns on in the settings of Android and which the system binds. From there
// `takeScreenshot` gives a picture of what the phone is showing —its screen and not this board's page— and it is the
// first thing this project asks of it: the window content (`AccessibilityNodeInfo`) will come the same way (docs/30,
// docs/50, docs/85).
//
// **The picture does not fit in a block of this board**: a screen of a phone is a megabyte or two of PNG and the free
// memory of the board is a hundred and sixty kilobytes, so the device hands it over in pieces as it arrives and whoever
// asked writes them (docs/50, docs/75).
#ifndef LUNOK_HAL_ACCESSIBILITY_H
#define LUNOK_HAL_ACCESSIBILITY_H

#include <stdint.h>

namespace hal {

// **What the phone says of its accessibility service**: whether the board has one, whether the person turned it on in
// the settings of Android —without that the service is not bound and nothing is given— and whether it can give a picture
// of the screen, which the service of the phone declares (`canTakeScreenshot`, Android 11 and up) (docs/30, docs/50).
struct AccessibilityCaps {
  bool present = false;
  bool enabled = false;
  // **And whether Android has the service bound right now** (27/12/2026, found on the phone as *«l'app phoneui
  // funcionava ahir, ara no»*): the switch of the settings can say «on» while the system has the service in its list of
  // crashed ones —the process was killed and a crashed service is not bound again until the person turns the switch off
  // and on—, and then every door of the phone answers nothing (docs/50, docs/85, docs/86).
  bool bound = false;
  bool screenshot = false;
  // **And whether the phone gives the tree of its windows** (27/12/2026, the owner: *«Usem les funcions d'asistencia
  // d'android per obtenir l'estructura de les apps i poder interactuar amb els controls UI enviant-los events»*): the
  // service reads the content of the windows when the person turned it on (docs/50).
  bool tree = false;
};

// **What a control of the phone can be told to do** (27/12/2026): the actions of `AccessibilityNodeInfo` that make a
// phone usable without a finger —press it, hold it, write in it, scroll it, give it the focus— (docs/30, docs/85).
enum class AccessAction : uint8_t { kClick, kLongClick, kSetText, kScrollForward, kScrollBackward, kFocus };

// **And an action of the system**, which belongs to no control: the way back, the home, the recent apps and the shade
// (docs/30, docs/85).
enum class AccessGlobal : uint8_t { kBack, kHome, kRecents, kNotifications };

// **Where a picture goes as it arrives** (docs/50, docs/75): a sink and not a buffer, because the whole screen of a phone
// is more memory than this board has.
class IScreenshotSink {
 public:
  virtual ~IScreenshotSink() {}
  virtual bool write(const uint8_t* data, uint32_t len) = 0;
};

// **The tree of the window in front of the phone, as text** (27/12/2026): one record per node and a first line with the
// window it belongs to, because the tree of a screen is a hundred nodes and a table of C structs would be a format of
// this board and not what the phone says (docs/30, docs/50):
//
//     w=<package>\tn=<count>
//     <id>\t<parent>\t<depth>\t<class>\t<text>\t<desc>\t<res>\t<x>\t<y>\t<w>\t<h>\t<flags>
//
// The four texts are escaped —`\\`, `\t` and `\n`— and the flags are letters: `c` clickable, `l` long clickable, `e`
// enabled, `k` checkable, `v` checked, `s` scrollable, `f` focusable, `F` focused, `d` editable, `S` selected, `V`
// visible and `p` a password.
class IAccessibility {
 public:
  virtual ~IAccessibility() {}
  virtual AccessibilityCaps caps() const = 0;
  // **The tree of what the phone has in front**, written into `out` as the text above and how many bytes it has; false
  // when it does not fit in `cap` or when the service is not on, with `last_error` saying which (docs/30, docs/50).
  virtual bool tree(char* out, uint32_t cap, uint32_t& wrote) = 0;
  // **An action on the node `id` of that tree**: false when the phone refuses it (docs/30, docs/85).
  virtual bool act(uint32_t id, AccessAction what, const char* text) = 0;
  // **An action of the system** (docs/30, docs/85).
  virtual bool global(AccessGlobal what) = 0;
  // **A picture of the screen of the phone**, in PNG, written into `sink` as it arrives; false when the phone gave none
  // and `last_error` says why (docs/30, docs/50, docs/85).
  virtual bool screenshot(IScreenshotSink& sink) = 0;
  // **The page of Android's settings where the person turns the service on**, which is the only way to get it: the
  // board cannot grant it to itself (docs/30, docs/85).
  virtual bool ask() = 0;
  virtual const char* last_error() const = 0;
};

}  // namespace hal

#endif  // LUNOK_HAL_ACCESSIBILITY_H
