// mbedTLS's memory on the Knomi: in PSRAM (2.3.1).
//
// Every HTTPS connection (the save codes, the relay, the Wi-Fi updates) needs two record buffers of about 16.7 KB,
// each in one piece. The Arduino core's mbedTLS takes them, and everything else it uses, from internal RAM only
// (CONFIG_MBEDTLS_INTERNAL_MEM_ALLOC). On 2.3.0 the Knomi had 54-74 KB of internal RAM free, but in pieces of 14-32 KB
// at most, so every connection failed at once with "SSL - Memory allocation failed" (-0x7F00): no save code ("no
// connection"), no relay, and no update check, so no way to fetch a fix over Wi-Fi (Fedor's two Knomis, 2026-12-01).
//
// mbedTLS asks for its memory through a function the game can set (MBEDTLS_PLATFORM_MEMORY, ESP-IDF's esp_config.h).
// Here it gets PSRAM first, as ESP-IDF's own CONFIG_MBEDTLS_EXTERNAL_MEM_ALLOC does, and internal RAM only if PSRAM is
// out. The Knomi has megabytes of PSRAM free, so a connection always finds its buffers, and the internal RAM stays for
// Wi-Fi. Tested on a Knomi: the relay, a new save code and the update check all connect (a handshake ~1.3 s).
//
// Not the XL: its internal RAM is laid out differently and its connections work (a relay connected beside a full
// update check, 2026-12-01). It keeps the core's way until it needs this.
#include "tls_mem.h"

#if defined(ARDUINO_ARCH_ESP32) && !defined(BOARD_HOST)
#include <Arduino.h>
#include <esp_heap_caps.h>
#include <mbedtls/platform.h>

#ifndef BOARD_WS21
static void *tlsCalloc(size_t n, size_t size) {
  if (size && n > SIZE_MAX / size) return nullptr;
  void *p = heap_caps_calloc(n, size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  if (!p) p = heap_caps_calloc(n, size, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
  return p;
}
static void tlsFree(void *p) { heap_caps_free(p); }
#endif

void tlsMemBegin() {
#ifndef BOARD_WS21
  if (!heap_caps_get_free_size(MALLOC_CAP_SPIRAM)) return;  // (no PSRAM: the core's way)
  mbedtls_platform_set_calloc_free(tlsCalloc, tlsFree);
#endif
}
#endif
