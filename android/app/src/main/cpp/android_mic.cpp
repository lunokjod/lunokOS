// **The microphone of the phone for the `android-device` model** (27/12/2026, the owner: *«Capturar audio amb el botó
// del micròfon. Un cop tinguis l'audio (mono) l'envíes a deepseek»*).
//
// The Java side (`HostAudio`) records with an `AudioRecord` on a thread of its own and keeps the samples; this file
// hands them to the HAL as signed sixteen-bit samples, which is what the kernel packs into the WAV that travels to the
// speech service (docs/50, docs/85, docs/86).
#include <jni.h>

#include <string.h>

#include "emu/hostmic.h"

namespace {

JavaVM* g_vm = nullptr;
jclass g_class = nullptr;
jmethodID g_allowed = nullptr;
jmethodID g_opus = nullptr;
jmethodID g_start = nullptr;
jmethodID g_read = nullptr;
jmethodID g_stop = nullptr;
// **The array one call fills**: a quarter of a second of sound at sixteen thousand hertz, which is more than a turn of the page
// ever has waiting and small enough that asking for it costs nothing (docs/85).
const uint32_t kMostFrames = 4000;

JNIEnv* current_env() {
  if (g_vm == nullptr) return nullptr;
  JNIEnv* env = nullptr;
  if (g_vm->GetEnv(reinterpret_cast<void**>(&env), JNI_VERSION_1_6) != JNI_OK) return nullptr;
  return env;
}

bool bridge_allowed() {
  JNIEnv* env = current_env();
  if (env == nullptr || g_allowed == nullptr) return false;
  const jboolean ok = env->CallStaticBooleanMethod(g_class, g_allowed);
  if (env->ExceptionCheck()) {
    env->ExceptionClear();
    return false;
  }
  return ok == JNI_TRUE;
}

// **Whether this phone records Ogg Opus**: Android 10 and on do, with the `MediaRecorder` of `HostAudio` (docs/85, docs/86).
bool bridge_opus() {
  JNIEnv* env = current_env();
  if (env == nullptr || g_opus == nullptr) return false;
  const jboolean ok = env->CallStaticBooleanMethod(g_class, g_opus);
  if (env->ExceptionCheck()) {
    env->ExceptionClear();
    return false;
  }
  return ok == JNI_TRUE;
}

bool bridge_start(int hz) {
  JNIEnv* env = current_env();
  if (env == nullptr || g_start == nullptr) return false;
  const jboolean ok = env->CallStaticBooleanMethod(g_class, g_start, static_cast<jint>(hz),
                                                   static_cast<jint>(hz * 2 * 15));
  if (env->ExceptionCheck()) {
    env->ExceptionClear();
    return false;
  }
  return ok == JNI_TRUE;
}

uint32_t bridge_read(int16_t* out, uint32_t frames) {
  JNIEnv* env = current_env();
  if (env == nullptr || g_read == nullptr || out == nullptr || frames == 0) return 0;
  const uint32_t want = (frames < kMostFrames) ? frames : kMostFrames;
  // **The array is of this call** (28/12/2026): a local reference kept in a static is only alive while the frame that
  // made it, and the frame of this thread is the thread (docs/85).
  jbyteArray piece = env->NewByteArray(static_cast<jsize>(kMostFrames * 2));
  if (piece == nullptr) return 0;
  const jint got = env->CallStaticIntMethod(g_class, g_read, piece);
  if (env->ExceptionCheck()) {
    env->ExceptionClear();
    env->DeleteLocalRef(piece);
    return 0;
  }
  if (got <= 0) {
    env->DeleteLocalRef(piece);
    return 0;
  }
  const uint32_t keep = (static_cast<uint32_t>(got) < want * 2) ? static_cast<uint32_t>(got) : (want * 2);
  env->GetByteArrayRegion(piece, 0, static_cast<jsize>(keep), reinterpret_cast<jbyte*>(out));
  env->DeleteLocalRef(piece);
  return keep / 2;
}

// **The Ogg file of a recording already closed**: everything the phone wrote is asked for in one array and copied into
// the block of the kernel (docs/85, docs/86).
uint32_t bridge_file(void* out, uint32_t room) {
  JNIEnv* env = current_env();
  if (env == nullptr || g_read == nullptr || out == nullptr || room == 0) return 0;
  jbyteArray piece = env->NewByteArray(static_cast<jsize>(room));
  if (piece == nullptr) return 0;
  const jint got = env->CallStaticIntMethod(g_class, g_read, piece);
  uint32_t keep = 0;
  if (got > 0) {
    keep = (static_cast<uint32_t>(got) < room) ? static_cast<uint32_t>(got) : room;
    env->GetByteArrayRegion(piece, 0, static_cast<jsize>(keep), reinterpret_cast<jbyte*>(out));
  }
  env->DeleteLocalRef(piece);
  if (env->ExceptionCheck()) {
    env->ExceptionClear();
    return 0;
  }
  return keep;
}

void bridge_stop() {
  JNIEnv* env = current_env();
  if (env == nullptr || g_stop == nullptr) return;
  env->CallStaticVoidMethod(g_class, g_stop);
  if (env->ExceptionCheck()) env->ExceptionClear();
}

}  // namespace

// **What the kernel asks the phone about its microphone**: the class and its five methods —the container it records and
// the four calls of the recorder—, taken once from a thread that has a JVM (docs/85).
extern "C" JNIEXPORT void JNICALL Java_org_lunokos_emulator_MainActivity_nativeMicInit(JNIEnv* env, jobject thiz) {
  (void)thiz;
  JavaVM* vm = nullptr;
  if (env->GetJavaVM(&vm) != JNI_OK) return;
  jclass local = env->FindClass("org/lunokos/emulator/HostAudio");
  if (local == nullptr) return;
  jclass global = static_cast<jclass>(env->NewGlobalRef(local));
  env->DeleteLocalRef(local);
  if (global == nullptr) return;
  g_vm = vm;
  g_class = global;
  g_allowed = env->GetStaticMethodID(g_class, "allowed", "()Z");
  g_opus = env->GetStaticMethodID(g_class, "usesOgg", "()Z");
  g_start = env->GetStaticMethodID(g_class, "start", "(II)Z");
  g_read = env->GetStaticMethodID(g_class, "read", "([B)I");
  g_stop = env->GetStaticMethodID(g_class, "stop", "()V");
  if (g_allowed == nullptr || g_opus == nullptr || g_start == nullptr || g_read == nullptr || g_stop == nullptr) {
    env->ExceptionClear();
    return;
  }
  emu::MicBridge bridge;
  bridge.allowed = &bridge_allowed;
  bridge.opus = &bridge_opus;
  bridge.start = &bridge_start;
  bridge.read = &bridge_read;
  bridge.file = &bridge_file;
  bridge.stop = &bridge_stop;
  emu::set_mic_bridge(bridge);
}
