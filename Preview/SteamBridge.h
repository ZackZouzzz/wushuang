#pragma once
#include <windows.h>
#include <shlobj.h>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>

namespace steam_platform {

// 8 Built-in & Steamworks Achievements
enum AchievementId : int {
    ACH_FIRST_SWEEP    = 0,
    ACH_SHIELD_BREAKER = 1,
    ACH_ARROW_SPLITTER = 2,
    ACH_JUST_DODGE     = 3,
    ACH_OIL_BLAST      = 4,
    ACH_BANNER_TAKEN   = 5,
    ACH_CAMP_CLEARED   = 6,
    ACH_RANK_S         = 7,
    ACH_COUNT          = 8
};

struct AchievementMeta {
    const char* apiName;
    const wchar_t* titleZh;
    const wchar_t* descZh;
    const wchar_t* titleEn;
    const wchar_t* descEn;
};

inline constexpr AchievementMeta kAchievements[ACH_COUNT] = {
    {"ACH_FIRST_SWEEP",    L"一刀五断", L"单次挥击同时命中 5 名或更多敌兵",       L"Five in One Stroke", L"Strike 5 or more enemies in a single swing"},
    {"ACH_SHIELD_BREAKER", L"碎盾先锋", L"使用挑斩或破军突刺震碎正面盾防",       L"Shield Breaker",     L"Shatter a frontal shield with Launcher or Surge"},
    {"ACH_ARROW_SPLITTER", L"挥刀断矢", L"挥刀在半空劈飞来袭敌箭",               L"Arrow Splitter",     L"Deflect an incoming arrow mid-air with your blade"},
    {"ACH_JUST_DODGE",     L"看破天机", L"迎着攻击瞬间垫步触发看破瞬闪",         L"Flash Step",         L"Trigger a Just Dodge right before an attack lands"},
    {"ACH_OIL_BLAST",      L"火牛破阵", L"引爆战场火油瓮重创敌军防线",           L"Firestarter",        L"Detonate an explosive oil jar in battle"},
    {"ACH_BANNER_TAKEN",   L"斩将夺旗", L"击败中庭营旗队长，截断敌军增援",       L"Banner Captured",    L"Defeat the Banner Captain to halt enemy reinforcements"},
    {"ACH_CAMP_CLEARED",   L"破营大捷", L"击败中军守将，通关《破营》三段战役",   L"Camp Conqueror",     L"Defeat the Camp General and clear the 3-stage campaign"},
    {"ACH_RANK_S",         L"万夫莫敌", L"在战役或演武结算中获得 S 级战功评价",  L"Peerless Warlord",   L"Achieve an S-Rank battle evaluation"}
};

struct SaveProfile {
    uint32_t magic = 0x50595356; // 'PYSV'
    uint32_t version = 2;
    uint32_t achMask = 0;
    int bestRank = 0;
    float bestCampaignSec = 0.f;
    int bestCombo = 0;
    int totalKills = 0;
    int langEnglish = 0;
    int fullscreen = 0;
    int muted = 0;
    int shake = 1;
    int weaponStyle = 0;
    // v2 settings
    int camFov = 52;
    int camSens = 10;     // 5..20 -> 0.5x..2.0x
    int softLock = 1;
    int showPopups = 1;
};

inline std::wstring saveFilePath() {
    wchar_t appData[MAX_PATH]{};
    if (SUCCEEDED(SHGetFolderPathW(nullptr, CSIDL_LOCAL_APPDATA, nullptr, SHGFP_TYPE_CURRENT, appData)) && appData[0]) {
        std::wstring dir = std::wstring(appData) + L"\\Poying";
        CreateDirectoryW(dir.c_str(), nullptr);
        return dir + L"\\save_v1.cfg";
    }
    return L"poying_save_v1.cfg";
}

inline void loadProfile(SaveProfile& out) {
    LANGID lid = GetUserDefaultUILanguage();
    out.langEnglish = ((lid & 0x3FF) == LANG_CHINESE) ? 0 : 1;
    FILE* f = _wfopen(saveFilePath().c_str(), L"rb");
    if (!f) return;
    SaveProfile tmp{};
    size_t readBytes = std::fread(&tmp, 1, sizeof(SaveProfile), f);
    if (readBytes >= offsetof(SaveProfile, camFov) && tmp.magic == 0x50595356 && (tmp.version == 1 || tmp.version == 2)) {
        if (tmp.version == 1) {
            tmp.camFov = out.camFov;
            tmp.camSens = out.camSens;
            tmp.softLock = out.softLock;
            tmp.showPopups = out.showPopups;
            tmp.version = 2;
        }
        out = tmp;
    }
    std::fclose(f);
}

inline void storeProfile(const SaveProfile& in) {
    FILE* f = _wfopen(saveFilePath().c_str(), L"wb");
    if (!f) return;
    std::fwrite(&in, sizeof(SaveProfile), 1, f);
    std::fclose(f);
}

// Dynamic zero-hard-dependency Steamworks C-ABI wrapper (activates automatically if steam_api64.dll is present)
class DynamicSteamClient {
public:
    bool active = false;

