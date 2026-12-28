// **The accessibility service of the phone for the `android-device` model** (26/12/2026, the owner: *«pots implementar
// AccessibilityService.takeScreenshot() accesible a Lua ?»*).
//
// The Java side (`HostAccessibility`) is the `AccessibilityService` that Android binds when the person turns it on, and
// it is the only door to the screen of the whole device. The kernel asks for a picture and Java answers with the bytes of
// a PNG: this file copies them into the sink the kernel gave, **a piece at a time**, because a screen of a phone is a
// megabyte or two and the board that this emulator stands in for has a hundred and sixty kilobytes of memory
// (docs/50, docs/85).
#include <jni.h>

#include <string.h>

#include "emu/hostaccess.h"

namespace {

JavaVM* g_vm = nullptr;
jclass g_class = nullptr;
jmethodID g_is_on = nullptr;
jmethodID g_bound = nullptr;
jmethodID g_can_shot = nullptr;
jmethodID g_shot = nullptr;
jmethodID g_open = nullptr;
jmethodID g_tree = nullptr;
jmethodID g_act = nullptr;
jmethodID g_global = nullptr;

JNIEnv* current_env() {
  if (g_vm == nullptr) return nullptr;
  JNIEnv* env = nullptr;
  if (g_vm->GetEnv(reinterpret_cast<void**>(&env), JNI_VERSION_1_6) != JNI_OK) return nullptr;
  return env;
}

// **How much of the picture crosses into this board at a time**: the bytes live in the heap of Java —a block of the phone
// and not of this board— and they are copied here in pieces of four kilobytes.
const jsize kPiece = 4096;

bool bridge_enabled() {
  JNIEnv* env = current_env();
  if (env == nullptr || g_is_on == nullptr) return false;
  const jboolean on = env->CallStaticBooleanMethod(g_class, g_is_on);
  if (env->ExceptionCheck()) {
    env->ExceptionClear();
    return false;
  }
  return on == JNI_TRUE;
}

bool bridge_can_shot() {
  JNIEnv* env = current_env();
  if (env == nullptr || g_can_shot == nullptr) return false;
  const jboolean on = env->CallStaticBooleanMethod(g_class, g_can_shot);
  if (env->ExceptionCheck()) {
    env->ExceptionClear();
    return false;
  }
  return on == JNI_TRUE;
}

// **Whether Android has the service bound** (27/12/2026): the switch of the settings may say «on» and the system have it
// in its list of crashed services, and then every door of the phone answers nothing (docs/85, docs/86).
bool bridge_bound() {
  JNIEnv* env = current_env();
  if (env == nullptr || g_bound == nullptr) return false;
  const jboolean on = env->CallStaticBooleanMethod(g_class, g_bound);
  if (env->ExceptionCheck()) {
    env->ExceptionClear();
    return false;
  }
  return on == JNI_TRUE;
}

// **A picture of the screen of the phone**, straight into the sink: the phone compresses it as a PNG and the bytes are
// given to whoever asked while they are still the block of Java (docs/85).
bool bridge_screenshot(hal::IScreenshotSink& sink) {
  JNIEnv* env = current_env();
  if (env == nullptr || g_shot == nullptr) return false;
  jbyteArray png = static_cast<jbyteArray>(env->CallStaticObjectMethod(g_class, g_shot));
  if (env->ExceptionCheck()) {
    env->ExceptionClear();
    return false;
  }
  if (png == nullptr) return false;
  const jsize bytes = env->GetArrayLength(png);
  if (bytes <= 0) {
    env->DeleteLocalRef(png);
    return false;
  }
  uint8_t piece[kPiece];
  bool ok = true;
  for (jsize at = 0; at < bytes && ok; at += kPiece) {
    const jsize take = (bytes - at < kPiece) ? (bytes - at) : kPiece;
    env->GetByteArrayRegion(png, at, take, reinterpret_cast<jbyte*>(piece));
    ok = sink.write(piece, static_cast<uint32_t>(take));
  }
  env->DeleteLocalRef(png);
  return ok;
}

// **The switch of Android** where the person turns the service on (docs/85).
bool bridge_ask() {
  JNIEnv* env = current_env();
  if (env == nullptr || g_open == nullptr) return false;
  const jboolean ok = env->CallStaticBooleanMethod(g_class, g_open);
  if (env->ExceptionCheck()) {
    env->ExceptionClear();
    return false;
  }
  return ok == JNI_TRUE;
}

// **The tree of the window in front of the phone** (27/12/2026): the text the service of Java writes into `out`, and how
// many bytes; zero when the phone gave none or when it does not fit in the room the kernel has (docs/50, docs/85).
uint32_t bridge_tree(char* out, uint32_t cap) {
  JNIEnv* env = current_env();
  if (env == nullptr || g_tree == nullptr || out == nullptr || cap == 0) return 0;
  jbyteArray text = static_cast<jbyteArray>(env->CallStaticObjectMethod(g_class, g_tree));
  if (env->ExceptionCheck()) {
    env->ExceptionClear();
    return 0;
  }
  if (text == nullptr) return 0;
  const jsize bytes = env->GetArrayLength(text);
  if (bytes <= 0 || static_cast<uint32_t>(bytes) > cap) {
    env->DeleteLocalRef(text);
    return 0;
  }
  env->GetByteArrayRegion(text, 0, bytes, reinterpret_cast<jbyte*>(out));
  env->DeleteLocalRef(text);
  return static_cast<uint32_t>(bytes);
}

// **An action on a control of the phone**: the words go as the bytes of the glass and not as a string of Java, because
// the glass is Latin-1 and a string that is not Modified UTF-8 aborts the app; `HostAccessibility` reads them as
// Latin-1 (docs/85).
bool bridge_act(uint32_t id, hal::AccessAction what, const char* text) {
  JNIEnv* env = current_env();
  if (env == nullptr || g_act == nullptr) return false;
  jbyteArray words = nullptr;
  if (text != nullptr) {
    const jsize len = static_cast<jsize>(strlen(text));
    words = env->NewByteArray(len);
    if (words != nullptr && len > 0) env->SetByteArrayRegion(words, 0, len, reinterpret_cast<const jbyte*>(text));
  }
  const jboolean ok = env->CallStaticBooleanMethod(g_class, g_act, static_cast<jint>(id), static_cast<jint>(what),
                                                   words);
  if (words != nullptr) env->DeleteLocalRef(words);
  if (env->ExceptionCheck()) {
    env->ExceptionClear();
    return false;
  }
  return ok == JNI_TRUE;
}

bool bridge_global(hal::AccessGlobal what) {
  JNIEnv* env = current_env();
  if (env == nullptr || g_global == nullptr) return false;
  const jboolean ok = env->CallStaticBooleanMethod(g_class, g_global, static_cast<jint>(what));
  if (env->ExceptionCheck()) {
    env->ExceptionClear();
    return false;
  }
  return ok == JNI_TRUE;
}

}  // namespace

