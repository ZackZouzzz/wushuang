#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <mmsystem.h>
#include <GL/gl.h>
#include <GL/glu.h>
#include <map>
#include <string>
#include <cstdio>
#include <cstring>
#include "../Source/Poying/ArenaMesh.h"
#include "SteamBridge.h"

namespace {
enum class Screen { Title, Records, Settings, Playing };

camp::Training game(camp::GameMode::Campaign);
camp::Mesh terrain, actors;
steam_platform::SaveProfile profile{};
steam_platform::DynamicSteamClient steamClient{};
steam_platform::DynamicXInput gamepad{};

HWND mainWnd = nullptr;
WINDOWPLACEMENT savedPlacement{sizeof(WINDOWPLACEMENT)};
bool isFullscreen = false;

Screen uiScreen = Screen::Title;
Screen settingsReturn = Screen::Title;
int menuIndex = 0;
float titleOrbitTime = 0.f;
bool hideHudForShot = false;
bool headlessMode = false;
bool mouseCaptured = false;
bool cursorHidden = false;

int toastAchId = -1;
float toastTimer = 0.f;
bool runRecorded = false;

bool down[256]{}, paused=false, muted=false, showDebug=false, shakeEnabled=true, langEn=false, showPopups=true, running=true;
int camFovDeg = 52;
int camSensStep = 10; // 5..20 -> 0.5x..2.0x
int mouseX = -1, mouseY = -1;
HDC dc; HGLRC context; GLuint scenery;
HFONT fonts[3]{}; int builtFontHeight = 0; std::map<unsigned,GLuint> glyphs;
int width=1280,height=720;
float camX=0.f, camY=-1.f, camPull=0.f;
float camYaw=0.f, camPitch=.56f, camDist=7.4f;
GLdouble projMat[16]{}, modelMat[16]{};
GLint viewPort[4]{};
std::array<float,240> frameTimesMs{};
int frameCursor=0, frameSamples=0;
std::array<std::vector<char>,6> sounds;

const wchar_t* tr(const wchar_t* zh, const wchar_t* en){ return langEn ? en : zh; }

float uiScale(){ return std::max(0.75f, float(height) / 720.f); }
float hudWidth(){ return float(width) / uiScale(); }
constexpr float hudHeight = 720.f;

void rebuildFontsIfNeeded(){
    if(std::abs(height - builtFontHeight) < 8 && fonts[0]) return;
    for(auto &kv : glyphs) glDeleteLists(kv.second, 1);
    glyphs.clear();
    for(int i=0;i<3;++i){
        if(fonts[i]) DeleteObject(fonts[i]);
        int px = (i==2) ? -int(32*uiScale()) : (i==1) ? -int(21*uiScale()) : -int(16*uiScale());
        fonts[i]=CreateFontW(px,0,0,0,i==2?FW_BOLD:FW_NORMAL,0,0,0,DEFAULT_CHARSET,0,0,ANTIALIASED_QUALITY,0,L"Microsoft YaHei");
    }
    builtFontHeight = height;
}

void setMouseCapture(HWND h, bool capture){
    if(headlessMode || !h) return;
    if(capture == mouseCaptured) return;
    mouseCaptured = capture;
    if(capture){
        RECT rc; GetClientRect(h, &rc);
        POINT center{(rc.right-rc.left)/2, (rc.bottom-rc.top)/2};
        ClientToScreen(h, &center);
        SetCursorPos(center.x, center.y);
        if(!cursorHidden){ ShowCursor(FALSE); cursorHidden = true; }
    } else {
        if(cursorHidden){ ShowCursor(TRUE); cursorHidden = false; }
    }
}

void syncSettingsToProfile(){
    profile.langEnglish = langEn ? 1 : 0;
    profile.fullscreen = isFullscreen ? 1 : 0;
    profile.muted = muted ? 1 : 0;
    profile.shake = shakeEnabled ? 1 : 0;
    profile.weaponStyle = (game.heroStyle == camp::HeroStyle::TwinHalberd) ? 1 : 0;
    profile.camFov = camFovDeg;
    profile.camSens = camSensStep;
    profile.softLock = game.softLockEnabled ? 1 : 0;
    profile.showPopups = showPopups ? 1 : 0;
    if (!headlessMode) steam_platform::storeProfile(profile);
}

void toggleFullscreen(HWND h){
    if (!h) return;
    DWORD style = GetWindowLongW(h, GWL_STYLE);
    if (!isFullscreen) {
        MONITORINFO mi{sizeof(mi)};
        if (GetWindowPlacement(h, &savedPlacement) && GetMonitorInfoW(MonitorFromWindow(h, MONITOR_DEFAULTTOPRIMARY), &mi)) {
            SetWindowLongW(h, GWL_STYLE, style & ~WS_OVERLAPPEDWINDOW);
            SetWindowPos(h, HWND_TOP, mi.rcMonitor.left, mi.rcMonitor.top,
                         mi.rcMonitor.right - mi.rcMonitor.left, mi.rcMonitor.bottom - mi.rcMonitor.top,
                         SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
            isFullscreen = true;
        }
    } else {
        SetWindowLongW(h, GWL_STYLE, style | WS_OVERLAPPEDWINDOW);
        SetWindowPlacement(h, &savedPlacement);
        SetWindowPos(h, nullptr, 0, 0, 0, 0,
                     SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
        isFullscreen = false;
    }
    syncSettingsToProfile();
}

void audio(){
    for(int type=0;type<6;type++){
        int samples = (type==4||type==5) ? 9200 : (type==2||type==3) ? 6500 : 3700;
        int bytes = samples*2;
        auto &w=sounds[type]; w.resize(44+bytes);
        auto word=[&](int offset,int value,int n){for(int i=0;i<n;i++)w[offset+i]=char((unsigned(value)>>(8*i))&255);};
        std::memcpy(w.data(),"RIFF",4);word(4,36+bytes,4);std::memcpy(w.data()+8,"WAVEfmt ",8);
        word(16,16,4);word(20,1,2);word(22,1,2);word(24,22050,4);word(28,44100,4);word(32,2,2);word(34,16,2);
        std::memcpy(w.data()+36,"data",4);word(40,bytes,4);
        unsigned noise=83u + unsigned(type)*977u;
        for(int i=0;i<samples;i++){
            noise=noise*1664525u+1013904223u;
            float t=i/22050.f, n=float(noise>>8)/8388608.f-1.f;
            float v=0.f;
            if(type==0){
                v=n*std::sin(camp::pi*i/samples)*std::exp(-12*t)*.45f;
            } else if(type==1){
                v=(std::sin(770*t+8*(1-std::exp(-35*t)))+.40f*n)*std::exp(-24*t);
            } else if(type==2){
                v=(std::sin(3900*t)+.39f*std::sin(9600*t))*std::exp(-17*t);
            } else if(type==3){
                v=(std::sin(260*t+12*(1-std::exp(-28*t)))*.75f + std::sin(520*t)*.35f + .38f*n)*std::exp(-13*t);
            } else if(type==4){
                v=(std::sin(520*t)*.45f + std::sin(780*t)*.35f + std::sin(195*t)*.55f + .25f*n)*std::exp(-6.8f*t);
            } else {
                float env = std::min(1.f, t*18.f)*std::exp(-4.8f*t);
                v=(std::sin(293.6f*2*camp::pi*t)*.55f + std::sin(440.f*2*camp::pi*t)*.35f + .08f*n)*env;
            }
            word(44+2*i,int(camp::clamp(v,-1.f,1.f)*10800),2);
        }
    }
}
void sound(int i){if(!muted && !headlessMode)PlaySoundA(sounds[i].data(),nullptr,SND_ASYNC|SND_MEMORY|SND_NODEFAULT);}

void unlockAch(int id){
    if(id<0 || id>=steam_platform::ACH_COUNT) return;
    uint32_t bit = (1u << id);
    if(profile.achMask & bit) return;
    profile.achMask |= bit;
    toastAchId = id;
    toastTimer = 4.0f;
    sound(5);
    steamClient.unlockSteamAchievement(steam_platform::kAchievements[id].apiName);
    if(!headlessMode) steam_platform::storeProfile(profile);
}

int unlockedCount(){
    int c=0;
    for(int i=0;i<steam_platform::ACH_COUNT;++i) if(profile.achMask & (1u<<i)) ++c;
    return c;
}

void checkRuntimeAchievements(){
    if(game.hits >= 5 || game.bestHits >= 5) unlockAch(steam_platform::ACH_FIRST_SWEEP);
    if(game.callout == camp::Callout::GuardBreak) unlockAch(steam_platform::ACH_SHIELD_BREAKER);
    if(game.deflectCount > 0) unlockAch(steam_platform::ACH_ARROW_SPLITTER);
    if(game.perfectDodges > 0) unlockAch(steam_platform::ACH_JUST_DODGE);
    if(game.callout == camp::Callout::Explosion) unlockAch(steam_platform::ACH_OIL_BLAST);
    if(game.bannerCaptured) unlockAch(steam_platform::ACH_BANNER_TAKEN);

    bool win = game.victory || (game.hp>0 && game.done());
    if(win && !runRecorded){
        runRecorded = true;
        profile.totalKills += game.kills;
        profile.bestCombo = std::max(profile.bestCombo, game.maxCombo);
        int rk = game.rankGrade();
        profile.bestRank = std::max(profile.bestRank, rk);
        if(game.mode == camp::GameMode::Campaign && game.victory){
            if(profile.bestCampaignSec <= 0.f || game.clearTime < profile.bestCampaignSec)
                profile.bestCampaignSec = game.clearTime;
            unlockAch(steam_platform::ACH_CAMP_CLEARED);
        }
        if(rk >= 3) unlockAch(steam_platform::ACH_RANK_S);
        if(!headlessMode) steam_platform::storeProfile(profile);
    }
}

void showMesh(const camp::Mesh &m){
    glBegin(GL_TRIANGLES);
    for(auto &v:m.vertices){glColor3f(v.c.r,v.c.g,v.c.b);glVertex3f(v.p.x,v.p.y,v.p.z);}
    glEnd();
}
void tint(int rgb){auto c=camp::color(rgb);glColor3f(c.r,c.g,c.b);}
void panel(float x,float y,float w,float h,int rgb){
    tint(rgb);glBegin(GL_QUADS);glVertex2f(x,y);glVertex2f(x+w,y);glVertex2f(x+w,y+h);glVertex2f(x,y+h);glEnd();
}
void label(float x,float y,const std::wstring &s,int font,int rgb){
    tint(rgb);glRasterPos2f(x,y);
    SelectObject(dc,fonts[font]);
    for(wchar_t c:s){
        unsigned key=(font<<16)|unsigned(c);
        auto it=glyphs.find(key);
        if(it==glyphs.end()){
            GLuint id=glGenLists(1);wglUseFontBitmapsW(dc,c,1,id);it=glyphs.emplace(key,id).first;
        }
        glCallList(it->second);
    }
}
std::wstring formatClock(float sec){
    int total=std::max(0,int(sec));
    wchar_t buf[32];
    std::swprintf(buf,32,L"%02d:%02d",total/60,total%60);
    return buf;
}
float percentile95Ms(){
    if(frameSamples<=0) return 0.f;
    std::vector<float> tmp(frameTimesMs.begin(), frameTimesMs.begin()+frameSamples);
    std::sort(tmp.begin(), tmp.end());
    size_t idx = std::min(tmp.size()-1, size_t(tmp.size()*0.95));
    return tmp[idx];
}
std::wstring stageTitle(){
    if(game.mode==camp::GameMode::Drill) return tr(L"营门练刀场", L"Gate Drill");
    if(game.mode==camp::GameMode::Siege) return tr(L"三十人围攻场", L"30-Enemy Siege");
    if(game.stage==1) return tr(L"第一段 · 营门突破", L"Stage 1 · Outer Gate");
    if(game.stage==2) return tr(L"第二段 · 争夺营旗", L"Stage 2 · Camp Banner");
    return tr(L"第三段 · 中军决战", L"Stage 3 · Command Tent");
}
std::wstring objectiveText(){
    if(game.mode==camp::GameMode::Drill)
        return langEn ? (L"Goal: Practice combos & J->K shield break (" + std::to_wstring(game.kills) + L" / 6)")
                      : (L"目标：练习轻重连段与破盾挑斩（击破 " + std::to_wstring(game.kills) + L" / 6）");
    if(game.mode==camp::GameMode::Siege)
        return langEn ? (L"Goal: 30-enemy siege test (" + std::to_wstring(game.kills) + L" / 30)")
                      : (L"目标：三十人同屏压测，检验走位、横扫与无双清场（击破 " + std::to_wstring(game.kills) + L" / 30）");
    if(game.stage==1)
        return langEn ? (L"Goal: Clear outer gate vanguard (" + std::to_wstring(game.stageAlive(1)) + L" left)")
                      : (L"目标：肃清营门前哨守军（剩余 " + std::to_wstring(game.stageAlive(1)) + L" 人）");
    if(game.stage==2){
        if(!game.stageEngaged) return tr(L"目标：外营门已破！穿过营门攻入营旗庭", L"Goal: Outer Gate open! Advance into Banner Courtyard");
        if(!game.bannerCaptured) return tr(L"目标：绕开或击碎盾墙，击败营旗队长截断增援", L"Goal: Break the shield wall & defeat Banner Captain");
        return tr(L"目标：营旗已夺、内门已开！向北突入中军决战庭", L"Goal: Banner taken! Charge through Inner Gate");
    }
    return tr(L"目标：看清守将起手招式，击败中军守将", L"Goal: Read the Camp General's telegraphs and defeat him");
}
const wchar_t* moveLabel(camp::Move m){
    switch(m){
    case camp::Move::Light:   return tr(L"一轻横斩", L"Light 1");
    case camp::Move::Return:  return tr(L"二轻回斩", L"Light 2");
    case camp::Move::Chop:    return tr(L"三轻踏劈", L"Light 3 Chop");
    case camp::Move::Lift:    return tr(L"破盾挑斩(J→K)", L"Launcher(J->K)");
    case camp::Move::Sweep:   return tr(L"重击横扫(K)", L"Heavy Sweep(K)");
    case camp::Move::Whirl:   return tr(L"转身大横扫(J→J→K)", L"Whirlwind(J->J->K)");
    case camp::Move::AirSlam: return tr(L"浮空裂地重劈", L"Aerial Slam");
    case camp::Move::Guard:   return tr(L"举刀格挡/弹反(E)", L"Guard / Parry(E)");
    case camp::Move::Musou:   return tr(L"无双乱舞(L)", L"Musou Frenzy(L)");
    case camp::Move::Dodge:   return tr(L"垫步闪避", L"Dodge Step");
    default:                  return tr(L"待机/移动", L"Idle / Move");
    }
}
const wchar_t* calloutLabel(camp::Callout c){
    switch(c){
    case camp::Callout::JustDodge:  return tr(L"【看破瞬闪！下一击强化破军突刺】", L"[JUST DODGE! Next strike triggers Armor-Piercing Surge]");
    case camp::Callout::Deflect:    return tr(L"【挥刀劈箭！无双 +10】", L"[ARROW DEFLECTED! Musou +10]");
    case camp::Callout::Explosion:  return tr(L"【火油瓮引爆！范围破甲】", L"[OIL JAR DETONATED! AoE Armor Break]");
    case camp::Callout::GuardBreak: return tr(L"【重击破盾！】", L"[SHIELD SHATTERED!]");
    case camp::Callout::Heal:       return tr(L"【行军肉包 · 体力 +3】", L"[Meat Bun · HP +3]");
    case camp::Callout::Wine:       return tr(L"【战意烈酒 · 无双 +35】", L"[War Wine · Musou +35]");
    case camp::Callout::Parry:      return tr(L"【铁壁弹反！震晕敌军 + 无双 +25】", L"[PERFECT PARRY! AoE Stun + Musou +25]");
    case camp::Callout::AirSlam:    return tr(L"【腾空裂地斩！】", L"[AERIAL GROUND SLAM!]");
    default:                        return L"";
    }
}
const wchar_t* rankLabel(int grade){
    if(langEn) return grade>=3 ? L"S · Peerless Warlord" : (grade==2 ? L"A · Vanguard Breaker" : L"B · Valiant Warrior");
    return grade>=3 ? L"S · 万夫莫敌" : (grade==2 ? L"A · 破阵先锋" : L"B · 骁勇善战");
}

void startMode(camp::GameMode m){
    game.setMode(m);
    camX=game.pos.x; camY=game.pos.y; camYaw=0.f;
    paused=false; runRecorded=false;
    uiScreen=Screen::Playing;
    menuIndex=0;
}
void cycleMode(){
    if(game.mode==camp::GameMode::Campaign) game.setMode(camp::GameMode::Drill);
    else if(game.mode==camp::GameMode::Drill) game.setMode(camp::GameMode::Siege);
    else game.setMode(camp::GameMode::Campaign);
    camX=game.pos.x; camY=game.pos.y; camYaw=0.f; paused=false; runRecorded=false;
}

int currentMenuCount(){
    if(uiScreen==Screen::Title) return 8;
    if(uiScreen==Screen::Records) return 1;
    if(uiScreen==Screen::Settings) return 9;
    return 7;
}

void executeMenuSelection(){
    sound(1);
    if(uiScreen==Screen::Title){
        switch(menuIndex){
        case 0: startMode(camp::GameMode::Campaign); break;
        case 1: startMode(camp::GameMode::Drill); break;
        case 2: startMode(camp::GameMode::Siege); break;
        case 3: game.toggleStyle(); syncSettingsToProfile(); break;
        case 4: uiScreen = Screen::Records; menuIndex = 0; break;
        case 5: settingsReturn = Screen::Title; uiScreen = Screen::Settings; menuIndex = 0; break;
        case 6: langEn = !langEn; syncSettingsToProfile(); break;
        case 7: running = false; break;
        }
    } else if(uiScreen==Screen::Records){
        uiScreen = Screen::Title; menuIndex = 4;
    } else if(uiScreen==Screen::Settings){
        switch(menuIndex){
        case 0: langEn = !langEn; break;
        case 1: toggleFullscreen(mainWnd); break;
        case 2: camFovDeg = (camFovDeg == 45) ? 52 : (camFovDeg == 52 ? 60 : 45); break;
        case 3: camSensStep = (camSensStep >= 20) ? 5 : camSensStep + 3; break;
        case 4: game.softLockEnabled = !game.softLockEnabled; break;
        case 5: showPopups = !showPopups; break;
        case 6: shakeEnabled = !shakeEnabled; if(!shakeEnabled) gamepad.stopRumble(); break;
        case 7: muted = !muted; break;
        case 8: uiScreen = settingsReturn; menuIndex = (settingsReturn==Screen::Title ? 5 : 3); break;
        }
        syncSettingsToProfile();
    } else if(paused){
        switch(menuIndex){
        case 0: paused = false; break;
        case 1: game.reset(); camX=game.pos.x; camY=game.pos.y; camYaw=0.f; paused=false; runRecorded=false; break;
        case 2: game.toggleStyle(); syncSettingsToProfile(); break;
        case 3: settingsReturn = Screen::Playing; uiScreen = Screen::Settings; menuIndex = 0; break;
        case 4: muted = !muted; syncSettingsToProfile(); break;
        case 5: paused = false; gamepad.stopRumble(); game.setMode(camp::GameMode::Campaign); camYaw=0.f; uiScreen = Screen::Title; menuIndex = 0; break;
        case 6: running = false; break;
        }
    }
}

bool hitMenuRow(float mx, float my, float rx, float ry, float rw, float rh){
    return mx >= rx && mx <= rx + rw && my >= ry && my <= ry + rh;
}

void drawMinimap(){
    float hw = hudWidth();
    float mw=108.f, mh=142.f, mx=hw-mw-18.f, my=84.f;
    panel(mx,my,mw,mh,0x1c2825);
    panel(mx,my,mw,2,0xc4a269);
    float minY = game.mode==camp::GameMode::Campaign ? -6.f : -6.5f;
    float maxY = game.mode==camp::GameMode::Campaign ? 43.f : 9.8f;
    float maxX = 11.8f;
    auto mapX=[&](float wx){ return mx + (wx + maxX)/(2*maxX) * mw; };
    auto mapY=[&](float wy){ return my + mh - (camp::clamp(wy,minY,maxY)-minY)/(maxY-minY) * (mh-8.f) - 4.f; };

    float g1y = mapY(9.f);
    panel(mx+4,g1y,mw*.36f,2,0x7d6b52);
    panel(mx+mw*.64f,g1y,mw*.36f-4,2,0x7d6b52);
    if(!game.gate1Open) panel(mx+mw*.36f,g1y,mw*.28f,2,0xd99b4e);
    if(game.mode==camp::GameMode::Campaign){
        float g2y = mapY(25.f);
        panel(mx+4,g2y,mw*.36f,2,0x7d6b52);
        panel(mx+mw*.64f,g2y,mw*.36f-4,2,0x7d6b52);
        if(!game.gate2Open) panel(mx+mw*.36f,g2y,mw*.28f,2,0xd99b4e);
        panel(mapX(0)-3,mapY(19.2f)-3,6,6,game.bannerCaptured?0x4ec9b0:0xc94938);
    }
    for(const auto &pr:game.props){
        if(!pr.intact || (game.mode==camp::GameMode::Campaign && pr.stageTag>game.stage+1)) continue;
        panel(mapX(pr.pos.x)-2,mapY(pr.pos.y)-2,4,4,pr.kind==camp::PropKind::OilJar?0xff8c3b:0xd4b872);
    }
    for(const auto &pk:game.pickups){
        if(!pk.active) continue;
        panel(mapX(pk.pos.x)-2.5f,mapY(pk.pos.y)-2.5f,5,5,0x6be898);
    }
    for(const auto &s:game.soldiers){
        if(s.hp<=0 || (game.mode==camp::GameMode::Campaign && s.stageTag>game.stage+1)) continue;
        bool isBoss = (s.kind==camp::UnitKind::General || s.kind==camp::UnitKind::Captain);
        float sz = isBoss ? 6.f : 3.6f;
        int col = isBoss ? 0xffd25a : (s.kind==camp::UnitKind::Archer ? 0xff9f59 : 0xde5444);
        panel(mapX(s.pos.x)-sz*.5f, mapY(s.pos.y)-sz*.5f, sz, sz, col);
    }
    panel(mapX(game.pos.x)-3.5f, mapY(game.pos.y)-3.5f, 7.f, 7.f, 0x5ff2e2);
}

void drawToast(){
    if(toastTimer <= 0.f || toastAchId < 0 || toastAchId >= steam_platform::ACH_COUNT || hideHudForShot) return;
    float hw = hudWidth();
    const auto &a = steam_platform::kAchievements[toastAchId];
    float tw = 340.f, th = 64.f, tx = hw - tw - 20.f, ty = hudHeight - th - 76.f;
    panel(tx, ty, tw, th, 0x1b2a27);
    panel(tx, ty, tw, 3, 0xf2c968);
    label(tx + 14, ty + 24, std::wstring(tr(L"★ 成就解锁：", L"★ Achievement: ")) + (langEn ? a.titleEn : a.titleZh), 0, 0xffe694);
    label(tx + 14, ty + 48, langEn ? a.descEn : a.descZh, 0, 0xd8e2dc);
}

void drawDamagePopups(){
    if(!showPopups || uiScreen!=Screen::Playing || hideHudForShot) return;
    float sc = uiScale();
    for(const auto &pp : game.popups){
        if(pp.ttl <= 0.f) continue;
        GLdouble sx=0, sy=0, sz=0;
        if(gluProject(pp.pos.x, pp.pos.y, pp.height, modelMat, projMat, viewPort, &sx, &sy, &sz) == GL_TRUE && sz > 0.0 && sz < 1.0){
            float lx = float(sx) / sc;
            float ly = float(height - sy) / sc;
            std::wstring txt = pp.crit ? (L"-" + std::to_wstring(pp.amount) + L"!") : (L"-" + std::to_wstring(pp.amount));
            label(lx - 10.f, ly, txt, pp.crit ? 1 : 0, pp.crit ? 0xffd15c : 0xfff3d4);
        }
    }
}

void render(){
    rebuildFontsIfNeeded();
    glViewport(0,0,width,height);glClearColor(.83f,.77f,.64f,1);glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
    glEnable(GL_DEPTH_TEST); glMatrixMode(GL_PROJECTION);glLoadIdentity();gluPerspective(double(camFovDeg),double(width)/height,.1,160);
    glMatrixMode(GL_MODELVIEW);glLoadIdentity();

    if(uiScreen != Screen::Playing){
        float ang = std::sin(titleOrbitTime * .35f) * .48f;
        float ex = std::sin(ang) * 7.8f, ey = -6.8f + std::cos(ang) * .8f;
        gluLookAt(ex, ey, 4.9f, 0.f, 3.2f, 1.35f, 0,0,1);
    } else {
        const camp::Soldier* boss = game.findBoss();
        const camp::Soldier* locked = game.getLockedEnemy();
        bool bossView = (boss && (game.mode!=camp::GameMode::Campaign || boss->stageTag==game.stage));
        float targetPull = (game.mode==camp::GameMode::Siege || (game.mode==camp::GameMode::Campaign && game.stage==3)) ? 1.15f : 0.f;
        camPull += (targetPull - camPull)*.08f;

        if(locked && !headlessMode){
            float desiredYaw = camp::bearing(locked->pos - game.pos);
            camYaw += camp::clamp(camp::angle(desiredYaw - camYaw), -.038f, .038f);
        }

        float dist = camDist + camPull;
        float horiz = dist * std::cos(camPitch);
        float vert  = dist * std::sin(camPitch);
        camX += (game.pos.x - camX)*.20f;
        camY += (game.pos.y - camY)*.20f;
        camp::Vec lookFwd = camp::forward(camYaw);
        float focusX = camX + lookFwd.x * 1.95f;
        float focusY = camY + lookFwd.y * 1.95f;
        if(locked){
            focusX = camX*.62f + locked->pos.x*.38f;
            focusY = camY*.62f + locked->pos.y*.38f;
        } else if(bossView && (boss->pos - game.pos).length() < 8.5f){
            focusX = focusX*.74f + boss->pos.x*.26f;
            focusY = focusY*.74f + boss->pos.y*.26f;
        }
        float shake = shakeEnabled ? game.shake*std::sin(game.time*160) : 0.f;
        camp::Vec rightVec{lookFwd.y, -lookFwd.x};
        float eyeX = camX - lookFwd.x * horiz + rightVec.x * shake;
        float eyeY = camY - lookFwd.y * horiz + rightVec.y * shake;
        float eyeZ = std::max(1.5f, 1.0f + vert);
        gluLookAt(eyeX, eyeY, eyeZ, focusX, focusY, 1.15f, 0,0,1);
    }

    glGetDoublev(GL_MODELVIEW_MATRIX, modelMat);
    glGetDoublev(GL_PROJECTION_MATRIX, projMat);
    glGetIntegerv(GL_VIEWPORT, viewPort);

    glCallList(scenery);camp::dynamicMesh(actors,game,showDebug);showMesh(actors);
    if(hideHudForShot) return;

    float hw = hudWidth();
    glDisable(GL_DEPTH_TEST);glMatrixMode(GL_PROJECTION);glLoadIdentity();glOrtho(0,hw,hudHeight,0,-1,1);
    glMatrixMode(GL_MODELVIEW);glLoadIdentity();

    drawDamagePopups();

    if(uiScreen == Screen::Title){
        float pw = 500.f, ph = 456.f, px = 54.f, py = std::max(36.f, (hudHeight - ph) * .5f);
        panel(px, py, pw, ph, 0x202e2b);
        panel(px, py, pw, 4, 0xd8ae67);
        label(px + 28, py + 52, tr(L"破 营   POYING", L"POYING  ·  破 营"), 2, 0xf6dfB4);
        label(px + 30, py + 82, tr(L"三国战术无双动作试玩版  ·  Steam Demo", L"Three Kingdoms Tactical Musou Action Demo"), 0, 0xcbbfa4);

        std::wstring rows[8] = {
            tr(L"开始《破营》三段战役", L"Start 3-Stage Campaign"),
            tr(L"演武场：营门练刀 (6人基准场)", L"Gate Training Drill (6 Enemies)"),
            tr(L"演武场：三十人同屏围攻", L"30-Enemy Siege Mode"),
            game.heroStyle==camp::HeroStyle::TwinHalberd ? tr(L"出战兵器：烈风双戟 (点击切换)", L"Weapon: Twin Halberds (Switch)")
                                                         : tr(L"出战兵器：青龙长刀 (点击切换)", L"Weapon: Azure Guandao (Switch)"),
            (langEn ? L"Achievements & Records (" : L"成就与战绩殿堂 (") + std::to_wstring(unlockedCount()) + L" / 8)",
            tr(L"系统与镜头设置 (画面/视角/操控)", L"System & Camera Settings"),
            tr(L"界面语言 / Language：简体中文", L"Language / 语言：English"),
            tr(L"退出桌面", L"Quit to Desktop")
        };
        for(int i=0;i<8;++i){
            float ry = py + 104.f + i * 40.f;
            bool sel = (menuIndex == i);
            panel(px + 24, ry, pw - 48, 34, sel ? 0x365952 : 0x283935);
            if(sel) panel(px + 24, ry, 5, 34, 0xf5ca69);
            label(px + 42, ry + 23, rows[i], 0, sel ? 0xfff3cb : 0xe4dac6);
        }
        std::wstring padStatus = gamepad.connected ? tr(L"已连接手柄 (支持震动)  |  支持键鼠与手柄操作", L"Controller Connected (Rumble Ready)  |  KB/M + Gamepad")
                                                   : tr(L"方向键/鼠标选择 · Enter/点击确认  |  战斗支持360°自由视角与锁定", L"W/S or Mouse to Select · Enter/Click to Confirm · 360° Camera & Lock-On");
        panel(0, hudHeight-40, hw, 40, 0x1b2724);
        label(28, hudHeight-14, padStatus + (steamClient.active ? L"   [SteamAPI Connected]" : L""), 0, 0xc5b99d);
        drawToast();
        return;
    }

    if(uiScreen == Screen::Records){
        float pw = 660.f, ph = 470.f, px = (hw - pw) * .5f, py = (hudHeight - ph) * .5f;
        panel(px, py, pw, ph, 0x202e2b);
        panel(px, py, pw, 4, 0xd8ae67);
        label(px + 26, py + 44, tr(L"成就与历史最高战绩", L"Achievements & Best Records"), 2, 0xf6dfb4);
        std::wstring bestTimeStr = profile.bestCampaignSec > 0.f ? formatClock(profile.bestCampaignSec) : L"--:--";
        std::wstring recLine = langEn
            ? (L"Best Clear: " + bestTimeStr + L"   Best Rank: " + (profile.bestRank>0?rankLabel(profile.bestRank):L"-") + L"   Max Combo: " + std::to_wstring(profile.bestCombo) + L"   Total KOs: " + std::to_wstring(profile.totalKills))
            : (L"最快破营：" + bestTimeStr + L"   最高评级：" + (profile.bestRank>0?rankLabel(profile.bestRank):L"暂无") + L"   最高连击：" + std::to_wstring(profile.bestCombo) + L"   累计击破：" + std::to_wstring(profile.totalKills));
        label(px + 26, py + 76, recLine, 0, 0xf1cb86);

        for(int i=0;i<steam_platform::ACH_COUNT;++i){
            bool got = (profile.achMask & (1u << i)) != 0;
            const auto &a = steam_platform::kAchievements[i];
            float ry = py + 94.f + i * 39.f;
            panel(px + 24, ry, pw - 48, 34, got ? 0x2c463f : 0x263330);
            std::wstring line = std::wstring(got ? L"[✓] " : L"[  ] ") + (langEn ? a.titleEn : a.titleZh) + L"  —  " + (langEn ? a.descEn : a.descZh);
            label(px + 36, ry + 23, line, 0, got ? 0xffe596 : 0xa5aea8);
        }
        panel(px + pw*.5f - 110, py + ph - 50, 220, 34, 0x365952);
        label(px + pw*.5f - 78, py + ph - 27, tr(L"返回主菜单 (Esc / Enter)", L"Back to Title (Esc)"), 0, 0xfff3cb);
        return;
    }

    if(uiScreen == Screen::Settings){
        float pw = 540.f, ph = 468.f, px = (hw - pw) * .5f, py = (hudHeight - ph) * .5f;
        panel(px, py, pw, ph, 0x202e2b);
        panel(px, py, pw, 4, 0xd8ae67);
        label(px + 28, py + 46, tr(L"系统与镜头设置", L"System & Camera Settings"), 2, 0xf6dfb4);

        wchar_t sensBuf[32]; std::swprintf(sensBuf, 32, L"%.1fx", camSensStep * 0.1f);
        std::wstring sRows[9] = {
            tr(L"界面语言 / Language：简体中文", L"Language / 语言：English"),
            isFullscreen ? tr(L"显示模式：无边框全屏 (F11)", L"Display: Borderless Fullscreen (F11)") : tr(L"显示模式：窗口化 (F11)", L"Display: Windowed (F11)"),
            std::wstring(tr(L"相机视野 (FOV)：", L"Camera FOV: ")) + std::to_wstring(camFovDeg) + L"°",
            std::wstring(tr(L"视角灵敏度：", L"Camera Sensitivity: ")) + sensBuf,
            game.softLockEnabled ? tr(L"群战软锁定辅助：开启", L"Soft-Lock Assist: ON") : tr(L"群战软锁定辅助：关闭", L"Soft-Lock Assist: OFF"),
            showPopups ? tr(L"战斗伤害跳字：开启", L"Damage Numbers: ON") : tr(L"战斗伤害跳字：关闭", L"Damage Numbers: OFF"),
            shakeEnabled ? tr(L"震屏与手柄震动：开启 (V)", L"Screen & Pad Rumble: ON (V)") : tr(L"震屏与手柄震动：关闭 (V)", L"Screen & Pad Rumble: OFF (V)"),
            muted ? tr(L"游戏音效：静音 (M)", L"Audio: Muted (M)") : tr(L"游戏音效：开启 (M)", L"Audio: ON (M)"),
            tr(L"保存并返回 (Esc)", L"Save & Back (Esc)")
        };
        for(int i=0;i<9;++i){
            float ry = py + 72.f + i * 41.f;
            bool sel = (menuIndex == i);
            panel(px + 26, ry, pw - 52, 34, sel ? 0x365952 : 0x283935);
            if(sel) panel(px + 26, ry, 5, 34, 0xf5ca69);
            label(px + 44, ry + 23, sRows[i], 0, sel ? 0xfff3cb : 0xe4dac6);
        }
        return;
    }

    // Active Battle HUD
    panel(0,0,hw,72,0x202e2b);panel(0,70,hw,2,0xc4a269);
    label(24,44,tr(L"破 营", L"POYING"),2,0xf2deba);
    label(144,43,stageTitle(),1,0xe3d5bc);
    label(372,42,objectiveText(),0,0xf6e6c2);
    label(hw-305,43,(langEn?L"KO ":L"击破 ")+std::to_wstring(game.kills)+(langEn?L"   Time ":L"    用时 ")+formatClock(game.victory?game.clearTime:game.time),1,0xf1cb86);

    panel(22,84,274,88,0x263430);
    label(32,107,tr(L"体力", L"HP"),0,0xeee4d0);
    panel(86,97,192,9,0x55584a);
    panel(86,97,192*std::max(0,game.hp)/float(std::max(1,game.maxHp)),9,0xc58558);

    bool musouReady = game.musou >= camp::Training::maxMusou;
    label(32,133,tr(L"无双", L"Musou"),0,musouReady?0xffe48f:0xddd5c1);
    panel(86,123,192,9,0x494f47);
    panel(86,123,192*(game.musou/camp::Training::maxMusou),9,musouReady?0xf4c44e:0x5ca4a0);
    label(32,160,game.heroStyle==camp::HeroStyle::TwinHalberd
          ? tr(L"兵器：烈风双戟 (Q/LB切换)", L"Weapon: Twin Halberds (Q/LB)")
          : tr(L"兵器：青龙长刀 (Q/LB切换)", L"Weapon: Azure Guandao (Q/LB)"),
          0, game.perfectTimer>0?0x8efaf0:0xd5cab4);

    if(musouReady && !game.done())
        label(306,134,tr(L"【按 L / 手柄B 释放无双】", L"[Press L / Pad-B for Musou]"),0,0xffe48f);
    if(game.comboHits>1){
        label(28,202,std::to_wstring(game.comboHits)+tr(L" 连击", L" HIT COMBO"),1,0xffdf8e);
        panel(28,210,120*(game.comboTimer/3.2f),4,0xf0b84c);
    } else if(game.lastHits>1){
        label(28,202,std::to_wstring(game.lastHits)+tr(L" 人连斩", L"-Kill Sweep"),1,0xffedc1);
    }

    if(game.callout!=camp::Callout::None && !game.done()){
        label(28,236,calloutLabel(game.callout),0,0x9ff7ec);
    }

    if(game.killCamTtl > 0.f && !game.done()){
        panel(hw*.5f-175, 138, 350, 46, 0x291a18);
        panel(hw*.5f-175, 138, 350, 3, 0xffd15c);
        label(hw*.5f-118, 170, tr(L"★  敌 将 讨 取 ！  ★", L"★  OFFICER DEFEATED!  ★"), 1, 0xffe68a);
    }

    const camp::Soldier* boss = game.findBoss();
    bool bossView = (boss && (game.mode!=camp::GameMode::Campaign || boss->stageTag==game.stage));
    if(bossView && !game.done()){
        float bw=410.f, bx=hw*.5f-bw*.5f, by=84.f;
        panel(bx,by,bw,44,0x2c2424);
        panel(bx,by,bw,2,0xd99e4e);
        std::wstring bname = boss->kind==camp::UnitKind::General ? tr(L"中军守将", L"Camp General") : tr(L"营旗队长", L"Banner Captain");
        if(boss->warning>0 || (boss->kind==camp::UnitKind::General && boss->attackTimer>0 && boss->bossMove==camp::BossAttack::Charge)){
            bname += boss->bossMove==camp::BossAttack::Slam ? tr(L"  · 重劈起手！", L" · Overhead Slam!") :
                     boss->bossMove==camp::BossAttack::Sweep ? tr(L"  · 大横扫起手！", L" · Wide Sweep!") :
                     boss->bossMove==camp::BossAttack::Charge ? tr(L"  · 裂地突进！", L" · Furious Charge!") : tr(L"  · 挥兵进攻！", L" · Attacking!");
        } else if(boss->vulnerable>0){
            bname += tr(L"  · 露出破绽！", L" · Vulnerable Opening!");
        }
        if(game.getLockedEnemy() == boss) bname += tr(L"  [已锁定]", L" [LOCKED]");
        label(bx+14,by+21,bname,0,boss->warning>0?0xffb184:(boss->vulnerable>0?0xffe588:0xf3dec0));
        panel(bx+14,by+29,bw-28,8,0x4f3e3b);
        panel(bx+14,by+29,(bw-28)*std::max(0,boss->hp)/float(std::max(1,boss->maxHp)),8,0xc94938);
    }

    drawMinimap();

    if(showDebug){
        int aliveCount=0; for(const auto &s:game.soldiers) if(s.hp>0) ++aliveCount;
        float p95=percentile95Ms();
        float curMs=frameSamples>0?frameTimesMs[(frameCursor+239)%240]:0.f;
        wchar_t prof[128];
        std::swprintf(prof,128,L"Enemies: %d   Frame: %.2f ms   P95: %.2f ms (<=16.7ms)",aliveCount,curMs,p95);
        panel(hw-615,84,478,62,0x1f2b28);
        label(hw-601,108,std::wstring(tr(L"招式状态：", L"Move: "))+moveLabel(game.move),0,0xdcebd8);
        label(hw-601,134,prof,0,p95<=16.7f?0x9be2a8:0xffb088);
    }

    if(!game.engaged && !paused && !game.done()){
        panel(hw/2-235,138,470,35,0x39443b);
        label(hw/2-218,162,tr(L"按 K/右键/手柄Y 横扫五人 · 移动鼠标转视角 · E弹反 · F锁定", L"K/RMB Sweep 5 · Mouse Orbit · E/RB Parry · F/MMB Lock-On"),0,0xfbe5b3);
    }

    panel(0,hudHeight-62,hw,62,0x202e2b);
    if(gamepad.connected){
        label(22,hudHeight-37,tr(L"左摇杆 移动   右摇杆 视角   RS 锁定   X 轻斩   Y 横扫   RB 弹反   B 无双   A 闪避   LB 切兵器",
                              L"L-Stick Move   R-Stick Cam   RS Lock   X Light   Y Sweep   RB Parry   B Musou   A Dodge   LB Weapon"),0,0xf1e8d4);
    } else {
        label(22,hudHeight-37,tr(L"WASD 移动   鼠标 360°视角   滚轮 视距   F/中键 锁定   J/左键 轻斩   K/右键 横扫   E 弹反   L 无双   空格 闪避",
                              L"WASD Move   Mouse Cam   Wheel Zoom   F/MMB Lock   J/LMB Light   K/RMB Sweep   E Parry   L Musou   Space Dodge"),0,0xf1e8d4);
    }
    label(22,hudHeight-13,tr(L"Q 切兵器   Tab 模式   Enter 战段重试   R 重开   F11 全屏   F3 刀路帧率   Esc 暂停/设置菜单",
                          L"Q Weapon   Tab Mode   Enter Retry Stage   R Restart   F11 Fullscreen   F3 Profiler   Esc Menu/Settings"),0,0xc5b99d);

    drawToast();

    if(paused){
        float mw=420.f, mh=356.f, mx=hw*.5f-mw*.5f, my=hudHeight*.5f-mh*.5f;
        panel(mx,my,mw,mh,0x22302c);
        panel(mx,my,mw,3,0xd4ab6a);
        label(mx+136,my+44,tr(L"战 场 暂 停", L"PAUSED"),2,0xf0d4a3);
        std::wstring pRows[7] = {
            tr(L"继续战斗 (Esc)", L"Resume Battle (Esc)"),
            tr(L"重新开始本关 (R)", L"Restart Stage/Run (R)"),
            game.heroStyle==camp::HeroStyle::TwinHalberd ? tr(L"切换兵器：烈风双戟", L"Weapon: Twin Halberds")
                                                         : tr(L"切换兵器：青龙长刀", L"Weapon: Azure Guandao"),
            tr(L"系统与镜头设置", L"System & Camera Settings"),
            muted ? tr(L"游戏音效：关闭 (M)", L"Audio: Muted (M)")
                  : tr(L"游戏音效：开启 (M)", L"Audio: On (M)"),
            tr(L"返回主菜单", L"Return to Title Menu"),
            tr(L"退出桌面", L"Quit to Desktop")
        };
        for(int i=0;i<7;++i){
            float ry = my + 64.f + i * 39.f;
            bool sel = (menuIndex == i);
            panel(mx + 24, ry, mw - 48, 33, sel ? 0x365952 : 0x293935);
            if(sel) panel(mx + 24, ry, 5, 33, 0xf5ca69);
            label(mx + 42, ry + 23, pRows[i], 0, sel ? 0xfff3cb : 0xe4dac6);
        }
    } else if(game.done()){
        bool win = game.victory || (game.hp>0 && game.done());
        float mw=476.f, mh=win?228.f:154.f;
        float mx=hw*.5f-mw*.5f, my=hudHeight*.5f-mh*.5f;
        panel(mx,my,mw,mh,0x23312d);
        panel(mx,my,mw,3,0xd4ab6a);
        if(win){
            label(mx+138,my+44,game.mode==camp::GameMode::Campaign?tr(L"破 营 大 捷",L"CAMP CONQUERED"):tr(L"演 武 通 关",L"STAGE CLEARED"),2,0xf6da9c);
            label(mx+136,my+78,std::wstring(tr(L"战功评级：",L"Battle Rank: "))+rankLabel(game.rankGrade()),1,0xffe484);
            float endTime = game.victory ? game.clearTime : game.time;
            label(mx+44,my+114,(langEn?L"Clear Time: ":L"通关用时：")+formatClock(endTime)+(langEn?L"      Total KOs: ":L"      总击破：")+std::to_wstring(game.kills),0,0xf1e6cf);
            label(mx+44,my+142,(langEn?L"Max Combo: ":L"最高连击：")+std::to_wstring(game.maxCombo)+(langEn?L"      Best Sweep: ":L"      最高一刀：")+std::to_wstring(game.bestHits)+(langEn?L"      Musou: ":L"      无双：")+std::to_wstring(game.musouUsed),0,0xd6ccb6);
            label(mx+44,my+168,(langEn?L"Just Dodges / Parries: ":L"瞬闪 / 弹反：")+std::to_wstring(game.perfectDodges)+L" / "+std::to_wstring(game.parryCount)+(langEn?L"      Arrows: ":L"      劈箭：")+std::to_wstring(game.deflectCount),0,0x9ee8dd);
            label(mx+64,my+204,tr(L"按 Enter/手柄A 再次出战    按 Esc 打开菜单/返回标题", L"Press Enter / Pad-A to Replay    Esc for Menu"),0,0xffe49c);
        } else {
            label(mx+152,my+48,tr(L"武 将 败 退", L"DEFEATED"),2,0xf0b899);
            if(game.mode==camp::GameMode::Campaign){
                label(mx+54,my+92,tr(L"按 Enter / 手柄A 从本战段检查点重试", L"Press Enter / Pad-A to Retry Current Stage"),0,0xffe49c);
                label(mx+84,my+124,tr(L"按 R 从外营门重开全关    Esc 返回菜单", L"Press R to Restart Campaign    Esc for Menu"),0,0xd5cab4);
            } else {
                label(mx+138,my+102,tr(L"按 Enter / R / 手柄A 立即再战", L"Press Enter / R / Pad-A to Retry"),0,0xffe49c);
            }
        }
    }
}

void updateMenuHover(int rawX, int rawY){
    float sc = uiScale();
    float mx = float(rawX) / sc, my = float(rawY) / sc;
    float hw = hudWidth();
    mouseX = rawX; mouseY = rawY;
    if(uiScreen == Screen::Title){
        float pw = 500.f, ph = 456.f, px = 54.f, py = std::max(36.f, (hudHeight - ph) * .5f);
        for(int i=0;i<8;++i){
            if(hitMenuRow(mx, my, px+24, py+104.f+i*40.f, pw-48, 34)) menuIndex = i;
        }
    } else if(uiScreen == Screen::Settings){
        float pw = 540.f, ph = 468.f, px = (hw - pw) * .5f, py = (hudHeight - ph) * .5f;
        for(int i=0;i<9;++i){
            if(hitMenuRow(mx, my, px+26, py+72.f+i*41.f, pw-52, 34)) menuIndex = i;
        }
    } else if(uiScreen == Screen::Playing && paused){
        float mw=420.f, mh=356.f, px=hw*.5f-mw*.5f, py=hudHeight*.5f-mh*.5f;
        for(int i=0;i<7;++i){
            if(hitMenuRow(mx, my, px+24, py+64.f+i*39.f, mw-48, 33)) menuIndex = i;
        }
    }
}

bool saveGlFramebufferBmp(const std::wstring& path, int w, int h){
    int rowStride = (w * 3 + 3) & ~3;
    std::vector<unsigned char> pixels(rowStride * h);
    glPixelStorei(GL_PACK_ALIGNMENT, 4);
    glReadPixels(0, 0, w, h, GL_BGR_EXT, GL_UNSIGNED_BYTE, pixels.data());
    FILE* f = _wfopen(path.c_str(), L"wb");
    if(!f) return false;
    BITMAPFILEHEADER bfh{};
    BITMAPINFOHEADER bih{};
    bfh.bfType = 0x4D42;
    bfh.bfOffBits = sizeof(bfh) + sizeof(bih);
    bfh.bfSize = bfh.bfOffBits + DWORD(pixels.size());
    bih.biSize = sizeof(bih);
    bih.biWidth = w;
    bih.biHeight = h;
    bih.biPlanes = 1;
    bih.biBitCount = 24;
    bih.biSizeImage = DWORD(pixels.size());
    std::fwrite(&bfh, sizeof(bfh), 1, f);
    std::fwrite(&bih, sizeof(bih), 1, f);
    std::fwrite(pixels.data(), pixels.size(), 1, f);
    std::fclose(f);
    return true;
}

int runScreenshotCapture(){
    width = 1920; height = 1080;
    uiScreen = Screen::Playing; paused = false; showDebug = false;

    auto stepFrames = [&](int n, camp::Vec in = {}){
        for(int i=0;i<n;++i){ game.step(1.f/120.f, in); render(); }
        glFinish();
    };

    // Shot 1: Opening 5-man sweep at Outer Gate
    game.setMode(camp::GameMode::Campaign);
    if(game.heroStyle != camp::HeroStyle::Guandao) game.toggleStyle();
    camX = game.pos.x; camY = game.pos.y;
    game.press(camp::Key::Heavy);
    stepFrames(38);
    saveGlFramebufferBmp(L"Steam\\screenshots\\raw_01.bmp", width, height);

    // Clean HUD-free key art render
    hideHudForShot = true;
    render(); glFinish();
    saveGlFramebufferBmp(L"Steam\\screenshots\\raw_keyart.bmp", width, height);
    hideHudForShot = false;

    // Shot 2: Stage 2 Shield Wall + Explosive Oil Jar blast
    game.setMode(camp::GameMode::Campaign);
    for(auto &s:game.soldiers) if(s.stageTag==1) s.hp=0;
    game.kills = 12;
    stepFrames(4);
    game.pos = {-1.8f, 13.0f}; game.yaw = -.35f; camX = game.pos.x; camY = game.pos.y;
    stepFrames(25);
    game.press(camp::Key::Heavy);
    stepFrames(34);
    saveGlFramebufferBmp(L"Steam\\screenshots\\raw_02.bmp", width, height);

    // Shot 3: 30-Enemy Siege Twin Halberds Musou Shockwave
    game.setMode(camp::GameMode::Siege);
    if(game.heroStyle != camp::HeroStyle::TwinHalberd) game.toggleStyle();
    camX = game.pos.x; camY = game.pos.y;
    game.press(camp::Key::Musou);
    stepFrames(126);
    saveGlFramebufferBmp(L"Steam\\screenshots\\raw_03.bmp", width, height);

    // Shot 4: Just Dodge aura & Arrow Deflect in Banner Courtyard
    if(game.heroStyle != camp::HeroStyle::Guandao) game.toggleStyle();
    game.setMode(camp::GameMode::Campaign);
    for(auto &s:game.soldiers) if(s.stageTag==1) s.hp=0;
    game.kills = 12; stepFrames(4);
    game.pos = {0.f, 15.2f}; camX = game.pos.x; camY = game.pos.y;
    game.perfectTimer = 1.2f; game.comboHits = 14; game.comboTimer = 2.9f;
    game.setCallout(camp::Callout::JustDodge, 1.2f);
    game.projectiles[0] = {{-.4f, 17.2f}, {0.f, -11.5f}, camp::pi, 1.2f, 2, true};
    game.press(camp::Key::Light);
    stepFrames(14);
    saveGlFramebufferBmp(L"Steam\\screenshots\\raw_04.bmp", width, height);

    // Shot 5: Stage 3 Camp General Phase 2 Boss Duel
    game.setMode(camp::GameMode::Campaign);
    game.stage = 3; game.stageEngaged = true; game.engaged = true;
    game.gate1Open = true; game.bannerCaptured = true;
    game.buildStageUnits(3);
    game.pos = {0.f, 29.2f}; game.musou = 100.f; game.kills = 26; game.comboHits = 9; game.comboTimer = 2.6f;
    camX = game.pos.x; camY = game.pos.y;
    for(auto &s:game.soldiers){
        if(s.kind==camp::UnitKind::General){
            s.pos = {0.f, 33.4f}; s.hp = 20; s.bossMove = camp::BossAttack::Slam; s.warning = .32f;
        }
    }
    stepFrames(8);
    saveGlFramebufferBmp(L"Steam\\screenshots\\raw_05.bmp", width, height);
    return glGetError() == GL_NO_ERROR ? 0 : 5;
}

LRESULT CALLBACK events(HWND h,UINT msg,WPARAM key,LPARAM l){
    switch(msg){
    case WM_SIZE:width=std::max(1,int(LOWORD(l)));height=std::max(1,int(HIWORD(l)));return 0;
    case WM_KILLFOCUS:
        std::fill(std::begin(down),std::end(down),false);
        gamepad.stopRumble();
        setMouseCapture(h, false);
        if(uiScreen==Screen::Playing && !headlessMode) paused=true;
        return 0;
    case WM_MOUSEMOVE:
        if(!mouseCaptured) updateMenuHover(int(short(LOWORD(l))), int(short(HIWORD(l))));
        return 0;
    case WM_MOUSEWHEEL:
        if(uiScreen==Screen::Playing && !paused){
            short delta = GET_WHEEL_DELTA_WPARAM(key);
            camDist = camp::clamp(camDist - (delta / 120.f) * .45f, 5.4f, 10.6f);
        }
        return 0;
    case WM_MBUTTONDOWN:
        if(uiScreen==Screen::Playing && !paused && !game.done()) game.toggleLockOn();
        return 0;
    case WM_LBUTTONDOWN:{
        int rawX = int(short(LOWORD(l))), rawY = int(short(HIWORD(l)));
        float sc = uiScale();
        float mx = float(rawX) / sc, my = float(rawY) / sc;
        float hw = hudWidth();
        updateMenuHover(rawX, rawY);
        if(uiScreen == Screen::Title){
            float pw = 500.f, ph = 456.f, px = 54.f, py = std::max(36.f, (hudHeight - ph) * .5f);
            for(int i=0;i<8;++i) if(hitMenuRow(mx, my, px+24, py+104.f+i*40.f, pw-48, 34)){ menuIndex=i; executeMenuSelection(); return 0; }
        } else if(uiScreen == Screen::Records){
            executeMenuSelection(); return 0;
        } else if(uiScreen == Screen::Settings){
            float pw = 540.f, ph = 468.f, px = (hw - pw) * .5f, py = (hudHeight - ph) * .5f;
            for(int i=0;i<9;++i) if(hitMenuRow(mx, my, px+26, py+72.f+i*41.f, pw-52, 34)){ menuIndex=i; executeMenuSelection(); return 0; }
        } else if(paused){
            float mw=420.f, mh=356.f, px=hw*.5f-mw*.5f, py=hudHeight*.5f-mh*.5f;
            for(int i=0;i<7;++i) if(hitMenuRow(mx, my, px+24, py+64.f+i*39.f, mw-48, 33)){ menuIndex=i; executeMenuSelection(); return 0; }
        } else if(!game.done()){
            game.press(camp::Key::Light);
        }
        return 0;
    }
    case WM_RBUTTONDOWN:
        if(uiScreen == Screen::Playing && !paused && !game.done()) game.press(camp::Key::Heavy);
        return 0;
    case WM_SYSKEYDOWN:
        if(key == VK_RETURN){ toggleFullscreen(h); return 0; }
        return DefWindowProcW(h,msg,key,l);
    case WM_KEYUP:if(key<256)down[key]=false;return 0;
    case WM_KEYDOWN:
        if(key>=256||down[key])return 0;
        down[key]=true;
        if(key==VK_F11){ toggleFullscreen(h); return 0; }
        if(uiScreen != Screen::Playing || paused){
            int cnt = currentMenuCount();
            if(key=='W' || key==VK_UP){ menuIndex = (menuIndex + cnt - 1) % cnt; sound(0); return 0; }
            if(key=='S' || key==VK_DOWN){ menuIndex = (menuIndex + 1) % cnt; sound(0); return 0; }
            if(key==VK_RETURN || key==VK_SPACE || key=='J'){ executeMenuSelection(); return 0; }
            if(key==VK_ESCAPE){
                if(uiScreen==Screen::Records){ uiScreen=Screen::Title; menuIndex=4; }
                else if(uiScreen==Screen::Settings){ uiScreen=settingsReturn; menuIndex=(settingsReturn==Screen::Title?5:3); }
                else if(paused){ paused=false; }
                return 0;
            }
            return 0;
        }
        if(key=='R'){game.reset();camX=game.pos.x;camY=game.pos.y;camYaw=0.f;paused=false;runRecorded=false;}
        if(key=='Q'){game.toggleStyle();syncSettingsToProfile();}
        if(key=='F'){game.toggleLockOn();}
        if(key=='1'){if(game.heroStyle!=camp::HeroStyle::Guandao){game.toggleStyle();syncSettingsToProfile();}}
        if(key=='2'){if(game.heroStyle!=camp::HeroStyle::TwinHalberd){game.toggleStyle();syncSettingsToProfile();}}
        if(key==VK_RETURN || key=='C'){
            if(game.done()){
                if(game.hp<=0 && game.mode==camp::GameMode::Campaign) game.retryStage();
                else game.reset();
                camX=game.pos.x; camY=game.pos.y; camYaw=0.f; paused=false; runRecorded=false;
            }
        }
        if(key==VK_TAB){cycleMode();}
        if(key==VK_F3)showDebug=!showDebug;
        if(key=='V'){shakeEnabled=!shakeEnabled;if(!shakeEnabled)gamepad.stopRumble();syncSettingsToProfile();}
        if(key==VK_ESCAPE){paused=true;menuIndex=0;gamepad.stopRumble();}
        if(key=='M'){muted=!muted;syncSettingsToProfile();}
        if(!paused && !game.done()){
            if(key=='J')game.press(camp::Key::Light);
            if(key=='K')game.press(camp::Key::Heavy);
            if(key=='E')game.press(camp::Key::Guard);
            if(key=='L' || key=='U')game.press(camp::Key::Musou);
            if(key==VK_SPACE)game.press(camp::Key::Dodge);
        }return 0;
    case WM_CLOSE:running=false;return 0;
    default:return DefWindowProcW(h,msg,key,l);
    }
}
}
int WINAPI WinMain(HINSTANCE instance,HINSTANCE,LPSTR args,int){
    bool smoke = std::strstr(args,"--smoke-test")!=nullptr;
    bool bench30 = std::strstr(args,"--benchmark-30")!=nullptr;
    bool captureShots = std::strstr(args,"--capture-screenshots")!=nullptr;
    headlessMode = (smoke || bench30 || captureShots);

    SetProcessDPIAware();
    if(!headlessMode){
        steam_platform::loadProfile(profile);
        langEn = profile.langEnglish != 0;
        muted = profile.muted != 0;
        shakeEnabled = profile.shake != 0;
        camFovDeg = (profile.camFov == 45 || profile.camFov == 60) ? profile.camFov : 52;
        camSensStep = camp::clamp(float(profile.camSens), 5.f, 20.f);
        game.softLockEnabled = profile.softLock != 0;
        showPopups = profile.showPopups != 0;
        if(profile.weaponStyle == 1 && game.heroStyle != camp::HeroStyle::TwinHalberd) game.toggleStyle();
        steamClient.init();
        gamepad.init();
    }

    HICON appIcon = LoadIconW(instance, MAKEINTRESOURCEW(101));
    WNDCLASSW wc{};wc.style=CS_OWNDC;wc.lpfnWndProc=events;wc.hInstance=instance;
    wc.hIcon=appIcon;wc.hCursor=LoadCursor(nullptr,IDC_ARROW);wc.lpszClassName=L"PoyingTraining";RegisterClassW(&wc);

    DWORD winStyle = (bench30 || captureShots) ? WS_POPUP : WS_OVERLAPPEDWINDOW;
    int initW = (bench30 || captureShots) ? 1920 : std::min(1280,GetSystemMetrics(SM_CXSCREEN)-40);
    int initH = (bench30 || captureShots) ? 1080 : std::min(800,GetSystemMetrics(SM_CYSCREEN)-80);
    HWND h=CreateWindowW(wc.lpszClassName,L"破营 Poying · Steam Demo",winStyle,
        (bench30||captureShots)?0:CW_USEDEFAULT,(bench30||captureShots)?0:CW_USEDEFAULT,
        initW,initH,nullptr,nullptr,instance,nullptr);
    if(!h)return 1;
    mainWnd = h;
    if(appIcon){
        SendMessageW(h, WM_SETICON, ICON_BIG, LPARAM(appIcon));
        SendMessageW(h, WM_SETICON, ICON_SMALL, LPARAM(appIcon));
    }

    dc=GetDC(h);PIXELFORMATDESCRIPTOR fmt{};fmt.nSize=sizeof(fmt);fmt.nVersion=1;fmt.dwFlags=PFD_DRAW_TO_WINDOW|PFD_SUPPORT_OPENGL|PFD_DOUBLEBUFFER;
    fmt.iPixelType=PFD_TYPE_RGBA;fmt.cColorBits=32;fmt.cDepthBits=24;
    int format=ChoosePixelFormat(dc,&fmt);
    if(!format||!SetPixelFormat(dc,format,&fmt)||!(context=wglCreateContext(dc))||!wglMakeCurrent(dc,context)){
        MessageBoxW(h,L"无法初始化 OpenGL 显示设备 / Failed to initialize OpenGL.",L"破营 Poying",MB_ICONERROR);return 2;
    }
    rebuildFontsIfNeeded();
    audio();camp::landscape(terrain);scenery=glGenLists(1);glNewList(scenery,GL_COMPILE);showMesh(terrain);glEndList();

    if(captureShots){
        int rc = runScreenshotCapture();
        wglMakeCurrent(nullptr,nullptr);wglDeleteContext(context);ReleaseDC(h,dc);DestroyWindow(h);
        return rc;
    }

    if(smoke){ uiScreen = Screen::Playing; }
    if(bench30){ width=1920; height=1080; uiScreen = Screen::Playing; game.setMode(camp::GameMode::Siege); }
    camX=game.pos.x; camY=game.pos.y;
    if(!headlessMode){
        ShowWindow(h,SW_SHOW);
        if(profile.fullscreen) toggleFullscreen(h);
    }

    LARGE_INTEGER freq,prev;QueryPerformanceFrequency(&freq);QueryPerformanceCounter(&prev);
    double debt=0;int frames=0;
    float padMenuCooldown = 0.f;

    while(running){
        LARGE_INTEGER frameStart;QueryPerformanceCounter(&frameStart);
        MSG msg;while(PeekMessageW(&msg,nullptr,0,0,PM_REMOVE)){TranslateMessage(&msg);DispatchMessageW(&msg);}
        LARGE_INTEGER now;QueryPerformanceCounter(&now);
        double elapsedSec = double(now.QuadPart-prev.QuadPart)/freq.QuadPart;
        float frameDt = float(std::min(.08, std::max(0.0, elapsedSec)));
        prev = now;

        float timeScale = (uiScreen==Screen::Playing && !paused && game.killCamTtl>0.f && !headlessMode) ? .28f : 1.f;
        debt += frameDt * timeScale;

        titleOrbitTime += frameDt;
        if(toastTimer > 0.f) toastTimer = std::max(0.f, toastTimer - frameDt);

        if(!headlessMode){
            steamClient.pump();
            gamepad.poll(frameDt, uiScreen==Screen::Playing && !paused && shakeEnabled);
            padMenuCooldown = std::max(0.f, padMenuCooldown - frameDt);

            bool shouldCapture = (uiScreen==Screen::Playing && !paused && !game.done() && GetForegroundWindow()==h);
            setMouseCapture(h, shouldCapture);
            if(shouldCapture){
                RECT rc; GetClientRect(h, &rc);
                POINT center{(rc.right-rc.left)/2, (rc.bottom-rc.top)/2};
                POINT cur{};
                if(GetCursorPos(&cur)){
                    ScreenToClient(h, &cur);
                    int dx = cur.x - center.x, dy = cur.y - center.y;
                    if(dx != 0 || dy != 0){
                        float sens = (camSensStep * 0.1f) * 0.0028f;
                        camYaw = camp::angle(camYaw + dx * sens);
                        camPitch = camp::clamp(camPitch + dy * sens * .8f, .24f, 1.05f);
                        POINT scrCenter = center;
                        ClientToScreen(h, &scrCenter);
                        SetCursorPos(scrCenter.x, scrCenter.y);
                    }
                }
            }

            if(uiScreen != Screen::Playing || paused){
                int cnt = currentMenuCount();
                if((gamepad.pressedEdges & steam_platform::DynamicXInput::BTN_DPAD_UP) || (gamepad.stickY > .6f && padMenuCooldown<=0.f)){
                    menuIndex = (menuIndex + cnt - 1) % cnt; padMenuCooldown = .22f; sound(0);
                } else if((gamepad.pressedEdges & steam_platform::DynamicXInput::BTN_DPAD_DOWN) || (gamepad.stickY < -.6f && padMenuCooldown<=0.f)){
                    menuIndex = (menuIndex + 1) % cnt; padMenuCooldown = .22f; sound(0);
                }
                if(gamepad.pressedEdges & (steam_platform::DynamicXInput::BTN_A | steam_platform::DynamicXInput::BTN_START)){
                    executeMenuSelection();
                } else if(gamepad.pressedEdges & steam_platform::DynamicXInput::BTN_B){
                    if(uiScreen==Screen::Records){ uiScreen=Screen::Title; menuIndex=4; }
                    else if(uiScreen==Screen::Settings){ uiScreen=settingsReturn; menuIndex=(settingsReturn==Screen::Title?5:3); }
                    else if(paused){ paused=false; }
                }
            } else {
                float rSens = (camSensStep * 0.1f) * 2.4f;
                if(std::abs(gamepad.rightStickX) > .05f) camYaw = camp::angle(camYaw + gamepad.rightStickX * rSens * frameDt);
                if(std::abs(gamepad.rightStickY) > .05f) camPitch = camp::clamp(camPitch - gamepad.rightStickY * rSens * .6f * frameDt, .24f, 1.05f);

                if(gamepad.pressedEdges & steam_platform::DynamicXInput::BTN_START){
                    paused = true; menuIndex = 0; gamepad.stopRumble();
                } else if(game.done()){
                    if(gamepad.pressedEdges & steam_platform::DynamicXInput::BTN_A){
                        if(game.hp<=0 && game.mode==camp::GameMode::Campaign) game.retryStage();
                        else game.reset();
                        camX=game.pos.x; camY=game.pos.y; camYaw=0.f; runRecorded=false;
                    } else if(gamepad.pressedEdges & steam_platform::DynamicXInput::BTN_BACK){
                        cycleMode();
                    }
                } else {
                    if(gamepad.pressedEdges & steam_platform::DynamicXInput::BTN_X)
                        game.press(camp::Key::Light);
                    if((gamepad.pressedEdges & steam_platform::DynamicXInput::BTN_Y) || gamepad.rtEdge)
                        game.press(camp::Key::Heavy);
                    if(gamepad.pressedEdges & steam_platform::DynamicXInput::BTN_RB)
                        game.press(camp::Key::Guard);
                    if(gamepad.pressedEdges & steam_platform::DynamicXInput::BTN_A)
                        game.press(camp::Key::Dodge);
                    if(gamepad.pressedEdges & steam_platform::DynamicXInput::BTN_B)
                        game.press(camp::Key::Musou);
                    if(gamepad.pressedEdges & steam_platform::DynamicXInput::BTN_RS)
                        game.toggleLockOn();
                    if(gamepad.pressedEdges & steam_platform::DynamicXInput::BTN_LB){
                        game.toggleStyle(); syncSettingsToProfile();
                    }
                    if(gamepad.pressedEdges & steam_platform::DynamicXInput::BTN_BACK)
                        cycleMode();
                }
            }
        }

        if(smoke){debt=1./60;if(frames==0)game.press(camp::Key::Heavy);}
        if(bench30){
            debt=1./60;
            if(frames==5) game.press(camp::Key::Musou);
            else if(frames==95) game.press(camp::Key::Heavy);
        }
        if(paused || uiScreen != Screen::Playing) debt=0;

        int oldHit=game.serial,oldBlock=game.guardSerial,oldSwing=game.swingSerial;
        int oldHeavy=game.heavySerial,oldMusou=game.musouSerial,oldEvent=game.eventSerial;
        float rawX = float(down['D']-down['A']) + gamepad.stickX;
        float rawY = float(down['W']-down['S']) + gamepad.stickY;
        float cs = std::cos(camYaw), sn = std::sin(camYaw);
        camp::Vec moveVec{rawX * cs + rawY * sn, -rawX * sn + rawY * cs};
        while(debt>=1./120){
            game.step(1.f/120, moveVec);
            debt-=1./120;
        }
        if(uiScreen == Screen::Playing && !headlessMode){
            checkRuntimeAchievements();
            if(game.musouSerial!=oldMusou){ sound(4); gamepad.triggerRumble(.85f, .24f, shakeEnabled); }
            else if(game.eventSerial!=oldEvent){ sound(5); }
            else if(game.guardSerial!=oldBlock){ sound(2); gamepad.triggerRumble(.35f, .10f, shakeEnabled); }
            else if(game.heavySerial!=oldHeavy){ sound(3); gamepad.triggerRumble(.68f, .16f, shakeEnabled); }
            else if(game.serial!=oldHit){ sound(1); }
            else if(game.swingSerial!=oldSwing){ sound(0); }
        }
        render();
        LARGE_INTEGER frameEnd;QueryPerformanceCounter(&frameEnd);
        float workMs = float(double(frameEnd.QuadPart-frameStart.QuadPart)*1000.0/freq.QuadPart);
        frameTimesMs[frameCursor] = workMs;
        frameCursor = (frameCursor + 1) % int(frameTimesMs.size());
        frameSamples = std::min(frameSamples + 1, int(frameTimesMs.size()));

        if(smoke&&++frames==60){
            unsigned char ground[3]{},sky[3]{};glPixelStorei(GL_PACK_ALIGNMENT,1);
            glReadPixels(width/2,height/3,1,1,GL_RGB,GL_UNSIGNED_BYTE,ground);
            glReadPixels(width/2,height-8,1,1,GL_RGB,GL_UNSIGNED_BYTE,sky);
            return game.kills==5&&game.lastHits==5&&std::memcmp(ground,sky,3)&&glGetError()==GL_NO_ERROR?0:3;
        }
        if(bench30&&++frames==180){
            glFinish();
            return (game.kills>=5 && percentile95Ms()<=16.7f && glGetError()==GL_NO_ERROR) ? 0 : 4;
        }
        SwapBuffers(dc);if(!headlessMode)Sleep(5);
    }
    setMouseCapture(h, false);
    gamepad.shutdown();
    steamClient.shutdown();
    PlaySoundA(nullptr,nullptr,0);wglMakeCurrent(nullptr,nullptr);wglDeleteContext(context);ReleaseDC(h,dc);DestroyWindow(h);return 0;
}

