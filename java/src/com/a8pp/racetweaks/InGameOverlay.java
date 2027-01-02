package com.a8pp.racetweaks;

import android.app.Activity;
import android.app.AlertDialog;
import android.content.Context;
import android.content.DialogInterface;
import android.content.res.ColorStateList;
import android.graphics.Canvas;
import android.graphics.Color;
import android.graphics.ColorFilter;
import android.graphics.Paint;
import android.graphics.Path;
import android.graphics.PixelFormat;
import android.graphics.Rect;
import android.graphics.RectF;
import android.graphics.Typeface;
import android.graphics.drawable.Drawable;
import android.graphics.drawable.GradientDrawable;
import android.os.Build;
import android.os.Handler;
import android.os.Looper;
import android.text.InputType;
import android.text.SpannableStringBuilder;
import android.text.Spanned;
import android.text.style.ForegroundColorSpan;
import android.util.TypedValue;
import android.view.Gravity;
import android.view.HapticFeedbackConstants;
import android.view.MotionEvent;
import android.view.View;
import android.view.ViewGroup;
import android.view.WindowManager;
import android.widget.CompoundButton;
import android.widget.EditText;
import android.widget.FrameLayout;
import android.widget.HorizontalScrollView;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.SeekBar;
import android.widget.Switch;
import android.widget.TextView;
import android.widget.Toast;

import java.lang.ref.WeakReference;
import java.util.ArrayList;
import java.util.List;

/**
 * In-game floating ball (with module App icon, long-press stealth hide/unhide for clean
 * screenshots/recordings), real-time parameter preview panel, dedicated Presets tab
 * (bidirectionally synced with companion App), Cinema Mode quick toggle, and minimal
 * Free Cam HUD with persisted movement speed.
 * All listeners use named classes for d8 --no-desugaring compatibility.
 */
public final class InGameOverlay {

    private static final int COL_PANEL_BG    = 0xD20B0F17;
    private static final int COL_SURFACE     = 0xDD131B2A;
    private static final int COL_SURFACE_ALT = 0xE61A2438;
    private static final int COL_BORDER      = 0xFF283A57;
    private static final int COL_CYAN        = 0xFF00D4FF;
    private static final int COL_CYAN_BG     = 0xCC0B273A;
    private static final int COL_GREEN       = 0xFF22C55E;
    private static final int COL_GREEN_BG    = 0xCC0D2B1D;
    private static final int COL_AMBER       = 0xFFF59E0B;
    private static final int COL_PURPLE      = 0xFFA855F7;
    private static final int COL_RED         = 0xFFEF4444;
    private static final int COL_TEXT_PRI    = 0xFFF1F5F9;
    private static final int COL_TEXT_SEC    = 0xFF9FB2CC;

    private static final int CAT_PRESETS = -1;
    private static final long LONG_PRESS_MS = 550L;

    private static final int[] CAT_ORDER = new int[] {
        CAT_PRESETS,
        EngineConfigSchema.CAT_RACE,
        EngineConfigSchema.CAT_UTILITY,
        EngineConfigSchema.CAT_CHEAT,
        EngineConfigSchema.CAT_RENDER,
        EngineConfigSchema.CAT_PHYSICS,
        EngineConfigSchema.CAT_QUALITY,
        EngineConfigSchema.CAT_HUD,
        EngineConfigSchema.CAT_TRAFFIC,
        EngineConfigSchema.CAT_ADVANCED
    };

    private static final Handler sMain = new Handler(Looper.getMainLooper());
    private static InGameOverlay sInstance;

    private WeakReference<Activity> mActRef = new WeakReference<>(null);
    private FrameLayout mRootLayer;
    private FloatingBallView mBall;
    private LinearLayout mPanel;
    private LinearLayout mParamsContainer;
    private TextView mPanelFreezeBtn;
    private TextView mPanelFreeCamBtn;
    private TextView mPanelCinemaBtn;
    private TextView mRangeBadge;
    private final Runnable mHideRangeBadgeTask = new HideRangeBadgeTask(this);
    private final List<TextView> mTabViews = new ArrayList<>();

    // Free Cam minimal HUD views (NO prose / hint labels!)
    private FrameLayout mFreeCamLayer;
    private FreeCamTouchLayer mTouchLayer;
    private View mFcVertBox;
    private View mFcSpdBar;
    private View mFcTopRight;
    private SeekBar mFcSpeedSeek;
    private SymbolCircleView mFcFreezeBtn;
    private TextView mFcSpeedVal;

    private boolean mEnabled = false;
    private boolean mPanelOpen = false;
    private boolean mFreeCamActive = false;
    private boolean mTimeFrozen = false;
    private boolean mWasFrozenBeforeFreeCam = false;
    private boolean mStealthHidden = false; // resets on game restart!
    private boolean mIsEn = false;
    private int mSelectedCat = EngineConfigSchema.CAT_RENDER;

    private boolean mRestoreApOnCinemaExit = false;
    private boolean mRestoreHudOnCinemaExit = false;
    private int mPreCinemaAutopilot = 0;
    private int mPreCinemaHideHud = 0;

    private float mBallX = -1f;
    private float mBallY = -1f;
    private float mDensity = 2.5f;

    private final int[] mVals = UserPresetStore.defaultEngineVals();
    private final UserPresetStore.BuiltinPreset[] mBuiltins = UserPresetStore.getBuiltinPresets();
    private final List<UserPresetStore.UserPreset> mUserPresets = new ArrayList<>();
    private String mActivePresetId = "";
    private long mPresetsTs = 0L;

    private int mRaceRacers = 0;
    private int mRaceLaps = 0;
    private int mRaceElimMs = 0;
    private int mRaceKnockdown = 0;
    private int mRaceTraffic = 0;
    private long mRaceTs = 0L;

    private float mMoveFwd = 0f;
    private float mMoveRight = 0f;
    private float mMoveUp = 0f;
    private float mSpeedMps = 35f;

    private InGameOverlay() {}

    public static synchronized InGameOverlay get() {
        if (sInstance == null) sInstance = new InGameOverlay();
        return sInstance;
    }

    /**
     * Crisp monochrome flat pause (||) or play (triangle) Drawable — never turns into color emoji.
     */
    public static Drawable makeSymbolDrawable(boolean isPause, int color, int sizePx) {
        SymbolDrawable d = new SymbolDrawable(isPause, color, sizePx);
        d.setBounds(0, 0, sizePx, sizePx);
        return d;
    }

    private static final class SymbolDrawable extends Drawable {
        private final boolean isPause;
        private final int sizePx;
        private final Paint paint = new Paint(Paint.ANTI_ALIAS_FLAG);
        private final Path triPath = new Path();
        private final RectF barRect = new RectF();

        SymbolDrawable(boolean isPause, int color, int sizePx) {
            this.isPause = isPause;
            this.sizePx = Math.max(8, sizePx);
            paint.setStyle(Paint.Style.FILL);
            paint.setColor(color);
        }

        @Override public int getIntrinsicWidth() { return sizePx; }
        @Override public int getIntrinsicHeight() { return sizePx; }

        @Override
        public void draw(Canvas canvas) {
            Rect b = getBounds();
            float w = b.width();
            float h = b.height();
            float l = b.left;
            float t = b.top;
            if (isPause) {
                float barW = w * 0.24f;
                float barH = h * 0.78f;
                float top = t + (h - barH) * 0.5f;
                float r = barW * 0.25f;
                barRect.set(l + w * 0.18f, top, l + w * 0.18f + barW, top + barH);
                canvas.drawRoundRect(barRect, r, r, paint);
                barRect.set(l + w * 0.58f, top, l + w * 0.58f + barW, top + barH);
                canvas.drawRoundRect(barRect, r, r, paint);
            } else {
                triPath.reset();
                triPath.moveTo(l + w * 0.22f, t + h * 0.12f);
                triPath.lineTo(l + w * 0.86f, t + h * 0.50f);
                triPath.lineTo(l + w * 0.22f, t + h * 0.88f);
                triPath.close();
                canvas.drawPath(triPath, paint);
            }
        }

        @Override public void setAlpha(int alpha) { paint.setAlpha(alpha); }
        @Override public void setColorFilter(ColorFilter cf) { paint.setColorFilter(cf); }
        @Override @SuppressWarnings("deprecation") public int getOpacity() { return PixelFormat.TRANSLUCENT; }
    }

    /**
     * Circular icon button rendering flat monochrome vector glyphs (pause/play/up/down/close)
     * with zero system emoji substitution.
     */
    private static final class SymbolCircleView extends View {
        static final int GLYPH_PAUSE = 0;
        static final int GLYPH_PLAY  = 1;
        static final int GLYPH_UP    = 2;
        static final int GLYPH_DOWN  = 3;
        static final int GLYPH_CLOSE = 4;

        private int glyph;
        private int color;
        private final Paint fillPaint = new Paint(Paint.ANTI_ALIAS_FLAG);
        private final Paint strokePaint = new Paint(Paint.ANTI_ALIAS_FLAG);
        private final Paint glyphPaint = new Paint(Paint.ANTI_ALIAS_FLAG);
        private final Path path = new Path();
        private final RectF rect = new RectF();
        private final float strokeW;

        SymbolCircleView(Context ctx, int glyph, int color, float density) {
            super(ctx);
            this.glyph = glyph;
            this.color = color;
            this.strokeW = Math.max(1.5f, density * 1.4f);
            fillPaint.setStyle(Paint.Style.FILL);
            fillPaint.setColor(0x880B0F17);
            strokePaint.setStyle(Paint.Style.STROKE);
            strokePaint.setStrokeWidth(strokeW);
            strokePaint.setColor(color);
            glyphPaint.setColor(color);
        }

        void setState(int newGlyph, int newColor) {
            this.glyph = newGlyph;
            this.color = newColor;
            strokePaint.setColor(newColor);
            glyphPaint.setColor(newColor);
            invalidate();
        }

        @Override
        protected void onDraw(Canvas c) {
            float w = getWidth();
            float h = getHeight();
            float cx = w * 0.5f;
            float cy = h * 0.5f;
            float r = Math.min(cx, cy) - strokeW;
            c.drawCircle(cx, cy, r, fillPaint);
            c.drawCircle(cx, cy, r, strokePaint);

            float sz = r * 0.92f;
            if (glyph == GLYPH_PAUSE) {
                glyphPaint.setStyle(Paint.Style.FILL);
                float bw = sz * 0.24f;
                float bh = sz * 0.86f;
                float rr = bw * 0.25f;
                rect.set(cx - sz * 0.34f, cy - bh * 0.5f, cx - sz * 0.34f + bw, cy + bh * 0.5f);
                c.drawRoundRect(rect, rr, rr, glyphPaint);
                rect.set(cx + sz * 0.10f, cy - bh * 0.5f, cx + sz * 0.10f + bw, cy + bh * 0.5f);
                c.drawRoundRect(rect, rr, rr, glyphPaint);
            } else if (glyph == GLYPH_PLAY) {
                glyphPaint.setStyle(Paint.Style.FILL);
                path.reset();
                path.moveTo(cx - sz * 0.26f, cy - sz * 0.42f);
                path.lineTo(cx + sz * 0.42f, cy);
                path.lineTo(cx - sz * 0.26f, cy + sz * 0.42f);
                path.close();
                c.drawPath(path, glyphPaint);
            } else if (glyph == GLYPH_UP) {
                glyphPaint.setStyle(Paint.Style.FILL);
                path.reset();
                path.moveTo(cx, cy - sz * 0.36f);
                path.lineTo(cx + sz * 0.42f, cy + sz * 0.28f);
                path.lineTo(cx - sz * 0.42f, cy + sz * 0.28f);
                path.close();
                c.drawPath(path, glyphPaint);
            } else if (glyph == GLYPH_DOWN) {
                glyphPaint.setStyle(Paint.Style.FILL);
                path.reset();
                path.moveTo(cx, cy + sz * 0.36f);
                path.lineTo(cx + sz * 0.42f, cy - sz * 0.28f);
                path.lineTo(cx - sz * 0.42f, cy - sz * 0.28f);
                path.close();
                c.drawPath(path, glyphPaint);
            } else if (glyph == GLYPH_CLOSE) {
                glyphPaint.setStyle(Paint.Style.STROKE);
                glyphPaint.setStrokeWidth(Math.max(2f, strokeW * 1.45f));
                glyphPaint.setStrokeCap(Paint.Cap.ROUND);
                float d = sz * 0.32f;
                c.drawLine(cx - d, cy - d, cx + d, cy + d, glyphPaint);
                c.drawLine(cx + d, cy - d, cx - d, cy + d, glyphPaint);
            }
        }
    }

    /**
     * Circular floating ball displaying our module App launcher icon clipped inside a neon status ring.
     * In stealth mode, renders zero pixels & zero elevation shadow while still listening for
     * a memory long-press at its exact spot to restore all mod HUD.
     */
    private static final class FloatingBallView extends View {
        private final Drawable appIcon;
        private final Paint bgPaint = new Paint(Paint.ANTI_ALIAS_FLAG);
        private final Paint ringPaint = new Paint(Paint.ANTI_ALIAS_FLAG);
        private final Paint textPaint = new Paint(Paint.ANTI_ALIAS_FLAG);
        private final Path clipPath = new Path();
        private final float ringW;
        private final float normalElev;
        private boolean stealth = false;

        FloatingBallView(Context ctx, Drawable appIcon, float density) {
            super(ctx);
            this.appIcon = appIcon;
            this.ringW = Math.max(2f, density * 2.0f);
            this.normalElev = density * 8f;
            bgPaint.setStyle(Paint.Style.FILL);
            bgPaint.setColor(0xDD0D1624);
            ringPaint.setStyle(Paint.Style.STROKE);
            ringPaint.setStrokeWidth(ringW);
            ringPaint.setColor(COL_CYAN);
            textPaint.setColor(COL_CYAN);
            textPaint.setTextAlign(Paint.Align.CENTER);
            textPaint.setTypeface(Typeface.MONOSPACE);
            textPaint.setFakeBoldText(true);
            textPaint.setTextSize(density * 13f);
            if (Build.VERSION.SDK_INT >= 21) setElevation(normalElev);
        }

        void setRingColor(int color) {
            ringPaint.setColor(color);
            textPaint.setColor(color);
            invalidate();
        }

        void setStealth(boolean s) {
            this.stealth = s;
            if (Build.VERSION.SDK_INT >= 21) {
                setElevation(s ? 0f : normalElev);
            }
            invalidate();
        }

        @Override
        protected void onDraw(Canvas c) {
            if (stealth) return; // 100% invisible for clean screenshots & recordings!
            int w = getWidth();
            int h = getHeight();
            float cx = w * 0.5f;
            float cy = h * 0.5f;
            float outerR = Math.min(cx, cy) - ringW * 0.5f;
            float innerR = Math.max(1f, outerR - ringW * 0.6f);

            c.drawCircle(cx, cy, outerR, bgPaint);

            if (appIcon != null) {
                int save = c.save();
                clipPath.reset();
                clipPath.addCircle(cx, cy, innerR, Path.Direction.CW);
                c.clipPath(clipPath);
                int pad = Math.round(ringW * 0.5f);
                appIcon.setBounds(pad, pad, w - pad, h - pad);
                appIcon.draw(c);
                c.restoreToCount(save);
            } else {
                Paint.FontMetrics fm = textPaint.getFontMetrics();
                float ty = cy - (fm.ascent + fm.descent) * 0.5f;
                c.drawText("A8", cx, ty, textPaint);
            }

            c.drawCircle(cx, cy, outerR, ringPaint);
        }
    }

    /**
     * Unified multi-touch Free Cam surface:
     * - Left half: Finger-following virtual joystick (spawns at touch-down point, tracks smoothly)
     * - Right half: Smooth touch-drag camera rotation (Yaw/Pitch)
     * In stealth mode, draws zero indicators while keeping full invisible camera flight!
     */
    private static final class FreeCamTouchLayer extends View {
        private final InGameOverlay ov;
        private final Paint outerFillPaint = new Paint(Paint.ANTI_ALIAS_FLAG);
        private final Paint outerRingPaint = new Paint(Paint.ANTI_ALIAS_FLAG);
        private final Paint knobPaint      = new Paint(Paint.ANTI_ALIAS_FLAG);
        private final Paint idleRingPaint  = new Paint(Paint.ANTI_ALIAS_FLAG);

