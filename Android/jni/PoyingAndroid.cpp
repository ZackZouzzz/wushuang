#include <jni.h>
#include <GLES2/gl2.h>
#include <android/log.h>
#include <chrono>
#include <cstddef>
#include <cstring>
#include <mutex>
#include "../../Source/Poying/ArenaMesh.h"

namespace {
std::mutex gMutex;
camp::Training gGame(camp::GameMode::Campaign);
camp::Mesh gTerrain, gActors;

float gInputX = 0.f, gInputY = 0.f;
bool gPaused = false, gShowDebug = false, gShakeEnabled = true;
float gCamX = 0.f, gCamY = -1.f, gCamPull = 0.f;
double gDebt = 0.0;
bool gClockInit = false;
std::chrono::steady_clock::time_point gPrevTick;

std::array<float, 240> gFrameMs{};
int gFrameCursor = 0, gFrameSamples = 0;

GLuint gProgram = 0;
GLuint gTerrainVbo = 0;
GLuint gDynamicVbo = 0;
GLsizei gTerrainVertexCount = 0;
GLint gAttrPos = -1, gAttrColor = -1, gUniMvp = -1;
int gViewportW = 1280, gViewportH = 720;

struct Mat4 { float m[16]{}; };

Mat4 multiply(const Mat4& a, const Mat4& b) {
    Mat4 r{};
    for (int col = 0; col < 4; ++col) {
        for (int row = 0; row < 4; ++row) {
            r.m[col * 4 + row] =
                a.m[0 * 4 + row] * b.m[col * 4 + 0] +
                a.m[1 * 4 + row] * b.m[col * 4 + 1] +
                a.m[2 * 4 + row] * b.m[col * 4 + 2] +
                a.m[3 * 4 + row] * b.m[col * 4 + 3];
        }
    }
    return r;
}

Mat4 perspective(float fovyDeg, float aspect, float zNear, float zFar) {
    Mat4 p{};
    float f = 1.f / std::tan(fovyDeg * camp::pi / 360.f);
    p.m[0] = f / std::max(0.1f, aspect);
    p.m[5] = f;
    p.m[10] = (zFar + zNear) / (zNear - zFar);
    p.m[11] = -1.f;
    p.m[14] = (2.f * zFar * zNear) / (zNear - zFar);
    return p;
}

Mat4 lookAt(camp::Point eye, camp::Point center, camp::Point up) {
    camp::Point f = camp::unit(center - eye);
    camp::Point s = camp::unit(camp::cross(f, up));
    camp::Point u = camp::cross(s, f);
    auto dot = [](camp::Point a, camp::Point b) { return a.x * b.x + a.y * b.y + a.z * b.z; };
    Mat4 v{};
    v.m[0] = s.x;  v.m[4] = s.y;  v.m[8]  = s.z;  v.m[12] = -dot(s, eye);
    v.m[1] = u.x;  v.m[5] = u.y;  v.m[9]  = u.z;  v.m[13] = -dot(u, eye);
    v.m[2] = -f.x; v.m[6] = -f.y; v.m[10] = -f.z; v.m[14] =  dot(f, eye);
    v.m[3] = 0.f;  v.m[7] = 0.f;  v.m[11] = 0.f;  v.m[15] = 1.f;
    return v;
}

GLuint compileShader(GLenum type, const char* src) {
    GLuint sh = glCreateShader(type);
    glShaderSource(sh, 1, &src, nullptr);
    glCompileShader(sh);
    return sh;
}

void initGlResources() {
    const char* vs = R"(
        uniform mat4 uMVP;
        attribute vec3 aPos;
        attribute vec3 aColor;
        varying vec3 vColor;
        void main() {
            vColor = aColor;
            gl_Position = uMVP * vec4(aPos, 1.0);
        }
    )";
    const char* fs = R"(
        precision mediump float;
        varying vec3 vColor;
        void main() {
            gl_FragColor = vec4(vColor, 1.0);
        }
    )";
    GLuint vShader = compileShader(GL_VERTEX_SHADER, vs);
    GLuint fShader = compileShader(GL_FRAGMENT_SHADER, fs);
    gProgram = glCreateProgram();
    glAttachShader(gProgram, vShader);
    glAttachShader(gProgram, fShader);
    glLinkProgram(gProgram);
    glDeleteShader(vShader);
    glDeleteShader(fShader);

    gAttrPos = glGetAttribLocation(gProgram, "aPos");
    gAttrColor = glGetAttribLocation(gProgram, "aColor");
    gUniMvp = glGetUniformLocation(gProgram, "uMVP");

    gTerrain.vertices.clear();
    camp::landscape(gTerrain);
    gTerrainVertexCount = static_cast<GLsizei>(gTerrain.vertices.size());

    GLuint bufs[2]{};
    glGenBuffers(2, bufs);
    gTerrainVbo = bufs[0];
    gDynamicVbo = bufs[1];

    glBindBuffer(GL_ARRAY_BUFFER, gTerrainVbo);
    glBufferData(GL_ARRAY_BUFFER,
                 static_cast<GLsizeiptr>(gTerrain.vertices.size() * sizeof(camp::Vertex)),
                 gTerrain.vertices.data(),
                 GL_STATIC_DRAW);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
}