// **What the kernel asks the phone about its screen**: the class and the four methods, taken once from a thread that has
// a JVM —the thread of the kernel has none of its own— (docs/85).
extern "C" JNIEXPORT void JNICALL Java_org_lunokos_emulator_MainActivity_nativeAccessibilityInit(
    JNIEnv* env, jobject thiz) {
  (void)thiz;
  JavaVM* vm = nullptr;
  if (env->GetJavaVM(&vm) != JNI_OK) return;
  jclass local = env->FindClass("org/lunokos/emulator/HostAccessibility");
  if (local == nullptr) return;
  jclass global = static_cast<jclass>(env->NewGlobalRef(local));
  env->DeleteLocalRef(local);
  if (global == nullptr) return;
  g_vm = vm;
  g_class = global;
  g_is_on = env->GetStaticMethodID(g_class, "isOn", "()Z");
  g_bound = env->GetStaticMethodID(g_class, "bound", "()Z");
  g_can_shot = env->GetStaticMethodID(g_class, "canShot", "()Z");
  g_shot = env->GetStaticMethodID(g_class, "screenshot", "()[B");
  g_open = env->GetStaticMethodID(g_class, "openSettings", "()Z");
  g_tree = env->GetStaticMethodID(g_class, "tree", "()[B");
  g_act = env->GetStaticMethodID(g_class, "act", "(II[B)Z");
  g_global = env->GetStaticMethodID(g_class, "global", "(I)Z");
  emu::AccessBridge bridge;
  bridge.enabled = &bridge_enabled;
  bridge.bound = &bridge_bound;
  bridge.can_shot = &bridge_can_shot;
  bridge.screenshot = &bridge_screenshot;
  bridge.ask = &bridge_ask;
  bridge.tree = &bridge_tree;
  bridge.act = &bridge_act;
  bridge.global = &bridge_global;
  emu::set_access_bridge(bridge);
}
