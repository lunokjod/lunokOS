// The HTTP of the apps on Android (docs/85): the phone's own client, `HostHttp.fetch`, called through
// JNI from a thread of its own so the turn of the kernel goes on while a page is on the wire.
#include <jni.h>

#include <atomic>
#include <string>
#include <thread>
#include <vector>

#include "emu/hosthttp.h"
#include "pal/pal.h"

namespace {

JavaVM* g_vm = nullptr;
jclass g_class = nullptr;
jmethodID g_fetch = nullptr;

// **What the request of the moment is**: built by the turn of the kernel and read by the thread, which
// is the only one that touches the strings while `g_state` is 1.
struct Job {
  std::string url;
  std::string user_agent;
  std::string cert_path;
  std::string out_path;
  bool post = false;
  bool insecure = false;
  int timeout_ms = 10000;
  long long ceiling = 0;
  // **What a POST carries** (26/12/2026): the body and the headers as `Name: value`, which is what the Java method takes.
  std::string body;
  std::vector<std::string> headers;
};

// **A string of the glass to Java as valid UTF-8** (27/12/2026, found on the phone as *«peta al enviar»*):
// `NewStringUTF` takes Modified UTF-8 and **aborts the whole app** on a byte that is not —and the text of a page is one
// byte a character, so an `é` of a conversation is 0xE9—, so what is not the UTF-8 of itself goes as `?` here instead
// of taking the phone down. **The body is not this**: it is bytes and travels as bytes (docs/85).
std::string as_java_text(const std::string& in) {
  std::string out;
  out.reserve(in.size());
  for (size_t i = 0; i < in.size();) {
    const unsigned char b = static_cast<unsigned char>(in[i]);
    if (b < 0x80) {
      out.push_back((b == 0) ? '?' : static_cast<char>(b));
      ++i;
      continue;
    }
    const size_t need = (b >= 0xF0) ? 4 : (b >= 0xE0) ? 3 : (b >= 0xC2) ? 2 : 0;
    bool ok = (need != 0) && (i + need <= in.size());
    for (size_t k = 1; ok && k < need; ++k) {
      const unsigned char c = static_cast<unsigned char>(in[i + k]);
      if (c < 0x80 || c > 0xBF) ok = false;
    }
    if (!ok || need == 4) {
      out.push_back('?');
      ++i;
      continue;
    }
    out.append(in, i, need);
    i += need;
  }
  return out;
}

Job g_job;
std::thread g_worker;
// 0 nothing on the wire, 1 the page is coming, 2 the answer is there.
std::atomic<int> g_state{0};
std::atomic<int> g_answer{0};

void fetch_it() {
  int answer = emu::kHttpConnectFailed;
  JNIEnv* env = nullptr;
  const bool attached = (g_vm != nullptr) && (g_vm->AttachCurrentThread(&env, nullptr) == JNI_OK);
  if (attached && env != nullptr && g_class != nullptr && g_fetch != nullptr) {
    const std::string url_text = as_java_text(g_job.url);
    const std::string agent_text = as_java_text(g_job.user_agent);
    const std::string cert_text = as_java_text(g_job.cert_path);
    const std::string out_text = as_java_text(g_job.out_path);
    jstring url = env->NewStringUTF(url_text.c_str());
    jstring agent = env->NewStringUTF(agent_text.c_str());
    jstring cert = env->NewStringUTF(cert_text.c_str());
    jstring out = env->NewStringUTF(out_text.c_str());
    // **The body goes as bytes and not as a String**: a JSON of the service is UTF-8 and a String would be re-encoded
    // through Modified UTF-8 —which aborts on a byte it does not like— with nothing to gain (docs/85).
    jbyteArray body = env->NewByteArray(static_cast<jsize>(g_job.body.size()));
    if (body != nullptr && !g_job.body.empty()) {
      env->SetByteArrayRegion(body, 0, static_cast<jsize>(g_job.body.size()),
                              reinterpret_cast<const jbyte*>(g_job.body.data()));
    }
    jclass strings = env->FindClass("java/lang/String");
    jobjectArray headers = nullptr;
    if (strings != nullptr) {
      headers = env->NewObjectArray(static_cast<jsize>(g_job.headers.size()), strings, nullptr);
      for (size_t i = 0; headers != nullptr && i < g_job.headers.size(); ++i) {
        const std::string header_text = as_java_text(g_job.headers[i]);
        jstring one = env->NewStringUTF(header_text.c_str());
        if (one == nullptr) continue;
        env->SetObjectArrayElement(headers, static_cast<jsize>(i), one);
        env->DeleteLocalRef(one);
      }
      env->DeleteLocalRef(strings);
    }
    if (url != nullptr && agent != nullptr && cert != nullptr && out != nullptr && body != nullptr) {
      answer = static_cast<int>(env->CallStaticIntMethod(
          g_class, g_fetch, url, agent, g_job.post ? JNI_TRUE : JNI_FALSE,
          g_job.insecure ? JNI_TRUE : JNI_FALSE, cert, static_cast<jint>(g_job.timeout_ms),
          static_cast<jlong>(g_job.ceiling), out, body, headers));
      if (env->ExceptionCheck()) {
        env->ExceptionClear();
        answer = emu::kHttpConnectFailed;
      }
    }
    if (url != nullptr) env->DeleteLocalRef(url);
    if (agent != nullptr) env->DeleteLocalRef(agent);
    if (cert != nullptr) env->DeleteLocalRef(cert);
    if (out != nullptr) env->DeleteLocalRef(out);
    if (body != nullptr) env->DeleteLocalRef(body);
    if (headers != nullptr) env->DeleteLocalRef(headers);
    g_vm->DetachCurrentThread();
  }
  g_answer.store(answer);
  g_state.store(2);
}

}  // namespace

