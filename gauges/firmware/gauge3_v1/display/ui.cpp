// ui.cpp - picks the look, and holds what every look shares: number formats, settings rows, history, demo screens.
#include "looks.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

// ================================================================ which look draws
// A look that is not in this build is a null pointer here (weak symbol) and BLACKOUT draws instead.
static LookFn look_fn(int id) {
  switch (id) {
    case LOOK_TODAY:       if (look_today) return look_today; break;
    case LOOK_FACTORY:     if (look_factory) return look_factory; break;
    case LOOK_OLD_IRON:    if (look_old_iron) return look_old_iron; break;
    case LOOK_RACE_DASH:   if (look_race_dash) return look_race_dash; break;
    case LOOK_FLIGHT_DECK: if (look_flight_deck) return look_flight_deck; break;
    case LOOK_RISING_FILL: if (look_rising_fill) return look_rising_fill; break;
  }
  return look_blackout;
}
bool ui_look_built(int id) { return id == LOOK_BLACKOUT || look_fn(id) != look_blackout; }

void ui_render(Canvas& cv, const G3Packet& p, const UiLocal& L) {
  int g = L.role >= 1 && L.role <= 3 ? L.role - 1 : 0;
  LookFn fn = look_fn(p.look[g]);
  cv.clip = nullptr;
  // While a LOOK is on trial, its gauge shows the main page in that look, with the look's name as the message.
  // So the driver sees the real thing and not the settings list. Every look gets this for free.
  if (L.link_ok && p.page[g] == PAGE_SETTINGS && ui_setting_editing(p, g + 1) &&
      g3_is_look(g3_settings_id(g + 1, ui_setting_sel(p, g + 1)))) {
    static G3Packet q; static UiLocal M; q = p; M = L;                  // static: the display task's stack is small
    q.page[g] = PAGE_MAIN; q.flags &= ~F_SET_EDIT;
    int id = p.look[g] < LOOK_COUNT ? (int)p.look[g] : (int)LOOK_BLACKOUT;
    snprintf(M.toast, sizeof M.toast, "%s", L.now_ms % 3600 < 2400 ? G3_LOOKS[id].name : "CLICK = SAVE");
    M.toast_until = L.now_ms + 1000;
    fn(cv, q, M);
  } else fn(cv, p, L);
  cv.clip = nullptr;
}

uint16_t* ui_face_buf = nullptr;
void ui_face(Canvas& cv, uint32_t key, void (*draw)(Canvas& cv, uint32_t key)) {
  static uint32_t have = 0;
  if (!ui_face_buf) { draw(cv, key); return; }
  if (have != key || !key) { Canvas f{ui_face_buf, cv.w, cv.h}; draw(f, key); have = key; }
  memcpy(cv.px, ui_face_buf, (size_t)cv.w * cv.h * 2);
}