float calcP95Ms() {
    if (gFrameSamples <= 0) return 0.f;
    std::vector<float> sorted(gFrameMs.begin(), gFrameMs.begin() + gFrameSamples);
    std::sort(sorted.begin(), sorted.end());
    size_t idx = std::min(sorted.size() - 1, static_cast<size_t>(sorted.size() * 0.95));
    return sorted[idx];
}

std::vector<char> buildWavClip(int type) {
    int samples = (type == 4 || type == 5) ? 9200 : (type == 2 || type == 3) ? 6500 : 3700;
    int bytes = samples * 2;
    std::vector<char> w(44 + bytes);
    auto word = [&](int offset, int value, int n) {
        for (int i = 0; i < n; ++i) w[offset + i] = static_cast<char>((static_cast<unsigned>(value) >> (8 * i)) & 255);
    };
    std::memcpy(w.data(), "RIFF", 4);
    word(4, 36 + bytes, 4);
    std::memcpy(w.data() + 8, "WAVEfmt ", 8);
    word(16, 16, 4);
    word(20, 1, 2);
    word(22, 1, 2);
    word(24, 22050, 4);
    word(28, 44100, 4);
    word(32, 2, 2);
    word(34, 16, 2);
    std::memcpy(w.data() + 36, "data", 4);
    word(40, bytes, 4);

    unsigned noise = 83u + static_cast<unsigned>(type) * 977u;
    for (int i = 0; i < samples; ++i) {
        noise = noise * 1664525u + 1013904223u;
        float t = i / 22050.f;
        float n = static_cast<float>(noise >> 8) / 8388608.f - 1.f;
        float v = 0.f;
        if (type == 0) {
            v = n * std::sin(camp::pi * i / samples) * std::exp(-12.f * t) * .45f;
        } else if (type == 1) {
            v = (std::sin(770.f * t + 8.f * (1.f - std::exp(-35.f * t))) + .40f * n) * std::exp(-24.f * t);
        } else if (type == 2) {
            v = (std::sin(3900.f * t) + .39f * std::sin(9600.f * t)) * std::exp(-17.f * t);
        } else if (type == 3) {
            v = (std::sin(260.f * t + 12.f * (1.f - std::exp(-28.f * t))) * .75f + std::sin(520.f * t) * .35f + .38f * n) * std::exp(-13.f * t);
        } else if (type == 4) {
            v = (std::sin(520.f * t) * .45f + std::sin(780.f * t) * .35f + std::sin(195.f * t) * .55f + .25f * n) * std::exp(-6.8f * t);
        } else {
            float env = std::min(1.f, t * 18.f) * std::exp(-4.8f * t);
            v = (std::sin(293.6f * 2.f * camp::pi * t) * .55f + std::sin(440.f * 2.f * camp::pi * t) * .35f + .08f * n) * env;
        }
        word(44 + 2 * i, static_cast<int>(camp::clamp(v, -1.f, 1.f) * 10800.f), 2);
    }
    return w;
}
} // namespace

