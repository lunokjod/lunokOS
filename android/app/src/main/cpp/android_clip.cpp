// **The clipboard of the phone for the `android-device` model** (26/12/2026, the owner: *«La placa android disposa del
// portapers d'android (has d'implementar poder rebre cadenes de text del portapers d'android al buffer que tingui
// cursor de lunokOS ("pegar" de tota la vida) … Aixó només ha d'estar actiu a la compilació d'android»*).
//
// The Java side (`HostClipboard`) reads the `ClipboardManager` of the phone on its main thread and gives the words as a
// string; this file copies them into the buffer the caller gave, cut at its ceiling, and answers how many bytes were
// written (docs/50, docs/85).
#include <jni.h>

#include <string.h>

#include "emu/hostclip.h"

namespace {

JavaVM* g_vm = nullptr;
jclass g_class = nullptr;
jmethodID g_text = nullptr;

JNIEnv* current_env() {
  if (g_vm == nullptr) return nullptr;
  JNIEnv* env = nullptr;
  if (g_vm->GetEnv(reinterpret_cast<void**>(&env), JNI_VERSION_1_6) != JNI_OK) return nullptr;
  return env;
}

uint32_t bridge_text(char* out, uint32_t cap) {
  JNIEnv* env = current_env();
  if (env == nullptr || g_text == nullptr || out == nullptr || cap == 0) return 0;
  out[0] = '\0';
  jstring words = static_cast<jstring>(env->CallStaticObjectMethod(g_class, g_text));
  if (env->ExceptionCheck()) {
    env->ExceptionClear();
    return 0;
  }
  if (words == nullptr) return 0;
  const char* utf = env->GetStringUTFChars(words, nullptr);
  if (utf == nullptr) {
    env->DeleteLocalRef(words);
    return 0;
  }
  const size_t len = strlen(utf);
  const uint32_t keep = (len < static_cast<size_t>(cap - 1)) ? static_cast<uint32_t>(len) : (cap - 1);
  memcpy(out, utf, keep);
  out[keep] = '\0';
  env->ReleaseStringUTFChars(words, utf);
  env->DeleteLocalRef(words);
  return keep;
}

}  // namespace

// **What the kernel asks the phone about its clipboard**: the class and its one method, taken once from a thread that
// has a JVM —the thread of the kernel has none of its own— (docs/85).
extern "C" JNIEXPORT void JNICALL Java_org_lunokos_emulator_MainActivity_nativeClipboardInit(
    JNIEnv* env, jobject thiz) {
  (void)thiz;
  JavaVM* vm = nullptr;
  if (env->GetJavaVM(&vm) != JNI_OK) return;
  jclass local = env->FindClass("org/lunokos/emulator/HostClipboard");
  if (local == nullptr) return;
  jclass global = static_cast<jclass>(env->NewGlobalRef(local));
  env->DeleteLocalRef(local);
  if (global == nullptr) return;
  g_vm = vm;
  g_class = global;
  g_text = env->GetStaticMethodID(g_class, "text", "()Ljava/lang/String;");
  emu::ClipBridge bridge;
  bridge.text = &bridge_text;
  emu::set_clip_bridge(bridge);
}
