package com.poying.game;

import android.content.Context;
import android.graphics.Canvas;
import android.graphics.Paint;
import android.graphics.RectF;
import android.graphics.Typeface;
import android.view.HapticFeedbackConstants;
import android.view.MotionEvent;
import android.view.View;
import java.util.Locale;

public final class TouchOverlayView extends View {
    public interface Listener {
        void onToggleMute();
        boolean isMuted();
    }

    private final Listener listener;
    private final Paint fillPaint = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint strokePaint = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint titlePaint = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint subPaint = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint bodyPaint = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint btnTextPaint = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint smallPaint = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final RectF rect = new RectF();
    private final float dp;

    // Synced HUD & minimap state from C++ GL thread
    private final int[] state = new int[28];
    private final int[] radar = new int[70];

    // Left virtual thumbstick state
    private int joyPointerId = MotionEvent.INVALID_POINTER_ID;
    private float joyBaseX, joyBaseY, joyKnobX, joyKnobY;
    private boolean joyActive = false;

    // Right action buttons press highlight
    private boolean pressLight, pressHeavy, pressDodge, pressMusou, pressGuard;
    private int lightPointer = -1, heavyPointer = -1, dodgePointer = -1, musouPointer = -1, guardPointer = -1;

    // Top bar pill rects & modal button rects
    private final RectF btnLock = new RectF();
    private final RectF btnStyle = new RectF();
    private final RectF btnMode = new RectF();
    private final RectF btnReset = new RectF();
    private final RectF btnDebug = new RectF();
    private final RectF btnMute = new RectF();
    private final RectF btnPause = new RectF();
    private final RectF modalPrimary = new RectF();
    private final RectF modalSecondary = new RectF();
    private final RectF modalTertiary = new RectF();

    public TouchOverlayView(Context context, Listener listener) {
        super(context);
        this.listener = listener;
        this.dp = context.getResources().getDisplayMetrics().density;
        setHapticFeedbackEnabled(true);

        Typeface bold = Typeface.create(Typeface.SANS_SERIF, Typeface.BOLD);
        Typeface normal = Typeface.create(Typeface.SANS_SERIF, Typeface.NORMAL);

        strokePaint.setStyle(Paint.Style.STROKE);

        titlePaint.setTypeface(bold);
        titlePaint.setTextSize(20f * dp);

        subPaint.setTypeface(bold);
        subPaint.setTextSize(14.5f * dp);

        bodyPaint.setTypeface(normal);
        bodyPaint.setTextSize(12.5f * dp);

        btnTextPaint.setTypeface(bold);
        btnTextPaint.setTextAlign(Paint.Align.CENTER);

        smallPaint.setTypeface(normal);
        smallPaint.setTextSize(11f * dp);

        state[3] = 10;
        state[4] = 10;
        state[1] = 1;
        state[2] = 1;
    }

    public void updateHudState(int[] latest, int[] latestRadar) {
        synchronized (state) {
            System.arraycopy(latest, 0, state, 0, Math.min(latest.length, state.length));
            if (latestRadar != null) {
                System.arraycopy(latestRadar, 0, radar, 0, Math.min(latestRadar.length, radar.length));
            }
        }
        postInvalidateOnAnimation();
    }

    private String calloutText(int id) {
        switch (id) {
            case 1: return "【看破瞬闪！下一击破军突刺】";
            case 2: return "【挥刀劈箭！无双 +10】";
            case 3: return "【火油瓮引爆！范围破甲】";
            case 4: return "【重击破盾！】";
            case 5: return "【行军肉包 · 体力 +3】";
            case 6: return "【战意烈酒 · 无双 +35】";
            case 7: return "【铁壁弹反！震晕敌军 + 无双 +25】";
            case 8: return "【腾空裂地斩！】";
            default: return "";
        }
    }

    private String rankText(int grade) {
        return grade >= 3 ? "S · 万夫莫敌" : (grade == 2 ? "A · 破阵先锋" : "B · 骁勇善战");
    }

    public void vibrateHeavy() {
        post(() -> performHapticFeedback(HapticFeedbackConstants.LONG_PRESS,
                HapticFeedbackConstants.FLAG_IGNORE_GLOBAL_SETTING));
    }

    private float lightCx(int w) { return w - 92f * dp; }
    private float lightCy(int h) { return h - 84f * dp; }
    private float lightR()       { return 42f * dp; }

    private float heavyCx(int w) { return w - 182f * dp; }
    private float heavyCy(int h) { return h - 130f * dp; }
    private float heavyR()       { return 35f * dp; }

    private float dodgeCx(int w) { return w - 190f * dp; }
    private float dodgeCy(int h) { return h - 50f * dp; }
    private float dodgeR()       { return 31f * dp; }

    private float musouCx(int w) { return w - 96f * dp; }
    private float musouCy(int h) { return h - 180f * dp; }
    private float musouR()       { return 34f * dp; }

    private float guardCx(int w) { return w - 252f * dp; }
    private float guardCy(int h) { return h - 98f * dp; }
    private float guardR()       { return 29f * dp; }

