# **The APK of the phone built by PlatformIO** (26/12/2026, the owner: *«es possible fer una entrada al projecte
# platformio perqué compili l'apk d'arduino? com es fa amb l'emulador»*): `pio run -e android-apk` runs the gradle
# command docs/85 gives by hand, with the same name of the artifact and the same paths.
#
# **The emulator's environment is a program of this machine and this one is not**: the APK is gradle's and the NDK's
# work, so the environment has no sources and one target —`targets = apk` in platformio.ini— and what the script adds
# is that target. Nothing of `src/` is compiled and no disk is assembled here: `make_assets.py` is gradle's own task.
Import("env")

import os
import subprocess

# **Gradle 8.11.1 needs a JDK that has `javac` between 17 and 21**, and the one this machine has by default is 25
# (docs/85): `JAVA_HOME` says which one when the person knows, and when it does not, 21 is what is looked for.
# **And a JDK unpacked in the home counts too** (28/12/2026): the 21 of the distribution was a JRE without `javac`, and a
# 21 downloaded beside the SDK (`~/jdk-21-openjdk-amd64`) needs no root to be installed and no line of the shell to be
# remembered — the build finds it the same way (docs/86).
def the_java_home():
    given = os.environ.get("JAVA_HOME")
    if given and os.path.exists(os.path.join(given, "bin", "javac")):
        return given
    for name in ("java-21-openjdk-amd64", "java-21-openjdk", "java-17-openjdk-amd64", "java-17-openjdk",
                 "jdk-21-openjdk-amd64", "jdk-17-openjdk-amd64"):
        for base in ("/usr/lib/jvm", "/opt/java", "/opt/jdk", os.path.expanduser("~")):
            place = os.path.join(base, name)
            if os.path.exists(os.path.join(place, "bin", "javac")):
                return place
    return None


def build_apk(target, source, env):
    root = env.subst("$PROJECT_DIR")
    where = os.path.join(root, "android")
    if not os.path.isdir(os.path.join(root, "build", "android", "SDL2")):
        print("android-apk: there is no build/android/SDL2: run tools/android/sdl2.sh first (docs/85)")
        return 1
    child = dict(os.environ)
    home = the_java_home()
    if home is not None:
        child["JAVA_HOME"] = home
        child["PATH"] = os.path.join(home, "bin") + os.pathsep + child.get("PATH", "")
    print("android-apk: JAVA_HOME=%s" % child.get("JAVA_HOME", "(the one of the machine)"))
    result = subprocess.run(["./gradlew", "assembleDebug", "--no-daemon", "--console=plain"], cwd=where, env=child)
    if result.returncode != 0:
        print("android-apk: gradle said no (%d)" % result.returncode)
        return result.returncode
    apk = os.path.join(where, "app", "build", "outputs", "apk", "debug", "app-debug.apk")
    print("android-apk: %s (%d bytes)" % (apk, os.path.getsize(apk) if os.path.exists(apk) else 0))
    return 0


env.AddCustomTarget(
    name="apk",
    dependencies=None,
    actions=[build_apk],
    title="Android APK",
    description="gradle assembleDebug of android/ — the emulator as an APK for the phone (docs/85)",
    always_build=True,
)
