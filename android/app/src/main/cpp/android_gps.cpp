// The GNSS of the phone for the `android-device` model (docs/85): the NMEA sentences that Android hands
// over through `LocationManager.addNmeaListener` arrive here from Java and wait in a buffer for the turn
// of the kernel, which feeds them to `hal::nmea` —the same parser that reads the cable of the T5S3.
#include <jni.h>

#include <atomic>
#include <mutex>
#include <string>

#include "emu/hostgps.h"

namespace {

JavaVM* g_vm = nullptr;
jclass g_class = nullptr;
jmethodID g_start = nullptr;
jmethodID g_stop = nullptr;

std::mutex g_lock;
// **What the phone has said and nobody has read**: sentences, one per line, as the driver of the board
// would find them on the wire. A cap keeps a runaway receiver from eating the phone's memory: the parser
// only ever needs the last cycle (docs/85).
std::string g_inbox;
const size_t kMostBytes = 8192;

JNIEnv* current_env() {
  if (g_vm == nullptr) return nullptr;
  JNIEnv* env = nullptr;
  if (g_vm->GetEnv(reinterpret_cast<void**>(&env), JNI_VERSION_1_6) != JNI_OK) return nullptr;
  return env;
}

}  // namespace

namespace emu {

// **The class of the phone and the machine of Java**, taken once from a thread that has both: the
// thread of the kernel is not a thread of Java and a class it looked up itself is not this app's
// (docs/85).
void android_gps_attach(void* vm, void* cls, void* start, void* stop) {
  g_vm = static_cast<JavaVM*>(vm);
  g_class = static_cast<jclass>(cls);
  g_start = static_cast<jmethodID>(start);
  g_stop = static_cast<jmethodID>(stop);
}

bool gps_start() {
  if (g_class == nullptr || g_start == nullptr) return false;
  JNIEnv* env = current_env();
  if (env == nullptr) return false;
  const jboolean ok = env->CallStaticBooleanMethod(g_class, g_start);
  if (env->ExceptionCheck()) {
    env->ExceptionClear();
    return false;
  }
  if (ok != JNI_TRUE) return false;
  std::lock_guard<std::mutex> hold(g_lock);
  g_inbox.clear();
  return true;
}

void gps_stop() {
  if (g_class == nullptr || g_stop == nullptr) return;
  JNIEnv* env = current_env();
  if (env == nullptr) return;
  env->CallStaticVoidMethod(g_class, g_stop);
  if (env->ExceptionCheck()) env->ExceptionClear();
  std::lock_guard<std::mutex> hold(g_lock);
  g_inbox.clear();
}

size_t gps_take(char* out, size_t cap) {
  if (out == nullptr || cap == 0) return 0;
  std::lock_guard<std::mutex> hold(g_lock);
  if (g_inbox.empty()) return 0;
  const size_t got = (g_inbox.size() < cap) ? g_inbox.size() : cap;
  g_inbox.copy(out, got);
  g_inbox.erase(0, got);
  return got;
}

}  // namespace emu

extern "C" JNIEXPORT void JNICALL Java_org_lunokos_emulator_HostGps_nativeNmea(JNIEnv* env, jclass cls,
                                                                             jstring sentence) {
  (void)cls;
  if (sentence == nullptr) return;
  const char* utf = env->GetStringUTFChars(sentence, nullptr);
  if (utf == nullptr) return;
  {
    std::lock_guard<std::mutex> hold(g_lock);
    if (g_inbox.size() + 1 < kMostBytes) {
      g_inbox.append(utf);
      g_inbox.push_back('\n');
    }
  }
  env->ReleaseStringUTFChars(sentence, utf);
}

extern "C" JNIEXPORT void JNICALL Java_org_lunokos_emulator_MainActivity_nativeGpsInit(JNIEnv* env,
                                                                                      jobject thiz) {
  (void)thiz;
  JavaVM* vm = nullptr;
  if (env->GetJavaVM(&vm) != JNI_OK) return;
  jclass local = env->FindClass("org/lunokos/emulator/HostGps");
  if (local == nullptr) return;
  jclass global = static_cast<jclass>(env->NewGlobalRef(local));
  env->DeleteLocalRef(local);
  if (global == nullptr) return;
  jmethodID start = env->GetStaticMethodID(global, "start", "()Z");
  jmethodID stop = env->GetStaticMethodID(global, "stop", "()V");
  if (start == nullptr || stop == nullptr) return;
  emu::android_gps_attach(vm, global, start, stop);
}