    private String stageTitle(int mode, int stage) {
        if (mode == 0) return "营门练刀场";
        if (mode == 2) return "三十人围攻场";
        if (stage == 1) return "第一段 · 营门突破";
        if (stage == 2) return "第二段 · 争夺营旗";
        return "第三段 · 中军决战";
    }

    private String objectiveText(int mode, int stage, int kills, int countInfo, int flags) {
        boolean stageEngaged = (flags & (1 << 1)) != 0;
        boolean bannerCap = (flags & (1 << 2)) != 0;
        if (mode == 0) return "练习轻重连段与 J→K 破盾（" + kills + "/6）";
        if (mode == 2) return "三十人同屏压测（击破 " + kills + "/30）";
        if (stage == 1) return "肃清营门前哨守军（剩余 " + countInfo + " 人）";
        if (stage == 2) {
            if (!stageEngaged) return "外门已破！北上突入营旗中庭";
            if (!bannerCap) return "绕盾或破盾，击破营旗队长截断增援";
            return "营旗已夺、内门已开！直取中军决战庭";
        }
        return "观察守将起手红圈，闪避后抓破绽或放无双";
    }

    private String moveName(int moveId) {
        switch (moveId) {
            case 1: return "一轻横斩";
            case 2: return "二轻回斩";
            case 3: return "三轻踏劈";
            case 4: return "破盾挑斩";
            case 5: return "重击横扫";
            case 6: return "转身大横扫";
            case 7: return "无双乱舞";
            case 8: return "垫步闪避";
            default: return "待机/移动";
        }
    }

    private String formatClock(int tenths) {
        int sec = Math.max(0, tenths / 10);
        return String.format(Locale.US, "%02d:%02d", sec / 60, sec % 60);
    }

    private void drawPillButton(Canvas c, RectF r, String text, int bgColor, int borderColor, int textColor) {
        fillPaint.setColor(bgColor);
        c.drawRoundRect(r, 7f * dp, 7f * dp, fillPaint);
        strokePaint.setStrokeWidth(1.3f * dp);
        strokePaint.setColor(borderColor);
        c.drawRoundRect(r, 7f * dp, 7f * dp, strokePaint);
        btnTextPaint.setTextSize(11.5f * dp);
        btnTextPaint.setColor(textColor);
        c.drawText(text, r.centerX(), r.centerY() + 4f * dp, btnTextPaint);
    }

    private void drawActionCircle(Canvas c, float cx, float cy, float r, String mainLabel, String subLabel,
                                  int fillCol, int ringCol, int textCol, boolean pressed) {
        float drawR = pressed ? r * 0.93f : r;
        fillPaint.setColor(pressed ? 0xEEFFE09A : fillCol);
        c.drawCircle(cx, cy, drawR, fillPaint);
        strokePaint.setStrokeWidth(2.4f * dp);
        strokePaint.setColor(ringCol);
        c.drawCircle(cx, cy, drawR, strokePaint);

        btnTextPaint.setColor(pressed ? 0xFF202B28 : textCol);
        btnTextPaint.setTextSize(r > 38f * dp ? 19f * dp : 15.5f * dp);
        c.drawText(mainLabel, cx, cy + (subLabel != null ? 1.5f * dp : 6f * dp), btnTextPaint);
        if (subLabel != null) {
            btnTextPaint.setTextSize(9.8f * dp);
            btnTextPaint.setColor(pressed ? 0xFF3A3222 : 0xFFE6D6B5);
            c.drawText(subLabel, cx, cy + 15.5f * dp, btnTextPaint);
        }
    }