// ================================================================ shared helpers
bool ui_blink(const UiLocal& L, int period_ms) { return (int)(L.now_ms % (uint32_t)period_ms) < period_ms * 6 / 10; }
bool ui_valid(const G3Packet& p, int v) { return (p.valid >> v) & 1; }
bool ui_selected(const G3Packet& p, const UiLocal& L) { return p.focus == FOCUS_ALL || p.focus == L.role; }
bool ui_toast(const UiLocal& L) { return L.now_ms < L.toast_until && L.toast[0]; }
float ui_frac(float v, float mn, float mx) { float f = (v - mn) / (mx - mn); return f > 0 ? (f > 1 ? 1 : f) : 0; }   // not-a-number gives 0
void ui_num(char* b, size_t n, float v, int dec, bool commas) {
  if (!(v > -1e7f && v < 1e7f)) { snprintf(b, n, "--"); return; }
  if (!commas) { snprintf(b, n, "%.*f", dec, (double)v); return; }
  long iv = lroundf(v); bool neg = iv < 0; if (neg) iv = -iv;
  char t[24]; snprintf(t, sizeof t, "%ld", iv);
  int len = (int)strlen(t), o = 0; if (neg) b[o++] = '-';
  for (int i = 0; i < len && o < (int)n - 2; i++) { b[o++] = t[i]; int rem = len - 1 - i; if (rem && rem % 3 == 0) b[o++] = ','; }
  b[o] = 0;
}
int ui_setting_sel(const G3Packet& p, int role) { int n = g3_settings_count(role); return p.set_idx < n ? p.set_idx : n - 1; }
bool ui_setting_editing(const G3Packet& p, int role) { return (p.flags & F_SET_EDIT) && p.focus == role; }
UiSetting ui_setting(const G3Packet& p, int role, int item) {
  UiSetting s; int id = g3_settings_id(role, item); const SettingDef& d = G3_SETTINGS[id < 0 ? 0 : id];
  s.id = id; s.selected = item == ui_setting_sel(p, role); s.editing = s.selected && ui_setting_editing(p, role);
  s.name = d.name; s.unit = d.unit; s.is_look = g3_is_look(id);
  float v = s.editing ? p.edit_val : p.set_val[id < 0 ? 0 : id];
  if (s.is_look) { int l = v >= 0 && v < (float)LOOK_COUNT ? (int)v : -1; snprintf(s.value, sizeof s.value, "%s", l < 0 ? "MIXED" : G3_LOOKS[l].name); }
  else ui_num(s.value, sizeof s.value, v, d.decimals, v >= 10000);
  return s;
}

void ui_hist_push(UiLocal& L, float v) {
  L.hist[L.hist_head] = v; L.hist_head = (L.hist_head + 1) % UI_HIST_N; if (L.hist_n < UI_HIST_N) L.hist_n++;
}
float ui_hist_value(int role, const G3Packet& p, bool* valid) {
  int v = role == 1 ? V_EGT : role == 2 ? V_BOOST : V_FRP_ACT;
  if (role == 3) { static const int m[UP_COUNT] = {V_FRP_ACT, V_LOAD, V_IAT, V_BATT, V_LOAD}; v = m[p.util_page % UP_COUNT]; }
  if (valid) *valid = ui_valid(p, v);
  return p.val[v];
}

// ================================================================ demo scenarios
// Gauge 2 / 3 values are REAL samples from the Nov 22 2026 v4 drive log
// (obd2-sniff/decode/README.md 'v4 drive'), except the alarm demos and IAT / battery / tilt.
struct Demo { const char* name; int role; };
static const Demo DEMOS[] = {
  {"g1_egt_normal", 1}, {"g1_egt_warn", 1}, {"g1_egt_alarm_blink", 1}, {"g1_egt_alarm_muted", 1},
  {"g1_egt_focused", 1}, {"g1_egt_peak_history", 1}, {"g1_settings_browse", 1}, {"g1_settings_edit", 1},
  {"g1_egt_no_probe", 1}, {"g1_peak_reset_toast", 1},
  {"g2_boost_pull", 2}, {"g2_boost_cruise", 2}, {"g2_exhaust_brake", 2}, {"g2_exhaust_brake_peak_caution", 2},
  {"g2_boost_alarm_demo", 2}, {"g2_peaks", 2}, {"g2_settings", 2}, {"g2_all_focused", 2},
  {"g3_rail_idle", 3}, {"g3_rail_pull", 3}, {"g3_rail_lag_alarm_demo", 3}, {"g3_rail_low_alarm_demo", 3},
  {"g3_load_pedal", 3}, {"g3_intake_air", 3}, {"g3_battery", 3}, {"g3_pitch_roll", 3}, {"g3_peaks", 3}, {"g3_settings", 3},
  {"no_signal", 1},
};
int ui_demo_count() { return sizeof(DEMOS) / sizeof(DEMOS[0]); }
const char* ui_demo_name(int i) { return DEMOS[i].name; }
int ui_demo_role(int i) { return DEMOS[i].role; }

