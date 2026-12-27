// **The accessibility service of the phone in the kernel** (26/12/2026, the owner: *«pots implementar
// AccessibilityService.takeScreenshot() accesible a Lua ?»*).
//
// The device belongs to the HAL and this module is the door Lua is given: a table `access` with what the phone says of
// its service, the switch where the person turns it on, and the picture of the screen written into a file. **The picture
// does not pass through a block of this board**: it is a megabyte or two of PNG and the free memory here is a hundred and
// sixty kilobytes, so the bytes are written as they arrive (docs/30, docs/50, docs/75).
#include "kernel/accessibility.h"

#include <stdio.h>
#include <string.h>

#include "kernel/fs_ops.h"
#include "kernel/meter.h"
#include "kernel/vfs.h"
#include "luabind/luabind.h"
#include "pal/pal.h"

namespace kernel {
namespace accessibility {
namespace {

hal::IAccessibility* g_access = nullptr;
// **The block the tree of the phone is read into** (27/12/2026): a screen of Android is a hundred nodes and the text of
// them is a few kilobytes, which is asked from the extra memory the first time the tree is read and kept while the
// board is on. A tree that does not fit says so instead of being cut in half (docs/30, docs/50, docs/75).
const uint32_t kTreeRoom = 32768;
char* g_tree = nullptr;
uint32_t g_tree_room = 0;

bool caps(hal::AccessibilityCaps& out) {
  if (g_access == nullptr) return false;
  out = g_access->caps();
  return true;
}

bool ask() {
  if (g_access == nullptr) return false;
  return g_access->ask();
}

// **The tree of the window in front of the phone**: the text the interpreter turns into a table of nodes (docs/30, docs/50).
bool the_tree(const char*& text, uint32_t& bytes, const char*& code, const char*& reason) {
  text = nullptr;
  bytes = 0;
  code = "E_IO";
  reason = "";
  if (g_access == nullptr) {
    code = "E_UNSUPPORTED";
    reason = "this board is not a phone";
    return false;
  }
  if (g_tree == nullptr) {
    pal::MemoryTag who_asks(pal::kMemoryBoard, "accessibility");
    g_tree = static_cast<char*>(pal::extra_memory().try_allocate(kTreeRoom + 1, true));
    if (g_tree == nullptr) {
      code = "E_MEM";
      reason = "there is no memory to read the tree of the phone";
      return false;
    }
    g_tree_room = kTreeRoom;
  }
  meter::Scope scope(meter::kAccessTree);
  uint32_t wrote = 0;
  const bool ok = g_access->tree(g_tree, g_tree_room, wrote);
  if (!ok || wrote == 0) {
    const char* why = g_access->last_error();
    reason = (why != nullptr && why[0] != '\0') ? why : "the phone gave no tree of its windows";
    return false;
  }
  if (wrote > g_tree_room) wrote = g_tree_room;
  g_tree[wrote] = '\0';
  text = g_tree;
  bytes = wrote;
  return true;
}

// **An action on a control of the phone** (27/12/2026): the name the interpreter gives is turned into the action of the
// HAL here, so the table of Lua keeps its own words and the HAL its enum (docs/30, docs/85).
bool an_action(uint32_t id, const char* what, const char* text, const char*& code, const char*& reason) {
  code = "E_IO";
  reason = "";
  if (g_access == nullptr) {
    code = "E_UNSUPPORTED";
    reason = "this board is not a phone";
    return false;
  }
  if (what == nullptr) {
    code = "E_INVAL";
    reason = "an action has a name";
    return false;
  }
  hal::AccessAction action = hal::AccessAction::kClick;
  if (strcmp(what, "click") == 0) {
    action = hal::AccessAction::kClick;
  } else if (strcmp(what, "long_click") == 0) {
    action = hal::AccessAction::kLongClick;
  } else if (strcmp(what, "set_text") == 0) {
    action = hal::AccessAction::kSetText;
  } else if (strcmp(what, "scroll_forward") == 0) {
    action = hal::AccessAction::kScrollForward;
  } else if (strcmp(what, "scroll_backward") == 0) {
    action = hal::AccessAction::kScrollBackward;
  } else if (strcmp(what, "focus") == 0) {
    action = hal::AccessAction::kFocus;
  } else {
    code = "E_INVAL";
    reason = "that is not an action a control of the phone knows";
    return false;
  }
  meter::Scope scope(meter::kAccessTree);
  if (!g_access->act(id, action, text)) {
    const char* why = g_access->last_error();
    reason = (why != nullptr && why[0] != '\0') ? why : "the phone refused the action";
    return false;
  }
  return true;
}

// **An action of the system** (docs/30, docs/85).
bool a_global_action(const char* what, const char*& code, const char*& reason) {
  code = "E_IO";
  reason = "";
  if (g_access == nullptr) {
    code = "E_UNSUPPORTED";
    reason = "this board is not a phone";
    return false;
  }
  if (what == nullptr) {
    code = "E_INVAL";
    reason = "an action of the system has a name";
    return false;
  }
  hal::AccessGlobal action = hal::AccessGlobal::kBack;
  if (strcmp(what, "back") == 0) {
    action = hal::AccessGlobal::kBack;
  } else if (strcmp(what, "home") == 0) {
    action = hal::AccessGlobal::kHome;
  } else if (strcmp(what, "recents") == 0) {
    action = hal::AccessGlobal::kRecents;
  } else if (strcmp(what, "notifications") == 0) {
    action = hal::AccessGlobal::kNotifications;
  } else {
    code = "E_INVAL";
    reason = "that is not an action of the system";
    return false;
  }
  meter::Scope scope(meter::kAccessTree);
  if (!g_access->global(action)) {
    const char* why = g_access->last_error();
    reason = (why != nullptr && why[0] != '\0') ? why : "the phone refused the action";
    return false;
  }
  return true;
}

const char* last_error() { return (g_access != nullptr) ? g_access->last_error() : ""; }

// **The file the picture is written into, a piece at a time** (docs/70, docs/75): a write that does not fit is a picture
// left half done, and whoever asked for it has to know.
class FileSink : public hal::IScreenshotSink {
 public:
  FileSink(hal::IStorage* storage, hal::FileSlot& slot) : storage_(storage), slot_(slot) {}
  bool write(const uint8_t* data, uint32_t len) override {
    if (storage_ == nullptr) return false;
    if (storage_->write(slot_, data, static_cast<int32_t>(len)) != static_cast<int32_t>(len)) return false;
    wrote_ += len;
    return true;
  }
  uint32_t wrote() const { return wrote_; }

