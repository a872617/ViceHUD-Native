#pragma once
// Persistent user configuration (/data/vicehud/config.ini) & Veyra Police Event State Machine
// Shared by v0.7.0 Tactical Police Mode and upcoming v0.7.5 In-Game Native Settings Menu.

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <string>

struct ViceConfig {
    bool enabled = true;
    bool police_tactical = true;   // false = Basic (v0.5.3 smoke strips), true = Tactical (v0.7.0 animations + state machine)
    float police_bg_alpha = 0.42f;
    float police_x = 86.0f;
    float police_y = 606.0f;
    float police_font_scale = 1.0f;  // 对讲/战术卡整体缩放系数（1.0=基准；0.80–3.00）：字号、背景宽度、行距同比联动，防文字出框，热重载

    bool lyrics_enabled = true;
    bool lyrics_bilingual = true;
    bool lyrics_scroll = true;
    bool lyrics_banner = true;
    uint32_t lyrics_anim_ms = 280u;
    float lyrics_x = 2480.0f;
    float lyrics_y = 824.0f;
    float lyrics_font_scale = 1.0f;  // 歌词字号缩放系数（1.0=基准；0.80–1.40），热重载

    bool reduced_motion = false;   // true = gentle fade-only / minimal slide (friendly for MEMC / motion sensitivity)

    // 灵敏度门限（网页可调，主循环周期热重载）。调低=收更远更灵敏；调高=只收近处大声。
    float npc_min_gain = 0.016f;    // 路人 NPC 入唱门限
    float npc_keep_gain = 0.007f;   // 路人 NPC 保持迟滞门限
    float pol_min_gain = 0.016f;    // 对讲/警察入唱门限
    float pol_keep_gain = 0.007f;   // 对讲/警察保持迟滞门限
    uint32_t hysteresis_ms = 650u;  // 语音保持迟滞窗口(ms)
    // 电台发声电平门限：右侧歌词仅在电台总线增益 ≥ 该值时推送，
    // 关台/换车残留（字段未清但电平已掉 0）时据此清词。调低=更灵敏，调高=只认大声。
    float radio_world_gain = 0.350f;

    static std::string trim(const std::string& s) {
        size_t a = 0, b = s.size();
        while (a < b && std::isspace(static_cast<unsigned char>(s[a]))) ++a;
        while (b > a && std::isspace(static_cast<unsigned char>(s[b - 1]))) --b;
        return s.substr(a, b - a);
    }

    bool load(const char* path) {
        std::ifstream f(path);
        if (!f) return false;
        std::string line;
        while (std::getline(f, line)) {
            size_t hash = line.find('#');
            if (hash != std::string::npos) line.resize(hash);
            size_t eq = line.find('=');
            if (eq == std::string::npos) continue;
            std::string k = trim(line.substr(0, eq));
            std::string v = trim(line.substr(eq + 1));
            if (k == "enabled") enabled = (v != "0" && v != "false");
            else if (k == "police_mode") police_tactical = (v != "basic" && v != "0");
            else if (k == "police_bg_alpha") police_bg_alpha = std::clamp(std::strtof(v.c_str(), nullptr), 0.10f, 0.85f);
            else if (k == "police_x") police_x = std::clamp(std::strtof(v.c_str(), nullptr), 20.0f, 1800.0f);
            else if (k == "police_y") police_y = std::clamp(std::strtof(v.c_str(), nullptr), 120.0f, 1600.0f);
            else if (k == "police_font_scale") police_font_scale = std::clamp(std::strtof(v.c_str(), nullptr), 0.80f, 3.00f);
            else if (k == "lyrics_enabled") lyrics_enabled = (v != "0" && v != "false");
            else if (k == "lyrics_bilingual") lyrics_bilingual = (v != "0" && v != "false");
            else if (k == "lyrics_scroll") lyrics_scroll = (v != "0" && v != "false");
            else if (k == "lyrics_banner") lyrics_banner = (v != "0" && v != "false");
            else if (k == "lyrics_anim_ms") lyrics_anim_ms = std::clamp<uint32_t>(static_cast<uint32_t>(std::strtoul(v.c_str(), nullptr, 10)), 0u, 600u);
            else if (k == "lyrics_x") lyrics_x = std::clamp(std::strtof(v.c_str(), nullptr), 1400.0f, 3000.0f);
            else if (k == "lyrics_y") lyrics_y = std::clamp(std::strtof(v.c_str(), nullptr), 200.0f, 1600.0f);
            else if (k == "lyrics_font_scale") lyrics_font_scale = std::clamp(std::strtof(v.c_str(), nullptr), 0.80f, 1.40f);
            else if (k == "reduced_motion") reduced_motion = (v == "1" || v == "true");
            else if (k == "npc_min_gain") npc_min_gain = std::clamp(std::strtof(v.c_str(), nullptr), 0.002f, 0.200f);
            else if (k == "npc_keep_gain") npc_keep_gain = std::clamp(std::strtof(v.c_str(), nullptr), 0.001f, 0.100f);
            else if (k == "pol_min_gain") pol_min_gain = std::clamp(std::strtof(v.c_str(), nullptr), 0.002f, 0.200f);
            else if (k == "pol_keep_gain") pol_keep_gain = std::clamp(std::strtof(v.c_str(), nullptr), 0.001f, 0.100f);
            else if (k == "hysteresis_ms") hysteresis_ms = std::clamp<uint32_t>(static_cast<uint32_t>(std::strtoul(v.c_str(), nullptr, 10)), 100u, 3000u);
            else if (k == "radio_world_gain") radio_world_gain = std::clamp(std::strtof(v.c_str(), nullptr), 0.050f, 1.000f);
        }
        return true;
    }

