// A tiny stand-in for the Arduino core, only so that hub.ino can run on a PC for the tests.
#pragma once
#include <ctype.h>
#include <math.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#define F(x) x
#define HIGH 1
#define LOW 0
#define OUTPUT 1
#define INPUT 0
extern uint32_t mock_ms; extern std::string mock_out; extern uint32_t mock_frame;
inline uint32_t millis() { return mock_ms; }
inline void delay(uint32_t) {}
inline void delayMicroseconds(uint32_t) {}
inline void pinMode(int, int) {}
void digitalWrite(int pin, int v); int digitalRead(int pin);
struct String { std::string s; const char* c_str() const { return s.c_str(); } };
struct Print {
  virtual size_t write(uint8_t) = 0; virtual size_t write(const uint8_t* b, size_t n) { for (size_t i = 0; i < n; i++) write(b[i]); return n; } virtual ~Print() {}
  size_t print(const char* s) { return write((const uint8_t*)s, strlen(s)); } size_t println(const char* s) { return print(s) + print("\n"); }
  __attribute__((format(printf, 2, 3))) int printf(const char* f, ...) { char b[600]; va_list a; va_start(a, f); int n = vsnprintf(b, sizeof b, f, a); va_end(a); print(b); return n; }
};
struct Stream : Print { int available() { return 0; } int read() { return -1; } };
struct MockSerial : Stream { bool keep; MockSerial(bool k) : keep(k) {} void begin(int) {} size_t write(uint8_t c) override { if (keep) mock_out += (char)c; return 1; } using Print::write; };
extern MockSerial Serial, Serial0;