        private boolean stealth = false;
        private int movePtrId = -1;
        private float baseX = 0f, baseY = 0f;
        private float knobX = 0f, knobY = 0f;

        private int lookPtrId = -1;
        private float lastLookX = 0f, lastLookY = 0f;

        // Stealth-mode double-tap anywhere -> toggle Time Freeze / Resume
        private boolean tapCandidate = false;
        private long tapDownTime = 0L;
        private float tapDownX = 0f, tapDownY = 0f;
        private long lastTapTime = 0L;
        private float lastTapX = 0f, lastTapY = 0f;

        FreeCamTouchLayer(Context ctx, InGameOverlay ov) {
            super(ctx);
            this.ov = ov;
            outerFillPaint.setStyle(Paint.Style.FILL);
            outerFillPaint.setColor(0x3A0B0F17);
            outerRingPaint.setStyle(Paint.Style.STROKE);
            outerRingPaint.setStrokeWidth(ov.dp(2));
            outerRingPaint.setColor(0xBB00D4FF);
            knobPaint.setStyle(Paint.Style.FILL);
            knobPaint.setColor(0xCC00D4FF);
            idleRingPaint.setStyle(Paint.Style.STROKE);
            idleRingPaint.setStrokeWidth(ov.dp(1));
            idleRingPaint.setColor(0x3800D4FF);
        }

        void setStealth(boolean s) {
            this.stealth = s;
            if (!s) {
                tapCandidate = false;
                lastTapTime = 0L;
            }
            invalidate();
        }

        void resetPointers() {
            movePtrId = -1;
            lookPtrId = -1;
            ov.mMoveFwd = 0f;
            ov.mMoveRight = 0f;
            ov.pushMoveState();
            invalidate();
        }

        @Override
        protected void onDraw(Canvas c) {
            if (stealth) return; // Zero visual indicators during stealth recording!
            float outerR = ov.dp(56);
            float knobR  = ov.dp(20);
            if (movePtrId != -1) {
                c.drawCircle(baseX, baseY, outerR, outerFillPaint);
                c.drawCircle(baseX, baseY, outerR, outerRingPaint);
                c.drawCircle(knobX, knobY, knobR, knobPaint);
            } else {
                float rx = getWidth() * 0.16f;
                float ry = getHeight() * 0.68f;
                c.drawCircle(rx, ry, ov.dp(34), idleRingPaint);
                c.drawCircle(rx, ry, ov.dp(7), idleRingPaint);
            }
        }

        @Override
        public boolean onTouchEvent(MotionEvent ev) {
            int action = ev.getActionMasked();
            int w = Math.max(1, getWidth());
            float splitX = w * 0.46f;
            float maxOff = ov.dp(46);

            if (action == MotionEvent.ACTION_DOWN || action == MotionEvent.ACTION_POINTER_DOWN) {
                int idx = ev.getActionIndex();
                int pid = ev.getPointerId(idx);
                float x = ev.getX(idx);
                float y = ev.getY(idx);
                if (action == MotionEvent.ACTION_DOWN && stealth) {
                    tapCandidate = true;
                    tapDownTime = ev.getEventTime();
                    tapDownX = x;
                    tapDownY = y;
                } else {
                    tapCandidate = false;
                }
                if (x < splitX && movePtrId == -1) {
                    movePtrId = pid;
                    baseX = x;
                    baseY = y;
                    knobX = x;
                    knobY = y;
                    ov.mMoveRight = 0f;
                    ov.mMoveFwd = 0f;
                    ov.pushMoveState();
                    invalidate();
                } else if (lookPtrId == -1) {
                    lookPtrId = pid;
                    lastLookX = x;
                    lastLookY = y;
                }
                return true;
            } else if (action == MotionEvent.ACTION_MOVE) {
                if (tapCandidate) {
                    float tx = ev.getX(0);
                    float ty = ev.getY(0);
                    if (Math.hypot(tx - tapDownX, ty - tapDownY) > ov.dp(14)) {
                        tapCandidate = false;
                    }
                }
                if (movePtrId != -1) {
                    int mIdx = ev.findPointerIndex(movePtrId);
                    if (mIdx >= 0) {
                        float mx = ev.getX(mIdx);
                        float my = ev.getY(mIdx);
                        float dx = mx - baseX;
                        float dy = my - baseY;
                        float dist = (float) Math.hypot(dx, dy);
                        if (dist > maxOff) {
                            float s = maxOff / dist;
                            dx *= s;
                            dy *= s;
                        }
                        knobX = baseX + dx;
                        knobY = baseY + dy;
                        ov.mMoveRight = dx / maxOff;
                        ov.mMoveFwd   = -dy / maxOff;
                        ov.pushMoveState();
                        invalidate();
                    }
                }
                if (lookPtrId != -1) {
                    int lIdx = ev.findPointerIndex(lookPtrId);
                    if (lIdx >= 0) {
                        float lx = ev.getX(lIdx);
                        float ly = ev.getY(lIdx);
                        float dx = lx - lastLookX;
                        float dy = ly - lastLookY;
                        lastLookX = lx;
                        lastLookY = ly;
                        float sens = 0.0042f / Math.max(1f, ov.mDensity * 0.45f);
                        RaceTweaksHook.addFreeCamLookFromOverlay(-dx * sens, -dy * sens);
                    }
                }
                return true;
            } else if (action == MotionEvent.ACTION_UP || action == MotionEvent.ACTION_POINTER_UP
                       || action == MotionEvent.ACTION_CANCEL) {
                int idx = ev.getActionIndex();
                int pid = ev.getPointerId(idx);
                if (action == MotionEvent.ACTION_CANCEL) {
                    tapCandidate = false;
                    resetPointers();
                } else {
                    if (action == MotionEvent.ACTION_UP && stealth && tapCandidate) {
                        tapCandidate = false;
                        long upTime = ev.getEventTime();
                        float ux = ev.getX(idx);
                        float uy = ev.getY(idx);
                        if ((upTime - tapDownTime) <= 220L && Math.hypot(ux - tapDownX, uy - tapDownY) <= ov.dp(14)) {
                            if (lastTapTime > 0L && (upTime - lastTapTime) <= 320L
                                    && Math.hypot(ux - lastTapX, uy - lastTapY) <= ov.dp(48)) {
                                lastTapTime = 0L;
                                ov.toggleTimeFreezeInternal();
                                try {
                                    performHapticFeedback(HapticFeedbackConstants.VIRTUAL_KEY);
                                } catch (Throwable ignored) {}
                            } else {
                                lastTapTime = upTime;
                                lastTapX = ux;
                                lastTapY = uy;
                            }
                        }
                    } else if (action == MotionEvent.ACTION_POINTER_UP) {
                        tapCandidate = false;
                    }
                    if (pid == movePtrId) {
                        movePtrId = -1;
                        ov.mMoveRight = 0f;
                        ov.mMoveFwd = 0f;
                        ov.pushMoveState();
                        invalidate();
                    }
                    if (pid == lookPtrId) {
                        lookPtrId = -1;
                    }
                }
                return true;
            }
            return true;
        }
    }

    public void setLanguageEnglish(boolean en) {
        mIsEn = en;
    }

    public void syncEngineVals(int[] vals) {
        if (vals == null) return;
        System.arraycopy(vals, 0, mVals, 0, Math.min(vals.length, mVals.length));
        sMain.post(new RefreshPanelTask(this));
    }

    public void syncFreeCamSpeed(final float speedMps) {
        sMain.post(new SyncSpeedTask(this, speedMps));
    }

    public void syncPresets(final String userPresetsJson, final String activePresetId, final long ts) {
        sMain.post(new SyncPresetsTask(this, userPresetsJson, activePresetId, ts));
    }

    public void syncRaceConfig(final int racers, final int laps, final int elimMs,
                               final int knockdown, final int traffic, final long ts) {
        sMain.post(new SyncRaceTask(this, racers, laps, elimMs, knockdown, traffic, ts));
    }

    public void syncSingleEngineVal(final int index, final int val) {
        sMain.post(new SyncSingleValTask(this, index, val));
    }

    public void setEnabled(final Activity act, final boolean enabled) {
        sMain.post(new SetEnabledTask(this, act, enabled));
    }

    public void onActivityResumed(final Activity act) {
        sMain.post(new AttachTask(this, act));
    }

    public void onActivityPaused(final Activity act) {
        sMain.post(new PauseResetInputTask(this, act));
    }

    public void onActivityDestroyed(final Activity act) {
        sMain.post(new DetachTask(this, act));
    }

    public void syncTimeFrozenFromExternal(final boolean frozen) {
        sMain.post(new SyncFreezeTask(this, frozen));
    }

    public void syncFreeCamAndFreezeFromNative(final boolean freecam, final boolean frozen) {
        sMain.post(new SyncNativeCamStateTask(this, freecam, frozen));
    }

    public boolean handleBackKey() {
        if (!mEnabled || mRootLayer == null) return false;
        if (mFreeCamActive) {
            sMain.post(new ExitFreeCamTask(this));
            return true;
        }
        if (mPanelOpen && !mStealthHidden) {
            sMain.post(new CollapsePanelTask(this));
            return true;
        }
        return false;
    }

    // ------------------------------------------------------------------------
    // Named Runnables / Listeners (d8 --no-desugaring safe)
    // ------------------------------------------------------------------------
    private static final class SyncSpeedTask implements Runnable {
        private final InGameOverlay ov;
        private final float spd;
        SyncSpeedTask(InGameOverlay ov, float spd) { this.ov = ov; this.spd = spd; }
        @Override public void run() {
            float clamped = clamp(spd, 2f, 250f);
            ov.mSpeedMps = clamped;
            if (ov.mFcSpeedSeek != null) {
                ov.mFcSpeedSeek.setProgress(speedToSeekProgress(clamped));
            }
            if (ov.mFcSpeedVal != null) {
                ov.mFcSpeedVal.setText(String.valueOf(Math.round(clamped)));
            }
        }
    }

    private static final class SyncPresetsTask implements Runnable {
        private final InGameOverlay ov;
        private final String json;
        private final String activeId;
        private final long ts;
        SyncPresetsTask(InGameOverlay ov, String json, String activeId, long ts) {
            this.ov = ov; this.json = json; this.activeId = activeId; this.ts = ts;
        }
        @Override public void run() {
            if (ov.mPresetsTs > 0L && ts < ov.mPresetsTs) {
                return; // Ignore stale async snapshot older than local overlay preset edit
            }
            if (ts > ov.mPresetsTs) ov.mPresetsTs = ts;
            ov.mUserPresets.clear();
            ov.mUserPresets.addAll(UserPresetStore.parseJson(json));
            ov.mActivePresetId = (activeId != null) ? activeId : "";
            if (ov.mPanelOpen && ov.mSelectedCat == CAT_PRESETS && ov.mParamsContainer != null) {
                ov.rebuildCategoryRows();
            }
        }
    }

    private static final class SyncRaceTask implements Runnable {
        private final InGameOverlay ov;
        private final int racers, laps, elimMs, kd, traffic;
        private final long ts;
        SyncRaceTask(InGameOverlay ov, int racers, int laps, int elimMs, int kd, int traffic, long ts) {
            this.ov = ov; this.racers = racers; this.laps = laps;
            this.elimMs = elimMs; this.kd = kd; this.traffic = traffic; this.ts = ts;
        }
        @Override public void run() {
            if (ov.mRaceTs > 0L && ts > 0L && ts < ov.mRaceTs) return;
            if (ts > ov.mRaceTs) ov.mRaceTs = ts;
            ov.mRaceRacers = Math.max(0, racers);
            ov.mRaceLaps = Math.max(0, laps);
            ov.mRaceElimMs = Math.max(0, elimMs);
            ov.mRaceKnockdown = Math.max(0, kd);
            ov.mRaceTraffic = Math.max(0, traffic);
            if (ov.mPanelOpen && ov.mSelectedCat == EngineConfigSchema.CAT_RACE && ov.mParamsContainer != null) {
                ov.rebuildCategoryRows();
            }
        }
    }

    private static final class SyncSingleValTask implements Runnable {
        private final InGameOverlay ov;
        private final int index, val;
        SyncSingleValTask(InGameOverlay ov, int index, int val) {
            this.ov = ov; this.index = index; this.val = val;
        }
        @Override public void run() {
            if (index >= 0 && index < ov.mVals.length) {
                ov.mVals[index] = val;
                if (ov.mPanelOpen && ov.mParamsContainer != null) {
                    ov.rebuildCategoryRows();
                }
            }
        }
    }

    private static final class OverlayParamChipClick implements View.OnClickListener {
        private final InGameOverlay ov;
        private final EngineConfigSchema.ParamDef def;
        private final int val;
        OverlayParamChipClick(InGameOverlay ov, EngineConfigSchema.ParamDef def, int val) {
            this.ov = ov; this.def = def; this.val = val;
        }
        @Override public void onClick(View v) {
            ov.applyOverlayNumericValue(def, val);
        }
    }

    private static final class OverlayRaceChipClick implements View.OnClickListener {
        private final InGameOverlay ov;
        private final int fieldId;
        private final int val;
        OverlayRaceChipClick(InGameOverlay ov, int fieldId, int val) {
            this.ov = ov; this.fieldId = fieldId; this.val = val;
        }
        @Override public void onClick(View v) {
            ov.applyOverlayRaceField(fieldId, val);
        }
    }

    private static final class OverlayRacePillClick implements View.OnClickListener {
        private final InGameOverlay ov;
        private final int fieldId;
        OverlayRacePillClick(InGameOverlay ov, int fieldId) {
            this.ov = ov; this.fieldId = fieldId;
        }
        @Override public void onClick(View v) {
            ov.showOverlayRaceNumberDialog(fieldId);
        }
    }

    private static final class OverlayRaceNumOk implements DialogInterface.OnClickListener {
        private final InGameOverlay ov;
        private final int fieldId;
        private final EditText input;
        OverlayRaceNumOk(InGameOverlay ov, int fieldId, EditText input) {
            this.ov = ov; this.fieldId = fieldId; this.input = input;
        }
        @Override public void onClick(DialogInterface dialog, int which) {
            String raw = input.getText().toString().trim();
            if (raw.isEmpty()) {
                ov.applyOverlayRaceField(fieldId, 0);
                return;
            }
            if (fieldId == 2) {
                try {
                    String norm = raw.replace(',', '.').replace('，', '.').replace('。', '.').replace('．', '.');
                    double sec = Double.parseDouble(norm);
                    if (Double.isNaN(sec) || Double.isInfinite(sec) || sec < 0.0 || sec > 2147483.0) {
                        ov.showToast(ov.tr("请输入有效秒数（如 0.333）", "Please enter valid seconds (e.g. 0.333)"));
                        return;
                    }
                    int ms = (sec <= 0.0) ? 0 : Math.max(50, (int) Math.round(sec * 1000.0));
                    ov.applyOverlayRaceField(fieldId, ms);
                } catch (NumberFormatException ignored) {
                    ov.showToast(ov.tr("请输入有效秒数（如 0.333）", "Please enter valid seconds (e.g. 0.333)"));
                }
            } else {
                try {
                    long v = Long.parseLong(raw);
                    if (v < 0L) v = 0L;
                    if (fieldId == 0 && v > 16384L) v = 16384L;
                    if (fieldId == 1 && v > 99L) v = 99L;
                    if (v > Integer.MAX_VALUE) v = Integer.MAX_VALUE;
                    ov.applyOverlayRaceField(fieldId, (int) v);
                } catch (NumberFormatException ignored) {
                    ov.showToast(ov.tr("请输入有效整数", "Please enter a valid integer"));
                }
            }
        }
    }

    private static final class OverlayRaceNumDefault implements DialogInterface.OnClickListener {
        private final InGameOverlay ov;
        private final int fieldId;
        OverlayRaceNumDefault(InGameOverlay ov, int fieldId) {
            this.ov = ov; this.fieldId = fieldId;
        }
        @Override public void onClick(DialogInterface dialog, int which) {
            ov.applyOverlayRaceField(fieldId, 0);
        }
    }

