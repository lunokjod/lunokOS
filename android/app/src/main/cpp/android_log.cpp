// The console of the system on the phone (27/12/2026, the owner: *«podem veure els logs de l'app en alguna banda?»*):
// a phone keeps no `stdout` of an app —it is the stdout of `libmain.so`, which goes to `/dev/null`— so the console of
// the kernel, the `console.print` of a page and the errors of the interpreter were written into a hole. Here the two
// descriptors are a pipe of our own and a thread of the bridge reads it and puts every line in logcat with the tag
// `lunokOS`, which is `adb logcat -s lunokOS` (docs/86).
#include <android/log.h>
#include <jni.h>

#include <pthread.h>
#include <stdio.h>
#include <unistd.h>

namespace {

const char* const kTag = "lunokOS";
// **One line of the console is not a page**: the kernel writes its lines under two kilobytes and what comes without a
// newline is cut, which is what a log of a phone wants anyway (docs/86).
const size_t kLineCap = 1536;
int g_read_end = -1;

void* read_the_console(void* arg) {
  (void)arg;
  char buffer[512];
  char line[kLineCap];
  size_t have = 0;
  for (;;) {
    const ssize_t got = ::read(g_read_end, buffer, sizeof(buffer));
    if (got <= 0) break;
    for (ssize_t i = 0; i < got; ++i) {
      const char c = buffer[i];
      if (c == '\n' || c == '\r') {
        if (have > 0) {
          line[have] = '\0';
          __android_log_write(ANDROID_LOG_INFO, kTag, line);
          have = 0;
        }
        continue;
      }
      if (have + 1 < sizeof(line)) {
        line[have++] = c;
        continue;
      }
      line[have] = '\0';
      __android_log_write(ANDROID_LOG_INFO, kTag, line);
      have = 0;
    }
  }
  return nullptr;
}

}  // namespace

extern "C" JNIEXPORT void JNICALL Java_org_lunokos_emulator_MainActivity_nativeLogInit(JNIEnv* env, jobject thiz) {
  (void)env;
  (void)thiz;
  if (g_read_end >= 0) return;
  int fds[2] = {-1, -1};
  if (::pipe(fds) != 0) return;
  g_read_end = fds[0];
  ::dup2(fds[1], STDOUT_FILENO);
  ::dup2(fds[1], STDERR_FILENO);
  ::close(fds[1]);
  // **A line at a time**: a pipe is a file to `stdio` and its buffer would hold the lines of the boot until it filled,
  // which is the difference between reading a log and reading a page of it at the end (docs/86).
  ::setvbuf(stdout, nullptr, _IOLBF, 0);
  ::setvbuf(stderr, nullptr, _IOLBF, 0);
  pthread_t thread;
  if (pthread_create(&thread, nullptr, read_the_console, nullptr) == 0) pthread_detach(thread);
}
