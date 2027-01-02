// Runs the real hub.ino on a PC: knob, looks, saved settings, EGT faults. Build: run.sh beside this file.
#include "Arduino.h"
#include "Preferences.h"
#include <initializer_list>
uint32_t mock_ms = 1000; std::string mock_out; uint32_t mock_frame = 0; std::map<std::string, float> nvs; MockSerial Serial(true), Serial0(false);
static int bit_no = 0;
#include "../../hub/hub.ino"
// --- the MAX31855 on its three pins ---
void digitalWrite(int pin, int v) { static int clk = 0; if (pin == PIN_EGT_CS && !v) bit_no = 31; if (pin == PIN_EGT_SCK) { if (clk && !v) bit_no--; clk = v; } }
int digitalRead(int pin) { return pin == PIN_EGT_SO && bit_no >= 0 ? (mock_frame >> bit_no) & 1 : 0; }
// --- no truck ---
static G3Packet last; void esp_now_send(const uint8_t*, const uint8_t* d, size_t n) { if (g3_check(d, (int)n)) memcpy(&last, d, n); else { puts("BAD PACKET"); exit(1); } }
void obd_begin(int, int, Print*) {} bool obd_value(RawId, float*, uint32_t) { return false; } bool obd_can_ok() { return true; } bool obd_discovered() { return true; } bool obd_ebp_supported() { return true; }
uint32_t obd_rx_frames() { return 0; } uint32_t obd_tx_errors() { return 0; } void obd_request_probe() {}
static KnobEvents ev; void knob_begin(int, int, int) {} KnobEvents knob_poll() { KnobEvents e = ev; ev = KnobEvents(); return e; }

static int bad = 0;
#define T(x) do { if (!(x)) { bad++; printf("FAIL line %d: %s\n", __LINE__, #x); } } while (0)
static void step(int ms = 250) { for (int i = 0; i < ms; i += 50) { mock_ms += 50; loop(); } }
static void turn(int d) { ev.turn = d; step(50); }
static void click() { ev.click = true; step(50); }
static void hold() { ev.hold = true; step(50); }
static std::string say(const char* s) { char b[80]; strcpy(b, s); mock_out.clear(); handle_line(b); step(50); return mock_out; }
static bool has(const std::string& s, const char* k) { return s.find(k) != std::string::npos; }
static uint32_t frame(float c, float chip, int f) { return ((uint32_t)(lroundf(c * 4) & 0x3FFF) << 18) | (f ? 1u << 16 : 0) | ((uint32_t)(lroundf(chip * 16) & 0xFFF) << 4) | f; }
static void to_settings(int focus) { hold(); while (last.focus) step(1000); for (int i = 0; i < focus; i++) click(); int n = 0; while (last.page[focus - 1] != PAGE_SETTINGS && n++ < 12) turn(1); }

