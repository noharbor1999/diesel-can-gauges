// looks.h - what a look file (look_<name>.cpp) gets and gives. See ADDING_A_LOOK.md.
#pragma once
#include <stddef.h>
#include "ui.h"

// A look draws the WHOLE 480x480 frame: every page of the gauge L.role (1 EGT, 2 BOOST / EXH BRAKE, 3 UTILITY),
// NO SIGNAL (L.link_ok false), selected ring, tags and message. It must first paint every pixel (the buffer holds an old frame).
typedef void (*LookFn)(Canvas& cv, const G3Packet& p, const UiLocal& L);
void look_blackout(Canvas& cv, const G3Packet& p, const UiLocal& L);
// weak = may be missing. The moment a file defines one of these, it is used. No list to edit.
#define LOOK_WEAK __attribute__((weak))
void look_today(Canvas& cv, const G3Packet& p, const UiLocal& L) LOOK_WEAK;
void look_factory(Canvas& cv, const G3Packet& p, const UiLocal& L) LOOK_WEAK;
void look_old_iron(Canvas& cv, const G3Packet& p, const UiLocal& L) LOOK_WEAK;
void look_race_dash(Canvas& cv, const G3Packet& p, const UiLocal& L) LOOK_WEAK;
void look_flight_deck(Canvas& cv, const G3Packet& p, const UiLocal& L) LOOK_WEAK;
void look_rising_fill(Canvas& cv, const G3Packet& p, const UiLocal& L) LOOK_WEAK;
bool ui_look_built(int id);

// ---- shared helpers (ui.cpp) ----
bool  ui_blink(const UiLocal& L, int period_ms = 400);       // true for the first 60 % of each period. Alarms use 400
bool  ui_valid(const G3Packet& p, int v);                    // val[v] is fresh
bool  ui_selected(const G3Packet& p, const UiLocal& L);      // the knob is on this gauge (or on all)
bool  ui_toast(const UiLocal& L);                            // L.toast is to be shown now
float ui_frac(float v, float mn, float mx);                  // 0..1, clamped
void  ui_num(char* b, size_t n, float v, int dec, bool commas = false);   // "-3,500". Nonsense values give "--"

// Settings page. Values are text, because a LOOK is shown by its name: always take them from here.
struct UiSetting { int id; const char* name; const char* unit; char value[16]; bool selected, editing, is_look; };
int  ui_setting_sel(const G3Packet& p, int role);            // highlighted row, 0 .. g3_settings_count(role) - 1
bool ui_setting_editing(const G3Packet& p, int role);
UiSetting ui_setting(const G3Packet& p, int role, int item);

// Costly background that seldom changes (a dial face with gradients): draw() runs once per key, later frames copy it.
// The key must hold everything the face depends on (look, gauge, page, limits, alarm state) and must not be 0.
// Without the buffer (not enough memory) draw() simply runs every frame.
extern uint16_t* ui_face_buf;                                // 480x480, set by display.ino
void ui_face(Canvas& cv, uint32_t key, void (*draw)(Canvas& cv, uint32_t key));