    private static final class SetEnabledTask implements Runnable {
        private final InGameOverlay ov;
        private final Activity act;
        private final boolean enabled;
        SetEnabledTask(InGameOverlay ov, Activity act, boolean enabled) {
            this.ov = ov; this.act = act; this.enabled = enabled;
        }
        @Override public void run() {
            ov.mEnabled = enabled;
            if (!enabled) {
                ov.disableFreeCamInternal();
                ov.mPanelOpen = false;
                ov.mStealthHidden = false;
                ov.detachInternal();
            } else if (act != null && !act.isFinishing() && !act.isDestroyed()) {
                ov.attachToActivityInternal(act);
            } else {
                Activity cur = ov.mActRef.get();
                if (cur != null && !cur.isFinishing() && !cur.isDestroyed()) {
                    ov.attachToActivityInternal(cur);
                }
            }
        }
    }

    private static final class AttachTask implements Runnable {
        private final InGameOverlay ov;
        private final Activity act;
        AttachTask(InGameOverlay ov, Activity act) { this.ov = ov; this.act = act; }
        @Override public void run() {
            if (act == null || act.isFinishing() || act.isDestroyed()) return;
            ov.mActRef = new WeakReference<>(act);
            if (ov.mEnabled) {
                ov.attachToActivityInternal(act);
            }
        }
    }

    private static final class DetachTask implements Runnable {
        private final InGameOverlay ov;
        private final Activity act;
        DetachTask(InGameOverlay ov, Activity act) { this.ov = ov; this.act = act; }
        @Override public void run() {
            if (act != null && act == ov.mActRef.get()) {
                ov.detachInternal();
                ov.mActRef = new WeakReference<>(null);
            }
        }
    }

    private static final class PauseResetInputTask implements Runnable {
        private final InGameOverlay ov;
        private final Activity act;
        PauseResetInputTask(InGameOverlay ov, Activity act) { this.ov = ov; this.act = act; }
        @Override public void run() {
            if (act != null && act != ov.mActRef.get()) return;
            ov.mMoveFwd = 0f;
            ov.mMoveRight = 0f;
            ov.mMoveUp = 0f;
            if (ov.mTouchLayer != null) ov.mTouchLayer.resetPointers();
            else RaceTweaksHook.setFreeCamMoveFromOverlay(0f, 0f, 0f);
        }
    }

    private static final class SyncFreezeTask implements Runnable {
        private final InGameOverlay ov;
        private final boolean frozen;
        SyncFreezeTask(InGameOverlay ov, boolean frozen) { this.ov = ov; this.frozen = frozen; }
        @Override public void run() {
            ov.mTimeFrozen = frozen;
            ov.refreshQuickButtons();
        }
    }

    private static final class SyncNativeCamStateTask implements Runnable {
        private final InGameOverlay ov;
        private final boolean freecam;
        private final boolean frozen;
        SyncNativeCamStateTask(InGameOverlay ov, boolean freecam, boolean frozen) {
            this.ov = ov; this.freecam = freecam; this.frozen = frozen;
        }
        @Override public void run() {
            ov.mFreeCamActive = freecam;
            ov.mTimeFrozen = frozen;
            if (!freecam) {
                ov.mMoveFwd = 0f;
                ov.mMoveRight = 0f;
                ov.mMoveUp = 0f;
                if (ov.mTouchLayer != null) ov.mTouchLayer.resetPointers();
            }
            ov.applyVisibilityStates();
        }
    }

    private static final class RefreshPanelTask implements Runnable {
        private final InGameOverlay ov;
        RefreshPanelTask(InGameOverlay ov) { this.ov = ov; }
        @Override public void run() {
            if (ov.mPanelOpen && ov.mParamsContainer != null) {
                ov.rebuildCategoryRows();
            }
            ov.refreshQuickButtons();
        }
    }

    private static final class ExitFreeCamTask implements Runnable {
        private final InGameOverlay ov;
        ExitFreeCamTask(InGameOverlay ov) { this.ov = ov; }
        @Override public void run() { ov.disableFreeCamInternal(); }
    }

    private static final class CollapsePanelTask implements Runnable {
        private final InGameOverlay ov;
        CollapsePanelTask(InGameOverlay ov) { this.ov = ov; }
        @Override public void run() { ov.setPanelOpenInternal(false); }
    }

    private static final class HideRangeBadgeTask implements Runnable {
        private final InGameOverlay ov;
        HideRangeBadgeTask(InGameOverlay ov) { this.ov = ov; }
        @Override public void run() {
            if (ov.mRangeBadge != null) ov.mRangeBadge.setVisibility(View.GONE);
        }
    }

    private static final class BallLongPressTask implements Runnable {
        private final BallTouchListener owner;
        private final View targetView;
        BallLongPressTask(BallTouchListener owner, View targetView) {
            this.owner = owner;
            this.targetView = targetView;
        }
        @Override public void run() {
            owner.onLongPressFired(targetView);
        }
    }

    private static final class BallTouchListener implements View.OnTouchListener {
        private final InGameOverlay ov;
        private float downRawX, downRawY;
        private float startX, startY;
        private boolean moved;
        private boolean longPressed;
        private Runnable pendingLongPress;

        BallTouchListener(InGameOverlay ov) { this.ov = ov; }

        private void cancelLongPress() {
            if (pendingLongPress != null) {
                sMain.removeCallbacks(pendingLongPress);
                pendingLongPress = null;
            }
        }

        void onLongPressFired(View v) {
            pendingLongPress = null;
            if (moved) return;
            longPressed = true;
            try {
                v.performHapticFeedback(HapticFeedbackConstants.LONG_PRESS);
            } catch (Throwable ignored) {}
            ov.toggleStealthHiddenInternal();
        }

        @Override
        public boolean onTouch(View v, MotionEvent ev) {
            int act = ev.getActionMasked();
            if (act == MotionEvent.ACTION_DOWN) {
                downRawX = ev.getRawX();
                downRawY = ev.getRawY();
                startX = v.getX();
                startY = v.getY();
                moved = false;
                longPressed = false;
                cancelLongPress();
                pendingLongPress = new BallLongPressTask(this, v);
                sMain.postDelayed(pendingLongPress, LONG_PRESS_MS);
                return true;
            } else if (act == MotionEvent.ACTION_MOVE) {
                float dx = ev.getRawX() - downRawX;
                float dy = ev.getRawY() - downRawY;
                float slop = ov.mStealthHidden ? ov.dp(18) : ov.dp(7);
                if (!moved && !longPressed && (dx * dx + dy * dy) > slop * slop) {
                    moved = true;
                    cancelLongPress();
                }
                if (moved && !ov.mStealthHidden && ov.mRootLayer != null) {
                    float maxX = Math.max(0f, ov.mRootLayer.getWidth() - v.getWidth());
                    float maxY = Math.max(0f, ov.mRootLayer.getHeight() - v.getHeight());
                    float nx = clamp(startX + dx, 0f, maxX);
                    float ny = clamp(startY + dy, 0f, maxY);
                    v.setX(nx);
                    v.setY(ny);
                    ov.mBallX = nx;
                    ov.mBallY = ny;
                }
                return true;
            } else if (act == MotionEvent.ACTION_UP || act == MotionEvent.ACTION_CANCEL) {
                cancelLongPress();
                if (act == MotionEvent.ACTION_UP && !moved && !longPressed && !ov.mStealthHidden) {
                    ov.setPanelOpenInternal(!ov.mPanelOpen);
                }
                return true;
            }
            return false;
        }
    }

    private static final class PanelActionClick implements View.OnClickListener {
        private final InGameOverlay ov;
        private final int op; // 1=freeze, 2=freecam, 3=close panel, 4=exit freecam, 5=cinema, 6=restart game, 7=save config
        PanelActionClick(InGameOverlay ov, int op) { this.ov = ov; this.op = op; }
        @Override public void onClick(View v) {
            if (op == 1) ov.toggleTimeFreezeInternal();
            else if (op == 2) ov.toggleFreeCamInternal();
            else if (op == 3) ov.setPanelOpenInternal(false);
            else if (op == 4) ov.disableFreeCamInternal();
            else if (op == 5) ov.toggleCinemaModeInternal(ov.mVals[71] == 0);
            else if (op == 6) ov.confirmRestartGameInternal();
            else if (op == 7) ov.saveConfigInternal();
        }
    }

    private static final class RestartGameConfirmOk implements DialogInterface.OnClickListener {
        private final InGameOverlay ov;
        RestartGameConfirmOk(InGameOverlay ov) { this.ov = ov; }
        @Override public void onClick(DialogInterface dialog, int which) {
            ov.performRestartGameInternal();
        }
    }

    private static final class TabClickListener implements View.OnClickListener {
        private final InGameOverlay ov;
        private final int cat;
        TabClickListener(InGameOverlay ov, int cat) { this.ov = ov; this.cat = cat; }
        @Override public void onClick(View v) {
            ov.mSelectedCat = cat;
            ov.updateTabStyles();
            ov.rebuildCategoryRows();
        }
    }

    private static final class OverlayBoolChange implements CompoundButton.OnCheckedChangeListener {
        private final InGameOverlay ov;
        private final int idx;
        OverlayBoolChange(InGameOverlay ov, int idx) { this.ov = ov; this.idx = idx; }
        @Override public void onCheckedChanged(CompoundButton buttonView, boolean isChecked) {
            if (idx == 71) {
                ov.toggleCinemaModeInternal(isChecked);
                return;
            }
            if (idx == 69) ov.mRestoreApOnCinemaExit = false;
            else if (idx == 70) ov.mRestoreHudOnCinemaExit = false;
            ov.mVals[idx] = isChecked ? 1 : 0;
            ov.pushValsLive(true);
            ov.refreshQuickButtons();
        }
    }

    private static final class OverlaySeekListener implements SeekBar.OnSeekBarChangeListener {
        private final InGameOverlay ov;
        private final EngineConfigSchema.ParamDef def;
        private final TextView pill;
        OverlaySeekListener(InGameOverlay ov, EngineConfigSchema.ParamDef def, TextView pill) {
            this.ov = ov; this.def = def; this.pill = pill;
        }
        @Override public void onProgressChanged(SeekBar seekBar, int progress, boolean fromUser) {
            if (!fromUser) return;
            int val = def.minVal + progress * Math.max(1, def.step);
            if (val > def.maxVal) val = def.maxVal;
            if (val < def.minVal) val = def.minVal;
            if (def.index == 57 && val < ov.mVals[4]) val = ov.mVals[4];
            if (def.index == 4 && ov.mVals[57] < val) ov.mVals[57] = val;
            if (def.index == 0 && ov.mVals[2] > val) ov.mVals[2] = val;
            if (def.index == 2 && ov.mVals[0] < val) ov.mVals[0] = val;
            if (def.index == 12 && ov.mVals[13] < val + 15) ov.mVals[13] = Math.min(500, val + 15);
            if (def.index == 13 && ov.mVals[12] > val - 15) ov.mVals[12] = Math.max(30, val - 15);
            if (def.index == 18 && ov.mVals[20] < val) ov.mVals[20] = val;
            if (def.index == 20 && val < ov.mVals[18]) val = ov.mVals[18];
            ov.mVals[def.index] = val;
            pill.setText(EngineConfigSchema.formatParamValue(def, val, ov.mVals, ov.mIsEn));
            ov.pushValsLive(false);
            if (isDistanceParam(def.index)) ov.notifyRangePreview(def, true);
        }
        @Override public void onStartTrackingTouch(SeekBar seekBar) {
            if (isDistanceParam(def.index)) ov.notifyRangePreview(def, true);
        }
        @Override public void onStopTrackingTouch(SeekBar seekBar) {
            ov.pushValsLive(true);
            if (isDistanceParam(def.index)) ov.notifyRangePreview(def, false);
        }
    }

    private static final class OverlayPillClick implements View.OnClickListener {
        private final InGameOverlay ov;
        private final EngineConfigSchema.ParamDef def;
        OverlayPillClick(InGameOverlay ov, EngineConfigSchema.ParamDef def) {
            this.ov = ov; this.def = def;
        }
        @Override public void onClick(View v) {
            ov.showOverlayParamNumberDialog(def);
        }
    }

    private static final class OverlayNumOk implements DialogInterface.OnClickListener {
        private final InGameOverlay ov;
        private final EngineConfigSchema.ParamDef def;
        private final EditText input;
        OverlayNumOk(InGameOverlay ov, EngineConfigSchema.ParamDef def, EditText input) {
            this.ov = ov; this.def = def; this.input = input;
        }
        @Override public void onClick(DialogInterface dialog, int which) {
            try {
                int v = Integer.parseInt(input.getText().toString().trim());
                ov.applyOverlayNumericValue(def, v);
            } catch (NumberFormatException ignored) {
                ov.showToast(ov.tr("请输入有效整数", "Please enter a valid integer"));
            }
        }
    }

    private static final class OverlayNumDefault implements DialogInterface.OnClickListener {
        private final InGameOverlay ov;
        private final EngineConfigSchema.ParamDef def;
        OverlayNumDefault(InGameOverlay ov, EngineConfigSchema.ParamDef def) {
            this.ov = ov; this.def = def;
        }
        @Override public void onClick(DialogInterface dialog, int which) {
            ov.applyOverlayNumericValue(def, def.defVal);
        }
    }

    private static final class PresetBtnClick implements View.OnClickListener {
        // op: 1=newSave, 2=applyUser, 3=overwriteUser, 4=renameUser, 5=deleteUser, 6=applyBuiltin, 7=copyBuiltin
        private final InGameOverlay ov;
        private final int op;
        private final String presetId;
        private final int builtinIdx;
        PresetBtnClick(InGameOverlay ov, int op, String presetId, int builtinIdx) {
            this.ov = ov; this.op = op; this.presetId = presetId; this.builtinIdx = builtinIdx;
        }
        @Override public void onClick(View v) {
            if (op == 1) ov.showCreatePresetDialog(null);
            else if (op == 2) ov.applyUserPresetInternal(presetId);
            else if (op == 3) ov.confirmOverwritePresetDialog(presetId);
            else if (op == 4) ov.showRenamePresetDialog(presetId);
            else if (op == 5) ov.confirmDeletePresetDialog(presetId);
            else if (op == 6) ov.applyBuiltinPresetInternal(builtinIdx);
            else if (op == 7) ov.showCreatePresetDialog(ov.mBuiltins[builtinIdx]);
        }
    }

    private static final class CreatePresetOk implements DialogInterface.OnClickListener {
        private final InGameOverlay ov;
        private final EditText input;
        private final UserPresetStore.BuiltinPreset copyBuiltin;
        CreatePresetOk(InGameOverlay ov, EditText input, UserPresetStore.BuiltinPreset copyBuiltin) {
            this.ov = ov; this.input = input; this.copyBuiltin = copyBuiltin;
        }
        @Override public void onClick(DialogInterface dialog, int which) {
            String name = input.getText().toString().trim();
            if (name.isEmpty()) {
                name = ov.tr("自定义预设 ", "Custom Preset ") + (ov.mUserPresets.size() + 1);
            }
            UserPresetStore.UserPreset created;
            if (copyBuiltin != null) {
                created = UserPresetStore.createFromBuiltin(copyBuiltin, name);
            } else {
                created = UserPresetStore.createFromValues(name, false, ov.mVals, 0, 0, 0, 0, 0);
                ov.mActivePresetId = created.id;
            }
            ov.mUserPresets.add(created);
            ov.savePresetsToBridge(false);
            ov.rebuildCategoryRows();
            ov.showToast(ov.tr("已保存预设「" + name + "」", "Saved \"" + name + "\""));
        }
    }

    private static final class OverwritePresetOk implements DialogInterface.OnClickListener {
        private final InGameOverlay ov;
        private final String presetId;
        OverwritePresetOk(InGameOverlay ov, String presetId) {
            this.ov = ov; this.presetId = presetId;
        }
        @Override public void onClick(DialogInterface dialog, int which) {
            UserPresetStore.UserPreset p = ov.findUserPreset(presetId);
            if (p == null) return;
            System.arraycopy(ov.mVals, 0, p.engineVals, 0, Math.min(ov.mVals.length, p.engineVals.length));
            p.updatedAt = System.currentTimeMillis();
            ov.mActivePresetId = p.id;
            ov.savePresetsToBridge(true);
            ov.rebuildCategoryRows();
            ov.showToast(ov.tr("已覆盖预设「" + p.name + "」", "Updated \"" + p.name + "\""));
        }
    }