namespace emu {

// **The class of the phone and the machine of Java**, taken once from a thread that has both: the
// thread of the kernel is not a thread of Java, and a class looked up from it is not this app's
// (docs/85).
void android_http_attach(void* vm, void* cls, void* fetch) {
  g_vm = static_cast<JavaVM*>(vm);
  g_class = static_cast<jclass>(cls);
  g_fetch = static_cast<jmethodID>(fetch);
}

bool http_start(const char* url, const char* user_agent, bool post, bool insecure,
                const char* cert_path, int timeout_ms, long long ceiling, const char* out_path,
                const char* body, int body_len, const char* const* header_names, const char* const* header_values,
                int header_count) {
  if (g_vm == nullptr || g_class == nullptr || g_fetch == nullptr) return false;
  if (g_state.load() == 1) return false;
  if (g_worker.joinable()) g_worker.join();
  g_job.url = (url != nullptr) ? url : "";
  g_job.user_agent = (user_agent != nullptr) ? user_agent : "";
  g_job.cert_path = (cert_path != nullptr) ? cert_path : "";
  g_job.out_path = (out_path != nullptr) ? out_path : "";
  g_job.post = post;
  g_job.insecure = insecure;
  g_job.timeout_ms = (timeout_ms > 0) ? timeout_ms : 1;
  g_job.ceiling = ceiling;
  g_job.body.assign((body != nullptr && body_len > 0) ? body : "", (body != nullptr && body_len > 0) ? body_len : 0);
  g_job.headers.clear();
  for (int i = 0; i < header_count; ++i) {
    if (header_names == nullptr || header_values == nullptr) break;
    if (header_names[i] == nullptr || header_values[i] == nullptr) continue;
    g_job.headers.push_back(std::string(header_names[i]) + ": " + header_values[i]);
  }
  g_answer.store(0);
  g_state.store(1);
  g_worker = std::thread(fetch_it);
  return true;
}

bool device_online() {
  if (g_vm == nullptr || g_class == nullptr) return false;
  // **Once a second**: the kernel asks the radio every turn and the phone's answer is a call through
  // binder, which is not a thing to pay fifty times a second (docs/85).
  const uint32_t kAskEveryMs = 1000;
  static uint32_t asked_at = 0;
  static bool asked = false;
  static bool online = false;
  const uint32_t now = static_cast<uint32_t>(pal::system().millis());
  if (asked && (now - asked_at) < kAskEveryMs) return online;
  asked = true;
  asked_at = now;
  JNIEnv* env = nullptr;
  if (g_vm->GetEnv(reinterpret_cast<void**>(&env), JNI_VERSION_1_6) != JNI_OK || env == nullptr) return false;
  const jmethodID method = env->GetStaticMethodID(g_class, "online", "()Z");
  if (method == nullptr) {
    env->ExceptionClear();
    return false;
  }
  const jboolean up = env->CallStaticBooleanMethod(g_class, method);
  if (env->ExceptionCheck()) {
    env->ExceptionClear();
    online = false;
    return online;
  }
  online = (up == JNI_TRUE);
  return online;
}

int http_state() { return g_state.load(); }

int http_answer() { return g_answer.load(); }

void http_release() {
  if (g_worker.joinable()) g_worker.join();
  g_state.store(0);
  g_answer.store(0);
}

}  // namespace emu

extern "C" JNIEXPORT void JNICALL Java_org_lunokos_emulator_MainActivity_nativeHttpInit(JNIEnv* env,
                                                                                       jobject thiz) {
  (void)thiz;
  JavaVM* vm = nullptr;
  if (env->GetJavaVM(&vm) != JNI_OK) return;
  jclass local = env->FindClass("org/lunokos/emulator/HostHttp");
  if (local == nullptr) return;
  jclass global = static_cast<jclass>(env->NewGlobalRef(local));
  env->DeleteLocalRef(local);
  if (global == nullptr) return;
  // **The signature of the method has to be the one the Java class has now** (26/12/2026, found on the phone as
  // `NoSuchMethodError` at the start: the body and the headers of a POST were added to `HostHttp.fetch` and this string was
  // left with the eight arguments it used to have) (docs/85).
  jmethodID fetch = env->GetStaticMethodID(
      global, "fetch",
      "(Ljava/lang/String;Ljava/lang/String;ZZLjava/lang/String;IJLjava/lang/String;"
      "[B[Ljava/lang/String;)I");
  if (fetch == nullptr) return;
  emu::android_http_attach(vm, global, fetch);
}
