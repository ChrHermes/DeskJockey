#pragma once
// Copy to config.local.h (ignored). Values seed NVS and are never logged.
#define DJ_SSID "YOUR_2_4_GHZ_WIFI"
#define DJ_PASSWORD "YOUR_WIFI_PASSWORD"
#define DJ_URL "https://bridge.example.invalid"
#define DJ_TOKEN "YOUR_INDIVIDUAL_RANDOM_DEVICE_SECRET"
#define DJ_CA R"CERT(-----BEGIN CERTIFICATE-----
YOUR_TRUSTED_CA_PEM
-----END CERTIFICATE-----
)CERT"
// Only for explicitly synthetic LOCAL mock bridge, never live accounts:
#define DJ_MOCK_HTTP 0
