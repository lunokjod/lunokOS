// **The launcher of the phone for the `android-device` model** (26/12/2026, the owner: *«add a HOME intent to the
// android board. To be able to act as a launcher, list apps, run them...»*).
//
// The other direction of `android_gps.cpp`: here the kernel asks and Java answers —`HostLauncher.apps()`,
// `HostLauncher.icon(id)`, `HostLauncher.run(id)`, `isHome()`, `home()` and `askHome()`— through the class and the
// methods taken once from a thread that has a JVM (docs/50, docs/85).
#include <jni.h>

#include <string.h>

#include "emu/hostlauncher.h"

namespace {

JavaVM* g_vm = nullptr;
jclass g_class = nullptr;
jmethodID g_apps = nullptr;
jmethodID g_icon = nullptr;
jmethodID g_run = nullptr;
jmethodID g_is_home = nullptr;
jmethodID g_home = nullptr;
jmethodID g_ask_home = nullptr;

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

// **`packageName<TAB>label`** is what Java gives and what a record of this board carries in two fields.
void split_a_record(const char* line, hal::LauncherApp& out) {
  const char* tab = (line != nullptr) ? strchr(line, '\t') : nullptr;
  if (tab == nullptr) {
    copy_into(out.id, sizeof(out.id), line);
    copy_into(out.label, sizeof(out.label), line);
    return;
  }
  char id[64];
  const size_t id_len = static_cast<size_t>(tab - line);
  const size_t keep = (id_len < sizeof(id) - 1) ? id_len : sizeof(id) - 1;
  memcpy(id, line, keep);
  id[keep] = '\0';
  copy_into(out.id, sizeof(out.id), id);
  copy_into(out.label, sizeof(out.label), tab + 1);
}

int bridge_list(hal::LauncherApp* out, int cap) {
  JNIEnv* env = current_env();
  if (env == nullptr || g_apps == nullptr) return 0;
  jobjectArray found = static_cast<jobjectArray>(env->CallStaticObjectMethod(g_class, g_apps));
  if (env->ExceptionCheck()) {
    env->ExceptionClear();
    return 0;
  }
  if (found == nullptr) return 0;
  const jsize count = env->GetArrayLength(found);
  int made = 0;
  for (jsize i = 0; i < count; ++i) {
    jstring one = static_cast<jstring>(env->GetObjectArrayElement(found, i));
    if (one != nullptr) {
      if (out != nullptr && made < cap) {
        const char* utf = env->GetStringUTFChars(one, nullptr);
        if (utf != nullptr) {
          split_a_record(utf, out[made]);
          env->ReleaseStringUTFChars(one, utf);
          ++made;
        }
      }
      env->DeleteLocalRef(one);
    }
  }
  env->DeleteLocalRef(found);
  // **`cap` zero is the question of how many there are**: the list is read whole from Java and the count is the answer.
  return (out == nullptr || cap <= 0) ? static_cast<int>(count) : made;
}

// **The picture of an app of the phone**: Java rasterises its icon and hands over a PNG, which is copied into the block
// the caller gave —and with `cap` zero only how many bytes it has is answered— (docs/50, docs/85).
int bridge_icon(const char* id, uint8_t* out, int cap) {
  JNIEnv* env = current_env();
  if (env == nullptr || g_icon == nullptr || id == nullptr || id[0] == '\0') return 0;
  jstring name = env->NewStringUTF(id);
  if (name == nullptr) return 0;
  jbyteArray png = static_cast<jbyteArray>(env->CallStaticObjectMethod(g_class, g_icon, name));
  env->DeleteLocalRef(name);
  if (env->ExceptionCheck()) {
    env->ExceptionClear();
    return 0;
  }
  if (png == nullptr) return 0;
  const jsize bytes = env->GetArrayLength(png);
  if (out != nullptr && cap > 0) {
    const jsize keep = (bytes < cap) ? bytes : static_cast<jsize>(cap);
    env->GetByteArrayRegion(png, 0, keep, reinterpret_cast<jbyte*>(out));
  }
  env->DeleteLocalRef(png);
  return static_cast<int>(bytes);
}

bool bridge_launch(const char* id) {
  JNIEnv* env = current_env();
  if (env == nullptr || g_run == nullptr || id == nullptr) return false;
  jstring name = env->NewStringUTF(id);
  if (name == nullptr) return false;
  const jboolean ok = env->CallStaticBooleanMethod(g_class, g_run, name);
  const bool failed = env->ExceptionCheck();
  if (failed) env->ExceptionClear();
  env->DeleteLocalRef(name);
  return !failed && ok == JNI_TRUE;
}

bool bridge_is_home() {
  JNIEnv* env = current_env();
  if (env == nullptr || g_is_home == nullptr) return false;
  const jboolean ok = env->CallStaticBooleanMethod(g_class, g_is_home);
  if (env->ExceptionCheck()) {
    env->ExceptionClear();
    return false;
  }
  return ok == JNI_TRUE;
}

bool bridge_home() {
  JNIEnv* env = current_env();
  if (env == nullptr || g_home == nullptr) return false;
  const jboolean ok = env->CallStaticBooleanMethod(g_class, g_home);
  if (env->ExceptionCheck()) {
    env->ExceptionClear();
    return false;
  }
  return ok == JNI_TRUE;
}

bool bridge_ask_home() {
  JNIEnv* env = current_env();
  if (env == nullptr || g_ask_home == nullptr) return false;
  const jboolean ok = env->CallStaticBooleanMethod(g_class, g_ask_home);
  if (env->ExceptionCheck()) {
    env->ExceptionClear();
    return false;
  }
  return ok == JNI_TRUE;
}

}  // namespace

extern "C" JNIEXPORT void JNICALL Java_org_lunokos_emulator_MainActivity_nativeLauncherInit(
    JNIEnv* env, jobject thiz) {
  (void)thiz;
  JavaVM* vm = nullptr;
  if (env->GetJavaVM(&vm) != JNI_OK) return;
  jclass local = env->FindClass("org/lunokos/emulator/HostLauncher");
  if (local == nullptr) return;
  jclass global = static_cast<jclass>(env->NewGlobalRef(local));
  env->DeleteLocalRef(local);
  if (global == nullptr) return;
  g_vm = vm;
  g_class = global;
  g_apps = env->GetStaticMethodID(g_class, "apps", "()[Ljava/lang/String;");
  g_icon = env->GetStaticMethodID(g_class, "icon", "(Ljava/lang/String;)[B");
  g_run = env->GetStaticMethodID(g_class, "run", "(Ljava/lang/String;)Z");
  g_is_home = env->GetStaticMethodID(g_class, "isHome", "()Z");
  g_home = env->GetStaticMethodID(g_class, "home", "()Z");
  g_ask_home = env->GetStaticMethodID(g_class, "askHome", "()Z");
  emu::LauncherBridge bridge;
  bridge.list = &bridge_list;
  bridge.icon = &bridge_icon;
  bridge.launch = &bridge_launch;
  bridge.is_home = &bridge_is_home;
  bridge.home = &bridge_home;
  bridge.ask_home = &bridge_ask_home;
  emu::set_launcher_bridge(bridge);
}