    @Override
    protected void onDraw(Canvas c) {
        super.onDraw(c);
        int w = getWidth();
        int h = getHeight();
        if (w <= 0 || h <= 0) return;

        int mode, stage, hp, maxHp, musouTenths, kills, tenths, lastHits, bestHits, musouUsed;
        int flags, countInfo, bossKind, bossHp, bossMaxHp, bossState, moveId, curMs100, p95Ms100;
        int heroStyle, comboHits, comboTimer100, maxCombo, calloutId, rankGrade, perfectDodges, deflectCount;
        int heroRx, heroRy, radarCount;
        int[] radarCopy = new int[70];
        synchronized (state) {
            mode = state[1];
            stage = state[2];
            hp = state[3];
            maxHp = Math.max(1, state[4]);
            musouTenths = state[5];
            kills = state[6];
            tenths = state[7];
            lastHits = state[8];
            bestHits = state[9];
            musouUsed = state[10];
            flags = state[11];
            countInfo = state[12];
            bossKind = state[13];
            bossHp = state[14];
            bossMaxHp = Math.max(1, state[15]);
            bossState = state[16];
            moveId = state[17];
            curMs100 = state[18];
            p95Ms100 = state[19];
            heroStyle = state[20];
            comboHits = state[21];
            comboTimer100 = state[22];
            maxCombo = state[23];
            calloutId = state[24];
            rankGrade = state[25];
            perfectDodges = state[26];
            deflectCount = state[27];
            System.arraycopy(radar, 0, radarCopy, 0, radar.length);
            heroRx = radarCopy[0];
            heroRy = radarCopy[1];
            radarCount = Math.min(32, Math.max(0, radarCopy[2]));
        }

        boolean engaged = (flags & (1 << 0)) != 0;
        boolean bannerCaptured = (flags & (1 << 2)) != 0;
        boolean done = (flags & (1 << 3)) != 0;
        boolean victory = (flags & (1 << 4)) != 0;
        boolean paused = (flags & (1 << 5)) != 0;
        boolean showDebug = (flags & (1 << 6)) != 0;
        boolean gate1Open = (flags & (1 << 8)) != 0;
        boolean gate2Open = (flags & (1 << 9)) != 0;
        boolean surgeReady = (flags & (1 << 10)) != 0;
        boolean musouReady = musouTenths >= 1000;

        // 1. Top Header Bar
        float barH = 44f * dp;
        fillPaint.setColor(0xDA1E2C29);
        c.drawRect(0, 0, w, barH, fillPaint);
        fillPaint.setColor(0xFFC4A269);
        c.drawRect(0, barH - 1.6f * dp, w, barH, fillPaint);

        titlePaint.setColor(0xFFF2DEBA);
        c.drawText("破 营", 14f * dp, 29f * dp, titlePaint);

        subPaint.setColor(0xFFE3D5BC);
        c.drawText(stageTitle(mode, stage), 74f * dp, 28f * dp, subPaint);

        // Top-right quick utility pills
        float pillH = 28f * dp, pillY = 8f * dp;
        float rightEdge = w - 10f * dp;
        btnPause.set(rightEdge - 48f * dp, pillY, rightEdge, pillY + pillH);
        btnMute.set(btnPause.left - 54f * dp, pillY, btnPause.left - 5f * dp, pillY + pillH);
        btnDebug.set(btnMute.left - 50f * dp, pillY, btnMute.left - 5f * dp, pillY + pillH);
        btnReset.set(btnDebug.left - 50f * dp, pillY, btnDebug.left - 5f * dp, pillY + pillH);
        btnMode.set(btnReset.left - 52f * dp, pillY, btnReset.left - 5f * dp, pillY + pillH);
        btnStyle.set(btnMode.left - 56f * dp, pillY, btnMode.left - 5f * dp, pillY + pillH);
        btnLock.set(btnStyle.left - 52f * dp, pillY, btnStyle.left - 5f * dp, pillY + pillH);

        if (btnLock.left > 230f * dp) {
            bodyPaint.setColor(0xFFF6E6C2);
            c.drawText(objectiveText(mode, stage, kills, countInfo, flags), 210f * dp, 27.5f * dp, bodyPaint);
        }

        drawPillButton(c, btnLock, "锁定", 0xCC2A3C38, 0xFFD9AE62, 0xFFFFE49C);
        drawPillButton(c, btnStyle, heroStyle == 1 ? "双戟" : "长刀", heroStyle == 1 ? 0xCC572A25 : 0xCC234747, 0xFFD9AE62, 0xFFFFF0CF);
        drawPillButton(c, btnMode, "模式", 0xCC2A3C38, 0xFF9E875B, 0xFFF2E5C9);
        drawPillButton(c, btnReset, "重开", 0xCC2A3C38, 0xFF9E875B, 0xFFF2E5C9);
        drawPillButton(c, btnDebug, "刀路", showDebug ? 0xDD3D5C47 : 0xCC2A3C38, 0xFF9E875B, 0xFFF2E5C9);
        drawPillButton(c, btnMute, listener.isMuted() ? "音:关" : "音:开", 0xCC2A3C38, 0xFF9E875B, 0xFFF2E5C9);
        drawPillButton(c, btnPause, paused ? "继续" : "暂停", 0xCC3B332A, 0xFFD4A85E, 0xFFFFE5AF);

        // 2. Top-Left Player HP, Musou, Combo & Callout
        float px = 14f * dp, py = barH + 8f * dp, pw = 196f * dp, ph = 50f * dp;
        rect.set(px, py, px + pw, py + ph);
        fillPaint.setColor(0xCC24332F);
        c.drawRoundRect(rect, 8f * dp, 8f * dp, fillPaint);

        smallPaint.setColor(0xFFEEE4D0);
        c.drawText("体力", px + 10f * dp, py + 19f * dp, smallPaint);
        fillPaint.setColor(0xFF525648);
        c.drawRoundRect(px + 44f * dp, py + 10f * dp, px + pw - 12f * dp, py + 19f * dp, 4f * dp, 4f * dp, fillPaint);
        float hpRatio = Math.max(0f, Math.min(1f, hp / (float) maxHp));
        fillPaint.setColor(0xFFC88456);
        c.drawRoundRect(px + 44f * dp, py + 10f * dp, px + 44f * dp + (pw - 56f * dp) * hpRatio, py + 19f * dp, 4f * dp, 4f * dp, fillPaint);

        smallPaint.setColor(musouReady ? 0xFFFFE48F : 0xFFDDD5C1);
        c.drawText("无双", px + 10f * dp, py + 40f * dp, smallPaint);
        fillPaint.setColor(0xFF474E45);
        c.drawRoundRect(px + 44f * dp, py + 31f * dp, px + pw - 12f * dp, py + 40f * dp, 4f * dp, 4f * dp, fillPaint);
        float musouRatio = Math.max(0f, Math.min(1f, musouTenths / 1000f));
        fillPaint.setColor(musouReady ? 0xFFF5C549 : 0xFF5CA4A0);
        c.drawRoundRect(px + 44f * dp, py + 31f * dp, px + 44f * dp + (pw - 56f * dp) * musouRatio, py + 40f * dp, 4f * dp, 4f * dp, fillPaint);

        smallPaint.setColor(0xFFF1CB86);
        String styleShort = heroStyle == 1 ? "烈风双戟" : "青龙长刀";
        c.drawText(styleShort + "  |  击破 " + kills + "  |  " + formatClock(tenths), px + 4f * dp, py + ph + 15f * dp, smallPaint);
        if (comboHits > 1) {
            subPaint.setColor(0xFFFFDF8E);
            c.drawText(comboHits + " 连击！", px + 6f * dp, py + ph + 35f * dp, subPaint);
            float cRatio = Math.max(0f, Math.min(1f, comboTimer100 / 320f));
            fillPaint.setColor(0xFFF0B84C);
            c.drawRect(px + 6f * dp, py + ph + 39f * dp, px + 6f * dp + 88f * dp * cRatio, py + ph + 42f * dp, fillPaint);
        } else if (lastHits > 1) {
            subPaint.setColor(0xFFFFEDC1);
            c.drawText(lastHits + " 人连斩！", px + 6f * dp, py + ph + 35f * dp, subPaint);
        }
        if (calloutId > 0 && !done) {
            bodyPaint.setColor(0xFF97FAF0);
            c.drawText(calloutText(calloutId), px + 4f * dp, py + ph + 57f * dp, bodyPaint);
        }

        // 3. Boss / Captain Health Bar (Top-Center)
        if (bossKind > 0 && !done) {
            float bw = Math.min(300f * dp, w * 0.40f);
            float bx = (w - bw) * 0.5f, by = barH + 8f * dp;
            rect.set(bx, by, bx + bw, by + 38f * dp);
            fillPaint.setColor(0xD82B2222);
            c.drawRoundRect(rect, 7f * dp, 7f * dp, fillPaint);
            strokePaint.setStrokeWidth(1.4f * dp);
            strokePaint.setColor(0xFFD99E4E);
            c.drawRoundRect(rect, 7f * dp, 7f * dp, strokePaint);

            String bTitle = (bossKind == 2) ? "中军守将" : "营旗队长";
            if (bossState == 1) bTitle += " · 重劈起手！";
            else if (bossState == 2) bTitle += " · 大横扫起手！";
            else if (bossState == 5) bTitle += " · 裂地突进！";
            else if (bossState == 3) bTitle += " · 挥兵进攻！";
            else if (bossState == 4) bTitle += " · 露出破绽！";

            bodyPaint.setColor((bossState == 1 || bossState == 2 || bossState == 5) ? 0xFFFFAE80
                    : (bossState == 4 ? 0xFFFFE588 : 0xFFF3DEC0));
            c.drawText(bTitle, bx + 12f * dp, by + 18f * dp, bodyPaint);

            fillPaint.setColor(0xFF4F3E3B);
            c.drawRoundRect(bx + 12f * dp, by + 24f * dp, bx + bw - 12f * dp, by + 31f * dp, 3f * dp, 3f * dp, fillPaint);
            float bRatio = Math.max(0f, Math.min(1f, bossHp / (float) bossMaxHp));
            fillPaint.setColor(0xFFC94938);
            c.drawRoundRect(bx + 12f * dp, by + 24f * dp, bx + 12f * dp + (bw - 24f * dp) * bRatio, by + 31f * dp, 3f * dp, 3f * dp, fillPaint);
        }

        // 4. Tactical Minimap Radar (Top-Right)
        float mapW = 74f * dp, mapH = 96f * dp;
        float mapLeft = w - mapW - 12f * dp, mapTop = barH + 8f * dp;
        rect.set(mapLeft, mapTop, mapLeft + mapW, mapTop + mapH);
        fillPaint.setColor(0xCC1A2522);
        c.drawRoundRect(rect, 6f * dp, 6f * dp, fillPaint);
        strokePaint.setStrokeWidth(1.2f * dp);
        strokePaint.setColor(0xFFB89964);
        c.drawRoundRect(rect, 6f * dp, 6f * dp, strokePaint);

        float minWy = (mode == 1) ? -6f : -6.5f;
        float maxWy = (mode == 1) ? 43f : 9.8f;
        float maxWx = 11.8f;
        float g1my = mapTop + mapH - ((9f - minWy) / (maxWy - minWy)) * (mapH - 8f * dp) - 4f * dp;
        fillPaint.setColor(gate1Open ? 0x8856B886 : 0xFFD99B4E);
        c.drawRect(mapLeft + 4f * dp, g1my, mapLeft + mapW - 4f * dp, g1my + 1.5f * dp, fillPaint);
        if (mode == 1) {
            float g2my = mapTop + mapH - ((25f - minWy) / (maxWy - minWy)) * (mapH - 8f * dp) - 4f * dp;
            fillPaint.setColor(gate2Open ? 0x8856B886 : 0xFFD99B4E);
            c.drawRect(mapLeft + 4f * dp, g2my, mapLeft + mapW - 4f * dp, g2my + 1.5f * dp, fillPaint);
            float banY = mapTop + mapH - ((19.2f - minWy) / (maxWy - minWy)) * (mapH - 8f * dp) - 4f * dp;
            fillPaint.setColor(bannerCaptured ? 0xFF4EC9B0 : 0xFFC94938);
            c.drawCircle(mapLeft + mapW * 0.5f, banY, 2.5f * dp, fillPaint);
        }
        for (int i = 0; i < radarCount; i++) {
            float wx = radarCopy[3 + i * 2] / 100f;
            int packedY = radarCopy[4 + i * 2];
            int tp = (packedY >> 16) & 0xFF;
            float wy = (packedY & 0xFFFF) / 100f - 20f;
            float rx = mapLeft + ((wx + maxWx) / (2f * maxWx)) * mapW;
            float ry = mapTop + mapH - ((Math.max(minWy, Math.min(maxWy, wy)) - minWy) / (maxWy - minWy)) * (mapH - 8f * dp) - 4f * dp;
            fillPaint.setColor(tp == 3 ? 0xFFFFD25A : tp == 2 ? 0xFFFF9F59 : tp == 4 ? 0xFFFF7A33 : tp == 5 ? 0xFF6BE898 : 0xFFDE5444);
            c.drawCircle(rx, ry, (tp == 3 ? 3.2f : 2.1f) * dp, fillPaint);
        }
        float hrx = mapLeft + (((heroRx / 100f) + maxWx) / (2f * maxWx)) * mapW;
        float hry = mapTop + mapH - ((Math.max(minWy, Math.min(maxWy, heroRy / 100f)) - minWy) / (maxWy - minWy)) * (mapH - 8f * dp) - 4f * dp;
        fillPaint.setColor(0xFF5FF2E2);
        c.drawCircle(hrx, hry, 3.2f * dp, fillPaint);

        // F3 Debug & Frame-Time Profiler Panel (left of minimap)
        if (showDebug) {
            float dw = 225f * dp, dx = mapLeft - dw - 8f * dp, dy = barH + 8f * dp;
            rect.set(dx, dy, dx + dw, dy + 44f * dp);
            fillPaint.setColor(0xD01D2825);
            c.drawRoundRect(rect, 7f * dp, 7f * dp, fillPaint);
            smallPaint.setColor(0xFFDCEBD8);
            c.drawText("招式：" + moveName(moveId), dx + 10f * dp, dy + 17f * dp, smallPaint);
            float curMs = curMs100 / 100f, p95Ms = p95Ms100 / 100f;
            smallPaint.setColor(p95Ms <= 16.7f ? 0xFF9BE2A8 : 0xFFFFB088);
            c.drawText(String.format(Locale.US, "帧 %.2fms | P95 %.2fms", curMs, p95Ms), dx + 10f * dp, dy + 35f * dp, smallPaint);
        }

        // Opening tactical hint
        if (!engaged && !paused && !done) {
            float tw = 310f * dp, tx = (w - tw) * 0.5f, ty = barH + 52f * dp;
            rect.set(tx, ty, tx + tw, ty + 28f * dp);
            fillPaint.setColor(0xCC354238);
            c.drawRoundRect(rect, 6f * dp, 6f * dp, fillPaint);
            btnTextPaint.setTextSize(11.5f * dp);
            btnTextPaint.setColor(0xFFFBE5B3);
            c.drawText("点【横扫】扫五人，可劈飞敌箭、引爆火油瓮、顶栏切双戟", rect.centerX(), ty + 18.5f * dp, btnTextPaint);
        }

        // 5. Touch Controls (Virtual Thumbstick + Right Musou Cluster) when active
        if (!paused && !done) {
            float jx = joyActive ? joyBaseX : 108f * dp;
            float jy = joyActive ? joyBaseY : h - 98f * dp;
            float kx = joyActive ? joyKnobX : jx;
            float ky = joyActive ? joyKnobY : jy;
            float jr = 56f * dp;

            fillPaint.setColor(0x4822312E);
            c.drawCircle(jx, jy, jr, fillPaint);
            strokePaint.setStrokeWidth(2f * dp);
            strokePaint.setColor(joyActive ? 0xBBD8B26E : 0x66C4A875);
            c.drawCircle(jx, jy, jr, strokePaint);

            fillPaint.setColor(joyActive ? 0xCCE8C47E : 0x88CFD6CC);
            c.drawCircle(kx, ky, 23f * dp, fillPaint);

            String lightSub = surgeReady ? "破军!" : "三连J";
            String heavySub = surgeReady ? "碎甲!" : (moveId == 1) ? "挑盾!" : (moveId == 2) ? "旋扫!" : "重扫";
            drawActionCircle(c, lightCx(w), lightCy(h), lightR(), "轻斩", lightSub,
                    surgeReady ? 0xDD1F7A78 : 0xBB1E5C5E, surgeReady ? 0xFF97FAF0 : 0xFFE6C27A, 0xFFFFF5DF, pressLight);
            drawActionCircle(c, heavyCx(w), heavyCy(h), heavyR(), "横扫", heavySub,
                    (surgeReady || moveId == 1 || moveId == 2) ? 0xDD9E3E2B : 0xBB7A3328, 0xFFF2BA68, 0xFFFFF2D9, pressHeavy);
            drawActionCircle(c, dodgeCx(w), dodgeCy(h), dodgeR(), "闪避", "瞬闪",
                    0xBB2C4246, 0xFFB8C9C4, 0xFFEDF5F2, pressDodge);
            drawActionCircle(c, guardCx(w), guardCy(h), guardR(), "弹反", "格挡",
                    0xBB264458, 0xFF8BE2DC, 0xFFE6FAF8, pressGuard);

            // Musou button with circular charge gauge arc
            float mx = musouCx(w), my = musouCy(h), mr = musouR();
            drawActionCircle(c, mx, my, mr, "无双", musouReady ? "满槽!" : (musouTenths / 10 + "%"),
                    musouReady ? 0xDDAD7A1E : 0x882A3533,
                    musouReady ? 0xFFFFE98A : 0xFF6B7872,
                    musouReady ? 0xFFFFFBE0 : 0xFFAAB4AE, pressMusou);
            if (musouTenths > 0 && !musouReady) {
                rect.set(mx - mr, my - mr, mx + mr, my + mr);
                strokePaint.setStrokeWidth(3.2f * dp);
                strokePaint.setColor(0xFFF4C44E);
                c.drawArc(rect, -90f, 360f * musouRatio, false, strokePaint);
            }
        }

        // 6. Pause / Victory Settlement / Stage Retry Modal
        if (paused || done) {
            fillPaint.setColor(0x770D1412);
            c.drawRect(0, 0, w, h, fillPaint);

            float mw = Math.min(410f * dp, w - 36f * dp);
            float mh = (victory || (hp > 0 && done)) ? 228f * dp : 168f * dp;
            float mx = (w - mw) * 0.5f, my = (h - mh) * 0.5f;
            rect.set(mx, my, mx + mw, my + mh);
            fillPaint.setColor(0xF222302C);
            c.drawRoundRect(rect, 12f * dp, 12f * dp, fillPaint);
            strokePaint.setStrokeWidth(2f * dp);
            strokePaint.setColor(0xFFD4AB6A);
            c.drawRoundRect(rect, 12f * dp, 12f * dp, strokePaint);

            modalPrimary.setEmpty();
            modalSecondary.setEmpty();
            modalTertiary.setEmpty();

            if (paused) {
                btnTextPaint.setTextSize(22f * dp);
                btnTextPaint.setColor(0xFFF0D4A3);
                c.drawText("战 场 暂 停", mx + mw * 0.5f, my + 42f * dp, btnTextPaint);

                float bw = (mw - 48f * dp) / 3f, by = my + 96f * dp;
                modalPrimary.set(mx + 12f * dp, by, mx + 12f * dp + bw, by + 42f * dp);
                modalSecondary.set(modalPrimary.right + 12f * dp, by, modalPrimary.right + 12f * dp + bw, by + 42f * dp);
                modalTertiary.set(modalSecondary.right + 12f * dp, by, modalSecondary.right + 12f * dp + bw, by + 42f * dp);
                drawPillButton(c, modalPrimary, "继续战斗", 0xFF2E5B52, 0xFFE5C178, 0xFFFFF6DF);
                drawPillButton(c, modalSecondary, "全关重开", 0xFF3A433E, 0xFFA8966E, 0xFFEAE0CA);
                drawPillButton(c, modalTertiary, "切换模式", 0xFF3A433E, 0xFFA8966E, 0xFFEAE0CA);
            } else if (victory || hp > 0) {
                btnTextPaint.setTextSize(21f * dp);
                btnTextPaint.setColor(0xFFF6DA9C);
                c.drawText(mode == 1 ? "破 营 大 捷" : "演 武 通 关", mx + mw * 0.5f, my + 34f * dp, btnTextPaint);

                btnTextPaint.setTextSize(15f * dp);
                btnTextPaint.setColor(0xFFFFE484);
                c.drawText("战功评级：" + rankText(rankGrade), mx + mw * 0.5f, my + 60f * dp, btnTextPaint);

                btnTextPaint.setTextSize(13f * dp);
                btnTextPaint.setColor(0xFFF1E6CF);
                c.drawText("用时：" + formatClock(tenths) + "    击破：" + kills + " 人    最高连击：" + maxCombo + " 连", mx + mw * 0.5f, my + 88f * dp, btnTextPaint);
                btnTextPaint.setTextSize(12f * dp);
                btnTextPaint.setColor(0xFFD6CCB6);
                c.drawText("一刀连斩：" + bestHits + " 人    无双：" + musouUsed + " 次    瞬闪/劈箭：" + perfectDodges + "/" + deflectCount, mx + mw * 0.5f, my + 112f * dp, btnTextPaint);

                float bw = (mw - 42f * dp) * 0.5f, by = my + 162f * dp;
                modalPrimary.set(mx + 14f * dp, by, mx + 14f * dp + bw, by + 42f * dp);
                modalSecondary.set(modalPrimary.right + 14f * dp, by, modalPrimary.right + 14f * dp + bw, by + 42f * dp);
                drawPillButton(c, modalPrimary, "再次出战", 0xFF2E5B52, 0xFFE5C178, 0xFFFFF6DF);
                drawPillButton(c, modalSecondary, "切换模式", 0xFF3A433E, 0xFFA8966E, 0xFFEAE0CA);
            } else {
                btnTextPaint.setTextSize(22f * dp);
                btnTextPaint.setColor(0xFFF0B899);
                c.drawText("武 将 败 退", mx + mw * 0.5f, my + 42f * dp, btnTextPaint);

                if (mode == 1) {
                    float bw = (mw - 42f * dp) * 0.5f, by = my + 92f * dp;
                    modalPrimary.set(mx + 14f * dp, by, mx + 14f * dp + bw, by + 44f * dp);
                    modalSecondary.set(modalPrimary.right + 14f * dp, by, modalPrimary.right + 14f * dp + bw, by + 44f * dp);
                    drawPillButton(c, modalPrimary, "本战段重试", 0xFF2E5B52, 0xFFE5C178, 0xFFFFF6DF);
                    drawPillButton(c, modalSecondary, "全关重开", 0xFF4A3531, 0xFFC58B6B, 0xFFF2DFD3);
                } else {
                    float bw = mw * 0.54f, bx = mx + (mw - bw) * 0.5f, by = my + 92f * dp;
                    modalPrimary.set(bx, by, bx + bw, by + 44f * dp);
                    drawPillButton(c, modalPrimary, "立即再战", 0xFF2E5B52, 0xFFE5C178, 0xFFFFF6DF);
                }
            }
        }
    }