    bool save(const char* path) const {
        FILE* f = std::fopen(path, "wb");
        if (!f) return false;
        std::fprintf(f,
            "# ViceHUD Native v0.7.0 Configuration\n"
            "enabled=%d\n"
            "police_mode=%s\n"
            "police_bg_alpha=%.2f\n"
            "police_x=%.0f\n"
            "police_y=%.0f\n"
            "police_font_scale=%.2f\n"
            "lyrics_enabled=%d\n"
            "lyrics_bilingual=%d\n"
            "lyrics_scroll=%d\n"
            "lyrics_banner=%d\n"
            "lyrics_anim_ms=%u\n"
            "lyrics_x=%.0f\n"
            "lyrics_y=%.0f\n"
            "lyrics_font_scale=%.2f\n"
            "reduced_motion=%d\n"
            "npc_min_gain=%.3f\n"
            "npc_keep_gain=%.3f\n"
            "pol_min_gain=%.3f\n"
            "pol_keep_gain=%.3f\n"
            "hysteresis_ms=%u\n"
            "radio_world_gain=%.3f\n",
            enabled ? 1 : 0,
            police_tactical ? "tactical" : "basic",
            police_bg_alpha, police_x, police_y,
            police_font_scale,
            lyrics_enabled ? 1 : 0,
            lyrics_bilingual ? 1 : 0,
            lyrics_scroll ? 1 : 0,
            lyrics_banner ? 1 : 0,
            lyrics_anim_ms,
            lyrics_x, lyrics_y, lyrics_font_scale,
            reduced_motion ? 1 : 0,
            npc_min_gain, npc_keep_gain, pol_min_gain, pol_keep_gain,
            hysteresis_ms, radio_world_gain);
        std::fclose(f);
        return true;
    }
};

enum class PoliceTacticalKind : uint8_t {
    None = 0,
    NormalDispatch,
    AirUnit,
    EmergencySupport,
    Roadblock,
    OfficerDown,
    TargetLost,
    PursuitRegained,
    StandDown,
};

struct PoliceTacticalUpdate {
    PoliceTacticalKind kind = PoliceTacticalKind::None;
    uint32_t bar_rgb = 0xE2E8F0u; // Cold white default for ordinary dispatch
    const char* tag_hex = "#E2E8F0";
    const char* status_title = nullptr;
    const char* status_detail = nullptr;
    uint32_t hold_ms = 0;
    bool breathing = false;
    bool clear_all = false;
};

inline bool contains_ci(const std::string& hay, const char* needle) {
    if (!needle || !needle[0]) return false;
    size_t nlen = std::strlen(needle);
    if (hay.size() < nlen) return false;
    for (size_t i = 0; i + nlen <= hay.size(); ++i) {
        size_t j = 0;
        for (; j < nlen; ++j) {
            unsigned char a = static_cast<unsigned char>(hay[i + j]);
            unsigned char b = static_cast<unsigned char>(needle[j]);
            if (std::tolower(a) != std::tolower(b)) break;
        }
        if (j == nlen) return true;
    }
    return false;
}

