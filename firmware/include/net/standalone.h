#pragma once
#ifdef DJ_STANDALONE
#include <Arduino.h>
namespace deskjockey {
struct SetupView {
  String ssid, password, pin, address, fingerprint, state;
  uint32_t seconds = 0;
  int wifiStatus = 0, reason = 0, ssidLength = 0, passwordLength = 0;
  bool ap = false, apFailed = false, clientReady = false, connected = false;
  bool wifiTesting = false, wifiFailed = false;
  bool authenticated = false, directMode = true, liveData = false;
  String code;
  bool starting = false, hasLimits = false;
  bool saved = false, restoring = false, storageError = false;
  uint32_t codeSeconds = 0, directReads = 0;
  bool hostnameOk = false;
  int serviceStatus = 0;
  uint32_t workerStackFree = 0, serverStackFree = 0;
};
using PublishSnapshot = void (*)(const String &, bool);
void standaloneStart(PublishSnapshot publish);
void standaloneOpenSetup();
bool standaloneWifiSetup();
void standaloneCloseSetup();
void standaloneRefresh();
void standaloneRenewCode();
bool standaloneAccountAction(bool replace);
bool standaloneBeginLogin(); // physical USB diagnostic; never emits login codes
bool standaloneTestTransport(); // unauthenticated HTTPS GET; never claims live data
SetupView standaloneView();
} // namespace deskjockey
#endif