    private boolean hitCircle(float x, float y, float cx, float cy, float r) {
        float dx = x - cx, dy = y - cy;
        return dx * dx + dy * dy <= (r * 1.18f) * (r * 1.18f);
    }

    private void tapFeedback() {
        performHapticFeedback(HapticFeedbackConstants.VIRTUAL_KEY,
                HapticFeedbackConstants.FLAG_IGNORE_GLOBAL_SETTING);
    }

    private void updateJoystick(float x, float y) {
        float maxR = 56f * dp;
        float dx = x - joyBaseX;
        float dy = y - joyBaseY;
        float dist = (float) Math.hypot(dx, dy);
        if (dist > maxR && dist > 0.001f) {
            dx = dx * maxR / dist;
            dy = dy * maxR / dist;
        }
        joyKnobX = joyBaseX + dx;
        joyKnobY = joyBaseY + dy;
        float normX = dx / maxR;
        float normY = -dy / maxR;
        if (Math.hypot(normX, normY) < 0.10f) {
            PoyingBridge.nativeSetMove(0f, 0f);
        } else {
            PoyingBridge.nativeSetMove(normX, normY);
        }
    }

    private void releasePointer(int pointerId) {
        if (pointerId == joyPointerId) {
            joyPointerId = MotionEvent.INVALID_POINTER_ID;
            joyActive = false;
            PoyingBridge.nativeSetMove(0f, 0f);
        }
        if (pointerId == lightPointer) { lightPointer = -1; pressLight = false; }
        if (pointerId == heavyPointer) { heavyPointer = -1; pressHeavy = false; }
        if (pointerId == dodgePointer) { dodgePointer = -1; pressDodge = false; }
        if (pointerId == musouPointer) { musouPointer = -1; pressMusou = false; }
        if (pointerId == guardPointer) { guardPointer = -1; pressGuard = false; }
    }

