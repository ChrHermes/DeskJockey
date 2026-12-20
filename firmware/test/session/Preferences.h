#pragma once
#include <string>
#include <vector>
#include <cstring>
#include <cstdint>
#include <random>

// In-memory NVS and Arduino adapters for host tests only.
struct String : std::string {
  using std::string::string;
  int indexOf(char c) const { return find(c) == npos ? -1 : int(find(c)); }
};
struct Preferences {
  static inline std::vector<uint8_t> store;
  bool begin(const char *, bool) { return true; }
  bool isKey(const char *) { return !store.empty(); }
  bool remove(const char *) { store.clear(); return true; }
  size_t getBytesLength(const char *) { return store.size(); }
  size_t putBytes(const char *, const uint8_t *p, size_t n) {
    store.assign(p,p+n);
    return n;
  }
  size_t getBytes(const char *, uint8_t *p, size_t n) {
    if (n != store.size()) return 0;
    memcpy(p,store.data(),n);
    return n;
  }
};
struct {
  uint64_t id = 42;
  uint64_t getEfuseMac() { return id; }
} ESP;
inline void esp_fill_random(uint8_t *p, size_t n) {
  std::random_device random;
  while (n--) *p++ = uint8_t(random());
}
static uint8_t DJ_SESSION_KEY[32] = {};