    private static final class RenamePresetOk implements DialogInterface.OnClickListener {
        private final InGameOverlay ov;
        private final String presetId;
        private final EditText input;
        RenamePresetOk(InGameOverlay ov, String presetId, EditText input) {
            this.ov = ov; this.presetId = presetId; this.input = input;
        }
        @Override public void onClick(DialogInterface dialog, int which) {
            String name = input.getText().toString().trim();
            if (name.isEmpty()) return;
            UserPresetStore.UserPreset p = ov.findUserPreset(presetId);
            if (p == null) return;
            p.name = name;
            p.updatedAt = System.currentTimeMillis();
            ov.savePresetsToBridge(false);
            ov.rebuildCategoryRows();
            ov.showToast(ov.tr("已重命名为「" + name + "」", "Renamed to \"" + name + "\""));
        }
    }

    private static final class DeletePresetOk implements DialogInterface.OnClickListener {
        private final InGameOverlay ov;
        private final String presetId;
        DeletePresetOk(InGameOverlay ov, String presetId) {
            this.ov = ov; this.presetId = presetId;
        }
        @Override public void onClick(DialogInterface dialog, int which) {
            String removed = null;
            for (int i = 0; i < ov.mUserPresets.size(); ++i) {
                if (presetId.equals(ov.mUserPresets.get(i).id)) {
                    removed = ov.mUserPresets.get(i).name;
                    ov.mUserPresets.remove(i);
                    break;
                }
            }
            if (removed != null) {
                if (presetId.equals(ov.mActivePresetId)) ov.mActivePresetId = "";
                ov.savePresetsToBridge(false);
                ov.rebuildCategoryRows();
                ov.showToast(ov.tr("已删除预设「" + removed + "」", "Deleted \"" + removed + "\""));
            }
        }
    }

    private static final class VerticalHoldListener implements View.OnTouchListener {
        private final InGameOverlay ov;
        private final float dir; // +1 ascend, -1 descend
        VerticalHoldListener(InGameOverlay ov, float dir) { this.ov = ov; this.dir = dir; }
        @Override public boolean onTouch(View v, MotionEvent ev) {
            int act = ev.getActionMasked();
            if (act == MotionEvent.ACTION_DOWN) {
                v.setAlpha(1.0f);
                ov.mMoveUp = dir;
                ov.pushMoveState();
                return true;
            } else if (act == MotionEvent.ACTION_UP || act == MotionEvent.ACTION_CANCEL) {
                v.setAlpha(0.78f);
                if (ov.mMoveUp == dir) {
                    ov.mMoveUp = 0f;
                    ov.pushMoveState();
                }
                return true;
            }
            return true;
        }
    }

    private static final class SpeedSeekListener implements SeekBar.OnSeekBarChangeListener {
        private final InGameOverlay ov;
        SpeedSeekListener(InGameOverlay ov) { this.ov = ov; }
        @Override public void onProgressChanged(SeekBar seekBar, int progress, boolean fromUser) {
            if (!fromUser) return;
            double t = progress / 100.0;
            float spd = (float) (2.0 * Math.pow(125.0, t));
            ov.mSpeedMps = spd;
            if (ov.mFcSpeedVal != null) {
                ov.mFcSpeedVal.setText(String.valueOf(Math.round(spd)));
            }
            RaceTweaksHook.setFreeCamSpeedFromOverlay(spd);
        }
        @Override public void onStartTrackingTouch(SeekBar seekBar) {}
        @Override public void onStopTrackingTouch(SeekBar seekBar) {
            RaceTweaksHook.saveFreeCamSpeedFromOverlay(ov.mSpeedMps);
        }
    }

    // ------------------------------------------------------------------------
    // Internal UI Construction & State
    // ------------------------------------------------------------------------
    private static float clamp(float v, float lo, float hi) {
        return v < lo ? lo : (v > hi ? hi : v);
    }

    private static int speedToSeekProgress(float spd) {
        float c = clamp(spd, 2.0f, 250.0f);
        int p = (int) Math.round(100.0 * Math.log(c / 2.0) / Math.log(125.0));
        return p < 0 ? 0 : (p > 100 ? 100 : p);
    }

    private int dp(int v) {
        return Math.round(v * mDensity);
    }

    private static ColorStateList makeSwitchThumbTint() {
        return new ColorStateList(
            new int[][] {
                new int[] { android.R.attr.state_checked },
                new int[] {}
            },
            new int[] { 0xFFFFFFFF, 0xFF55657D }
        );
    }

    private static ColorStateList makeSwitchTrackTint(int onTrackColor) {
        return new ColorStateList(
            new int[][] {
                new int[] { android.R.attr.state_checked },
                new int[] {}
            },
            new int[] { onTrackColor, 0xFF1A2433 }
        );
    }

    private GradientDrawable roundRect(int fill, int stroke, int strokeDp, int radiusDp) {
        GradientDrawable d = new GradientDrawable();
        d.setColor(fill);
        d.setCornerRadius(dp(radiusDp));
        if (strokeDp > 0) d.setStroke(dp(strokeDp), stroke);
        return d;
    }

    private String tr(String zh, String en) {
        return mIsEn ? en : zh;
    }

    private void showToast(String msg) {
        Activity act = mActRef.get();
        if (act != null && !act.isFinishing() && !act.isDestroyed()) {
            try {
                Toast.makeText(act, msg, Toast.LENGTH_SHORT).show();
            } catch (Throwable ignored) {}
        }
    }

    private void pushValsLive(boolean syncBridgeImmediate) {
        RaceTweaksHook.applyOverlayEngineVals(mVals, syncBridgeImmediate);
    }

    private void savePresetsToBridge(boolean includeEngineVals) {
        mPresetsTs = Math.max(System.currentTimeMillis(), mPresetsTs + 1L);
        RaceTweaksHook.saveOverlayPresets(
            UserPresetStore.toJson(mUserPresets),
            mActivePresetId,
            includeEngineVals ? mVals : null,
            mPresetsTs);
    }

    private void pushMoveState() {
        RaceTweaksHook.setFreeCamMoveFromOverlay(mMoveFwd, mMoveRight, mMoveUp);
    }

    private UserPresetStore.UserPreset findUserPreset(String id) {
        if (id == null || id.isEmpty()) return null;
        for (int i = 0; i < mUserPresets.size(); ++i) {
            UserPresetStore.UserPreset p = mUserPresets.get(i);
            if (id.equals(p.id)) return p;
        }
        return null;
    }

    private Drawable loadModuleAppIcon(Activity act) {
        try {
            return act.getPackageManager().getApplicationIcon(EngineConfigSchema.MODULE_PKG);
        } catch (Throwable ignored) {}
        try {
            Context modCtx = act.createPackageContext(EngineConfigSchema.MODULE_PKG, Context.CONTEXT_IGNORE_SECURITY);
            int id = modCtx.getResources().getIdentifier("ic_launcher", "drawable", EngineConfigSchema.MODULE_PKG);
            if (id != 0) return modCtx.getResources().getDrawable(id, modCtx.getTheme());
        } catch (Throwable ignored) {}
        return null;
    }

    private void attachToActivityInternal(Activity act) {
        if (act == null || act.isFinishing() || act.isDestroyed()) return;
        ViewGroup decor = null;
        try {
            if (act.getWindow() != null) {
                decor = (ViewGroup) act.getWindow().getDecorView();
            }
        } catch (Throwable ignored) {}
        if (decor == null) return;

        if (mRootLayer != null && mRootLayer.getParent() == decor) {
            mRootLayer.setVisibility(View.VISIBLE);
            mTimeFrozen = RaceTweaksHook.isTimeFrozenNative();
            mFreeCamActive = RaceTweaksHook.isFreeCamEnabledNative();
            if (!mFreeCamActive) {
                mMoveUp = 0f;
                if (mTouchLayer != null) mTouchLayer.resetPointers();
            }
            applyVisibilityStates();
            return;
        }

        detachInternal();
        mDensity = act.getResources().getDisplayMetrics().density;
        mActRef = new WeakReference<>(act);
        mTimeFrozen = RaceTweaksHook.isTimeFrozenNative();
        mFreeCamActive = RaceTweaksHook.isFreeCamEnabledNative();

        mRootLayer = new FrameLayout(act);
        mRootLayer.setLayoutParams(new FrameLayout.LayoutParams(
            ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.MATCH_PARENT));

        // 1. Minimal Free Cam HUD Layer
        buildFreeCamLayer(act);
        mRootLayer.addView(mFreeCamLayer);

        // 2. Expanded Real-Time Preview Panel
        buildControlPanel(act);
        mRootLayer.addView(mPanel);

        // 2b. Compact Range-Ring Legend Pill (shown only while adjusting distance sliders in-race)
        mRangeBadge = new TextView(act);
        mRangeBadge.setTextSize(TypedValue.COMPLEX_UNIT_SP, 11f);
        mRangeBadge.setTypeface(Typeface.DEFAULT_BOLD);
        mRangeBadge.setTextColor(COL_TEXT_PRI);
        mRangeBadge.setPadding(dp(10), dp(5), dp(10), dp(5));
        mRangeBadge.setVisibility(View.GONE);
        if (Build.VERSION.SDK_INT >= 21) mRangeBadge.setElevation(dp(6));
        FrameLayout.LayoutParams rbLp = new FrameLayout.LayoutParams(
            ViewGroup.LayoutParams.WRAP_CONTENT, ViewGroup.LayoutParams.WRAP_CONTENT);
        rbLp.gravity = Gravity.TOP | Gravity.START;
        rbLp.leftMargin = dp(66);
        rbLp.topMargin = dp(12);
        mRootLayer.addView(mRangeBadge, rbLp);

        // 3. Draggable Floating Ball (always topmost so long-press stealth works everywhere!)
        buildFloatingBall(act);
        mRootLayer.addView(mBall);

        decor.addView(mRootLayer);
        applyVisibilityStates();
    }

    private void detachInternal() {
        clearRangePreview();
        if (mRootLayer != null) {
            try {
                ViewGroup p = (ViewGroup) mRootLayer.getParent();
                if (p != null) p.removeView(mRootLayer);
            } catch (Throwable ignored) {}
        }
        mRootLayer = null;
        mBall = null;
        mPanel = null;
        mParamsContainer = null;
        mPanelFreezeBtn = null;
        mPanelFreeCamBtn = null;
        mPanelCinemaBtn = null;
        mRangeBadge = null;
        mFreeCamLayer = null;
        mTouchLayer = null;
        mFcVertBox = null;
        mFcSpdBar = null;
        mFcTopRight = null;
        mFcSpeedSeek = null;
        mFcFreezeBtn = null;
        mFcSpeedVal = null;
        mTabViews.clear();
    }

    private void buildFloatingBall(Activity act) {
        int size = dp(44);
        Drawable icon = loadModuleAppIcon(act);
        mBall = new FloatingBallView(act, icon, mDensity);

        FrameLayout.LayoutParams lp = new FrameLayout.LayoutParams(size, size);
        mBall.setLayoutParams(lp);
        if (mBallX < 0f || mBallY < 0f) {
            mBallX = dp(14);
            mBallY = dp(86);
        }
        mBall.setX(mBallX);
        mBall.setY(mBallY);
        mBall.setOnTouchListener(new BallTouchListener(this));
    }

    private void buildControlPanel(Activity act) {
        int scrW = act.getResources().getDisplayMetrics().widthPixels;
        int scrH = act.getResources().getDisplayMetrics().heightPixels;
        int panelW = Math.max(dp(280), Math.min(dp(400), (int) (scrW * 0.48f)));
        int panelH = Math.max(dp(240), (int) (scrH * 0.88f));

        mPanel = new LinearLayout(act);
        mPanel.setOrientation(LinearLayout.VERTICAL);
        mPanel.setBackground(roundRect(COL_PANEL_BG, COL_BORDER, 1, 14));
        mPanel.setPadding(dp(10), dp(8), dp(10), dp(8));
        mPanel.setClickable(true);
        if (Build.VERSION.SDK_INT >= 21) mPanel.setElevation(dp(7));

        FrameLayout.LayoutParams lp = new FrameLayout.LayoutParams(panelW, panelH);
        lp.gravity = Gravity.END | Gravity.CENTER_VERTICAL;
        lp.rightMargin = dp(10);
        mPanel.setLayoutParams(lp);

        // Top quick-action bar: Time Freeze + Free Cam + Cinema Mode + Close
        LinearLayout topBar = new LinearLayout(act);
        topBar.setOrientation(LinearLayout.HORIZONTAL);
        topBar.setGravity(Gravity.CENTER_VERTICAL);

        mPanelFreezeBtn = new TextView(act);
        mPanelFreezeBtn.setGravity(Gravity.CENTER);
        mPanelFreezeBtn.setTextSize(TypedValue.COMPLEX_UNIT_SP, 11f);
        mPanelFreezeBtn.setTypeface(Typeface.DEFAULT_BOLD);
        mPanelFreezeBtn.setPadding(dp(6), dp(6), dp(6), dp(6));
        mPanelFreezeBtn.setOnClickListener(new PanelActionClick(this, 1));
        topBar.addView(mPanelFreezeBtn, new LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 1f));

        addHSp(act, topBar, 5);

