#pragma once
#include <map>
#include <string>
extern std::map<std::string, float> nvs;
struct Preferences {
  void begin(const char*, bool) {} float g(const char* k, float d) { auto i = nvs.find(k); return i == nvs.end() ? d : i->second; }
  float getFloat(const char* k, float d) { return g(k, d); } void putFloat(const char* k, float v) { nvs[k] = v; }
  uint8_t getUChar(const char* k, uint8_t d) { return (uint8_t)g(k, d); } void putUChar(const char* k, uint8_t v) { nvs[k] = v; }
  bool getBool(const char* k, bool d) { return g(k, d); } void putBool(const char* k, bool v) { nvs[k] = v; }
  int8_t getChar(const char* k, int8_t d) { return (int8_t)g(k, d); } void putChar(const char* k, int8_t v) { nvs[k] = v; }
};