    @Override
    public boolean onTouchEvent(MotionEvent ev) {
        int w = getWidth(), h = getHeight();
        int action = ev.getActionMasked();
        int idx = ev.getActionIndex();
        int pid = ev.getPointerId(idx);
        float x = ev.getX(idx), y = ev.getY(idx);

        int flags, mode, hp;
        synchronized (state) {
            flags = state[11];
            mode = state[1];
            hp = state[3];
        }
        boolean done = (flags & (1 << 3)) != 0;
        boolean paused = (flags & (1 << 5)) != 0;

        if (action == MotionEvent.ACTION_DOWN || action == MotionEvent.ACTION_POINTER_DOWN) {
            // Top bar utility buttons
            if (btnPause.contains(x, y)) { tapFeedback(); PoyingBridge.nativeCommand(4); invalidate(); return true; }
            if (btnMute.contains(x, y))  { tapFeedback(); listener.onToggleMute(); invalidate(); return true; }
            if (btnDebug.contains(x, y)) { tapFeedback(); PoyingBridge.nativeCommand(5); invalidate(); return true; }
            if (btnReset.contains(x, y)) { tapFeedback(); PoyingBridge.nativeCommand(1); invalidate(); return true; }
            if (btnMode.contains(x, y))  { tapFeedback(); PoyingBridge.nativeCommand(3); invalidate(); return true; }
            if (btnStyle.contains(x, y)) { tapFeedback(); PoyingBridge.nativeCommand(8); invalidate(); return true; }
            if (btnLock.contains(x, y))  { tapFeedback(); PoyingBridge.nativeCommand(9); invalidate(); return true; }

            // Modal buttons when paused or finished
            if (paused) {
                if (modalPrimary.contains(x, y))   { tapFeedback(); PoyingBridge.nativeCommand(4); invalidate(); return true; }
                if (modalSecondary.contains(x, y)) { tapFeedback(); PoyingBridge.nativeCommand(1); invalidate(); return true; }
                if (modalTertiary.contains(x, y))  { tapFeedback(); PoyingBridge.nativeCommand(3); invalidate(); return true; }
                return true;
            }
            if (done) {
                if (modalPrimary.contains(x, y)) {
                    tapFeedback();
                    PoyingBridge.nativeCommand((hp <= 0 && mode == 1) ? 2 : 1);
                    invalidate();
                    return true;
                }
                if (modalSecondary.contains(x, y)) {
                    tapFeedback();
                    PoyingBridge.nativeCommand(hp <= 0 ? 1 : 3);
                    invalidate();
                    return true;
                }
                return true;
            }

            // Right action cluster
            if (hitCircle(x, y, lightCx(w), lightCy(h), lightR())) {
                lightPointer = pid; pressLight = true; tapFeedback();
                PoyingBridge.nativePressAction(1); invalidate(); return true;
            }
            if (hitCircle(x, y, heavyCx(w), heavyCy(h), heavyR())) {
                heavyPointer = pid; pressHeavy = true; tapFeedback();
                PoyingBridge.nativePressAction(2); invalidate(); return true;
            }
            if (hitCircle(x, y, dodgeCx(w), dodgeCy(h), dodgeR())) {
                dodgePointer = pid; pressDodge = true; tapFeedback();
                PoyingBridge.nativePressAction(3); invalidate(); return true;
            }
            if (hitCircle(x, y, musouCx(w), musouCy(h), musouR())) {
                musouPointer = pid; pressMusou = true; tapFeedback();
                PoyingBridge.nativePressAction(4); invalidate(); return true;
            }
            if (hitCircle(x, y, guardCx(w), guardCy(h), guardR())) {
                guardPointer = pid; pressGuard = true; tapFeedback();
                PoyingBridge.nativePressAction(5); invalidate(); return true;
            }

            // Left virtual floating joystick
            if (x < w * 0.48f && y > 48f * dp && joyPointerId == MotionEvent.INVALID_POINTER_ID) {
                joyPointerId = pid;
                joyActive = true;
                joyBaseX = Math.max(68f * dp, Math.min(w * 0.40f, x));
                joyBaseY = Math.max(115f * dp, Math.min(h - 68f * dp, y));
                joyKnobX = joyBaseX;
                joyKnobY = joyBaseY;
                PoyingBridge.nativeSetMove(0f, 0f);
                invalidate();
                return true;
            }
        } else if (action == MotionEvent.ACTION_MOVE) {
            if (joyPointerId != MotionEvent.INVALID_POINTER_ID) {
                int jIdx = ev.findPointerIndex(joyPointerId);
                if (jIdx >= 0) {
                    updateJoystick(ev.getX(jIdx), ev.getY(jIdx));
                    invalidate();
                }
            }
        } else if (action == MotionEvent.ACTION_POINTER_UP || action == MotionEvent.ACTION_UP) {
            releasePointer(pid);
            if (action == MotionEvent.ACTION_UP) {
                releasePointer(joyPointerId);
                pressLight = pressHeavy = pressDodge = pressMusou = pressGuard = false;
            }
            invalidate();
        } else if (action == MotionEvent.ACTION_CANCEL) {
            joyPointerId = MotionEvent.INVALID_POINTER_ID;
            joyActive = false;
            pressLight = pressHeavy = pressDodge = pressMusou = pressGuard = false;
            PoyingBridge.nativeSetMove(0f, 0f);
            invalidate();
        }
        return true;
    }
}
