// **The page the apps ask for, fetched by the phone** (26/12/2026, docs/85).
//
// On the ESP32 the client is `esp_http_client`; on the PC the emulator runs `curl` as a child; an APK
// has neither, so the Android band hands the request to the phone's own `HttpURLConnection` through
// JNI (`org.lunokos.emulator.HostHttp`) on a thread of its own, and the turn of the kernel goes on
// while the page is on the wire. The body is written to the file the caller names —the same way
// `curl -o` does— and the answer is the HTTP status or one of the negative causes of `HostHttp`.
#ifndef LUNOK_EMU_HOSTHTTP_H
#define LUNOK_EMU_HOSTHTTP_H

#include "hal/hal.h"

namespace emu {

// **What the client of the phone says when there is no answer**: negative, in the order the Java
// class declares them, and the band turns them into the same causes the board has (docs/30, docs/85).
const int kHttpConnectFailed = -1;
const int kHttpTlsFailed = -2;
const int kHttpTooBig = -3;
const int kHttpFileFailed = -4;

// A page on the wire. False when one is still coming or the phone has no client attached.
// **And what a POST carries** (26/12/2026): the body and the headers, `count` of them, which is what an API of a language
// model asks for (docs/30, docs/85).
bool http_start(const char* url, const char* user_agent, bool post, bool insecure,
                const char* cert_path, int timeout_ms, long long ceiling, const char* out_path,
                const char* body, int body_len, const char* const* header_names, const char* const* header_values,
                int header_count);

// 0 when nothing is on the wire, 1 while the page is coming and 2 once the answer is there.
int http_state();

// The HTTP status the phone gave, or one of the negative causes above. Valid once `http_state` is 2.
int http_answer();

// Lets the finished thread go, so another page can be asked for.
void http_release();

// **There is a network in the phone** (26/12/2026): what the radio of the `android-device` model
// answers when the kernel asks it, read from the phone itself (`ConnectivityManager`). The board has
// no antenna of its own: the network of its apps is the one the phone is on (docs/85).
bool device_online();

// **What the last page that was asked for carried** (26/12/2026, the DeepSeek chat): the body and the headers of a POST,
// so a case says that the JSON and the `Authorization` went out as they were written and not cut (docs/30, docs/85).
const char* http_asked_body();
// **And where it went** (27/12/2026): the address of the last page that was asked for (docs/86).
const char* http_asked_url();
int http_asked_headers();
const char* http_asked_header(const char* name);

// **The three switches of the panel are on in the phone** (26/12/2026, the owner: *«En la versió android deshabilita el
// desplegable superior, habilita tot, Bluetooth, wifi i gps per defecte»*): the radio of `android-device` is the network
// of the phone —there is no antenna to switch on—, the keyboard is the Bluetooth of the phone and the receiver is the one
// it carries, so a fresh state does not start with the three of them closed. The word goes into the store only when it
// has none: a person who switches one off in the Settings app keeps it off (docs/30, docs/85).
bool the_phone_switches_are_on(hal::IKeyValue* store);

}  // namespace emu

#endif  // LUNOK_EMU_HOSTHTTP_H
