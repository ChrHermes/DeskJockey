#pragma once
namespace deskjockey {
constexpr const char *DEVICE_URL = "https://auth.openai.com/codex/device";
enum class Step { Wifi, Portal, Wait, Login, Pending, Fetch, Ready };
inline Step setupStep(bool ap, bool connected, bool direct, bool authenticated,
                      bool limits, bool pending, bool portal) {
  if (ap)
    return portal ? Step::Portal : Step::Wifi;
  if (!connected)
    return Step::Wait;
  if (!direct || portal)
    return Step::Portal;
  if (authenticated)
    return limits ? Step::Ready : Step::Fetch;
  return pending ? Step::Pending : Step::Login;
}
// Both fields are generated locally from ASCII letters, digits and hyphens.
template<class S> S wifiPayload(const S &ssid, const S &password) {
  return S("WIFI:T:WPA;S:") + ssid + ";P:" + password + ";;";
}
} // namespace deskjockey
