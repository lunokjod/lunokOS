// **The notifications of the phone for the `android-device` model** (26/12/2026, the owner: *«the app has to read every
// notification; I think it was a NotificationListenerService, implement it in the android board»*).
//
// `NotificationListenerService` is the only door Android opens to the notifications of the whole phone, and the Java
// side (`HostNotifications`) is the one that holds it: every notification it sees posted or removed crosses here and
// waits in the queue of the emulator, which the kernel reads as a device of the board (docs/50, docs/85).
#include <jni.h>

#include "emu/hostnotifications.h"

namespace {

const char* text_of(JNIEnv* env, jstring text) {
  if (text == nullptr) return "";
  const char* utf = env->GetStringUTFChars(text, nullptr);
  return (utf != nullptr) ? utf : "";
}

void release(JNIEnv* env, jstring text, const char* utf) {
  if (text != nullptr && utf != nullptr) env->ReleaseStringUTFChars(text, utf);
}

}  // namespace

extern "C" JNIEXPORT void JNICALL Java_org_lunokos_emulator_HostNotifications_nativePosted(
    JNIEnv* env, jclass cls, jstring app, jstring title, jstring text) {
  (void)cls;
  const char* a = text_of(env, app);
  const char* t = text_of(env, title);
  const char* x = text_of(env, text);
  emu::post_notification(a, t, x, false);
  release(env, text, x);
  release(env, title, t);
  release(env, app, a);
}

extern "C" JNIEXPORT void JNICALL Java_org_lunokos_emulator_HostNotifications_nativeRemoved(
    JNIEnv* env, jclass cls, jstring app, jstring title, jstring text) {
  (void)cls;
  const char* a = text_of(env, app);
  const char* t = text_of(env, title);
  const char* x = text_of(env, text);
  emu::post_notification(a, t, x, true);
  release(env, text, x);
  release(env, title, t);
  release(env, app, a);
}

extern "C" JNIEXPORT void JNICALL Java_org_lunokos_emulator_HostNotifications_nativeEnabled(
    JNIEnv* env, jclass cls, jboolean on) {
  (void)env;
  (void)cls;
  emu::set_notifications_enabled(on == JNI_TRUE);
}
