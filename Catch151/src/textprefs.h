// The save as text, on every device: the same "key hex" lines a computer's save file has (host/host_prefs.cpp), one
// per key, in key order, "-" for an empty value. Pet::saveTo() and Pet::loadFrom() write and read it through the same
// calls they use on the NVS, so the text always has exactly the keys the save has: a board's typed NVS and a
// computer's file come out the same. Cloud save (src/cloud.h) sends it; it's checked line by line before anything
// reads it (SAVE_TEXT_MAX, SAVE_LINES_MAX, the same rules as the server's, relay/SAVES.md).
#pragma once
#include <stdint.h>
#include <string.h>
#include <map>
#include <string>
#include <vector>

#define SAVE_TEXT_MAX 49152  // 48 KB: the server's limit (relay/SAVES.md); the Lv 100 Club's kept list is up to 24 KB of it
#define SAVE_LINES_MAX 300
#define SAVE_KEY_MAX 15  // the NVS's longest key

class TextPrefs {
public:
  // ----- what Pet::saveTo() and Pet::loadFrom() call, as Preferences has them -----
  bool isKey(const char *k) const { return kv_.count(k) > 0; }
  size_t putBytes(const char *k, const void *v, size_t len) {
    const uint8_t *p = (const uint8_t *)v;
    kv_[k].assign(p, p + len);
    return len;
  }
  size_t putString(const char *k, const char *v) { return putBytes(k, v, strlen(v) + 1); }
  size_t putBool(const char *k, bool v) { uint8_t b = v ? 1 : 0; return putBytes(k, &b, 1); }
  size_t putUChar(const char *k, uint8_t v) { return putBytes(k, &v, sizeof v); }
  size_t putChar(const char *k, int8_t v) { return putBytes(k, &v, sizeof v); }
  size_t putShort(const char *k, int16_t v) { return putBytes(k, &v, sizeof v); }
  size_t putUShort(const char *k, uint16_t v) { return putBytes(k, &v, sizeof v); }
  size_t putUInt(const char *k, uint32_t v) { return putBytes(k, &v, sizeof v); }
  bool getBool(const char *k, bool def = false) const { return get<uint8_t>(k, def ? 1 : 0) != 0; }
  uint8_t getUChar(const char *k, uint8_t def = 0) const { return get(k, def); }
  int8_t getChar(const char *k, int8_t def = 0) const { return get(k, def); }
  int16_t getShort(const char *k, int16_t def = 0) const { return get(k, def); }
  uint16_t getUShort(const char *k, uint16_t def = 0) const { return get(k, def); }
  uint32_t getUInt(const char *k, uint32_t def = 0) const { return get(k, def); }
  size_t getBytes(const char *k, void *buf, size_t maxLen) const {
    auto it = kv_.find(k);
    if (it == kv_.end()) return 0;  // like the NVS: the buffer is left as it was
    size_t n = it->second.size() < maxLen ? it->second.size() : maxLen;
    if (n) memcpy(buf, it->second.data(), n);
    return n;
  }
  size_t getString(const char *k, char *buf, size_t maxLen) const {
    if (!maxLen) return 0;
    auto it = kv_.find(k);
    if (it == kv_.end()) {
      buf[0] = 0;
      return 0;
    }
    size_t n = it->second.size() < maxLen ? it->second.size() : maxLen - 1;
    if (n) memcpy(buf, it->second.data(), n);
    buf[n] = 0;
    return strlen(buf);
  }

  // ----- as text -----
  std::string text() const {
    static const char HX[] = "0123456789abcdef";
    std::string s;
    s.reserve(kv_.size() * 20);
    for (const auto &e : kv_) {
      s += e.first;
      s += ' ';
      if (e.second.empty()) s += '-';
      for (uint8_t b : e.second) {
        s += HX[b >> 4];
        s += HX[b & 15];
      }
      s += '\n';
    }
    return s;
  }
  // Reads text made by text() (or a computer's save file). false, with nothing kept, if any line isn't
  // "key hex" (a key of 1 to SAVE_KEY_MAX letters, digits or _, one space, an even run of lowercase hex or "-"),
  // or it's too long. A last line without its "\n" is fine.
  bool parse(const char *s, size_t len) {
    kv_.clear();
    if (len > SAVE_TEXT_MAX) return false;
    size_t lines = 0, i = 0;
    while (i < len) {
      if (++lines > SAVE_LINES_MAX) return fail();
      size_t k0 = i;
      while (i < len && keyChar(s[i])) i++;
      size_t kn = i - k0;
      if (kn < 1 || kn > SAVE_KEY_MAX || i >= len || s[i] != ' ') return fail();
      std::string key(s + k0, kn);
      i++;
      std::vector<uint8_t> v;
      if (i < len && s[i] == '-') {
        i++;
      } else {
        size_t h0 = i;
        while (i < len && hexVal(s[i]) >= 0) i++;
        size_t hn = i - h0;
        if (hn == 0 || (hn & 1)) return fail();
        for (size_t j = h0; j < i; j += 2) v.push_back((uint8_t)(hexVal(s[j]) << 4 | hexVal(s[j + 1])));
      }
      if (i < len && s[i] != '\n') return fail();
      i++;  // past the "\n"
      kv_[key] = v;
    }
    return true;
  }
  bool parse(const std::string &s) { return parse(s.data(), s.size()); }
  size_t size() const { return kv_.size(); }
  void clear() { kv_.clear(); }

  // FNV-1a of the text: has the save changed since it was last sent?
  static uint32_t hash(const std::string &s) {
    uint32_t h = 2166136261u;
    for (unsigned char c : s) h = (h ^ c) * 16777619u;
    return h;
  }

private:
  std::map<std::string, std::vector<uint8_t> > kv_;
  template <class T>
  T get(const char *k, T def) const {
    auto it = kv_.find(k);
    if (it == kv_.end() || it->second.size() != sizeof(T)) return def;
    T out;
    memcpy(&out, it->second.data(), sizeof(T));
    return out;
  }
  bool fail() {
    kv_.clear();
    return false;
  }
  static bool keyChar(char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_';
  }
  static int hexVal(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    return -1;
  }
};