        mPanelFreeCamBtn = new TextView(act);
        mPanelFreeCamBtn.setGravity(Gravity.CENTER);
        mPanelFreeCamBtn.setTextSize(TypedValue.COMPLEX_UNIT_SP, 11f);
        mPanelFreeCamBtn.setTypeface(Typeface.DEFAULT_BOLD);
        mPanelFreeCamBtn.setPadding(dp(6), dp(6), dp(6), dp(6));
        mPanelFreeCamBtn.setOnClickListener(new PanelActionClick(this, 2));
        topBar.addView(mPanelFreeCamBtn, new LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 1f));

        addHSp(act, topBar, 5);

        mPanelCinemaBtn = new TextView(act);
        mPanelCinemaBtn.setGravity(Gravity.CENTER);
        mPanelCinemaBtn.setTextSize(TypedValue.COMPLEX_UNIT_SP, 11f);
        mPanelCinemaBtn.setTypeface(Typeface.DEFAULT_BOLD);
        mPanelCinemaBtn.setPadding(dp(6), dp(6), dp(6), dp(6));
        mPanelCinemaBtn.setOnClickListener(new PanelActionClick(this, 5));
        topBar.addView(mPanelCinemaBtn, new LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 1f));

        addHSp(act, topBar, 5);

        TextView closeBtn = new TextView(act);
        closeBtn.setText("\u2715");
        closeBtn.setGravity(Gravity.CENTER);
        closeBtn.setTextColor(COL_TEXT_SEC);
        closeBtn.setTextSize(TypedValue.COMPLEX_UNIT_SP, 13f);
        closeBtn.setTypeface(Typeface.DEFAULT_BOLD);
        closeBtn.setBackground(roundRect(COL_SURFACE_ALT, COL_BORDER, 1, 8));
        closeBtn.setPadding(dp(9), dp(5), dp(9), dp(5));
        closeBtn.setOnClickListener(new PanelActionClick(this, 3));
        topBar.addView(closeBtn);

        mPanel.addView(topBar);

        // Category tab strip (with dedicated Presets tab at index 0)
        HorizontalScrollView tabScroll = new HorizontalScrollView(act);
        tabScroll.setHorizontalScrollBarEnabled(false);
        LinearLayout tabRow = new LinearLayout(act);
        tabRow.setOrientation(LinearLayout.HORIZONTAL);
        mTabViews.clear();
        String[] shortZh = {"渲染", "物理", "画质", "HUD", "交通", "高级", "作弊", "功能", "赛事"};
        String[] shortEn = {"Render", "Phys", "Quality", "HUD", "Traffic", "Adv", "Cheats", "Tools", "Race"};
        for (int i = 0; i < CAT_ORDER.length; ++i) {
            int cat = CAT_ORDER[i];
            TextView tv = new TextView(act);
            if (cat == CAT_PRESETS) {
                tv.setText(tr("预设", "Presets"));
            } else {
                tv.setText(mIsEn ? shortEn[cat] : shortZh[cat]);
            }
            tv.setTextSize(TypedValue.COMPLEX_UNIT_SP, 11.5f);
            tv.setTypeface(Typeface.DEFAULT_BOLD);
            tv.setPadding(dp(9), dp(5), dp(9), dp(5));
            tv.setTag(Integer.valueOf(cat));
            tv.setOnClickListener(new TabClickListener(this, cat));
            LinearLayout.LayoutParams tLp = new LinearLayout.LayoutParams(
                ViewGroup.LayoutParams.WRAP_CONTENT, ViewGroup.LayoutParams.WRAP_CONTENT);
            if (i > 0) tLp.leftMargin = dp(5);
            tabRow.addView(tv, tLp);
            mTabViews.add(tv);
        }
        tabScroll.addView(tabRow);
        LinearLayout.LayoutParams tsLp = new LinearLayout.LayoutParams(
            ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT);
        tsLp.topMargin = dp(7);
        tsLp.bottomMargin = dp(6);
        mPanel.addView(tabScroll, tsLp);

        // Scrollable parameter / presets list
        ScrollView sv = new ScrollView(act);
        mParamsContainer = new LinearLayout(act);
        mParamsContainer.setOrientation(LinearLayout.VERTICAL);
        sv.addView(mParamsContainer, new ViewGroup.LayoutParams(
            ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT));
        mPanel.addView(sv, new LinearLayout.LayoutParams(
            ViewGroup.LayoutParams.MATCH_PARENT, 0, 1f));

        // Pinned bottom bar: Save Config (1f) + Restart Game (2.2f), matching companion App layout
        LinearLayout bottomBar = new LinearLayout(act);
        bottomBar.setOrientation(LinearLayout.HORIZONTAL);
        bottomBar.setGravity(Gravity.CENTER_VERTICAL);
        LinearLayout.LayoutParams bbLp = new LinearLayout.LayoutParams(
            ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT);
        bbLp.topMargin = dp(6);

        TextView saveBtn = new TextView(act);
        saveBtn.setText(tr("保存配置", "Save"));
        saveBtn.setGravity(Gravity.CENTER);
        saveBtn.setTextColor(COL_CYAN);
        saveBtn.setTextSize(TypedValue.COMPLEX_UNIT_SP, 12f);
        saveBtn.setTypeface(Typeface.DEFAULT_BOLD);
        saveBtn.setBackground(roundRect(COL_SURFACE_ALT, COL_CYAN, 1, 8));
        saveBtn.setPadding(dp(10), dp(7), dp(10), dp(7));
        saveBtn.setOnClickListener(new PanelActionClick(this, 7));
        bottomBar.addView(saveBtn, new LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 1f));

        View bottomGap = new View(act);
        bottomBar.addView(bottomGap, new LinearLayout.LayoutParams(dp(8), 1));

        TextView restartBtn = new TextView(act);
        restartBtn.setText(tr("\u26A1 重启游戏", "\u26A1 Restart Game"));
        restartBtn.setGravity(Gravity.CENTER);
        restartBtn.setTextColor(Color.WHITE);
        restartBtn.setTextSize(TypedValue.COMPLEX_UNIT_SP, 12f);
        restartBtn.setTypeface(Typeface.DEFAULT_BOLD);
        GradientDrawable restartBg = new GradientDrawable(
            GradientDrawable.Orientation.LEFT_RIGHT, new int[]{0xFFFF5E1A, 0xFFD92B04});
        restartBg.setCornerRadius(dp(8));
        restartBtn.setBackground(restartBg);
        restartBtn.setPadding(dp(10), dp(7), dp(10), dp(7));
        restartBtn.setOnClickListener(new PanelActionClick(this, 6));
        bottomBar.addView(restartBtn, new LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 2.2f));

        mPanel.addView(bottomBar, bbLp);

        updateTabStyles();
        rebuildCategoryRows();
    }

    private void buildFreeCamLayer(Activity act) {
        mFreeCamLayer = new FrameLayout(act);
        mFreeCamLayer.setLayoutParams(new FrameLayout.LayoutParams(
            ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.MATCH_PARENT));

        // 1. Unified multi-touch layer: left half = finger-following joystick, right half = look drag
        mTouchLayer = new FreeCamTouchLayer(act, this);
        mTouchLayer.setLayoutParams(new FrameLayout.LayoutParams(
            ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.MATCH_PARENT));
        mFreeCamLayer.addView(mTouchLayer);

        // 2. Ascend / Descend buttons positioned comfortably inward in the right-thumb zone
        LinearLayout vertBox = new LinearLayout(act);
        vertBox.setOrientation(LinearLayout.VERTICAL);
        vertBox.setGravity(Gravity.CENTER_HORIZONTAL);
        mFcVertBox = vertBox;

        int vBtnSz = dp(52);
        SymbolCircleView btnUp = new SymbolCircleView(act, SymbolCircleView.GLYPH_UP, COL_CYAN, mDensity);
        btnUp.setAlpha(0.78f);
        btnUp.setLayoutParams(new LinearLayout.LayoutParams(vBtnSz, vBtnSz));
        btnUp.setOnTouchListener(new VerticalHoldListener(this, +1.0f));
        vertBox.addView(btnUp);

        View vGap = new View(act);
        vertBox.addView(vGap, new LinearLayout.LayoutParams(1, dp(18)));

        SymbolCircleView btnDown = new SymbolCircleView(act, SymbolCircleView.GLYPH_DOWN, COL_CYAN, mDensity);
        btnDown.setAlpha(0.78f);
        btnDown.setLayoutParams(new LinearLayout.LayoutParams(vBtnSz, vBtnSz));
        btnDown.setOnTouchListener(new VerticalHoldListener(this, -1.0f));
        vertBox.addView(btnDown);

        FrameLayout.LayoutParams vLp = new FrameLayout.LayoutParams(
            ViewGroup.LayoutParams.WRAP_CONTENT, ViewGroup.LayoutParams.WRAP_CONTENT);
        vLp.gravity = Gravity.END | Gravity.CENTER_VERTICAL;
        vLp.rightMargin = dp(56);
        vLp.topMargin = dp(24);
        mFreeCamLayer.addView(vertBox, vLp);

        // 3. Compact top-center speed slider + numeric readout only (persisted speed, NO hint text!)
        LinearLayout spdBar = new LinearLayout(act);
        spdBar.setOrientation(LinearLayout.HORIZONTAL);
        spdBar.setGravity(Gravity.CENTER_VERTICAL);
        spdBar.setBackground(roundRect(0x880B0F17, 0x6600D4FF, 1, 14));
        spdBar.setPadding(dp(10), dp(4), dp(10), dp(4));
        mFcSpdBar = spdBar;

        mFcSpeedSeek = new SeekBar(act);
        mFcSpeedSeek.setMax(100);
        mFcSpeedSeek.setProgress(speedToSeekProgress(mSpeedMps));
        if (Build.VERSION.SDK_INT >= 21) {
            mFcSpeedSeek.setProgressTintList(ColorStateList.valueOf(COL_CYAN));
            mFcSpeedSeek.setThumbTintList(ColorStateList.valueOf(COL_CYAN));
            mFcSpeedSeek.setProgressBackgroundTintList(ColorStateList.valueOf(0x663A4D6B));
        }
        mFcSpeedSeek.setOnSeekBarChangeListener(new SpeedSeekListener(this));
        spdBar.addView(mFcSpeedSeek, new LinearLayout.LayoutParams(dp(150), ViewGroup.LayoutParams.WRAP_CONTENT));

        mFcSpeedVal = new TextView(act);
        mFcSpeedVal.setText(String.valueOf(Math.round(mSpeedMps)));
        mFcSpeedVal.setTextColor(COL_CYAN);
        mFcSpeedVal.setTextSize(TypedValue.COMPLEX_UNIT_SP, 11.5f);
        mFcSpeedVal.setTypeface(Typeface.MONOSPACE, Typeface.BOLD);
        mFcSpeedVal.setPadding(dp(6), 0, dp(2), 0);
        spdBar.addView(mFcSpeedVal);

        FrameLayout.LayoutParams sLp = new FrameLayout.LayoutParams(
            ViewGroup.LayoutParams.WRAP_CONTENT, ViewGroup.LayoutParams.WRAP_CONTENT);
        sLp.gravity = Gravity.TOP | Gravity.CENTER_HORIZONTAL;
        sLp.topMargin = dp(12);
        mFreeCamLayer.addView(spdBar, sLp);

        // 4. Top-right minimal vector icon actions: Freeze/Resume (|| / >) & Exit (X)
        LinearLayout topRight = new LinearLayout(act);
        topRight.setOrientation(LinearLayout.HORIZONTAL);
        topRight.setGravity(Gravity.CENTER_VERTICAL);
        mFcTopRight = topRight;

        int iconSz = dp(38);
        mFcFreezeBtn = new SymbolCircleView(act, SymbolCircleView.GLYPH_PAUSE, COL_CYAN, mDensity);
        mFcFreezeBtn.setLayoutParams(new LinearLayout.LayoutParams(iconSz, iconSz));
        mFcFreezeBtn.setOnClickListener(new PanelActionClick(this, 1));
        topRight.addView(mFcFreezeBtn);

        View trGap = new View(act);
        topRight.addView(trGap, new LinearLayout.LayoutParams(dp(10), 1));

        SymbolCircleView btnExit = new SymbolCircleView(act, SymbolCircleView.GLYPH_CLOSE, COL_RED, mDensity);
        btnExit.setLayoutParams(new LinearLayout.LayoutParams(iconSz, iconSz));
        btnExit.setOnClickListener(new PanelActionClick(this, 4));
        topRight.addView(btnExit);

        FrameLayout.LayoutParams trLp = new FrameLayout.LayoutParams(
            ViewGroup.LayoutParams.WRAP_CONTENT, ViewGroup.LayoutParams.WRAP_CONTENT);
        trLp.gravity = Gravity.TOP | Gravity.END;
        trLp.topMargin = dp(12);
        trLp.rightMargin = dp(18);
        mFreeCamLayer.addView(topRight, trLp);
    }

    private void updateTabStyles() {
        for (int i = 0; i < mTabViews.size(); ++i) {
            TextView tv = mTabViews.get(i);
            int cat = ((Integer) tv.getTag()).intValue();
            boolean sel = (cat == mSelectedCat);
            if (cat == CAT_PRESETS) {
                tv.setTextColor(sel ? 0xFFFFD580 : COL_AMBER);
                tv.setBackground(roundRect(sel ? 0xCC331D08 : COL_SURFACE, sel ? COL_AMBER : COL_BORDER, 1, 7));
            } else {
                tv.setTextColor(sel ? COL_CYAN : COL_TEXT_SEC);
                tv.setBackground(roundRect(sel ? COL_CYAN_BG : COL_SURFACE, sel ? COL_CYAN : COL_BORDER, 1, 7));
            }
        }
    }

    private TextView makeCompactBtn(Activity act, String label, int textColor, int bgColor, View.OnClickListener l) {
        TextView tv = new TextView(act);
        tv.setText(label);
        tv.setTextColor(textColor);
        tv.setTextSize(TypedValue.COMPLEX_UNIT_SP, 10.5f);
        tv.setTypeface(Typeface.DEFAULT_BOLD);
        tv.setBackground(roundRect(bgColor, textColor, 1, 6));
        tv.setPadding(dp(8), dp(4), dp(8), dp(4));
        tv.setOnClickListener(l);
        return tv;
    }

    private void addHSp(Activity act, LinearLayout parent, int wDp) {
        View sp = new View(act);
        parent.addView(sp, new LinearLayout.LayoutParams(dp(wDp), 1));
    }

    private void buildPresetsTabContent(Activity act) {
        TextView btnNew = new TextView(act);
        btnNew.setText(tr("+ 将当前参数另存为新预设", "+ Save Current as New Preset"));
        btnNew.setGravity(Gravity.CENTER);
        btnNew.setTextColor(COL_GREEN);
        btnNew.setTextSize(TypedValue.COMPLEX_UNIT_SP, 12f);
        btnNew.setTypeface(Typeface.DEFAULT_BOLD);
        btnNew.setBackground(roundRect(COL_GREEN_BG, COL_GREEN, 1, 9));
        btnNew.setPadding(dp(10), dp(8), dp(10), dp(8));
        btnNew.setOnClickListener(new PresetBtnClick(this, 1, null, -1));
        LinearLayout.LayoutParams newLp = new LinearLayout.LayoutParams(
            ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT);
        newLp.bottomMargin = dp(8);
        mParamsContainer.addView(btnNew, newLp);

        TextView secUser = new TextView(act);
        secUser.setText(tr(
            "我的预设 (" + mUserPresets.size() + ") · 与 APP 实时同步",
            "My Presets (" + mUserPresets.size() + ") · Synced with App"));
        secUser.setTextColor(COL_CYAN);
        secUser.setTextSize(TypedValue.COMPLEX_UNIT_SP, 11.5f);
        secUser.setTypeface(Typeface.DEFAULT_BOLD);
        LinearLayout.LayoutParams suLp = new LinearLayout.LayoutParams(
            ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT);
        suLp.bottomMargin = dp(5);
        mParamsContainer.addView(secUser, suLp);

        if (mUserPresets.isEmpty()) {
            TextView empty = new TextView(act);
            empty.setText(tr("暂无自定义预设", "No custom presets yet"));
            empty.setTextColor(COL_TEXT_SEC);
            empty.setTextSize(TypedValue.COMPLEX_UNIT_SP, 11f);
            empty.setPadding(dp(4), dp(4), dp(4), dp(8));
            mParamsContainer.addView(empty);
        } else {
            for (int i = 0; i < mUserPresets.size(); ++i) {
                UserPresetStore.UserPreset p = mUserPresets.get(i);
                boolean active = p.id != null && p.id.equals(mActivePresetId);

                LinearLayout card = new LinearLayout(act);
                card.setOrientation(LinearLayout.VERTICAL);
                card.setBackground(roundRect(active ? 0xDD102B40 : COL_SURFACE, active ? COL_CYAN : 0xFF1D2940, 1, 8));
                card.setPadding(dp(8), dp(7), dp(8), dp(7));
                LinearLayout.LayoutParams cLp = new LinearLayout.LayoutParams(
                    ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT);
                cLp.bottomMargin = dp(5);

                TextView tvName = new TextView(act);
                tvName.setText((active ? "\u2605 " : "") + p.name);
                tvName.setTextColor(active ? Color.WHITE : COL_TEXT_PRI);
                tvName.setTextSize(TypedValue.COMPLEX_UNIT_SP, 12.5f);
                tvName.setTypeface(Typeface.DEFAULT_BOLD);
                card.addView(tvName);

                TextView tvSum = new TextView(act);
                tvSum.setText(p.summaryText(mIsEn));
                tvSum.setTextColor(COL_TEXT_SEC);
                tvSum.setTextSize(TypedValue.COMPLEX_UNIT_SP, 10f);
                LinearLayout.LayoutParams smLp = new LinearLayout.LayoutParams(
                    ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT);
                smLp.topMargin = dp(1);
                card.addView(tvSum, smLp);

                HorizontalScrollView actScroll = new HorizontalScrollView(act);
                actScroll.setHorizontalScrollBarEnabled(false);
                LinearLayout actRow = new LinearLayout(act);
                actRow.setOrientation(LinearLayout.HORIZONTAL);
                actRow.addView(makeCompactBtn(act, tr("应用", "Apply"), COL_CYAN, COL_CYAN_BG,
                    new PresetBtnClick(this, 2, p.id, -1)));
                addHSp(act, actRow, 5);
                actRow.addView(makeCompactBtn(act, tr("覆盖", "Save"), COL_GREEN, COL_GREEN_BG,
                    new PresetBtnClick(this, 3, p.id, -1)));
                addHSp(act, actRow, 5);
                actRow.addView(makeCompactBtn(act, tr("改名", "Rename"), COL_TEXT_PRI, COL_SURFACE_ALT,
                    new PresetBtnClick(this, 4, p.id, -1)));
                addHSp(act, actRow, 5);
                actRow.addView(makeCompactBtn(act, tr("删除", "Del"), COL_RED, 0xCC331418,
                    new PresetBtnClick(this, 5, p.id, -1)));
                actScroll.addView(actRow);

                LinearLayout.LayoutParams aLp = new LinearLayout.LayoutParams(
                    ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT);
                aLp.topMargin = dp(6);
                card.addView(actScroll, aLp);

                mParamsContainer.addView(card, cLp);
            }
        }

        TextView secSys = new TextView(act);
        secSys.setText(tr("系统预设", "Built-in Presets"));
        secSys.setTextColor(COL_AMBER);
        secSys.setTextSize(TypedValue.COMPLEX_UNIT_SP, 11.5f);
        secSys.setTypeface(Typeface.DEFAULT_BOLD);
        LinearLayout.LayoutParams ssLp = new LinearLayout.LayoutParams(
            ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT);
        ssLp.topMargin = dp(6);
        ssLp.bottomMargin = dp(5);
        mParamsContainer.addView(secSys, ssLp);

        for (int i = 0; i < mBuiltins.length; ++i) {
            UserPresetStore.BuiltinPreset bp = mBuiltins[i];
            LinearLayout card = new LinearLayout(act);
            card.setOrientation(LinearLayout.VERTICAL);
            card.setBackground(roundRect(COL_SURFACE, 0xFF1D2940, 1, 8));
            card.setPadding(dp(8), dp(7), dp(8), dp(7));
            LinearLayout.LayoutParams cLp = new LinearLayout.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT);
            cLp.bottomMargin = dp(5);

            TextView tvName = new TextView(act);
            tvName.setText(bp.getName(mIsEn));
            tvName.setTextColor(bp.accentColor);
            tvName.setTextSize(TypedValue.COMPLEX_UNIT_SP, 12.5f);
            tvName.setTypeface(Typeface.DEFAULT_BOLD);
            card.addView(tvName);

            TextView tvSum = new TextView(act);
            tvSum.setText(bp.summaryText(mIsEn));
            tvSum.setTextColor(COL_TEXT_SEC);
            tvSum.setTextSize(TypedValue.COMPLEX_UNIT_SP, 10f);
            card.addView(tvSum);

            LinearLayout actRow = new LinearLayout(act);
            actRow.setOrientation(LinearLayout.HORIZONTAL);
            actRow.addView(makeCompactBtn(act, tr("应用", "Apply"), bp.accentColor, COL_SURFACE_ALT,
                new PresetBtnClick(this, 6, null, i)));
            addHSp(act, actRow, 6);
            actRow.addView(makeCompactBtn(act, tr("复制为我的", "Copy"), COL_CYAN, COL_CYAN_BG,
                new PresetBtnClick(this, 7, null, i)));
            LinearLayout.LayoutParams aLp = new LinearLayout.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT);
            aLp.topMargin = dp(6);
            card.addView(actRow, aLp);

            mParamsContainer.addView(card, cLp);
        }
    }

    private void applyUserPresetInternal(String presetId) {
        UserPresetStore.UserPreset p = findUserPreset(presetId);
        if (p == null) return;
        System.arraycopy(p.engineVals, 0, mVals, 0, Math.min(p.engineVals.length, mVals.length));
        mVals[68] = 1; // Keep floating overlay active while editing in-game
        mActivePresetId = p.id;
        RaceTweaksHook.applyOverlayPreset(mVals, mActivePresetId);
        rebuildCategoryRows();
        refreshQuickButtons();
        showToast(tr("已应用预设「" + p.name + "」", "Applied \"" + p.name + "\""));
    }

    private void applyBuiltinPresetInternal(int idx) {
        if (idx < 0 || idx >= mBuiltins.length) return;
        UserPresetStore.BuiltinPreset bp = mBuiltins[idx];
        System.arraycopy(bp.engineVals, 0, mVals, 0, Math.min(bp.engineVals.length, mVals.length));
        mVals[68] = 1; // Keep floating overlay active while editing in-game
        mActivePresetId = "";
        RaceTweaksHook.applyOverlayPreset(mVals, "");
        rebuildCategoryRows();
        refreshQuickButtons();
        showToast(tr("已应用系统预设「" + bp.name + "」", "Applied \"" + bp.nameEn + "\""));
    }

    private void showCreatePresetDialog(UserPresetStore.BuiltinPreset copyBuiltin) {
        Activity act = mActRef.get();
        if (act == null || act.isFinishing() || act.isDestroyed()) return;

        LinearLayout box = new LinearLayout(act);
        box.setOrientation(LinearLayout.VERTICAL);
        box.setPadding(dp(16), dp(10), dp(16), dp(6));

        EditText et = new EditText(act);
        et.setSingleLine(true);
        et.setTextColor(Color.WHITE);
        et.setTextSize(TypedValue.COMPLEX_UNIT_SP, 15f);
        String defName = (copyBuiltin != null)
            ? UserPresetStore.makeUniqueCopyName(mUserPresets, copyBuiltin.getName(mIsEn), mIsEn)
            : (tr("我的配置 ", "My Preset ") + (mUserPresets.size() + 1));
        et.setText(defName);
        et.selectAll();
        box.addView(et);

        AlertDialog.Builder b = new AlertDialog.Builder(act, android.R.style.Theme_DeviceDefault_Dialog_Alert);
        b.setTitle(copyBuiltin != null
            ? tr("复制系统预设", "Copy Built-in Preset")
            : tr("另存当前参数为预设", "Save Current as Preset"));
        b.setView(box);
        b.setPositiveButton(tr("保存", "Save"), new CreatePresetOk(this, et, copyBuiltin));
        b.setNegativeButton(tr("取消", "Cancel"), null);
        AlertDialog dlg = b.create();
        if (dlg.getWindow() != null) {
            dlg.getWindow().setSoftInputMode(WindowManager.LayoutParams.SOFT_INPUT_STATE_ALWAYS_VISIBLE);
        }
        dlg.show();
        et.requestFocus();
    }

    private void confirmOverwritePresetDialog(String presetId) {
        Activity act = mActRef.get();
        UserPresetStore.UserPreset p = findUserPreset(presetId);
        if (act == null || p == null || act.isFinishing() || act.isDestroyed()) return;

        AlertDialog.Builder b = new AlertDialog.Builder(act, android.R.style.Theme_DeviceDefault_Dialog_Alert);
        b.setTitle(tr("覆盖保存预设", "Overwrite Preset"));
        b.setMessage(tr(
            "确定用当前悬浮窗的参数覆盖「" + p.name + "」吗？",
            "Overwrite \"" + p.name + "\" with current settings?"));
        b.setPositiveButton(tr("覆盖", "Overwrite"), new OverwritePresetOk(this, presetId));
        b.setNegativeButton(tr("取消", "Cancel"), null);
        b.show();
    }

    private void showRenamePresetDialog(String presetId) {
        Activity act = mActRef.get();
        UserPresetStore.UserPreset p = findUserPreset(presetId);
        if (act == null || p == null || act.isFinishing() || act.isDestroyed()) return;

        LinearLayout box = new LinearLayout(act);
        box.setOrientation(LinearLayout.VERTICAL);
        box.setPadding(dp(16), dp(10), dp(16), dp(6));

        EditText et = new EditText(act);
        et.setSingleLine(true);
        et.setText(p.name);
        et.selectAll();
        et.setTextColor(Color.WHITE);
        et.setTextSize(TypedValue.COMPLEX_UNIT_SP, 15f);
        box.addView(et);

        AlertDialog.Builder b = new AlertDialog.Builder(act, android.R.style.Theme_DeviceDefault_Dialog_Alert);
        b.setTitle(tr("重命名预设", "Rename Preset"));
        b.setView(box);
        b.setPositiveButton(tr("确定", "OK"), new RenamePresetOk(this, presetId, et));
        b.setNegativeButton(tr("取消", "Cancel"), null);
        AlertDialog dlg = b.create();
        if (dlg.getWindow() != null) {
            dlg.getWindow().setSoftInputMode(WindowManager.LayoutParams.SOFT_INPUT_STATE_ALWAYS_VISIBLE);
        }
        dlg.show();
        et.requestFocus();
    }

    private void confirmDeletePresetDialog(String presetId) {
        Activity act = mActRef.get();
        UserPresetStore.UserPreset p = findUserPreset(presetId);
        if (act == null || p == null || act.isFinishing() || act.isDestroyed()) return;

        AlertDialog.Builder b = new AlertDialog.Builder(act, android.R.style.Theme_DeviceDefault_Dialog_Alert);
        b.setTitle(tr("删除预设", "Delete Preset"));
        b.setMessage(tr(
            "确定删除自定义预设「" + p.name + "」吗？",
            "Delete preset \"" + p.name + "\"?"));
        b.setPositiveButton(tr("删除", "Delete"), new DeletePresetOk(this, presetId));
        b.setNegativeButton(tr("取消", "Cancel"), null);
        b.show();
    }

    private void rebuildCategoryRows() {
        Activity act = mActRef.get();
        if (act == null || mParamsContainer == null) return;
        mParamsContainer.removeAllViews();

        if (mSelectedCat == CAT_PRESETS) {
            buildPresetsTabContent(act);
            return;
        }

        if (mSelectedCat == EngineConfigSchema.CAT_RACE) {
            buildOverlayRaceRows(act);
        }

        if (mSelectedCat == EngineConfigSchema.CAT_CHEAT) {
            boolean onlineLocked = RaceTweaksHook.isInRaceNative() && !RaceTweaksHook.isSinglePlayerAllowedNative();
            TextView notice = new TextView(act);
            notice.setText(onlineLocked
                ? tr("当前为多人联机/线上模式，所有作弊功能已自动禁用",
                     "Multiplayer / online event active — all cheats auto-disabled")
                : tr("仅离线单机模式可用，多人联机与线上杯赛将自动禁用",
                     "Offline Single-Player only — auto-disabled in MP & online events"));
            notice.setTextColor(onlineLocked ? 0xFFFFB4B4 : 0xFFFFD580);
            notice.setTextSize(TypedValue.COMPLEX_UNIT_SP, 10.5f);
            notice.setTypeface(Typeface.DEFAULT_BOLD);
            notice.setBackground(roundRect(onlineLocked ? 0xCC3B1115 : 0xCC331D08, onlineLocked ? COL_RED : COL_AMBER, 1, 7));
            notice.setPadding(dp(8), dp(6), dp(8), dp(6));
            LinearLayout.LayoutParams nLp = new LinearLayout.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT);
            nLp.bottomMargin = dp(6);
            mParamsContainer.addView(notice, nLp);
        }

        for (int i = 0; i < EngineConfigSchema.PARAMS.length; ++i) {
            EngineConfigSchema.ParamDef def = EngineConfigSchema.PARAMS[i];
            if (def.category != mSelectedCat) continue;
            if (def.index == 68) continue;

            LinearLayout row = new LinearLayout(act);
            row.setOrientation(LinearLayout.VERTICAL);
            row.setBackground(roundRect(COL_SURFACE, 0xFF1D2940, 1, 8));
            row.setPadding(dp(8), dp(6), dp(8), dp(6));
            LinearLayout.LayoutParams rLp = new LinearLayout.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT);
            rLp.bottomMargin = dp(5);

            LinearLayout top = new LinearLayout(act);
            top.setOrientation(LinearLayout.HORIZONTAL);
            top.setGravity(Gravity.CENTER_VERTICAL);

            TextView tvTitle = new TextView(act);
            tvTitle.setText(def.getTitle(mIsEn));
            tvTitle.setTextColor(def.requiresRestart ? 0xFFFFB86B : COL_TEXT_PRI);
            tvTitle.setTextSize(TypedValue.COMPLEX_UNIT_SP, 12f);
            tvTitle.setTypeface(Typeface.DEFAULT_BOLD);
            top.addView(tvTitle, new LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 1f));

            if (def.isBool) {
                Switch sw = new Switch(act);
                sw.setChecked(mVals[def.index] != 0);
                if (Build.VERSION.SDK_INT >= 23) {
                    sw.setThumbTintList(makeSwitchThumbTint());
                    sw.setTrackTintList(makeSwitchTrackTint(def.requiresRestart ? 0xFFFF8C2E : COL_CYAN));
                }
                sw.setOnCheckedChangeListener(new OverlayBoolChange(this, def.index));
                top.addView(sw);
                row.addView(top);
            } else {
                TextView pill = new TextView(act);
                pill.setText(EngineConfigSchema.formatParamValue(def, mVals[def.index], mVals, mIsEn));
                pill.setTextColor(COL_CYAN);
                pill.setTextSize(TypedValue.COMPLEX_UNIT_SP, 11f);
                pill.setTypeface(Typeface.MONOSPACE, Typeface.BOLD);
                pill.setBackground(roundRect(COL_CYAN_BG, 0xFF1A4F73, 1, 6));
                pill.setPadding(dp(7), dp(3), dp(7), dp(3));
                top.addView(pill);
                row.addView(top);

                pill.setOnClickListener(new OverlayPillClick(this, def));
                if (def.index == 78) {
                    int curVal = mVals[78];
                    pill.setTextColor(curVal > 0 ? 0xFFFFB066 : COL_TEXT_SEC);
                    pill.setBackground(roundRect(curVal > 0 ? 0xCC33180A : 0xFF132238, curVal > 0 ? 0xFFFF8C2E : 0xFF284266, 1, 6));
                    String[] labels = mIsEn
                        ? new String[]{"All", "Cars Only", "Bikes Only"}
                        : new String[]{"全部", "仅汽车", "仅摩托"};
                    LinearLayout chipRow = new LinearLayout(act);
                    chipRow.setOrientation(LinearLayout.HORIZONTAL);
                    for (int ci = 0; ci < labels.length; ++ci) {
                        boolean sel = (curVal == ci);
                        TextView chip = new TextView(act);
                        chip.setText(labels[ci]);
                        chip.setTextSize(TypedValue.COMPLEX_UNIT_SP, 10.5f);
                        chip.setTypeface(Typeface.DEFAULT_BOLD);
                        chip.setGravity(Gravity.CENTER);
                        chip.setTextColor(sel ? 0xFFFFB066 : COL_TEXT_SEC);
                        chip.setBackground(roundRect(sel ? 0xCC33180A : 0xFF0E1A2B, sel ? 0xFFFF8C2E : 0xFF22344F, 1, 6));
                        chip.setPadding(dp(8), dp(4), dp(8), dp(4));
                        chip.setOnClickListener(new OverlayParamChipClick(this, def, ci));
                        LinearLayout.LayoutParams cLp = new LinearLayout.LayoutParams(
                            0, ViewGroup.LayoutParams.WRAP_CONTENT, 1f);
                        if (ci > 0) cLp.leftMargin = dp(5);
                        chipRow.addView(chip, cLp);
                    }
                    LinearLayout.LayoutParams crLp = new LinearLayout.LayoutParams(
                        ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT);
                    crLp.topMargin = dp(5);
                    row.addView(chipRow, crLp);
                } else {
                    SeekBar sb = new SeekBar(act);
                    int step = Math.max(1, def.step);
                    int maxSteps = Math.max(1, (def.maxVal - def.minVal) / step);
                    int prog = (mVals[def.index] - def.minVal) / step;
                    if (prog < 0) prog = 0;
                    if (prog > maxSteps) prog = maxSteps;
                    sb.setMax(maxSteps);
                    sb.setProgress(prog);
                    if (Build.VERSION.SDK_INT >= 21) {
                        sb.setProgressTintList(ColorStateList.valueOf(COL_CYAN));
                        sb.setThumbTintList(ColorStateList.valueOf(COL_CYAN));
                        sb.setProgressBackgroundTintList(ColorStateList.valueOf(0xFF283A57));
                    }
                    sb.setOnSeekBarChangeListener(new OverlaySeekListener(this, def, pill));
                    LinearLayout.LayoutParams sLp = new LinearLayout.LayoutParams(
                        ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT);
                    sLp.topMargin = dp(2);
                    row.addView(sb, sLp);
                }
            }

            mParamsContainer.addView(row, rLp);
        }
    }

    private void applyOverlayNumericValue(EngineConfigSchema.ParamDef def, int val) {
        if (val < def.minVal) val = def.minVal;
        if (val > def.maxVal) val = def.maxVal;
        if (def.index == 57 && val < mVals[4]) val = mVals[4];
        if (def.index == 4 && mVals[57] < val) mVals[57] = val;
        if (def.index == 0 && mVals[2] > val) mVals[2] = val;
        if (def.index == 2 && mVals[0] < val) mVals[0] = val;
        if (def.index == 12 && mVals[13] < val + 15) mVals[13] = Math.min(500, val + 15);
        if (def.index == 13 && mVals[12] > val - 15) mVals[12] = Math.max(30, val - 15);
        if (def.index == 18 && mVals[20] < val) mVals[20] = val;
        if (def.index == 20 && val < mVals[18]) val = mVals[18];
        mVals[def.index] = val;
        pushValsLive(true);
        if (isDistanceParam(def.index)) notifyRangePreview(def, false);
        rebuildCategoryRows();
    }

    private static boolean isDistanceParam(int idx) {
        switch (idx) {
            case 3: case 4: case 5: case 12: case 13: case 14:
            case 18: case 20: case 21: case 39: case 46: case 57: case 76:
            case 80: case 81:
                return true;
            default:
                return false;
        }
    }

    private static int getRangePrimaryColor(int idx) {
        switch (idx) {
            case 3:  return 0xFF00E5FF;
            case 5:  return 0xFF38BDF8;
            case 4:  return 0xFFFF4D6D;
            case 57: return 0xFFFFB703;
            case 46: return 0xFFA855F7;
            case 12: return 0xFF22C55E;
            case 13: return 0xFFFB923C;
            case 14: return 0xFFF43F5E;
            case 18: return 0xFF84CC16;
            case 20: return 0xFFFACC15;
            case 21: return 0xFF14B8A6;
            case 39: return 0xFFF59E0B;
            case 76: return 0xFFE879F9;
            case 80: return 0xFF60A5FA;
            case 81: return 0xFFFB7185;
            default: return COL_CYAN;
        }
    }

    private void clearRangePreview() {
        sMain.removeCallbacks(mHideRangeBadgeTask);
        if (mRangeBadge != null) mRangeBadge.setVisibility(View.GONE);
        RaceTweaksHook.setRangePreviewFromOverlay(-1, false);
    }

    private void notifyRangePreview(EngineConfigSchema.ParamDef def, boolean dragging) {
        if (def == null || !isDistanceParam(def.index) || mStealthHidden) return;
        RaceTweaksHook.setRangePreviewFromOverlay(def.index, dragging);
        if (mRangeBadge == null || !RaceTweaksHook.isInRaceNative()) return;
        int pCol = getRangePrimaryColor(def.index);
        SpannableStringBuilder sb = new SpannableStringBuilder();
        int s0 = sb.length();
        sb.append("\u25CF ");
        sb.setSpan(new ForegroundColorSpan(pCol), s0, sb.length(), Spanned.SPAN_EXCLUSIVE_EXCLUSIVE);
        sb.append(def.getTitle(mIsEn)).append(" ");
        sb.append(EngineConfigSchema.formatParamValue(def, mVals[def.index], mVals, mIsEn));
        String compLabel = null;
        int compCol = COL_TEXT_SEC;
        switch (def.index) {
            case 3:
                if (mVals[5] > 0 && mVals[5] != mVals[3]) { compLabel = tr("轨道最远 ", "Rail Max ") + mVals[5] + "m"; compCol = 0xFF38BDF8; }
                break;
            case 5:
                if (mVals[5] > 0 && mVals[3] > 0 && mVals[5] != mVals[3]) { compLabel = tr("渲染视距 ", "Horizon ") + mVals[3] + "m"; compCol = 0xFF00E5FF; }
                break;
            case 4:
                if (mVals[56] != 0 && mVals[57] > mVals[4]) { compLabel = tr("渐隐 ", "Fade ") + mVals[57] + "m"; compCol = 0xFFFFB703; }
                break;
            case 57:
                if (mVals[4] > 0 && mVals[4] < mVals[57]) { compLabel = tr("隐形 ", "Min ") + mVals[4] + "m"; compCol = 0xFFFF4D6D; }
                break;
            case 46:
                if (mVals[46] > 0) { compLabel = tr("3倍再降半 ", "3x Tier ") + (mVals[46] * 3) + "m"; compCol = 0xFFC084FC; }
                break;
            case 12:
                compLabel = tr("退回 ", "Demote ") + Math.max(mVals[13], mVals[12] + 15) + "m"; compCol = 0xFFFB923C;
                break;
            case 13:
            case 14:
                compLabel = tr("唤醒 ", "Wake ") + mVals[12] + "m"; compCol = 0xFF22C55E;
                break;
            case 18:
                if (mVals[20] > mVals[18]) { compLabel = "LOD2 " + mVals[20] + "m"; compCol = 0xFFFACC15; }
                break;
            case 20:
                if (mVals[18] > 0 && mVals[18] < mVals[20]) { compLabel = "LOD1 " + mVals[18] + "m"; compCol = 0xFF84CC16; }
                break;
            case 39:
                compLabel = tr("休眠 ", "Sleep ") + (mVals[39] + 17) + "m"; compCol = 0xFFFB923C;
                break;
            case 76:
                if (mVals.length > 80 && mVals[80] > 0) { compLabel = tr("代理合批 ", "Proxy ") + mVals[80] + "m"; compCol = 0xFF60A5FA; }
                break;
            case 80:
                if (mVals.length > 76 && mVals[76] > 0) { compLabel = tr("实例化 ", "Inst ") + mVals[76] + "m"; compCol = 0xFFE879F9; }
                break;
            default:
                break;
        }
        if (compLabel != null) {
            sb.append("   ");
            int cs = sb.length();
            sb.append("\u25CB ").append(compLabel);
            sb.setSpan(new ForegroundColorSpan(compCol), cs, sb.length(), Spanned.SPAN_EXCLUSIVE_EXCLUSIVE);
        }
        boolean lockPlayer = (mVals.length > 79 && mVals[79] != 0);
        boolean isCamRefParam = (def.index == 76 || def.index == 80 || def.index == 81);
        boolean isPlayerCenter = lockPlayer || def.index == 39 || (!mFreeCamActive && !isCamRefParam);
        boolean cinemaOn = (mVals.length > 71 && mVals[71] != 0);
        if (mFreeCamActive || cinemaOn || isCamRefParam) {
            sb.append("  ");
            int ts = sb.length();
            sb.append(isPlayerCenter ? tr("[玩家中心]", "[Player]") : tr("[镜头中心]", "[Camera]"));
            sb.setSpan(new ForegroundColorSpan(isPlayerCenter ? COL_TEXT_SEC : 0xFFD8B4FE),
                       ts, sb.length(), Spanned.SPAN_EXCLUSIVE_EXCLUSIVE);
        }
        mRangeBadge.setText(sb);
        mRangeBadge.setBackground(roundRect(0xCC0B0F17, pCol, 1, 10));
        mRangeBadge.setVisibility(View.VISIBLE);
        sMain.removeCallbacks(mHideRangeBadgeTask);
        if (!dragging) {
            sMain.postDelayed(mHideRangeBadgeTask, 2300L);
        }
    }

    private int getOverlayRaceFieldVal(int fieldId) {
        switch (fieldId) {
            case 0: return mRaceRacers;
            case 1: return mRaceLaps;
            case 2: return mRaceElimMs;
            case 3: return mRaceKnockdown;
            case 4: return mRaceTraffic;
            default: return 0;
        }
    }

    private String formatOverlayRaceField(int fieldId) {
        switch (fieldId) {
            case 0:
                return mRaceRacers > 0
                    ? (mIsEn ? (mRaceRacers + " racers") : (mRaceRacers + " 人"))
                    : tr("默认 (8)", "Def (8)");
            case 1:
                return mRaceLaps > 0
                    ? (mIsEn ? (mRaceLaps == 1 ? "1 lap" : (mRaceLaps + " laps")) : (mRaceLaps + " 圈"))
                    : tr("默认", "Default");
            case 2:
                return EngineConfigSchema.formatElimMs(mRaceElimMs, mIsEn);
            case 3:
                return mRaceKnockdown > 0
                    ? (mIsEn ? String.valueOf(mRaceKnockdown) : (mRaceKnockdown + " 辆"))
                    : tr("默认 (15)", "Def (15)");
            case 4:
                return mRaceTraffic > 0
                    ? (mIsEn ? (mRaceTraffic + " cars") : (mRaceTraffic + " 辆"))
                    : tr("默认 (关)", "Def (Off)");
            default:
                return tr("默认", "Default");
        }
    }

    private void applyOverlayRaceField(int fieldId, int val) {
        if (val < 0) val = 0;
        switch (fieldId) {
            case 0: mRaceRacers = val; break;
            case 1: mRaceLaps = val; break;
            case 2: mRaceElimMs = val; break;
            case 3: mRaceKnockdown = val; break;
            case 4: mRaceTraffic = val; break;
            default: return;
        }
        mRaceTs = System.currentTimeMillis();
        RaceTweaksHook.applyOverlayRaceConfig(mRaceRacers, mRaceLaps, mRaceElimMs, mRaceKnockdown, mRaceTraffic);
        rebuildCategoryRows();
    }

    private void addOverlayRaceRow(Activity act, int fieldId, String title, int[] presetVals, String[] presetLabels) {
        LinearLayout row = new LinearLayout(act);
        row.setOrientation(LinearLayout.VERTICAL);
        row.setBackground(roundRect(COL_SURFACE, 0xFF1D2940, 1, 8));
        row.setPadding(dp(8), dp(6), dp(8), dp(6));
        LinearLayout.LayoutParams rLp = new LinearLayout.LayoutParams(
            ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT);
        rLp.bottomMargin = dp(5);

        LinearLayout top = new LinearLayout(act);
        top.setOrientation(LinearLayout.HORIZONTAL);
        top.setGravity(Gravity.CENTER_VERTICAL);

        TextView tvTitle = new TextView(act);
        tvTitle.setText(title);
        tvTitle.setTextColor(COL_TEXT_PRI);
        tvTitle.setTextSize(TypedValue.COMPLEX_UNIT_SP, 12f);
        tvTitle.setTypeface(Typeface.DEFAULT_BOLD);
        top.addView(tvTitle, new LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 1f));

        int curVal = getOverlayRaceFieldVal(fieldId);
        TextView pill = new TextView(act);
        pill.setText(formatOverlayRaceField(fieldId));
        pill.setTextColor(curVal > 0 ? 0xFFFFB066 : COL_TEXT_SEC);
        pill.setTextSize(TypedValue.COMPLEX_UNIT_SP, 11f);
        pill.setTypeface(Typeface.MONOSPACE, Typeface.BOLD);
        pill.setBackground(roundRect(curVal > 0 ? 0xCC33180A : 0xFF132238, curVal > 0 ? 0xFFFF8C2E : 0xFF284266, 1, 6));
        pill.setPadding(dp(8), dp(3), dp(8), dp(3));
        pill.setOnClickListener(new OverlayRacePillClick(this, fieldId));
        top.addView(pill);
        row.addView(top);

        HorizontalScrollView hsv = new HorizontalScrollView(act);
        hsv.setHorizontalScrollBarEnabled(false);
        LinearLayout chipRow = new LinearLayout(act);
        chipRow.setOrientation(LinearLayout.HORIZONTAL);
        for (int i = 0; i < presetVals.length; ++i) {
            boolean sel = (curVal == presetVals[i]);
            TextView chip = new TextView(act);
            chip.setText(presetLabels[i]);
            chip.setTextSize(TypedValue.COMPLEX_UNIT_SP, 10.5f);
            chip.setTypeface(Typeface.DEFAULT_BOLD);
            chip.setTextColor(sel ? 0xFFFFB066 : COL_TEXT_SEC);
            chip.setBackground(roundRect(sel ? 0xCC33180A : 0xFF0E1A2B, sel ? 0xFFFF8C2E : 0xFF22344F, 1, 6));
            chip.setPadding(dp(8), dp(3), dp(8), dp(3));
            chip.setOnClickListener(new OverlayRaceChipClick(this, fieldId, presetVals[i]));
            LinearLayout.LayoutParams cLp = new LinearLayout.LayoutParams(
                ViewGroup.LayoutParams.WRAP_CONTENT, ViewGroup.LayoutParams.WRAP_CONTENT);
            if (i > 0) cLp.leftMargin = dp(5);
            chipRow.addView(chip, cLp);
        }
        hsv.addView(chipRow);
        LinearLayout.LayoutParams hLp = new LinearLayout.LayoutParams(
            ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT);
        hLp.topMargin = dp(5);
        row.addView(hsv, hLp);

        mParamsContainer.addView(row, rLp);
    }

    private void buildOverlayRaceRows(Activity act) {
        TextView notice = new TextView(act);
        notice.setText(tr(
            "快速比赛参数与主界面 / 长按 Select 弹窗实时互通（下一局或重开生效）",
            "Synced live with companion App & long-press Select popup (applies on race start/restart)"));
        notice.setTextColor(0xFFFFD580);
        notice.setTextSize(TypedValue.COMPLEX_UNIT_SP, 10.5f);
        notice.setTypeface(Typeface.DEFAULT_BOLD);
        notice.setBackground(roundRect(0xCC331D08, COL_AMBER, 1, 7));
        notice.setPadding(dp(8), dp(6), dp(8), dp(6));
        LinearLayout.LayoutParams nLp = new LinearLayout.LayoutParams(
            ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT);
        nLp.bottomMargin = dp(6);
        mParamsContainer.addView(notice, nLp);

        String defLbl = tr("默认", "Def");
        addOverlayRaceRow(act, 0, tr("参赛车手总数", "Total Racers"),
            new int[]{0, 512, 1024, 2048, 4096, 10000},
            new String[]{defLbl, "512", "1024", "2048", "4096", "10K"});
        addOverlayRaceRow(act, 1, tr("比赛圈数", "Race Laps"),
            new int[]{0, 1, 2, 3, 5, 10},
            mIsEn ? new String[]{"Def", "1L", "2L", "3L", "5L", "10L"}
                  : new String[]{"默认", "1圈", "2圈", "3圈", "5圈", "10圈"});
        addOverlayRaceRow(act, 2, tr("淘汰赛间隔时间", "Elimination Interval"),
            new int[]{0, 100, 333, 1000, 5000, 15000},
            new String[]{defLbl, "0.1s", "0.33s", "1s", "5s", "15s"});
        addOverlayRaceRow(act, 3, tr("撞毁模式目标数", "Knockdown Target"),
            new int[]{0, 15, 50, 100, 500, 1000},
            new String[]{defLbl, "15", "50", "100", "500", "1000"});
        addOverlayRaceRow(act, 4, tr("交通车密度", "Traffic Density"),
            new int[]{0, 128, 512, 2048, 4096, 8192},
            new String[]{defLbl, "128", "512", "2048", "4096", "8192"});
    }

    private void showOverlayRaceNumberDialog(int fieldId) {
        Activity act = mActRef.get();
        if (act == null || act.isFinishing() || act.isDestroyed()) return;
        LinearLayout box = new LinearLayout(act);
        box.setOrientation(LinearLayout.VERTICAL);
        box.setPadding(dp(16), dp(10), dp(16), dp(6));

        String title;
        String hintText;
        switch (fieldId) {
            case 0:
                title = tr("参赛车手总数", "Total Racers");
                hintText = tr("输入 0 = 默认（8 人），支持 1 ~ 16384", "Enter 0 = Default (8), supports 1 ~ 16384");
                break;
            case 1:
                title = tr("比赛圈数", "Race Laps");
                hintText = tr("输入 0 = 默认，支持 1 ~ 99 圈", "Enter 0 = Default, supports 1 ~ 99 laps");
                break;
            case 2:
                title = tr("淘汰赛间隔时间（秒）", "Elimination Interval (Sec)");
                hintText = tr("输入 0 = 默认（30s）；支持小数如 0.1、0.333", "Enter 0 = Default (30s); decimals ok e.g. 0.1, 0.333");
                break;
            case 3:
                title = tr("撞毁模式目标数", "Knockdown Target");
                hintText = tr("输入 0 = 默认（15 辆）", "Enter 0 = Default (15)");
                break;
            default:
                title = tr("交通车密度", "Traffic Density");
                hintText = tr("输入 0 = 默认（关闭），支持自定义总数", "Enter 0 = Default (Off), custom traffic total");
                break;
        }

        TextView hint = new TextView(act);
        hint.setText(hintText);
        hint.setTextColor(COL_TEXT_SEC);
        hint.setTextSize(TypedValue.COMPLEX_UNIT_SP, 12f);
        box.addView(hint);

        EditText et = new EditText(act);
        et.setSingleLine(true);
        if (fieldId == 2) {
            et.setKeyListener(android.text.method.DigitsKeyListener.getInstance("0123456789.,，。．"));
            et.setRawInputType(InputType.TYPE_CLASS_NUMBER | InputType.TYPE_NUMBER_FLAG_DECIMAL);
            if (mRaceElimMs > 0) {
                String secStr = String.format(java.util.Locale.US, "%.3f", mRaceElimMs / 1000.0)
                    .replaceAll("0+$", "").replaceAll("\\.$", "");
                et.setText(secStr);
            }
        } else {
            et.setInputType(InputType.TYPE_CLASS_NUMBER);
            int cur = getOverlayRaceFieldVal(fieldId);
            if (cur > 0) et.setText(String.valueOf(cur));
        }
        et.selectAll();
        et.setTextColor(Color.WHITE);
        et.setTypeface(Typeface.MONOSPACE, Typeface.BOLD);
        et.setTextSize(TypedValue.COMPLEX_UNIT_SP, 18f);
        box.addView(et);

        AlertDialog.Builder b = new AlertDialog.Builder(act, android.R.style.Theme_DeviceDefault_Dialog_Alert);
        b.setTitle(title);
        b.setView(box);
        b.setPositiveButton(tr("确定", "OK"), new OverlayRaceNumOk(this, fieldId, et));
        b.setNeutralButton(tr("恢复默认", "Default"), new OverlayRaceNumDefault(this, fieldId));
        b.setNegativeButton(tr("取消", "Cancel"), null);
        AlertDialog dlg = b.create();
        if (dlg.getWindow() != null) {
            dlg.getWindow().setSoftInputMode(WindowManager.LayoutParams.SOFT_INPUT_STATE_ALWAYS_VISIBLE);
        }
        dlg.show();
        et.requestFocus();
    }

    private void showOverlayParamNumberDialog(EngineConfigSchema.ParamDef def) {
        if (def.index == 78) {
            applyOverlayNumericValue(def, (mVals[78] + 1) % 3);
            return;
        }
        Activity act = mActRef.get();
        if (act == null || act.isFinishing() || act.isDestroyed()) return;
        LinearLayout box = new LinearLayout(act);
        box.setOrientation(LinearLayout.VERTICAL);
        box.setPadding(dp(16), dp(10), dp(16), dp(6));

        TextView hint = new TextView(act);
        String unit = def.getUnit(mIsEn);
        String unitSuffix = unit.isEmpty() ? "" : (" " + unit);
        if (def.index == 62) {
            hint.setText(tr(
                "有效范围：50 ~ 500 %，输入 505 = ∞（完全不限速）（默认 100）",
                "Valid range: 50 ~ 500 %, enter 505 = ∞ (Unlimited) (Default 100)"));
        } else {
            hint.setText(tr(
                "有效范围：" + def.minVal + " ~ " + def.maxVal + unitSuffix + "（默认 " + def.defVal + "）",
                "Valid range: " + def.minVal + " ~ " + def.maxVal + unitSuffix + " (Default " + def.defVal + ")"));
        }
        hint.setTextColor(COL_TEXT_SEC);
        hint.setTextSize(TypedValue.COMPLEX_UNIT_SP, 12f);
        box.addView(hint);

        EditText et = new EditText(act);
        et.setSingleLine(true);
        et.setInputType(InputType.TYPE_CLASS_NUMBER);
        et.setText(String.valueOf(mVals[def.index]));
        et.selectAll();
        et.setTextColor(Color.WHITE);
        et.setTypeface(Typeface.MONOSPACE, Typeface.BOLD);
        et.setTextSize(TypedValue.COMPLEX_UNIT_SP, 18f);
        box.addView(et);

        AlertDialog.Builder b = new AlertDialog.Builder(act, android.R.style.Theme_DeviceDefault_Dialog_Alert);
        b.setTitle(def.getTitle(mIsEn));
        b.setView(box);
        b.setPositiveButton(tr("确定", "OK"), new OverlayNumOk(this, def, et));
        b.setNeutralButton(tr("恢复默认", "Default"), new OverlayNumDefault(this, def));
        b.setNegativeButton(tr("取消", "Cancel"), null);
        AlertDialog dlg = b.create();
        if (dlg.getWindow() != null) {
            dlg.getWindow().setSoftInputMode(WindowManager.LayoutParams.SOFT_INPUT_STATE_ALWAYS_VISIBLE);
        }
        dlg.show();
        et.requestFocus();
    }

    private void saveConfigInternal() {
        pushValsLive(true);
        if (mRaceTs > 0L) {
            RaceTweaksHook.applyOverlayRaceConfig(mRaceRacers, mRaceLaps, mRaceElimMs, mRaceKnockdown, mRaceTraffic);
        }
        String updatedPresetName = null;
        UserPresetStore.UserPreset activeP = findUserPreset(mActivePresetId);
        if (activeP != null) {
            System.arraycopy(mVals, 0, activeP.engineVals, 0,
                Math.min(mVals.length, activeP.engineVals.length));
            activeP.raceRacers    = mRaceRacers;
            activeP.raceLaps      = mRaceLaps;
            activeP.raceElimMs    = mRaceElimMs;
            activeP.raceKnockdown = mRaceKnockdown;
            activeP.raceTraffic   = mRaceTraffic;
            activeP.updatedAt     = System.currentTimeMillis();
            savePresetsToBridge(true);
            if (mPanelOpen && mSelectedCat == CAT_PRESETS && mParamsContainer != null) {
                rebuildCategoryRows();
            }
            updatedPresetName = activeP.name;
        }
        if (updatedPresetName != null && !updatedPresetName.isEmpty()) {
            showToast(tr(
                "配置已保存，并已更新当前预设「" + updatedPresetName + "」",
                "Settings saved & updated preset \"" + updatedPresetName + "\""));
        } else {
            showToast(tr("配置已保存", "Settings saved"));
        }
    }

    private void confirmRestartGameInternal() {
        Activity act = mActRef.get();
        if (act == null || act.isFinishing() || act.isDestroyed()) return;
        AlertDialog.Builder b = new AlertDialog.Builder(act, android.R.style.Theme_DeviceDefault_Dialog_Alert);
        b.setTitle(tr("重启游戏", "Restart Game"));
        b.setMessage(tr(
            "确定立即强退并重新启动游戏吗？当前比赛进度将不会保留。",
            "Force-stop and relaunch Asphalt 8++ now? Current race progress will be lost."));
        b.setPositiveButton(tr("立即重启", "Restart"), new RestartGameConfirmOk(this));
        b.setNegativeButton(tr("取消", "Cancel"), null);
        b.show();
    }

    private void performRestartGameInternal() {
        clearRangePreview();
        mPanelOpen = false;
        mFreeCamActive = false;
        mTimeFrozen = false;
        mMoveFwd = mMoveRight = mMoveUp = 0f;
        applyVisibilityStates();
        showToast(tr("正在重启游戏...", "Restarting game..."));
        RaceTweaksHook.requestRestartGameFromOverlay(mVals);
    }

    private void toggleStealthHiddenInternal() {
        mStealthHidden = !mStealthHidden;
        if (mStealthHidden) {
            mPanelOpen = false;
            clearRangePreview();
        }
        applyVisibilityStates();
    }

    private boolean isOnlineRestrictedRace() {
        return RaceTweaksHook.isInRaceNative() && !RaceTweaksHook.isSinglePlayerAllowedNative();
    }

    private void toggleCinemaModeInternal(boolean enable) {
        if (enable && isOnlineRestrictedRace()) {
            showToast(tr("多人联机/线上模式已自动禁用", "Auto-disabled in Multiplayer / online events"));
            return;
        }
        if (enable) {
            mPreCinemaAutopilot = mVals[69];
            mPreCinemaHideHud   = mVals[70];
            mRestoreApOnCinemaExit  = (mVals[69] == 0);
            mRestoreHudOnCinemaExit = (mVals[70] == 0);
            mVals[71] = 1;
            mVals[69] = 1;
            mVals[70] = 1;
        } else {
            mVals[71] = 0;
            if (mRestoreApOnCinemaExit) {
                mVals[69] = mPreCinemaAutopilot;
                mRestoreApOnCinemaExit = false;
            }
            if (mRestoreHudOnCinemaExit) {
                mVals[70] = mPreCinemaHideHud;
                mRestoreHudOnCinemaExit = false;
            }
        }
        pushValsLive(true);
        if (mPanelOpen) {
            rebuildCategoryRows();
        }
        refreshQuickButtons();
    }

    private void setPanelOpenInternal(boolean open) {
        mPanelOpen = open;
        if (open) {
            mTimeFrozen = RaceTweaksHook.isTimeFrozenNative();
            mFreeCamActive = RaceTweaksHook.isFreeCamEnabledNative();
            RaceTweaksHook.refreshOverlayFromBridgeAsync();
            rebuildCategoryRows();
        }
        applyVisibilityStates();
    }

    private void toggleTimeFreezeInternal() {
        if (!mTimeFrozen && isOnlineRestrictedRace()) {
            showToast(tr("多人联机/线上模式已自动禁用", "Auto-disabled in Multiplayer / online events"));
            return;
        }
        mTimeFrozen = !mTimeFrozen;
        RaceTweaksHook.setTimeFrozenFromOverlay(mTimeFrozen);
        refreshQuickButtons();
    }

    private void toggleFreeCamInternal() {
        if (mFreeCamActive) {
            disableFreeCamInternal();
        } else {
            if (isOnlineRestrictedRace()) {
                showToast(tr("多人联机/线上模式已自动禁用", "Auto-disabled in Multiplayer / online events"));
                return;
            }
            if (RaceTweaksHook.isGamePausedNative()) {
                showToast(tr("游戏当前已暂停，请先继续比赛再开启自由视角", "Game is paused — resume the race first"));
                return;
            }
            mWasFrozenBeforeFreeCam = mTimeFrozen;
            if (!mTimeFrozen) {
                mTimeFrozen = true;
                RaceTweaksHook.setTimeFrozenFromOverlay(true);
            }
            mFreeCamActive = true;
            mPanelOpen = false;
            mMoveFwd = mMoveRight = mMoveUp = 0f;
            if (mFcSpeedSeek != null) mFcSpeedSeek.setProgress(speedToSeekProgress(mSpeedMps));
            if (mFcSpeedVal != null) mFcSpeedVal.setText(String.valueOf(Math.round(mSpeedMps)));
            RaceTweaksHook.setFreeCamSpeedFromOverlay(mSpeedMps);
            RaceTweaksHook.setFreeCamMoveFromOverlay(0f, 0f, 0f);
            RaceTweaksHook.setFreeCamEnabledFromOverlay(true);
            applyVisibilityStates();
        }
    }

    private void disableFreeCamInternal() {
        boolean wasActive = mFreeCamActive;
        mFreeCamActive = false;
        mMoveFwd = mMoveRight = mMoveUp = 0f;
        if (mTouchLayer != null) mTouchLayer.resetPointers();
        RaceTweaksHook.setFreeCamMoveFromOverlay(0f, 0f, 0f);
        RaceTweaksHook.setFreeCamEnabledFromOverlay(false);
        if (wasActive && !mWasFrozenBeforeFreeCam && mTimeFrozen) {
            mTimeFrozen = false;
            RaceTweaksHook.setTimeFrozenFromOverlay(false);
        }
        applyVisibilityStates();
    }

    private void applyVisibilityStates() {
        if (mBall != null) {
            mBall.setStealth(mStealthHidden);
        }
        if (mPanel != null) {
            mPanel.setVisibility((mPanelOpen && !mStealthHidden) ? View.VISIBLE : View.GONE);
        }
        if (mFreeCamLayer != null) {
            mFreeCamLayer.setVisibility(mFreeCamActive ? View.VISIBLE : View.GONE);
            if (mTouchLayer != null) mTouchLayer.setStealth(mStealthHidden);
            int hudVis = mStealthHidden ? View.GONE : View.VISIBLE;
            if (mFcVertBox != null) mFcVertBox.setVisibility(hudVis);
            if (mFcSpdBar != null) mFcSpdBar.setVisibility(hudVis);
            if (mFcTopRight != null) mFcTopRight.setVisibility(hudVis);
        }
        refreshQuickButtons();
    }

    private void refreshQuickButtons() {
        boolean cinemaOn = (mVals.length > 71 && mVals[71] != 0);
        if (mBall != null) {
            int ring = mFreeCamActive ? COL_PURPLE
                     : (cinemaOn ? 0xFFFF5E1A : (mTimeFrozen ? COL_AMBER : COL_CYAN));
            mBall.setRingColor(ring);
        }
        if (mPanelFreezeBtn != null) {
            if (mTimeFrozen) {
                mPanelFreezeBtn.setText(tr("恢复", "Resume"));
                mPanelFreezeBtn.setTextColor(0xFFFFD580);
                mPanelFreezeBtn.setBackground(roundRect(0xCC331D08, COL_AMBER, 1, 8));
                mPanelFreezeBtn.setCompoundDrawables(
                    makeSymbolDrawable(false, 0xFFFFD580, dp(11)), null, null, null);
                mPanelFreezeBtn.setCompoundDrawablePadding(dp(4));
            } else {
                mPanelFreezeBtn.setText(tr("时停", "Freeze"));
                mPanelFreezeBtn.setTextColor(COL_CYAN);
                mPanelFreezeBtn.setBackground(roundRect(COL_CYAN_BG, COL_CYAN, 1, 8));
                mPanelFreezeBtn.setCompoundDrawables(
                    makeSymbolDrawable(true, COL_CYAN, dp(11)), null, null, null);
                mPanelFreezeBtn.setCompoundDrawablePadding(dp(4));
            }
        }
        if (mPanelFreeCamBtn != null) {
            if (mFreeCamActive) {
                mPanelFreeCamBtn.setText(tr("退自由", "Exit FC"));
                mPanelFreeCamBtn.setTextColor(0xFFE9D5FF);
                mPanelFreeCamBtn.setBackground(roundRect(0xCC2E1065, COL_PURPLE, 1, 8));
            } else {
                mPanelFreeCamBtn.setText(tr("自由视角", "FreeCam"));
                mPanelFreeCamBtn.setTextColor(COL_GREEN);
                mPanelFreeCamBtn.setBackground(roundRect(COL_GREEN_BG, COL_GREEN, 1, 8));
            }
        }
        if (mPanelCinemaBtn != null) {
            if (cinemaOn) {
                mPanelCinemaBtn.setText(tr("退电影", "Exit Cin"));
                mPanelCinemaBtn.setTextColor(0xFFFFD580);
                mPanelCinemaBtn.setBackground(roundRect(0xCC3D1C08, 0xFFFF5E1A, 1, 8));
            } else {
                mPanelCinemaBtn.setText(tr("电影模式", "Cinema"));
                mPanelCinemaBtn.setTextColor(COL_AMBER);
                mPanelCinemaBtn.setBackground(roundRect(0xCC2B1D08, COL_AMBER, 1, 8));
            }
        }
        if (mFcFreezeBtn != null) {
            int col = mTimeFrozen ? COL_AMBER : COL_CYAN;
            int glyph = mTimeFrozen ? SymbolCircleView.GLYPH_PLAY : SymbolCircleView.GLYPH_PAUSE;
            mFcFreezeBtn.setState(glyph, col);
        }
    }
}
