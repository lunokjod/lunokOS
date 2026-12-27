// **The notifications of the phone for the `android-device` model** (26/12/2026, the owner: *«the app has to read every
// notification; I think it was a NotificationListenerService, implement it in the android board»*).
//
// `NotificationListenerService` is the only door Android opens to the notifications of the whole phone, and the Java
// side (`HostNotifications`) is the one that holds it: every notification it sees posted or removed crosses here and
// waits in the queue of the emulator, which the kernel reads as a device of the board (docs/50, docs/85). The other
// direction is the shade: the kernel asks and Java answers —what the phone has now and the switch of the system— with
// the class and the methods taken once from a thread that has a JVM, like the launcher of the phone.
#include <jni.h>

#include <stdlib.h>

#include "emu/hostnotifications.h"

namespace {

JavaVM* g_vm = nullptr;
jclass g_class = nullptr;
jmethodID g_active = nullptr;
jmethodID g_open = nullptr;

JNIEnv* current_env() {
  if (g_vm == nullptr) return nullptr;
  JNIEnv* env = nullptr;
  if (g_vm->GetEnv(reinterpret_cast<void**>(&env), JNI_VERSION_1_6) != JNI_OK) return nullptr;
  return env;
}

void copy_into(char* out, size_t cap, const char* text) {
  if (out == nullptr || cap == 0) return;
  if (text == nullptr) {
    out[0] = '\0';
    return;
  }
  size_t i = 0;
  for (; text[i] != '\0' && i + 1 < cap; ++i) out[i] = text[i];
  out[i] = '\0';
}

// **The words of one notification in the flat answer of `HostNotifications.active()`** (26/12/2026): the name of the
// app, its package, the title, the short text, the moment it was posted, the whole body, the lines of an inbox, the
// subtext, the channel, the category, the actions, the group, the badge, the progress, the most of the progress, the
// colour, the importance and the flags. The same order on both sides and in one place, so a field added to the record is
// a line here and a word in Java and nothing else (docs/85).
const int kFields = 18;

// **One field of the flat array**, taken as a string of the JVM and given back when the record is filled.
struct Field {
  jstring text = nullptr;
  const char* utf = "";
  bool owned = false;
};

void take_field(JNIEnv* env, jobjectArray found, jsize at, Field& out) {
  out.text = static_cast<jstring>(env->GetObjectArrayElement(found, at));
  if (out.text == nullptr) return;
  const char* utf = env->GetStringUTFChars(out.text, nullptr);
  if (utf != nullptr) {
    out.utf = utf;
    out.owned = true;
  }
}

void give_field(JNIEnv* env, Field& one) {
  if (one.text == nullptr) return;
  if (one.owned) env->ReleaseStringUTFChars(one.text, one.utf);
  env->DeleteLocalRef(one.text);
  one.text = nullptr;
  one.utf = "";
  one.owned = false;
}

// **A record out of its `kFields` words**, starting at `at` of the flat array.
void read_fields(JNIEnv* env, jobjectArray found, jsize at, hal::Notification& one) {
  Field f[kFields];
  for (int i = 0; i < kFields; ++i) take_field(env, found, at + i, f[i]);
  copy_into(one.label, sizeof(one.label), f[0].utf);
  copy_into(one.app, sizeof(one.app), f[1].utf);
  copy_into(one.title, sizeof(one.title), f[2].utf);
  copy_into(one.text, sizeof(one.text), f[3].utf);
  one.when_ms = static_cast<int64_t>(strtoll(f[4].utf, nullptr, 10));
  copy_into(one.big_text, sizeof(one.big_text), f[5].utf);
  copy_into(one.lines, sizeof(one.lines), f[6].utf);
  copy_into(one.subtext, sizeof(one.subtext), f[7].utf);
  copy_into(one.channel, sizeof(one.channel), f[8].utf);
  copy_into(one.category, sizeof(one.category), f[9].utf);
  copy_into(one.actions, sizeof(one.actions), f[10].utf);
  copy_into(one.group, sizeof(one.group), f[11].utf);
  one.number = static_cast<int32_t>(strtol(f[12].utf, nullptr, 10));
  one.progress = static_cast<int32_t>(strtol(f[13].utf, nullptr, 10));
  one.progress_max = static_cast<int32_t>(strtol(f[14].utf, nullptr, 10));
  one.color = static_cast<int32_t>(strtol(f[15].utf, nullptr, 10));
  one.importance = static_cast<int8_t>(strtol(f[16].utf, nullptr, 10));
  one.flags = static_cast<uint8_t>(strtol(f[17].utf, nullptr, 10));
  one.removed = false;
  for (int i = 0; i < kFields; ++i) give_field(env, f[i]);
}

// **The notifications the phone has right now**: the system is asked each time, because the shade is a state and not
// an event, and the answer is `kFields` words per notification, the newest first (docs/50, docs/85).
int bridge_list(hal::Notification* out, int cap) {
  JNIEnv* env = current_env();
  if (env == nullptr || g_active == nullptr) return 0;
  jobjectArray found = static_cast<jobjectArray>(env->CallStaticObjectMethod(g_class, g_active));
  if (env->ExceptionCheck()) {
    env->ExceptionClear();
    return 0;
  }
  if (found == nullptr) return 0;
  const jsize words = env->GetArrayLength(found);
  int made = 0;
  for (jsize i = 0; i + kFields <= words; i += kFields) {
    if (out != nullptr && made < cap) read_fields(env, found, i, out[made]);
    ++made;
  }
  env->DeleteLocalRef(found);
  return made;
}

// **The switch of the system** where the person grants the access to the notifications (docs/85).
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

}  // namespace

// **A notification that the phone posted or took away**, as the same `kFields` words the shade answers with: the two
// doors differ in one bit and in nothing else (docs/85).
extern "C" JNIEXPORT void JNICALL Java_org_lunokos_emulator_HostNotifications_nativePosted(
    JNIEnv* env, jclass cls, jobjectArray fields, jboolean removed) {
  (void)cls;
  if (fields == nullptr) return;
  if (env->GetArrayLength(fields) < kFields) return;
  hal::Notification one;
  read_fields(env, fields, 0, one);
  emu::post_notification(one, removed == JNI_TRUE);
}

extern "C" JNIEXPORT void JNICALL Java_org_lunokos_emulator_HostNotifications_nativeEnabled(
    JNIEnv* env, jclass cls, jboolean on) {
  (void)env;
  (void)cls;
  emu::set_notifications_enabled(on == JNI_TRUE);
}

// **What the kernel asks the phone about its notifications**: the class and the two methods, taken once from a thread
// that has a JVM —the thread of the kernel has none of its own— (docs/85).
extern "C" JNIEXPORT void JNICALL Java_org_lunokos_emulator_MainActivity_nativeNotificationsInit(
    JNIEnv* env, jobject thiz) {
  (void)thiz;
  JavaVM* vm = nullptr;
  if (env->GetJavaVM(&vm) != JNI_OK) return;
  jclass local = env->FindClass("org/lunokos/emulator/HostNotifications");
  if (local == nullptr) return;
  jclass global = static_cast<jclass>(env->NewGlobalRef(local));
  env->DeleteLocalRef(local);
  if (global == nullptr) return;
  g_vm = vm;
  g_class = global;
  g_active = env->GetStaticMethodID(g_class, "active", "()[Ljava/lang/String;");
  g_open = env->GetStaticMethodID(g_class, "openSettings", "()Z");
  emu::NotificationsBridge bridge;
  bridge.list = &bridge_list;
  bridge.ask = &bridge_ask;
  emu::set_notifications_bridge(bridge);
}
