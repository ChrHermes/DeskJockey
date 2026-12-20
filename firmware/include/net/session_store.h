#pragma once
#include <Preferences.h>
#include <mbedtls/gcm.h>
#include <mbedtls/platform_util.h>
#include <vector>

// Called exclusively by the direct worker. Single NVS blob for atomic rotation.
// Record v1: random 96-bit nonce | 128-bit tag | encrypted account ID + LF + refresh token.
namespace sessionStore {
constexpr size_t header = 28, limit = 4096;
constexpr char key[] = "session-v1";
struct Buffer : std::vector<uint8_t> {
  explicit Buffer(size_t size) : std::vector<uint8_t>(size) {}
  ~Buffer() { mbedtls_platform_zeroize(data(), size()); }
};
inline bool crypt(bool seal, Buffer &record, Buffer &plain) {
  auto nonce = record.data(), tag = nonce + 12, cipher = tag + 16;
  uint64_t device = ESP.getEfuseMac();
  auto aad = reinterpret_cast<const uint8_t *>(&device);
  mbedtls_gcm_context ctx;
  mbedtls_gcm_init(&ctx);
  int rc = mbedtls_gcm_setkey(&ctx, MBEDTLS_CIPHER_ID_AES, DJ_SESSION_KEY, 256);
  if (!rc) {
    if (seal) {
      esp_fill_random(nonce, 12);
      rc = mbedtls_gcm_crypt_and_tag(&ctx, MBEDTLS_GCM_ENCRYPT, plain.size(),
          nonce, 12, aad, sizeof device, plain.data(), cipher, 16, tag);
    } else {
      rc = mbedtls_gcm_auth_decrypt(&ctx, plain.size(), nonce, 12, aad,
          sizeof device, tag, 16, cipher, plain.data());
    }
  }
  mbedtls_gcm_free(&ctx);
  return rc == 0;
}
inline bool erase() {
  Preferences p;
  if (!p.begin("dj-auth", false)) return false;
  return !p.isKey(key) || p.remove(key);
}
inline bool save(const String &id, const String &token) {
  size_t n = id.length() + 1 + token.length();
  if (!id.length() || !token.length() || id.indexOf('\n') >= 0 || n > limit)
    return false;
  Buffer plain(n), record(n + header);
  memcpy(plain.data(), id.c_str(), id.length());
  plain[id.length()] = '\n';
  memcpy(plain.data() + id.length() + 1, token.c_str(), token.length());
  Preferences p;
  return crypt(true, record, plain) && p.begin("dj-auth", false) &&
         p.putBytes(key, record.data(), record.size()) == record.size();
}
inline bool load(String &id, String &token) {
  Preferences p;
  if (!p.begin("dj-auth", true) || !p.isKey(key)) return false;
  size_t n = p.getBytesLength(key);
  if (n < header + 3 || n > limit + header) return false;
  Buffer record(n), plain(n - header);
  if (p.getBytes(key, record.data(), n) != n || !crypt(false, record, plain))
    return false;
  const char *s = reinterpret_cast<const char *>(plain.data());
  size_t i = 0;
  while (i < plain.size() && s[i] != '\n') ++i;
  if (!i || i > 128 || i + 1 >= plain.size()) return false;
  id = String(s, i);
  token = String(s + i + 1, plain.size() - i - 1);
  return id.length() == i && token.length() == plain.size() - i - 1;
}
} // namespace sessionStore
