#include "vice_config.h"

#include <cmath>
#include <iostream>
#include <stdexcept>
#include <string>

static void check(bool ok, const char* msg) {
    if (!ok) throw std::runtime_error(msg);
}

int main() {
    // 1. Defaults & clamping
    ViceConfig cfg;
    check(cfg.enabled, "default enabled");
    check(cfg.npc_max_lines == 1, "default npc_max_lines == 1");
    check(cfg.menu_combo == 0, "default menu_combo == 0 (touchpad left)");

    cfg.npc_max_lines = -5;
    cfg.police_font_scale = 9.0f;
    cfg.menu_combo = 99;
    cfg.clamp_all();
    check(cfg.npc_max_lines == 0, "npc_max_lines clamps to 0");
    check(std::fabs(cfg.police_font_scale - 2.50f) < 1e-4f, "police_font_scale clamps to 2.50");
    check(cfg.menu_combo == 5, "menu_combo clamps to 5");

    // 2. npc_max_lines=0 & community npc_enabled=0 compatibility
    ViceConfig c2;
    c2.apply_kv("npc_enabled", "0");
    c2.clamp_all();
    check(c2.npc_max_lines == 0, "npc_enabled=0 disables NPC lines");
    check(std::fabs(c2.npc_min_gain - 0.045f) < 1e-4f, "disabling NPC preserves npc_min_gain");

    c2.apply_kv("npc_enabled", "1");
    check(c2.npc_max_lines == 1, "npc_enabled=1 restores 1 NPC line from 0");

    c2.apply_kv("npc_max_lines", "2");
    c2.apply_kv("npc_enabled", "1");
    check(c2.npc_max_lines == 2, "npc_enabled=1 preserves explicit 2 lines");

    // 3. JSON roundtrip including npc_max_lines == 0
    ViceConfig c3;
    c3.npc_max_lines = 0;
    c3.lyrics_bilingual = false;
    c3.menu_combo = 2;
    c3.lyrics_font_scale = 1.35f;
    std::string js = c3.to_json();
    check(js.find("\"npc_max_lines\":0") != std::string::npos, "to_json emits npc_max_lines:0");

    ViceConfig c4;
    c4.apply_json(js);
    check(c4.npc_max_lines == 0, "apply_json preserves npc_max_lines=0");
    check(!c4.lyrics_bilingual, "apply_json preserves lyrics_bilingual=false");
    check(c4.menu_combo == 2, "apply_json preserves menu_combo=2");
    check(std::fabs(c4.lyrics_font_scale - 1.35f) < 1e-3f, "apply_json preserves lyrics_font_scale");

    // 4. Police tactical event classification
    auto rb = classify_tactical_event("dispatch", "前方已部署路障", "");
    check(rb.kind == PoliceTacticalKind::Roadblock, "roadblock classified");
    auto lost = classify_tactical_event("police", "我们失去目视了", "");
    check(lost.kind == PoliceTacticalKind::TargetLost && lost.breathing, "target lost breathing");
    auto disp = classify_tactical_event("dispatch", "收到，正在赶往现场", "");
    check(disp.kind == PoliceTacticalKind::NormalDispatch, "ordinary dispatch not misclassified as air unit");
    auto air = classify_tactical_event("air_unit", "空中监控中", "");
    check(air.kind == PoliceTacticalKind::AirUnit, "air unit classified");

    std::cout << "PASS vice_config & tactical classifier\n";
    return 0;
}