    void init() {
        dll = LoadLibraryW(L"steam_api64.dll");
        if (!dll) return;

        using FnInit = bool (__cdecl*)();
        using FnInitFlat = int (__cdecl*)(char*);
        auto fnInitFlat = reinterpret_cast<FnInitFlat>(GetProcAddress(dll, "SteamAPI_InitFlat"));
        auto fnInit = reinterpret_cast<FnInit>(GetProcAddress(dll, "SteamAPI_Init"));

        bool ok = false;
        if (fnInitFlat) {
            char errMsg[1024]{};
            ok = (fnInitFlat(errMsg) == 0);
        } else if (fnInit) {
            ok = fnInit();
        }
        if (!ok) {
            FreeLibrary(dll);
            dll = nullptr;
            return;
        }

        fnRunCallbacks = reinterpret_cast<void (__cdecl*)()>(GetProcAddress(dll, "SteamAPI_RunCallbacks"));
        fnShutdown = reinterpret_cast<void (__cdecl*)()>(GetProcAddress(dll, "SteamAPI_Shutdown"));
        fnSetAch = reinterpret_cast<bool (__cdecl*)(void*, const char*)>(
            GetProcAddress(dll, "SteamAPI_ISteamUserStats_SetAchievement"));
        fnStoreStats = reinterpret_cast<bool (__cdecl*)(void*)>(
            GetProcAddress(dll, "SteamAPI_ISteamUserStats_StoreStats"));

        const char* statsVersions[] = {
            "SteamAPI_SteamUserStats_v013",
            "SteamAPI_SteamUserStats_v012",
            "SteamAPI_SteamUserStats_v011"
        };
        for (const char* ver : statsVersions) {
            auto getter = reinterpret_cast<void* (__cdecl*)()>(GetProcAddress(dll, ver));
            if (getter) {
                userStats = getter();
                if (userStats) break;
            }
        }
        active = true;
    }

    void pump() {
        if (active && fnRunCallbacks) fnRunCallbacks();
    }

    void unlockSteamAchievement(const char* apiName) {
        if (!active || !userStats || !fnSetAch) return;
        if (fnSetAch(userStats, apiName) && fnStoreStats) {
            fnStoreStats(userStats);
        }
    }

    void shutdown() {
        if (active && fnShutdown) fnShutdown();
        if (dll) {
            FreeLibrary(dll);
            dll = nullptr;
        }
        active = false;
    }

private:
    HMODULE dll = nullptr;
    void* userStats = nullptr;
    void (__cdecl* fnRunCallbacks)() = nullptr;
    void (__cdecl* fnShutdown)() = nullptr;
    bool (__cdecl* fnSetAch)(void*, const char*) = nullptr;
    bool (__cdecl* fnStoreStats)(void*) = nullptr;
};

// Dynamic XInput Gamepad + Dual-Motor Rumble Wrapper (Xbox / Steam Input / Steam Deck)
struct XInputGamepadState {
    WORD buttons = 0;
    BYTE leftTrigger = 0;
    BYTE rightTrigger = 0;
    SHORT thumbLX = 0;
    SHORT thumbLY = 0;
    SHORT thumbRX = 0;
    SHORT thumbRY = 0;
};
struct XInputPacket {
    DWORD packetNumber = 0;
    XInputGamepadState pad{};
};
struct XInputRumble {
    WORD leftMotor = 0;
    WORD rightMotor = 0;
};

class DynamicXInput {
public:
    static constexpr WORD BTN_DPAD_UP    = 0x0001;
    static constexpr WORD BTN_DPAD_DOWN  = 0x0002;
    static constexpr WORD BTN_DPAD_LEFT  = 0x0004;
    static constexpr WORD BTN_DPAD_RIGHT = 0x0008;
    static constexpr WORD BTN_START      = 0x0010;
    static constexpr WORD BTN_BACK       = 0x0020;
    static constexpr WORD BTN_RS         = 0x0080;
    static constexpr WORD BTN_LB         = 0x0100;
    static constexpr WORD BTN_RB         = 0x0200;
    static constexpr WORD BTN_A          = 0x1000;
    static constexpr WORD BTN_B          = 0x2000;
    static constexpr WORD BTN_X          = 0x4000;
    static constexpr WORD BTN_Y          = 0x8000;

