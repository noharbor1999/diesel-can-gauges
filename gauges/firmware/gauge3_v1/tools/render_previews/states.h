// states.h - every screen a gauge can show, for the PC tests. The first 50 match /home/claude/ui/states.json.
#pragma once
#include "../../display/looks.h"
#include <functional>
#include <math.h>
#include <string.h>
#include <vector>
struct S { const char *id, *group, *cap; int role; std::function<void(G3Packet&, UiLocal&)> f; };
#define F []([[maybe_unused]] G3Packet& p, [[maybe_unused]] UiLocal& L)
#define V(x) p.val[x]
#define AL(x) p.alarms |= (x)
static void toast(UiLocal& L, const char* s) { L.toast_until = 20000; strcpy(L.toast, s); }
static std::vector<S> T = {
 {"egt_normal","EGT","Normal",1,F{}},
 {"egt_warn","EGT","Warning, over 1,250",1,F{V(V_EGT)=1292;AL(A_EGT_WARN);}},
 {"egt_high","EGT","Alarm, over 1,400. Blinks and buzzes",1,F{V(V_EGT)=1436;p.peak[V_EGT]=1436;AL(A_EGT_WARN|A_EGT_ALARM);}},
 {"egt_muted","EGT","Alarm, buzzer muted",1,F{V(V_EGT)=1418;p.peak[V_EGT]=1436;AL(A_EGT_WARN|A_EGT_ALARM);p.flags|=F_MUTED;}},
 {"egt_probe","EGT","Probe fault",1,F{p.valid&=~(1<<V_EGT);p.flags&=~F_EGT_PROBE;}},
 {"egt_nodata","EGT","No reading yet",1,F{p.valid&=~(1<<V_EGT);}},
 {"egt_peak","EGT","Peak and last 2 minutes",1,F{p.focus=FOCUS_G1;p.page[0]=PAGE_PEAK;V(V_EGT)=1105;}},
 {"egt_peak_new","EGT","Peak page just after start-up",1,F{p.focus=FOCUS_G1;p.page[0]=PAGE_PEAK;V(V_EGT)=420;p.peak[V_EGT]=420;L.hist_n=0;}},
 {"egt_set","EGT","Settings",1,F{p.focus=FOCUS_G1;p.page[0]=PAGE_SETTINGS;}},
 {"egt_set_edit","EGT","Changing a setting",1,F{p.focus=FOCUS_G1;p.page[0]=PAGE_SETTINGS;p.set_idx=1;p.flags|=F_SET_EDIT;p.edit_val=1450;}},
 {"boost_cruise","BOOST / EXHAUST BRAKE","Boost, cruising",2,F{}},
 {"boost_pull","BOOST / EXHAUST BRAKE","Boost, pulling hard",2,F{V(V_BOOST)=32.3f;V(V_EBP)=51;}},
 {"boost_warn","BOOST / EXHAUST BRAKE","Boost warning, over 35",2,F{V(V_BOOST)=36.1f;V(V_EBP)=53;AL(A_BOOST_WARN);}},
 {"boost_high","BOOST / EXHAUST BRAKE","Boost alarm, over 38",2,F{V(V_BOOST)=38.5f;V(V_EBP)=55;AL(A_BOOST_WARN|A_BOOST_ALARM);}},
 {"boost_muted","BOOST / EXHAUST BRAKE","Boost alarm, muted",2,F{V(V_BOOST)=38.5f;V(V_EBP)=55;AL(A_BOOST_WARN|A_BOOST_ALARM);p.flags|=F_MUTED;}},
 {"boost_noebp","BOOST / EXHAUST BRAKE","Truck gives no back pressure",2,F{p.valid&=~(1<<V_EBP);p.flags&=~F_EBP_SUPPORTED;}},
 {"boost_nodata","BOOST / EXHAUST BRAKE","No reading yet",2,F{p.valid&=~((1<<V_BOOST)|(1<<V_EBP));}},
 {"brake","BOOST / EXHAUST BRAKE","Exhaust brake on, switches by itself",2,F{p.flags|=F_G2_EBP;V(V_BOOST)=2.6f;V(V_EBP)=58;V(V_BRAKE_HP)=86;}},
 {"brake_warn","BOOST / EXHAUST BRAKE","Brake warning, over 65",2,F{p.flags|=F_G2_EBP;V(V_BOOST)=2.3f;V(V_EBP)=66;V(V_BRAKE_HP)=81;AL(A_EBP_WARN);}},
 {"brake_high","BOOST / EXHAUST BRAKE","Brake alarm, over 70",2,F{p.flags|=F_G2_EBP;V(V_BOOST)=2.3f;V(V_EBP)=71.5f;V(V_BRAKE_HP)=92;AL(A_EBP_WARN|A_EBP_ALARM);}},
 {"boost_peaks","BOOST / EXHAUST BRAKE","Peaks and last 2 minutes",2,F{p.focus=FOCUS_G2;p.page[1]=PAGE_PEAK;}},
 {"boost_set","BOOST / EXHAUST BRAKE","Settings",2,F{p.focus=FOCUS_G2;p.page[1]=PAGE_SETTINGS;p.set_idx=2;}},
 {"boost_set_edit","BOOST / EXHAUST BRAKE","Changing a setting",2,F{p.focus=FOCUS_G2;p.page[1]=PAGE_SETTINGS;p.set_idx=4;p.flags|=F_SET_EDIT;p.edit_val=1.2f;}},
 {"rail_idle","UTILITY","Rail pressure, idling",3,F{V(V_FRP_ACT)=4635;V(V_FRP_CMD)=4696;}},
 {"rail_pull","UTILITY","Rail pressure, pulling hard",3,F{V(V_FRP_ACT)=25500;V(V_FRP_CMD)=25700;}},
 {"rail_lag","UTILITY","Rail lag alarm, 2,500 behind",3,F{V(V_FRP_ACT)=18000;V(V_FRP_CMD)=21500;AL(A_FRP_MM);}},
 {"rail_low","UTILITY","Rail low alarm, under 4,000",3,F{V(V_FRP_ACT)=3600;V(V_FRP_CMD)=4700;AL(A_FRP_LOW);}},
 {"rail_muted","UTILITY","Rail alarm, muted",3,F{V(V_FRP_ACT)=18000;V(V_FRP_CMD)=21500;AL(A_FRP_MM);p.flags|=F_MUTED;}},
 {"rail_nodata","UTILITY","No reading yet",3,F{p.valid&=~((1<<V_FRP_ACT)|(1<<V_FRP_CMD));}},
 {"load","UTILITY","Engine load and pedal",3,F{p.util_page=UP_LOAD;V(V_LOAD)=82;V(V_PEDAL)=74;}},
 {"iat","UTILITY","Intake air",3,F{p.util_page=UP_IAT;V(V_IAT)=118;}},
 {"iat_hot","UTILITY","Intake air warning, over 150",3,F{p.util_page=UP_IAT;V(V_IAT)=158;AL(A_IAT_WARN);}},
 {"batt","UTILITY","Battery",3,F{p.util_page=UP_BATT;V(V_BATT)=14.1f;}},
 {"batt_low","UTILITY","Battery warning, under 12.0",3,F{p.util_page=UP_BATT;V(V_BATT)=11.6f;AL(A_BATT_LOW);}},
 {"tilt","UTILITY","Pitch and roll",3,F{p.util_page=UP_TILT;L.pitch=4.5f;L.roll=-6;}},
 {"tilt_na","UTILITY","Tilt sensor missing",3,F{p.util_page=UP_TILT;L.imu_ok=false;}},
 {"util_banner","UTILITY","Rail alarm while on another page",3,F{p.util_page=UP_BATT;V(V_BATT)=14.1f;V(V_FRP_ACT)=18000;V(V_FRP_CMD)=21500;AL(A_FRP_MM);}},
 {"util_peaks","UTILITY","Peaks",3,F{p.focus=FOCUS_G3;p.page[2]=PAGE_PEAK;}},
 {"util_set","UTILITY","Settings",3,F{p.focus=FOCUS_G3;p.page[2]=PAGE_SETTINGS;p.set_idx=1;}},
 {"util_set_edit","UTILITY","Changing a setting",3,F{p.focus=FOCUS_G3;p.page[2]=PAGE_SETTINGS;p.set_idx=2;p.flags|=F_SET_EDIT;p.edit_val=12.3f;}},
 {"selected","ANY GAUGE","Selected with the knob",1,F{p.focus=FOCUS_G1;V(V_EGT)=1105;}},
 {"toast_peak","ANY GAUGE","Message: peak reset",1,F{V(V_EGT)=1105;p.peak[V_EGT]=1105;toast(L,"PEAK RESET");}},
 {"toast_bright","ANY GAUGE","Message: brightness",2,F{toast(L,"BRIGHT 55%");}},
 {"toast_level","ANY GAUGE","Message: level set, pitch page",3,F{p.util_page=UP_TILT;p.focus=FOCUS_G3;toast(L,"LEVEL SET");}},
 {"no_can","ANY GAUGE","No data from the truck",2,F{p.flags&=~F_CAN_OK;p.valid=1<<V_EGT;}},
 {"test","ANY GAUGE","Bench test",1,F{p.flags|=F_TEST_MODE;}},
 {"test_sweep","ANY GAUGE","Bench test, sweep running",2,F{V(V_BOOST)=25.8f;V(V_EBP)=36;p.flags|=F_TEST_MODE|F_SWEEP;}},
 {"nosig_1","ANY GAUGE","Lost the hub, gauge 1",1,F{L.link_ok=false;}},
 {"nosig_2","ANY GAUGE","Lost the hub, gauge 2",2,F{L.link_ok=false;}},
 {"nosig_3","ANY GAUGE","Lost the hub, gauge 3",3,F{L.link_ok=false;}},
 // --- states that the 50 pictures do not have ---
 {"x_look_browse","EXTRA","Settings, LOOK row",1,F{p.focus=FOCUS_G1;p.page[0]=PAGE_SETTINGS;p.set_idx=2;}},
 {"x_look_trial","EXTRA","LOOK on trial: main page, its name",2,F{p.focus=FOCUS_G2;p.page[1]=PAGE_SETTINGS;p.set_idx=5;p.flags|=F_SET_EDIT;p.edit_val=p.look[1];}},
 {"x_look_trial2","EXTRA","LOOK on trial: how to save",1,F{p.focus=FOCUS_G1;p.page[0]=PAGE_SETTINGS;p.set_idx=2;p.flags|=F_SET_EDIT;p.edit_val=p.look[0];L.now_ms=3000;}},
 {"x_look_all","EXTRA","Settings, LOOK ALL, gauges differ",3,F{p.focus=FOCUS_G3;p.page[2]=PAGE_SETTINGS;p.set_idx=5;p.set_val[S_LOOK_ALL]=-1;}},
 {"x_ebp_hidden","EXTRA","Back pressure alarm while BOOST shows",2,F{V(V_BOOST)=30;V(V_EBP)=74;AL(A_EBP_WARN|A_EBP_ALARM);}},
 {"x_ebp_hidden_muted","EXTRA","The same, muted",2,F{V(V_BOOST)=30;V(V_EBP)=74;AL(A_EBP_WARN|A_EBP_ALARM);p.flags|=F_MUTED;}},
 {"x_both","EXTRA","Boost and back pressure alarm",2,F{V(V_BOOST)=39;V(V_EBP)=74;AL(A_EBP_WARN|A_EBP_ALARM|A_BOOST_WARN|A_BOOST_ALARM);}},
 {"x_brake_muted","EXTRA","Brake alarm, muted",2,F{p.flags|=F_G2_EBP|F_MUTED;V(V_EBP)=71.5f;V(V_BRAKE_HP)=92;AL(A_EBP_WARN|A_EBP_ALARM);}},
 {"x_hot_and_rail","EXTRA","Hot intake and rail alarm",3,F{p.util_page=UP_IAT;V(V_IAT)=158;V(V_FRP_ACT)=18000;V(V_FRP_CMD)=21500;AL(A_IAT_WARN|A_FRP_MM);}},
 {"x_tilt_rail","EXTRA","Tilt and rail alarm",3,F{p.util_page=UP_TILT;L.pitch=-12.5f;L.roll=21;AL(A_FRP_MM);}},
 {"x_set_alarm","EXTRA","Settings during an alarm",1,F{V(V_EGT)=1436;p.focus=FOCUS_G1;p.page[0]=PAGE_SETTINGS;AL(A_EGT_WARN|A_EGT_ALARM);p.flags|=F_TEST_MODE;}},
 {"x_limits","EXTRA","Limits changed by the driver",1,F{V(V_EGT)=1120;p.set_val[S_EGT_WARN]=1000;p.set_val[S_EGT_ALARM]=1200;AL(A_EGT_WARN);}},
 {"x_rail_zero","EXTRA","Engine off",3,F{V(V_FRP_ACT)=0;V(V_FRP_CMD)=0;}},
 {"x_dark_high","EXTRA","EGT alarm, dark half of the blink",1,F{V(V_EGT)=1436;p.peak[V_EGT]=1436;AL(A_EGT_WARN|A_EGT_ALARM);L.now_ms=300;}},
 {"x_dark_brake","EXTRA","Brake alarm, dark half",2,F{p.flags|=F_G2_EBP;V(V_EBP)=71.5f;V(V_BRAKE_HP)=92;AL(A_EBP_WARN|A_EBP_ALARM);L.now_ms=300;}},
 {"x_dark_rail","EXTRA","Rail alarm, dark half",3,F{V(V_FRP_ACT)=18000;V(V_FRP_CMD)=21500;AL(A_FRP_MM);L.now_ms=300;}},
};
static void build_state(size_t i, int look, G3Packet& p, UiLocal& L) {
  ui_demo_build(0, p, L); L.hist_n = 0; L.hist_head = 0; L.role = T[i].role;
  for (int k = 0; k < UI_HIST_N; k++) {
    float t = k / (float)UI_HIST_N;
    ui_hist_push(L, L.role == 1 ? 700 + 560 * sinf(t * 3.1416f) + 40 * sinf(t * 40) : 4 + 27 * sinf(t * 3.1416f) * sinf(t * 3.1416f) + 1.5f * sinf(t * 31));
  }
  for (int g = 0; g < 3; g++) { p.look[g] = (uint8_t)look; p.set_val[S_LOOK1 + g] = look; }
  p.set_val[S_LOOK_ALL] = look;
  T[i].f(p, L);
}
