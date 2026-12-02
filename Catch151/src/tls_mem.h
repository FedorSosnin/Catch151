#pragma once
// Where mbedTLS keeps its memory on a board (tls_mem.cpp): set once, at the start of setup(), before any HTTPS.
#if defined(ARDUINO_ARCH_ESP32) && !defined(BOARD_HOST)
void tlsMemBegin();
#else
inline void tlsMemBegin() {}
#endif