void ui_demo_build(int i, G3Packet& p, UiLocal& L) {
  memset(&p, 0, sizeof p);
  for (int s = 0; s < S_COUNT; s++) p.set_val[s] = G3_SETTINGS[s].def;
  p.flags = F_CAN_OK | F_EGT_PROBE | F_EBP_SUPPORTED | F_EB_BCAST;
  p.valid = 0xFFFF; p.brightness = 80;
  float* v = p.val;
  v[V_EGT] = 985; v[V_BOOST] = 9.0f; v[V_EBP] = 9.0f; v[V_FRP_ACT] = 8000; v[V_FRP_CMD] = 8150;
  v[V_LOAD] = 30; v[V_PEDAL] = 22; v[V_IAT] = 104; v[V_BATT] = 14.2f; v[V_RPM] = 1650; v[V_BRAKE_HP] = 0;
  float* pk = p.peak;   // drive peaks (Nov 22 2026)
  pk[V_EGT] = 1288; pk[V_BOOST] = 32.3f; pk[V_EBP] = 66.0f; pk[V_BRAKE_HP] = 86;
  pk[V_FRP_ACT] = 25524; pk[V_FRP_CMD] = 25696; pk[V_LOAD] = 82; pk[V_PEDAL] = 82; pk[V_RPM] = 2734;
  pk[V_IAT] = 131; pk[V_BATT] = 13.1f;
  L.role = DEMOS[i].role; L.link_ok = true; L.now_ms = 100; L.imu_ok = true; L.pitch = 0; L.roll = 0;
  L.hist_n = 0; L.hist_head = 0; L.toast_until = 0;
  for (int k = 0; k < UI_HIST_N; k++) {   // synthetic 2-minute history (EGT: tow up a grade; boost: pulls to ~32 psi)
    float t = k / (float)UI_HIST_N;
    float h = L.role == 1 ? 700 + 560 * sinf(t * 3.1416f) + 40 * sinf(t * 40)
                          : 4 + 27 * sinf(t * 3.1416f) * sinf(t * 3.1416f) + 1.5f * sinf(t * 31);
    ui_hist_push(L, h);
  }
  const char* n = DEMOS[i].name;
  if (!strcmp(n, "g1_egt_warn")) { v[V_EGT] = 1292; p.alarms = A_EGT_WARN; }
  else if (!strcmp(n, "g1_egt_alarm_blink")) { v[V_EGT] = 1436; pk[V_EGT] = 1436; p.alarms = A_EGT_WARN | A_EGT_ALARM; }
  else if (!strcmp(n, "g1_egt_alarm_muted")) { v[V_EGT] = 1418; pk[V_EGT] = 1436; p.alarms = A_EGT_WARN | A_EGT_ALARM; p.flags |= F_MUTED; }
  else if (!strcmp(n, "g1_egt_focused")) { p.focus = FOCUS_G1; v[V_EGT] = 1105; }
  else if (!strcmp(n, "g1_egt_peak_history")) { p.focus = FOCUS_G1; p.page[0] = PAGE_PEAK; v[V_EGT] = 1105; }
  else if (!strcmp(n, "g1_settings_browse")) { p.focus = FOCUS_G1; p.page[0] = PAGE_SETTINGS; p.set_idx = 0; }
  else if (!strcmp(n, "g1_settings_edit")) { p.focus = FOCUS_G1; p.page[0] = PAGE_SETTINGS; p.set_idx = 1; p.flags |= F_SET_EDIT; p.edit_val = 1450; }
  else if (!strcmp(n, "g1_egt_no_probe")) { p.valid &= ~(1 << V_EGT); p.flags &= ~F_EGT_PROBE; p.flags |= F_TEST_MODE; }
  else if (!strcmp(n, "g1_peak_reset_toast")) { pk[V_EGT] = 1105; v[V_EGT] = 1105; L.toast_until = 2000; strcpy(L.toast, "PEAK RESET"); }
  // gauge 2: P6 pull, cruise, B7 brake, B1 brake peak
  else if (!strcmp(n, "g2_boost_pull")) { v[V_BOOST] = 32.3f; v[V_EBP] = 51.0f; v[V_PEDAL] = 82; v[V_LOAD] = 82; v[V_RPM] = 1980; }
  else if (!strcmp(n, "g2_boost_cruise")) { v[V_BOOST] = 9.0f; v[V_EBP] = 9.0f; v[V_PEDAL] = 22; }
  else if (!strcmp(n, "g2_exhaust_brake")) { p.flags |= F_G2_EBP; v[V_BOOST] = 2.6f; v[V_EBP] = 58.0f; v[V_BRAKE_HP] = 86; v[V_PEDAL] = 0; v[V_RPM] = 1700; }
  else if (!strcmp(n, "g2_exhaust_brake_peak_caution")) { p.flags |= F_G2_EBP; v[V_BOOST] = 2.3f; v[V_EBP] = 66.0f; v[V_BRAKE_HP] = 81; v[V_PEDAL] = 0; p.alarms = A_EBP_WARN; }
  else if (!strcmp(n, "g2_boost_alarm_demo")) { v[V_BOOST] = 38.5f; v[V_EBP] = 55.0f; v[V_PEDAL] = 100; p.alarms = A_BOOST_WARN | A_BOOST_ALARM; }
  else if (!strcmp(n, "g2_peaks")) { p.focus = FOCUS_G2; p.page[1] = PAGE_PEAK; }
  else if (!strcmp(n, "g2_all_focused")) { p.focus = FOCUS_ALL; v[V_BOOST] = 25.8f; v[V_EBP] = 35.8f; p.flags |= F_TEST_MODE | F_SWEEP; }
  else if (!strcmp(n, "g2_settings")) { p.focus = FOCUS_G2; p.page[1] = PAGE_SETTINGS; p.set_idx = 2; }
  // gauge 3: parked idle median, P6 pull, demos
  else if (!strcmp(n, "g3_rail_idle")) { p.util_page = UP_FRP; v[V_FRP_ACT] = 4635; v[V_FRP_CMD] = 4696; v[V_RPM] = 700; }
  else if (!strcmp(n, "g3_rail_pull")) { p.util_page = UP_FRP; v[V_FRP_ACT] = 25500; v[V_FRP_CMD] = 25700; }
  else if (!strcmp(n, "g3_rail_lag_alarm_demo")) { p.util_page = UP_FRP; v[V_FRP_ACT] = 18000; v[V_FRP_CMD] = 21500; p.alarms = A_FRP_MM; }
  else if (!strcmp(n, "g3_rail_low_alarm_demo")) { p.util_page = UP_FRP; v[V_FRP_ACT] = 3600; v[V_FRP_CMD] = 4700; v[V_RPM] = 700; p.alarms = A_FRP_LOW; }
  else if (!strcmp(n, "g3_load_pedal")) { p.util_page = UP_LOAD; v[V_LOAD] = 82; v[V_PEDAL] = 82; }
  else if (!strcmp(n, "g3_intake_air")) { p.util_page = UP_IAT; v[V_IAT] = 118; }
  else if (!strcmp(n, "g3_battery")) { p.util_page = UP_BATT; v[V_BATT] = 14.1f; }
  else if (!strcmp(n, "g3_pitch_roll")) { p.util_page = UP_TILT; L.pitch = 4.5f; L.roll = -6.0f; }
  else if (!strcmp(n, "g3_peaks")) { p.focus = FOCUS_G3; p.page[2] = PAGE_PEAK; }
  else if (!strcmp(n, "g3_settings")) { p.focus = FOCUS_G3; p.page[2] = PAGE_SETTINGS; p.set_idx = 1; }
  else if (!strcmp(n, "no_signal")) { L.link_ok = false; }
}