inline PoliceTacticalUpdate classify_tactical_event(const std::string& role,
                                                    const std::string& zh,
                                                    const std::string& en) {
    auto has = [&](const char* k) -> bool {
        return zh.find(k) != std::string::npos || contains_ci(en, k);
    };

    // 1. Stand down / pursuit cleared
    if (has("全体撤离") || has("取消追捕") || has("解除警戒") || has("停止搜寻") ||
        has("stand down") || has("all clear") || has("call off the pursuit")) {
        return {PoliceTacticalKind::StandDown, 0x94A3B8u, "#CBD5E1", nullptr, nullptr, 0, false, true};
    }

    // 2. Roadblock / Spike Strip (Red #EF4444)
    if (has("路障") || has("刺带") || has("钉刺") || has("拦截线") || has("封锁道路") ||
        has("roadblock") || has("spike strip") || has("barricade")) {
        return {PoliceTacticalKind::Roadblock, 0xEF4444u, "#FCA5A5",
                "战术态势", "前方已部署路障", 22000u, false, false};
    }

    // 3. Officer Down (Red #EF4444)
    if (has("警员倒地") || has("同事倒地") || has("警官倒地") || has("警员中弹") ||
        has("officer down") || has("unit down")) {
        return {PoliceTacticalKind::OfficerDown, 0xEF4444u, "#FCA5A5",
                "高危警情", "警员倒地 · 火力升级", 18000u, false, false};
    }

    // 4. Target Lost / Searching (Amber #F59E0B + breathing border/accent)
    if (has("失去目视") || has("丢失目标") || has("失去目标") || has("看不见嫌疑人") ||
        has("目标消失") || has("搜寻周边") || has("搜索区域") ||
        has("lost visual") || has("lost eyes") || has("lost sight") || has("lost the suspect")) {
        return {PoliceTacticalKind::TargetLost, 0xF59E0Bu, "#FCD34D",
                "目标丢失", "警方正在搜寻周边", 24000u, true, false};
    }

    // 5. Regained visual / active pursuit
    if (has("重新目击") || has("重新发现") || has("已发现嫌疑人") || has("已锁定目标") ||
        has("regained visual") || has("visual id") || has("eyes back on")) {
        return {PoliceTacticalKind::PursuitRegained, 0x38BDF8u, "#7DD3FC",
                "追捕态势", "警方已重新锁定目标", 10000u, false, false};
    }

    // 6. Emergency Support / SWAT / Military (Amber #F59E0B, Military Red #EF4444)
    if (role == "military" || contains_ci(role, "military") || has("军方") || has("国民警卫队")) {
        return {PoliceTacticalKind::EmergencySupport, 0xEF4444u, "#FCA5A5",
                "最高警戒", "军方单位已介入", 22000u, false, false};
    }
    if (has("特警") || has("增援") || has("紧急支援") || has("请求支援") || has("重火力") ||
        has("SWAT") || has("NOOSE") || has("backup") || has("reinforcement") || has("tactical unit")) {
        return {PoliceTacticalKind::EmergencySupport, 0xF59E0Bu, "#FCD34D",
                "紧急支援", "增援单位正在赶往现场", 18000u, false, false};
    }

    // 7. Air Unit (Cyan #38BDF8) — strictly exclude central/dispatch/airport roles to avoid false triggers
    bool is_dispatch_role = contains_ci(role, "dispatch") || contains_ci(role, "central") || contains_ci(role, "airport");
    if ((role == "air_unit" || (!is_dispatch_role && contains_ci(role, "heli"))) ||
        has("直升机已到达") || has("直升机正在") || has("空中单位已到达") ||
        has("空中监控") || has("chopper overhead") || has("air unit on scene")) {
        return {PoliceTacticalKind::AirUnit, 0x38BDF8u, "#7DD3FC",
                "空中单位", "警用直升机正在空中监控", 14000u, false, false};
    }

    // 8. Ordinary Dispatch (Cold White #E2E8F0)
    return {PoliceTacticalKind::NormalDispatch, 0xE2E8F0u, "#E2E8F0", nullptr, nullptr, 0, false, false};
}