    bool connected = false;
    float stickX = 0.f, stickY = 0.f;
    float rightStickX = 0.f, rightStickY = 0.f;
    WORD pressedEdges = 0;
    bool rtEdge = false;

    void init() {
        const wchar_t* libs[] = {L"xinput1_4.dll", L"xinput1_3.dll", L"xinput9_1_0.dll"};
        for (const wchar_t* name : libs) {
            dll = LoadLibraryW(name);
            if (dll) {
                fnGetState = reinterpret_cast<DWORD (WINAPI*)(DWORD, XInputPacket*)>(GetProcAddress(dll, "XInputGetState"));
                fnSetState = reinterpret_cast<DWORD (WINAPI*)(DWORD, XInputRumble*)>(GetProcAddress(dll, "XInputSetState"));
                if (fnGetState) break;
                FreeLibrary(dll);
                dll = nullptr;
            }
        }
    }

    void poll(float dt, bool allowRumble) {
        pressedEdges = 0;
        rtEdge = false;
        stickX = 0.f;
        stickY = 0.f;
        rightStickX = 0.f;
        rightStickY = 0.f;
        if (!fnGetState) return;

        XInputPacket pkt{};
        bool found = false;
        for (DWORD idx = 0; idx < 4; ++idx) {
            if (fnGetState(idx, &pkt) == ERROR_SUCCESS) {
                activeSlot = idx;
                found = true;
                break;
            }
        }
        connected = found;
        if (!found) {
            prevButtons = 0;
            prevRt = false;
            return;
        }

        WORD cur = pkt.pad.buttons;
        pressedEdges = static_cast<WORD>(cur & ~prevButtons);
        prevButtons = cur;

        bool curRt = pkt.pad.rightTrigger > 120;
        rtEdge = curRt && !prevRt;
        prevRt = curRt;

        auto normAxis = [](SHORT v) {
            constexpr float dz = 7800.f;
            float fv = static_cast<float>(v);
            if (fv > -dz && fv < dz) return 0.f;
            return fv > 0 ? (fv - dz) / (32767.f - dz) : (fv + dz) / (32768.f - dz);
        };
        stickX = normAxis(pkt.pad.thumbLX);
        stickY = normAxis(pkt.pad.thumbLY);
        rightStickX = normAxis(pkt.pad.thumbRX);
        rightStickY = normAxis(pkt.pad.thumbRY);
        if (cur & BTN_DPAD_LEFT)  stickX = -1.f;
        if (cur & BTN_DPAD_RIGHT) stickX =  1.f;
        if (cur & BTN_DPAD_UP)    stickY =  1.f;
        if (cur & BTN_DPAD_DOWN)  stickY = -1.f;

        if (rumbleTimer > 0.f) {
            rumbleTimer -= dt;
            if (rumbleTimer <= 0.f || !allowRumble) stopRumble();
        }
    }

    void triggerRumble(float strength01, float durationSec, bool enabled) {
        if (!enabled || !connected || !fnSetState) return;
        WORD low = static_cast<WORD>(38000.f * strength01);
        WORD high = static_cast<WORD>(26000.f * strength01);
        XInputRumble vib{low, high};
        fnSetState(activeSlot, &vib);
        rumbleTimer = durationSec;
    }

    void stopRumble() {
        rumbleTimer = 0.f;
        if (fnSetState && connected) {
            XInputRumble zero{0, 0};
            fnSetState(activeSlot, &zero);
        }
    }

    void shutdown() {
        stopRumble();
        if (dll) {
            FreeLibrary(dll);
            dll = nullptr;
        }
    }

private:
    HMODULE dll = nullptr;
    DWORD activeSlot = 0;
    WORD prevButtons = 0;
    bool prevRt = false;
    float rumbleTimer = 0.f;
    DWORD (WINAPI* fnGetState)(DWORD, XInputPacket*) = nullptr;
    DWORD (WINAPI* fnSetState)(DWORD, XInputRumble*) = nullptr;
};

} // namespace steam_platform
