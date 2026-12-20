// Build against a host copy of mbedTLS 2.28. No device header or credentials.
#include "net/session_store.h"
#include <cassert>
#include <iostream>

int main() {
  using namespace sessionStore;
  String id, token;
  esp_fill_random(DJ_SESSION_KEY, sizeof DJ_SESSION_KEY);
  assert(!load(id,token));
  assert(!save("", "example") && !save("account", ""));
  assert(!save("account", String(4096, 'z')));
  assert(save("one", "example-refresh-token"));
  auto initial = Preferences::store;
  assert(load(id,token) && id == "one" && token == "example-refresh-token");
  assert(save(id,token) && initial != Preferences::store);
  assert(save("one", "rotated"));
  assert(load(id,token) && token == "rotated");
  ++ESP.id;
  assert(!load(id,token));
  --ESP.id;
  assert(save("two", "replacement"));
  assert(load(id,token) && id == "two" && token == "replacement");
  assert(erase() && !load(id,token) && erase());
  std::cout << "Session storage roundtrip, rotation, replacement and erase OK\n";
}