extern "C" {

JNIEXPORT void JNICALL
Java_com_poying_game_PoyingBridge_nativeSurfaceCreated(JNIEnv*, jclass) {
    std::lock_guard<std::mutex> lock(gMutex);
    initGlResources();
    gClockInit = false;
    gCamX = gGame.pos.x;
    gCamY = gGame.pos.y;
}

JNIEXPORT void JNICALL
Java_com_poying_game_PoyingBridge_nativeSurfaceChanged(JNIEnv*, jclass, jint width, jint height) {
    std::lock_guard<std::mutex> lock(gMutex);
    gViewportW = std::max(1, static_cast<int>(width));
    gViewportH = std::max(1, static_cast<int>(height));
    glViewport(0, 0, gViewportW, gViewportH);
}

JNIEXPORT void JNICALL
Java_com_poying_game_PoyingBridge_nativeSetMove(JNIEnv*, jclass, jfloat x, jfloat y) {
    std::lock_guard<std::mutex> lock(gMutex);
    gInputX = camp::clamp(x, -1.f, 1.f);
    gInputY = camp::clamp(y, -1.f, 1.f);
}

JNIEXPORT void JNICALL
Java_com_poying_game_PoyingBridge_nativePressAction(JNIEnv*, jclass, jint actionId) {
    std::lock_guard<std::mutex> lock(gMutex);
    if (gPaused || gGame.done()) return;
    switch (actionId) {
        case 1: gGame.press(camp::Key::Light); break;
        case 2: gGame.press(camp::Key::Heavy); break;
        case 3: gGame.press(camp::Key::Dodge); break;
        case 4: gGame.press(camp::Key::Musou); break;
        case 5: gGame.press(camp::Key::Guard); break;
        default: break;
    }
}

JNIEXPORT void JNICALL
Java_com_poying_game_PoyingBridge_nativeCommand(JNIEnv*, jclass, jint cmdId) {
    std::lock_guard<std::mutex> lock(gMutex);
    switch (cmdId) {
        case 1: // Full reset
            gGame.reset();
            gCamX = gGame.pos.x;
            gCamY = gGame.pos.y;
            gPaused = false;
            break;
        case 2: // Retry stage checkpoint (or reset if victorious)
            if (gGame.hp <= 0 && gGame.mode == camp::GameMode::Campaign) gGame.retryStage();
            else gGame.reset();
            gCamX = gGame.pos.x;
            gCamY = gGame.pos.y;
            gPaused = false;
            break;
        case 3: // Cycle mode: Campaign -> Drill -> Siege30
            if (gGame.mode == camp::GameMode::Campaign) gGame.setMode(camp::GameMode::Drill);
            else if (gGame.mode == camp::GameMode::Drill) gGame.setMode(camp::GameMode::Siege);
            else gGame.setMode(camp::GameMode::Campaign);
            gCamX = gGame.pos.x;
            gCamY = gGame.pos.y;
            gPaused = false;
            break;
        case 4: // Toggle pause
            gPaused = !gPaused;
            break;
        case 5: // Toggle F3 blade & perf debug
            gShowDebug = !gShowDebug;
            break;
        case 6: // Toggle camera shake
            gShakeEnabled = !gShakeEnabled;
            break;
        case 7: // Force pause (e.g. onPause lifecycle)
            gPaused = true;
            gInputX = 0.f;
            gInputY = 0.f;
            break;
        case 8: // Toggle weapon style (Guandao <-> TwinHalberd)
            gGame.toggleStyle();
            break;
        case 9: // Toggle Lock-On
            gGame.toggleLockOn();
            break;
        default:
            break;
    }
}

JNIEXPORT jbyteArray JNICALL
Java_com_poying_game_PoyingBridge_nativeGetSoundWav(JNIEnv* env, jclass, jint soundIndex) {
    std::vector<char> wav = buildWavClip(camp::clamp(static_cast<int>(soundIndex), 0, 5));
    jbyteArray arr = env->NewByteArray(static_cast<jsize>(wav.size()));
    if (arr) {
        env->SetByteArrayRegion(arr, 0, static_cast<jsize>(wav.size()), reinterpret_cast<const jbyte*>(wav.data()));
    }
    return arr;
}

JNIEXPORT void JNICALL
Java_com_poying_game_PoyingBridge_nativeStepAndRender(JNIEnv* env, jclass, jintArray outState, jintArray outRadar) {
    auto frameStart = std::chrono::steady_clock::now();
    jint hud[28]{};
    jint radar[70]{};
    hud[0] = -1;
    Mat4 mvp{};

    {
        std::lock_guard<std::mutex> lock(gMutex);
        if (!gClockInit) {
            gPrevTick = frameStart;
            gClockInit = true;
        }
        double elapsedSec = std::chrono::duration<double>(frameStart - gPrevTick).count();
        gPrevTick = frameStart;
        gDebt += std::min(0.08, std::max(0.0, elapsedSec));
        if (gPaused) gDebt = 0.0;

        int oldHit = gGame.serial, oldBlock = gGame.guardSerial, oldSwing = gGame.swingSerial;
        int oldHeavy = gGame.heavySerial, oldMusou = gGame.musouSerial, oldEvent = gGame.eventSerial;

        while (gDebt >= 1.0 / 120.0) {
            gGame.step(1.f / 120.f, {gInputX, gInputY});
            gDebt -= 1.0 / 120.0;
        }

        if (gGame.musouSerial != oldMusou) hud[0] = 4;
        else if (gGame.eventSerial != oldEvent) hud[0] = 5;
        else if (gGame.guardSerial != oldBlock) hud[0] = 2;
        else if (gGame.heavySerial != oldHeavy) hud[0] = 3;
        else if (gGame.serial != oldHit) hud[0] = 1;
        else if (gGame.swingSerial != oldSwing) hud[0] = 0;

        const camp::Soldier* boss = gGame.findBoss();
        bool bossView = (boss && (gGame.mode != camp::GameMode::Campaign || boss->stageTag == gGame.stage));
        float targetPull = (gGame.mode == camp::GameMode::Siege || (gGame.mode == camp::GameMode::Campaign && gGame.stage == 3)) ? 1.15f : 0.25f;
        gCamPull += (targetPull - gCamPull) * .08f;
        float focusX = gGame.pos.x, focusY = gGame.pos.y + 1.95f;
        if (bossView && (boss->pos - gGame.pos).length() < 8.5f) {
            focusX = gGame.pos.x * .72f + boss->pos.x * .28f;
            focusY = std::max(focusY, gGame.pos.y * .68f + boss->pos.y * .32f);
        }
        gCamX += (gGame.pos.x - gCamX) * .18f;
        gCamY += (gGame.pos.y - gCamY) * .18f;
        float shake = gShakeEnabled ? gGame.shake * std::sin(gGame.time * 160.f) : 0.f;

        Mat4 proj = perspective(51.f, static_cast<float>(gViewportW) / static_cast<float>(gViewportH), .15f, 160.f);
        Mat4 view = lookAt({gCamX + shake, gCamY - 6.8f - gCamPull, 4.85f + gCamPull * .75f},
                           {focusX, focusY, 1.15f},
                           {0.f, 0.f, 1.f});
        mvp = multiply(proj, view);

        camp::dynamicMesh(gActors, gGame, gShowDebug);

        hud[1] = static_cast<jint>(gGame.mode);
        hud[2] = gGame.stage;
        hud[3] = gGame.hp;
        hud[4] = gGame.maxHp;
        hud[5] = static_cast<jint>(gGame.musou * 10.f);
        hud[6] = gGame.kills;
        hud[7] = static_cast<jint>((gGame.victory ? gGame.clearTime : gGame.time) * 10.f);
        hud[8] = gGame.lastHits;
        hud[9] = gGame.bestHits;
        hud[10] = gGame.musouUsed;
        int flags = 0;
        if (gGame.engaged) flags |= (1 << 0);
        if (gGame.stageEngaged) flags |= (1 << 1);
        if (gGame.bannerCaptured) flags |= (1 << 2);
        if (gGame.done()) flags |= (1 << 3);
        if (gGame.victory) flags |= (1 << 4);
        if (gPaused) flags |= (1 << 5);
        if (gShowDebug) flags |= (1 << 6);
        if (gShakeEnabled) flags |= (1 << 7);
        if (gGame.gate1Open) flags |= (1 << 8);
        if (gGame.gate2Open) flags |= (1 << 9);
        if (gGame.perfectTimer > 0.f) flags |= (1 << 10);
        hud[11] = flags;

        int aliveCount = 0;
        for (const auto& s : gGame.soldiers) if (s.hp > 0) ++aliveCount;
        hud[12] = (gGame.mode == camp::GameMode::Campaign && gGame.stage == 1) ? gGame.stageAlive(1) : aliveCount;

        if (bossView && !gGame.done()) {
            hud[13] = (boss->kind == camp::UnitKind::General) ? 2 : 1;
            hud[14] = std::max(0, boss->hp);
            hud[15] = std::max(1, boss->maxHp);
            if (boss->warning > 0.f || (boss->kind == camp::UnitKind::General && boss->attackTimer > 0.f && boss->bossMove == camp::BossAttack::Charge)) {
                hud[16] = (boss->bossMove == camp::BossAttack::Slam) ? 1 :
                          (boss->bossMove == camp::BossAttack::Sweep) ? 2 :
                          (boss->bossMove == camp::BossAttack::Charge) ? 5 : 3;
            } else if (boss->vulnerable > 0.f) {
                hud[16] = 4;
            }
        }
        hud[17] = static_cast<jint>(gGame.move);
        hud[20] = (gGame.heroStyle == camp::HeroStyle::TwinHalberd) ? 1 : 0;
        hud[21] = gGame.comboHits;
        hud[22] = static_cast<jint>(gGame.comboTimer * 100.f);
        hud[23] = gGame.maxCombo;
        hud[24] = static_cast<jint>(gGame.callout);
        hud[25] = gGame.rankGrade();
        hud[26] = gGame.perfectDodges;
        hud[27] = gGame.deflectCount;

        radar[0] = static_cast<jint>(gGame.pos.x * 100.f);
        radar[1] = static_cast<jint>(gGame.pos.y * 100.f);
        int rc = 0;
        auto pushBlip = [&](float x, float y, int type) {
            if (rc >= 32) return;
            radar[3 + rc * 2] = static_cast<jint>(x * 100.f);
            int encY = static_cast<int>((y + 20.f) * 100.f) & 0xFFFF;
            radar[4 + rc * 2] = (type << 16) | encY;
            ++rc;
        };
        for (const auto& pr : gGame.props) {
            if (!pr.intact || (gGame.mode == camp::GameMode::Campaign && pr.stageTag > gGame.stage + 1)) continue;
            if (pr.kind == camp::PropKind::OilJar) pushBlip(pr.pos.x, pr.pos.y, 4);
        }
        for (const auto& pk : gGame.pickups) {
            if (pk.active) pushBlip(pk.pos.x, pk.pos.y, 5);
        }
        for (const auto& s : gGame.soldiers) {
            if (s.hp <= 0 || (gGame.mode == camp::GameMode::Campaign && s.stageTag > gGame.stage + 1)) continue;
            int tp = (s.kind == camp::UnitKind::General || s.kind == camp::UnitKind::Captain) ? 3 :
                     (s.kind == camp::UnitKind::Archer) ? 2 : 1;
            pushBlip(s.pos.x, s.pos.y, tp);
        }
        radar[2] = rc;
    }

    glViewport(0, 0, gViewportW, gViewportH);
    glClearColor(.83f, .77f, .64f, 1.f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glEnable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);

    glUseProgram(gProgram);
    glUniformMatrix4fv(gUniMvp, 1, GL_FALSE, mvp.m);
    glEnableVertexAttribArray(gAttrPos);
    glEnableVertexAttribArray(gAttrColor);

    constexpr GLsizei stride = static_cast<GLsizei>(sizeof(camp::Vertex));
    const void* posOffset = reinterpret_cast<const void*>(offsetof(camp::Vertex, p));
    const void* colOffset = reinterpret_cast<const void*>(offsetof(camp::Vertex, c));

    if (gTerrainVbo && gTerrainVertexCount > 0) {
        glBindBuffer(GL_ARRAY_BUFFER, gTerrainVbo);
        glVertexAttribPointer(gAttrPos, 3, GL_FLOAT, GL_FALSE, stride, posOffset);
        glVertexAttribPointer(gAttrColor, 3, GL_FLOAT, GL_FALSE, stride, colOffset);
        glDrawArrays(GL_TRIANGLES, 0, gTerrainVertexCount);
    }

    if (!gActors.vertices.empty()) {
        glBindBuffer(GL_ARRAY_BUFFER, gDynamicVbo);
        glBufferData(GL_ARRAY_BUFFER,
                     static_cast<GLsizeiptr>(gActors.vertices.size() * sizeof(camp::Vertex)),
                     gActors.vertices.data(),
                     GL_STREAM_DRAW);
        glVertexAttribPointer(gAttrPos, 3, GL_FLOAT, GL_FALSE, stride, posOffset);
        glVertexAttribPointer(gAttrColor, 3, GL_FLOAT, GL_FALSE, stride, colOffset);
        glDrawArrays(GL_TRIANGLES, 0, static_cast<GLsizei>(gActors.vertices.size()));
    }

    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glDisableVertexAttribArray(gAttrPos);
    glDisableVertexAttribArray(gAttrColor);

    auto frameEnd = std::chrono::steady_clock::now();
    float workMs = static_cast<float>(std::chrono::duration<double, std::milli>(frameEnd - frameStart).count());
    {
        std::lock_guard<std::mutex> lock(gMutex);
        gFrameMs[gFrameCursor] = workMs;
        gFrameCursor = (gFrameCursor + 1) % static_cast<int>(gFrameMs.size());
        gFrameSamples = std::min(gFrameSamples + 1, static_cast<int>(gFrameMs.size()));
        hud[18] = static_cast<jint>(workMs * 100.f);
        hud[19] = static_cast<jint>(calcP95Ms() * 100.f);
    }

    if (outState && env->GetArrayLength(outState) >= 28) {
        env->SetIntArrayRegion(outState, 0, 28, hud);
    }
    if (outRadar && env->GetArrayLength(outRadar) >= 70) {
        env->SetIntArrayRegion(outRadar, 0, 70, radar);
    }
}

} // extern "C"