int main() {
  nvs["s0"] = 1300; nvs["s7"] = 3000; nvs["s11"] = 77; nvs["s12"] = LOOK_TODAY;            // settings of the old firmware, one nonsense look, one good look
  mock_frame = frame(500, 25, 0); setup(); step();
  T(last.version == 3 && last.set_val[S_EGT_WARN] == 1300 && last.set_val[S_FRP_MM] == 3000 && last.set_val[S_EGT_ALARM] == 1400);
  T(last.look[0] == LOOK_DEFAULT && last.look[1] == LOOK_TODAY && last.look[2] == LOOK_DEFAULT && last.set_val[S_LOOK_ALL] == -1);
  // every setting can be reached, and turning past both ends leaves the page
  for (int g = 1; g <= 3; g++) { to_settings(g); T(last.page[g - 1] == PAGE_SETTINGS && last.set_idx == 0); for (int i = 1; i < g3_settings_count(g); i++) { turn(1); T(last.set_idx == i); } turn(1); T(last.page[g - 1] == PAGE_MAIN); }
  T(g3_settings_count(1) == 3 && g3_settings_count(2) == 6 && g3_settings_count(3) == 6);
  // EGT LOOK: trial shows at once, hold cancels, click saves
  to_settings(1); turn(1); turn(1); T(g3_settings_id(1, last.set_idx) == S_LOOK1); click(); T(last.flags & F_SET_EDIT); int a = last.look[0];
  turn(1); T(last.look[0] != a && G3_LOOKS[last.look[0]].ready && last.look[1] == LOOK_TODAY && last.set_val[S_LOOK1] == a); hold(); T(last.look[0] == a && !(last.flags & F_SET_EDIT));
  click(); turn(1); int b = last.look[0]; click(); T(last.look[0] == b && last.set_val[S_LOOK1] == b && nvs["s11"] == b && !(last.flags & F_SET_EDIT));
  for (int i = 0, n = 0; i < LOOK_COUNT; i++) { n += G3_LOOKS[i].ready; if (i == LOOK_COUNT - 1) { click(); for (int k = 0; k < n; k++) turn(-1); T(last.look[0] == b); hold(); } }   // a full round ends where it began
  // a trial lasts longer than the normal 8 s, then goes back by itself
  click(); turn(1); int c = last.look[0]; step(12000); T(last.look[0] == c && last.focus == FOCUS_G1); step(20000); T(last.look[0] == b && last.focus == 0 && last.page[0] == PAGE_MAIN);
  to_settings(1); step(9000); T(last.focus == 0);
  // LOOK ALL from MIXED: starts at gauge 3's look, moves all three, saves three, never stores itself
  say("look 1 classic"); say("look 2 blackout"); say("look 3 classic"); T(last.set_val[S_LOOK_ALL] == -1);
  to_settings(3); for (int i = 0; i < 5; i++) turn(1); T(g3_settings_id(3, last.set_idx) == S_LOOK_ALL); click(); T(last.look[0] == LOOK_TODAY && last.look[1] == LOOK_TODAY && last.look[2] == LOOK_TODAY);
  hold(); T(last.look[1] == LOOK_BLACKOUT); click(); click(); T(last.set_val[S_LOOK_ALL] == (float)LOOK_TODAY && nvs["s12"] == (float)LOOK_TODAY && !nvs.count("s14"));
  // console
  T(has(say("look"), "gauge 1 = CLASSIC")); T(has(say("look all blackout"), "gauge 3 = BLACKOUT") && last.look[0] == LOOK_BLACKOUT); T(has(say("look 2 99"), "no such look")); T(has(say("look 5 classic"), "usage")); T(has(say("look 1"), "usage"));
  T(look_find("old", "iron") == LOOK_OLD_IRON && look_find("risingfill", nullptr) == LOOK_RISING_FILL && look_find("zzz", nullptr) == -1);
  if (!G3_LOOKS[LOOK_FACTORY].ready) T(has(say("look 1 factory"), "not ready") && last.look[0] == LOOK_BLACKOUT);
  T(has(say("settings"), "LOOK ALL")); T(has(say("setting 11 1"), "gauge 1 = CLASSIC") && last.look[0] == 1); T(has(say("setting 14 0"), "gauge 1 = BLACKOUT") && last.look[0] == 0); T(has(say("setting 1 1500"), "saved") && nvs["s1"] == 1500); T(has(say("setting 15 0"), "usage"));
  say("look 1 classic"); say("defaults"); T(last.set_val[S_EGT_ALARM] == 1400 && last.look[0] == LOOK_DEFAULT);
  // a normal setting still edits in its own steps
  to_settings(1); click(); turn(1); T(last.edit_val == 1260); click(); T(nvs["s0"] == 1260);
  step(9000);
  // EGT: each fault by itself, and the short-to-ground option
  mock_frame = frame(600, 30, 0); step(3000); T((last.valid & 1) && (last.flags & F_EGT_PROBE) && fabsf(last.val[V_EGT] - 1112) < 1); T(has(say("egt"), "600.00 C") && has(mock_out, "30.00 C") && has(mock_out, "fault now        none"));
  const char* w[] = {"OPEN", "SHORT TO GROUND", "SHORT TO VCC"};
  for (int i = 0; i < 3; i++) { mock_frame = frame(600, 30, 1 << i); step(1500); T(!(last.valid & 1) && !(last.flags & F_EGT_PROBE)); T(has(say("egt"), w[i])); T(has(mock_out, "no, shows a probe fault")); }
  mock_frame = frame(600, 30, 2); T(has(say("egt ground on"), "ON") && nvs["egtgnd"] == 1); step(1500); T((last.valid & 1) && (last.flags & F_EGT_PROBE));
  for (int f : {1, 3, 4, 6}) { mock_frame = frame(600, 30, f); step(1500); T(!(last.valid & 1)); }
  T(has(say("egt ground off"), "off") && nvs["egtgnd"] == 0); mock_frame = frame(600, 30, 2); step(1500); T(!(last.valid & 1)); T(has(say("egt ground"), "usage"));
  for (uint32_t r : {0u, 0xFFFFFFFFu}) { mock_frame = r; step(1500); T(!(last.valid & 1)); T(has(say("egt"), "NO ANSWER")); }
  T(has(say("status"), "fault: NO ANSWER")); mock_frame = frame(600, 30, 0); step(1500); T(last.valid & 1);
  // RAIL LAG needs a running engine: key on with the engine off must stay quiet (cmd about 4,600 psi, rail about 50)
  say("clear all"); say("set frp_cmd 4641"); say("set frp_act 60"); say("set rpm 0"); step(3000); T(!(last.alarms & A_FRP_MM));
  say("set rpm 700"); step(500); T(!(last.alarms & A_FRP_MM)); step(2500); T(last.alarms & A_FRP_MM);
  say("set rpm 0"); step(3000); T(!(last.alarms & A_FRP_MM));
  say("set rpm 1650"); say("set frp_cmd 21500"); say("set frp_act 18000"); step(3000); T(last.alarms & A_FRP_MM); say("clear all"); step(3000); T(!(last.alarms & A_FRP_MM));
  // radio power: starts at the limit, can be changed and is saved, nonsense is refused
  T(has(say("txpower"), "radio power = 11.00 dBm")); T(has(say("status"), "radio=11.00 dBm"));
  T(has(say("txpower 8.5"), "radio power = 8.50 dBm (saved)") && nvs["txq"] == 34); T(has(say("txpower 25"), "usage") && nvs["txq"] == 34); T(has(say("txpower 1"), "usage"));
  T(has(say("txpower 11"), "11.00 dBm (saved)") && nvs["txq"] == 44);
  // everything together for a while
  say("sweep on"); srand(3); for (int i = 0; i < 20000; i++) { int r = rand() % 12; if (r < 5) ev.turn = rand() % 7 - 3; else if (r == 5) ev.click = true; else if (r == 6) ev.hold = true; step(50 * (1 + rand() % 4)); T(last.look[0] < LOOK_COUNT && G3_LOOKS[last.look[0]].ready && last.set_idx < 8); if (bad > 5) break; }
  printf("hub: %s (packet %zu of 250 bytes)\n", bad ? "FAILED" : "all passed", sizeof(G3Packet)); return bad != 0;
}
