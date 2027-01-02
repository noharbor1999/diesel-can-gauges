#pragma once
#include "Arduino.h"
#define WIFI_STA 1
struct MockWiFi { void mode(int) {} void disconnect() {} String macAddress() { return {"00:00"}; } }; static MockWiFi WiFi;
