// looks.cpp - runs the REAL drawing code of the displays on a PC.
//   looks render OUT [look ...]   every state of states.h as OUT/<look>/<state>.ppm
//   looks fuzz N [look ...]       N random packets per look (build with the sanitizers), checks that every pixel is painted
//   looks bench [look ...]        drawing time per look, compared with TODAY
#include "states.h"
#include <chrono>
#include <random>
#include <stdio.h>
#include <stdlib.h>
#include <string>
#include <sys/stat.h>
#ifdef _WIN32                 // MinGW: mkdir takes the name only
#include <direct.h>
#define mkdir(name, mode) _mkdir(name)
#endif
static uint16_t fb[480 * 480], face[480 * 480];
static int find(const char* n) { for (int l = 0; l < LOOK_COUNT; l++) { std::string k = G3_LOOKS[l].name; for (char& c : k) c = c == ' ' ? '_' : (char)tolower(c); if (k == n) return l; } return -1; }
static std::string file(int l) { std::string k = G3_LOOKS[l].name; for (char& c : k) c = c == ' ' ? '_' : (char)tolower(c); return k; }
static int problems = 0;
static void check(const char* where, int look) {
  if (gfx_missing) { printf("MISSING %d characters (last: code %d) in %s / %s\n", gfx_missing, (unsigned char)gfx_missing_what, file(look).c_str(), where); problems++; }
  if (gfx_overflow) { printf("PATH TOO LONG, %d edges lost in %s / %s\n", gfx_overflow, file(look).c_str(), where); problems++; }
  gfx_missing = gfx_overflow = 0;
}
int main(int argc, char** argv) {
  std::string cmd = argc > 1 ? argv[1] : ""; int a = cmd == "bench" ? 2 : 3; if (argc < a) { puts("looks render OUT | fuzz N | bench   [look ...]"); return 2; }
  std::vector<int> L0; for (int i = a; i < argc; i++) { int l = find(argv[i]); if (l < 0) { printf("no look %s\n", argv[i]); return 2; } L0.push_back(l); }
  if (L0.empty()) for (int l = 0; l < LOOK_COUNT; l++) if (ui_look_built(l)) L0.push_back(l);
  ui_face_buf = face; Canvas cv{fb, 480, 480}; static G3Packet p; static UiLocal L;
  if (cmd == "render") for (int l : L0) {
    std::string d = std::string(argv[2]) + "/" + file(l); mkdir(argv[2], 0755); mkdir(d.c_str(), 0755);
    for (size_t i = 0; i < T.size(); i++) {
      build_state(i, l, p, L); ui_render(cv, p, L); check(T[i].id, l);
      FILE* f = fopen((d + "/" + T[i].id + ".ppm").c_str(), "wb"); fprintf(f, "P6 480 480 255\n");
      for (uint16_t c : fb) { unsigned char r[3] = {(unsigned char)((c >> 11) * 255 / 31), (unsigned char)(((c >> 5) & 63) * 255 / 63), (unsigned char)((c & 31) * 255 / 31)}; fwrite(r, 1, 3, f); }
      fclose(f);
    }
    printf("%s: %zu states\n", file(l).c_str(), T.size());
  }
  if (cmd == "fuzz") for (int l : L0) {
    std::mt19937 r(7); auto u = [&](float lo, float hi) { return lo + (hi - lo) * (r() % 100001) / 100000.f; }; int n = atoi(argv[2]);
    static uint16_t one[480 * 480];
    for (int k = 0; k < n; k++) {
      build_state(r() % T.size(), l, p, L); L.role = 1 + r() % 3; if (r() % 8) L.link_ok = true;
      const float top[V_COUNT] = {2400, 65, 110, 33000, 33000, 105, 105, 300, 17, 4000, 300};
      for (int v = 0; v < V_COUNT; v++) { p.val[v] = u(0, top[v]); p.peak[v] = u(0, top[v]); if (r() % 400 == 0) p.val[v] = r() % 2 ? NAN : 1e30f; if (r() % 50 == 0) p.val[v] = 0; }
      for (int s = 0; s < S_LOOK1; s++) if (r() % 3 == 0) p.set_val[s] = u(G3_SETTINGS[s].mn, G3_SETTINGS[s].mx);
      p.valid = r() % 4 ? 0xFFFF : r(); p.flags = (uint16_t)(r() & 0x1FF); p.alarms = r() % 2 ? 0 : r() & r() & 0x3FF;
      p.focus = r() % FOCUS_COUNT; for (int g = 0; g < 3; g++) p.page[g] = r() % 3 ? 0 : r() % 3; p.util_page = r() % UP_COUNT; p.set_idx = r() % 9;
      p.edit_val = r() % 2 ? r() % LOOK_COUNT : u(0, 10000); if (r() % 100 == 0) p.look[L.role - 1] = (uint8_t)r();
      L.now_ms = r() % 100000; L.pitch = u(-90, 90); L.roll = u(-180, 180); if (r() % 2) { L.pitch /= 5; L.roll /= 8; } L.imu_ok = r() % 10; L.hist_n = r() % (UI_HIST_N + 1); L.hist_head = r() % UI_HIST_N;
      for (float& h : L.hist) h = u(-50, 2600);
      if (r() % 4 == 0) { const char* m[] = {"PEAK RESET", "BRIGHT 100%", "LEVEL SET"}; strcpy(L.toast, m[r() % 3]); L.toast_until = L.now_ms + 500; } else L.toast_until = 0;
      memset(fb, 0x5A, sizeof fb); ui_render(cv, p, L); memcpy(one, fb, sizeof fb); memset(fb, 0xA5, sizeof fb); ui_render(cv, p, L);
      if (memcmp(one, fb, sizeof fb)) { printf("NOT FULLY PAINTED: %s, packet %d\n", file(l).c_str(), k); problems++; if (problems > 20) return 1; }
      char w[32]; snprintf(w, sizeof w, "random packet %d", k); check(w, l); if (problems > 20) return 1;
    }
    printf("%s: %d random packets\n", file(l).c_str(), n);
  }
  if (cmd == "bench") {
    auto run = [&](int l, std::vector<double>& per) {
      per.assign(T.size(), 1e9);
      for (int rep = 0; rep < 25; rep++) for (size_t i = 0; i < T.size(); i++) { build_state(i, l, p, L); auto t0 = std::chrono::steady_clock::now(); ui_render(cv, p, L); double us = std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - t0).count(); if (us < per[i]) per[i] = us; }
      double s = 0; for (size_t i = 0; i < 50; i++) s += per[i]; return s / 50;
    };
    std::vector<double> base, per; double b = run(LOOK_TODAY, base); printf("today        mean %6.0f us per frame on this PC = 1.00\n", b);
    for (int l : L0) if (l != LOOK_TODAY) { double m = run(l, per); size_t w = 0; for (size_t i = 0; i < T.size(); i++) if (per[i] > per[w]) w = i; printf("%-12s mean %6.0f us = %.2f, slowest %s %.0f us = %.2f\n", file(l).c_str(), m, m / b, T[w].id, per[w], per[w] / b); }
  }
  if (problems) printf("%d PROBLEMS\n", problems);
  return problems != 0;
}