 private:
  hal::IStorage* storage_;
  hal::FileSlot& slot_;
  uint32_t wrote_ = 0;
};

// **The name of the file**: `.png` when the path says nothing, and nothing else, because a picture of the phone is a PNG
// and a file with the extension of one format and the bytes of another is worse than no file (docs/70).
bool the_target(const char* path, char* out, size_t cap, const char*& code, const char*& reason) {
  const char* slash = strrchr(path, '/');
  const char* name = (slash != nullptr) ? slash + 1 : path;
  const char* dot = strrchr(name, '.');
  if (dot == nullptr || dot[1] == '\0') {
    const int wrote = snprintf(out, cap, "%s.png", path);
    if (wrote <= 0 || static_cast<size_t>(wrote) >= cap) {
      code = "E_INVAL";
      reason = "that path is too long";
      return false;
    }
    return true;
  }
  char format[8] = {0};
  snprintf(format, sizeof(format), "%s", dot + 1);
  for (char* at = format; *at != '\0'; ++at) {
    if (*at >= 'A' && *at <= 'Z') *at = static_cast<char>(*at - 'A' + 'a');
  }
  if (strcmp(format, "png") != 0) {
    code = "E_INVAL";
    reason = "a picture of the phone goes out as .png";
    return false;
  }
  snprintf(out, cap, "%s", path);
  return true;
}

// **The picture of the screen of the phone at `path`**: the number of bytes written and the name the file has —with the
// extension that was added—, and the two texts are the reason when it returns false (docs/30, docs/70).
bool save_the_screen(const char* path, char* written, size_t cap, uint32_t& bytes, const char*& code,
                     const char*& reason) {
  bytes = 0;
  code = "E_IO";
  reason = "";
  if (written != nullptr && cap > 0) written[0] = '\0';
  if (g_access == nullptr) {
    code = "E_UNSUPPORTED";
    reason = "this board is not a phone";
    return false;
  }
  if (path == nullptr || path[0] == '\0') {
    code = "E_INVAL";
    reason = "a picture needs a path";
    return false;
  }
  char target[128];
  if (!the_target(path, target, sizeof(target), code, reason)) return false;
  // **And the path is an app's** (26/12/2026, found in the review the agent mode asked for): the picture used to land
  // wherever `vfs::resolve` found the path —the flash included— because this door never asked the policy of docs/70.
  // A page writes where it could write a file and nowhere else (docs/30, docs/70).
  char allowed_place[128];
  luabind::FsError err = luabind::FsError::kOk;
  if (!write_path(target, allowed_place, sizeof(allowed_place), false, err)) {
    code = "E_INVAL";
    reason = "an app writes only inside its own ground";
    return false;
  }

  hal::IStorage* storage = nullptr;
  char rel[96];
  if (!vfs::resolve(allowed_place, storage, rel, sizeof(rel)) || storage == nullptr) {
    code = "E_INVAL";
    reason = "there is no ground at that path";
    return false;
  }
  hal::FileSlot file = {};
  if (!storage->open(rel, hal::OpenMode::kWrite, file)) {
    reason = "the file would not open for writing";
    return false;
  }
  meter::Scope scope(meter::kAccessShot);
  FileSink sink(storage, file);
  const bool gave = g_access->screenshot(sink);
  storage->close(file);
  if (!gave) {
    // **The half picture is erased** (docs/70): a file that says `.png` and is not one is worse than no file, and the
    // card would keep it for ever.
    storage->remove(rel);
    const char* why = g_access->last_error();
    reason = (why != nullptr && why[0] != '\0') ? why : "the phone did not give the screen";
    return false;
  }
  bytes = sink.wrote();
  if (written != nullptr && cap > 0) snprintf(written, cap, "%s", allowed_place);
  return true;
}

}  // namespace

bool boot(hal::IPlatform& platform) {
  g_access = platform.accessibility();
  // **A board that boots again reads the tree of the phone into a block of its own**: the one the boot before asked for
  // is given back here, because the memory the board had is not the memory it has now (docs/30, docs/75).
  if (g_tree != nullptr) {
    pal::extra_memory().release(g_tree);
    g_tree = nullptr;
    g_tree_room = 0;
  }
  luabind::AccessOps ops = {};
  if (g_access != nullptr) {
    ops.available = &available;
    ops.caps = &caps;
    ops.screenshot = &save_the_screen;
    ops.ask = &ask;
    ops.last_error = &last_error;
    ops.tree = &the_tree;
    ops.act = &an_action;
    ops.global = &a_global_action;
  }
  luabind::set_access_ops(ops);
  return g_access != nullptr;
}

bool available() { return g_access != nullptr; }

}  // namespace accessibility
}  // namespace kernel
