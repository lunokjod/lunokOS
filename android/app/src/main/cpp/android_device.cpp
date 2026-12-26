// The bridge between the Android app and the emulator: the battery of the phone, read by the Java
// side (`BatteryManager`) and handed to `emu::set_device_battery`, which is the cell of the
// `android-device` model, and the back gesture of the system, which is the key under the glass
// (docs/85).
#include <jni.h>
#include <stdint.h>

#include "emu/hostback.h"
#include "emu/hostbattery.h"

extern "C" JNIEXPORT void JNICALL Java_org_lunokos_emulator_MainActivity_nativeBattery(
    JNIEnv* env, jobject thiz, jint percent, jboolean charging, jboolean full, jboolean on_cable, jint mv,
    jint ma, jint temp_c10, jint plugged) {
  (void)env;
  (void)thiz;
  emu::DeviceBattery battery;
  battery.present = true;
  battery.percent = (percent < 0) ? 0 : ((percent > 100) ? 100 : static_cast<int>(percent));
  battery.charging = (charging == JNI_TRUE);
  battery.full = (full == JNI_TRUE);
  battery.on_cable = (on_cable == JNI_TRUE);
  battery.plugged = static_cast<int>(plugged);
  battery.mv = static_cast<int>(mv);
  // **`Integer.MIN_VALUE` is «the device did not answer the current»**: a zero is a measurement and
  // an absence is not, and the page must not print 0 mA for a property this phone does not have
  // (docs/85).
  battery.current_known = (static_cast<int>(ma) != INT32_MIN);
  battery.ma = battery.current_known ? static_cast<int>(ma) : 0;
  battery.temp_c10 = static_cast<int>(temp_c10);
  emu::set_device_battery(battery);
}

extern "C" JNIEXPORT void JNICALL Java_org_lunokos_emulator_MainActivity_nativeBack(JNIEnv* env,
                                                                                   jobject thiz) {
  (void)env;
  (void)thiz;
  emu::ask_the_back();
}
