package com.a8pp.racetweaks;

import android.app.Activity;
import android.app.AlertDialog;
import android.content.BroadcastReceiver;
import android.content.Context;
import android.content.DialogInterface;
import android.content.Intent;
import android.content.IntentFilter;
import android.graphics.Color;
import android.graphics.Typeface;
import android.os.Build;
import android.os.Bundle;
import android.os.Handler;
import android.os.HandlerThread;
import android.os.Looper;
import android.os.Process;
import android.text.InputType;
import android.util.Log;
import android.view.KeyEvent;
import android.view.WindowManager;
import android.widget.EditText;
import android.widget.LinearLayout;
import android.widget.TextView;

import org.json.JSONObject;

import java.io.ByteArrayOutputStream;
import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.lang.ref.WeakReference;
import java.util.Locale;

import de.robv.android.xposed.IXposedHookLoadPackage;
import de.robv.android.xposed.IXposedHookZygoteInit;
import de.robv.android.xposed.XC_MethodHook;
import de.robv.android.xposed.XSharedPreferences;
import de.robv.android.xposed.XposedBridge;
import de.robv.android.xposed.callbacks.XC_LoadPackage;

public final class RaceTweaksHook implements IXposedHookZygoteInit, IXposedHookLoadPackage {
    private static final String TAG = "A8PP_MOD";
    private static final String TARGET_PKG = EngineConfigSchema.TARGET_PKG;
    private static final int PARAM_ELIM_SEC = 2;

    private static String sModulePath;
    private static volatile boolean sNativeLoaded = false;
    private static volatile boolean sEngineHooked = false;
    private static volatile boolean sReceiversRegistered = false;
    private static volatile boolean sOverlayEnabled = false;
    private static volatile boolean sUiIsEn = false;
    private static XSharedPreferences sXPrefs = null;
    private static WeakReference<Activity> sCurrentActivity = new WeakReference<>(null);
    private static volatile Context sAppContext = null;
    private static WeakReference<AlertDialog> sActiveDialog = new WeakReference<>(null);
    private static String sConfigDir = EngineConfigSchema.GAME_CFG_DIR;

    // Background worker for non-blocking ContentProvider sync back to companion App
    private static Handler sBridgeHandler = null;
    private static Runnable sPendingEngineSync = null;

    private static native void nativeInit(String configDir);
    private static native void nativeSetConfigDir(String configDir);
    private static native void nativeApplyEngineConfig(int[] values);
    private static native void nativeApplyEngineConfigAndSave(int[] values);
    private static native void nativeApplyRaceConfig(long guiTs, int racers, int laps, int elimMs, int knockdown, int traffic);
    private static native void nativeOnLibraryLoaded();
    private static native void nativeOnNumberEntered(long sessionId, int paramId, long value);
    private static native boolean nativeIsPopupOpen();
    private static native void nativeRequestClosePopup();
    private static native void nativeSetTimeFrozen(boolean frozen);
    private static native void nativeSetStealthHideHud(boolean hidden);
    private static native boolean nativeIsTimeFrozen();
    private static native void nativeSetFreeCamEnabled(boolean enabled);
    private static native boolean nativeIsFreeCamEnabled();
    private static native void nativeSetFreeCamMove(float fwd, float right, float up);
    private static native void nativeAddFreeCamLook(float dyaw, float dpitch);
    private static native void nativeSetFreeCamSpeed(float speedMps);
    private static native void nativeSetRangePreview(int paramIndex, boolean dragging);
    private static native void nativeSetUiLang(boolean isEn);
    private static native boolean nativeIsInRace();
    private static native boolean nativeIsGamePaused();
    private static native boolean nativeIsSinglePlayerAllowed();

    private static synchronized Handler getBridgeHandler() {
        if (sBridgeHandler == null) {
            HandlerThread ht = new HandlerThread("A8ppBridgeSync");
            ht.start();
            sBridgeHandler = new Handler(ht.getLooper());
        }
        return sBridgeHandler;
    }

    private static Context getBridgeContext() {
        Context ctx = sAppContext;
        if (ctx != null) return ctx;
        Activity act = sCurrentActivity.get();
        if (act != null) {
            ctx = act.getApplicationContext();
            if (ctx != null) {
                sAppContext = ctx;
                return ctx;
            }
            return act;
        }
        try {
            ctx = (Context) Class.forName("android.app.ActivityThread").getMethod("currentApplication").invoke(null);
            if (ctx != null) sAppContext = ctx;
            return ctx;
        } catch (Throwable ignored) {
            return null;
        }
    }

    private static final class OverlayPresetFileData {
        final long ts;
        final String activePresetId;
        final String userPresetsJson;
        OverlayPresetFileData(long ts, String activePresetId, String userPresetsJson) {
            this.ts = ts;
            this.activePresetId = activePresetId;
            this.userPresetsJson = userPresetsJson;
        }
    }

    private static void writeOverlayPresetsFile(String userPresetsJson, String activePresetId, long ts) {
        try {
            File dir = new File(sConfigDir);
            if (!dir.exists()) dir.mkdirs();
            File tmp = new File(dir, "a8pp_presets_overlay.json.tmp");
            File dst = new File(dir, "a8pp_presets_overlay.json");
            JSONObject o = new JSONObject();
            o.put("ts", ts);
            o.put("active_preset_id", activePresetId != null ? activePresetId : "");
            o.put("user_presets", userPresetsJson != null ? userPresetsJson : "[]");
            byte[] bytes = o.toString().getBytes("UTF-8");
            FileOutputStream fos = new FileOutputStream(tmp);
            try {
                fos.write(bytes);
                fos.getFD().sync();
            } finally {
                fos.close();
            }
            if (!tmp.renameTo(dst)) {
                FileOutputStream fos2 = new FileOutputStream(dst);
                try {
                    fos2.write(bytes);
                } finally {
                    fos2.close();
                }
                tmp.delete();
            }
        } catch (Throwable t) {
            Log.w(TAG, "writeOverlayPresetsFile warning: " + t.getMessage());
        }
    }

    private static OverlayPresetFileData readOverlayPresetsFile() {
        try {
            File f = new File(sConfigDir, "a8pp_presets_overlay.json");
            if (!f.isFile() || !f.canRead() || f.length() <= 0 || f.length() > 512 * 1024) return null;
            FileInputStream fis = new FileInputStream(f);
            ByteArrayOutputStream bos = new ByteArrayOutputStream();
            byte[] buf = new byte[4096];
            int n;
            try {
                while ((n = fis.read(buf)) > 0) bos.write(buf, 0, n);
            } finally {
                fis.close();
            }
            JSONObject o = new JSONObject(new String(bos.toByteArray(), "UTF-8"));
            long ts = o.optLong("ts", 0L);
            String aid = o.optString("active_preset_id", "");
            String raw = o.optString("user_presets", "");
            if (ts <= 0L || raw.isEmpty()) return null;
            return new OverlayPresetFileData(ts, aid, raw);
        } catch (Throwable ignored) {
            return null;
        }
    }

    private static final class BridgeCallTask implements Runnable {
        private final String method;
        private final Bundle extras;
        BridgeCallTask(String method, Bundle extras) {
            this.method = method;
            this.extras = extras;
        }
        @Override public void run() {
            Context ctx = getBridgeContext();
            if (ctx == null) {
                Log.w(TAG, "Bridge call " + method + " skipped: no Context");
                return;
            }
            for (int attempt = 0; attempt < 2; ++attempt) {
                try {
                    Bundle res = ctx.getContentResolver().call(
                        ConfigBridgeProvider.CONTENT_URI, method, null, extras);
                    if (res != null && res.getBoolean("ok", false)) return;
                    Log.w(TAG, "Bridge call " + method + " attempt " + (attempt + 1) + " returned " + res);
                } catch (Throwable t) {
                    Log.w(TAG, "Bridge call " + method + " attempt " + (attempt + 1) + " failed: " + t.getMessage());
                }
                if (attempt == 0) {
                    try { Thread.sleep(120L); } catch (InterruptedException ignored) {}
                }
            }
        }
    }

    private static final class RefreshBridgeTask implements Runnable {
        @Override public void run() {
            syncPrefsToNative();
        }
    }

    private static final class FallbackRestartActivityTask implements Runnable {
        @Override public void run() {
            Activity act = sCurrentActivity.get();
            if (act == null || act.isFinishing() || act.isDestroyed()) return;
            try {
                Intent it = new Intent();
                it.setClassName(EngineConfigSchema.MODULE_PKG, EngineConfigSchema.MODULE_PKG + ".MainActivity");
                it.putExtra(MainActivity.EXTRA_AUTO_RESTART_GAME, true);
                it.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK | Intent.FLAG_ACTIVITY_CLEAR_TOP);
                act.startActivity(it);
            } catch (Throwable t) {
                Log.w(TAG, "Fallback restart launch failed: " + t.getMessage());
            }
        }
    }

    private static final class RestartGameBridgeTask implements Runnable {
        private final Bundle extras;
        RestartGameBridgeTask(Bundle extras) { this.extras = extras; }
        @Override public void run() {
            boolean handled = false;
            Context ctx = getBridgeContext();
            if (ctx != null) {
                try {
                    Bundle res = ctx.getContentResolver().call(
                        ConfigBridgeProvider.CONTENT_URI,
                        ConfigBridgeProvider.METHOD_RESTART_GAME,
                        null,
                        extras);
                    if (res != null && res.getBoolean(ConfigBridgeProvider.KEY_HANDLED, false)) {
                        handled = true;
                    }
                } catch (Throwable t) {
                    Log.w(TAG, "Bridge restart_game warning: " + t.getMessage());
                }
            }
            if (!handled) {
                new Handler(Looper.getMainLooper()).post(new FallbackRestartActivityTask());
            }
        }
    }

    private static void postBridgeEngineSync(int[] values, String activePresetIdOrNull, boolean immediate) {
        if (values == null) return;
        int[] copy = new int[values.length];
        System.arraycopy(values, 0, copy, 0, values.length);
        Bundle b = new Bundle();
        b.putIntArray(ConfigBridgeProvider.KEY_ENGINE_VALS, copy);
        if (activePresetIdOrNull != null) {
            b.putString(ConfigBridgeProvider.KEY_ACTIVE_PRESET_ID, activePresetIdOrNull);
        }
        Handler h = getBridgeHandler();
        synchronized (RaceTweaksHook.class) {
            if (sPendingEngineSync != null) {
                h.removeCallbacks(sPendingEngineSync);
            }
            sPendingEngineSync = new BridgeCallTask(ConfigBridgeProvider.METHOD_SET_ENGINE, b);
            if (immediate) {
                h.post(sPendingEngineSync);
            } else {
                h.postDelayed(sPendingEngineSync, 180L);
            }
        }
    }

    // Bridge helpers called by InGameOverlay
    static void applyOverlayRaceConfig(int racers, int laps, int elimMs, int knockdown, int traffic) {
        long ts = System.currentTimeMillis();
        if (sNativeLoaded) {
            try {
                nativeApplyRaceConfig(ts, racers, laps, elimMs, knockdown, traffic);
            } catch (Throwable t) {
                Log.w(TAG, "applyOverlayRaceConfig error: " + t.getMessage());
            }
        }
        Bundle b = new Bundle();
        b.putLong(ConfigBridgeProvider.KEY_RACE_TS, ts);
        b.putInt(ConfigBridgeProvider.KEY_RACE_RACERS, racers);
        b.putInt(ConfigBridgeProvider.KEY_RACE_LAPS, laps);
        b.putInt(ConfigBridgeProvider.KEY_RACE_ELIM_MS, elimMs);
        b.putInt(ConfigBridgeProvider.KEY_RACE_KD, knockdown);
        b.putInt(ConfigBridgeProvider.KEY_RACE_TRAFFIC, traffic);
        getBridgeHandler().post(new BridgeCallTask(ConfigBridgeProvider.METHOD_SET_RACE, b));
    }

    // Called from native a8pp_native_ui.h via JNI when user edits the long-press SELECT popup
    public static void onPopupConfigChanged(int racers, int laps, int elimMs, int knockdown, int traffic, int aiVehicleType) {
        int vt = (aiVehicleType < 0) ? 0 : ((aiVehicleType > 2) ? 2 : aiVehicleType);
        long ts = System.currentTimeMillis();
        InGameOverlay ov = InGameOverlay.get();
        ov.syncRaceConfig(racers, laps, elimMs, knockdown, traffic, ts);
        ov.syncSingleEngineVal(78, vt);
        Bundle b = new Bundle();
        b.putLong(ConfigBridgeProvider.KEY_RACE_TS, ts);
        b.putInt(ConfigBridgeProvider.KEY_RACE_RACERS, racers);
        b.putInt(ConfigBridgeProvider.KEY_RACE_LAPS, laps);
        b.putInt(ConfigBridgeProvider.KEY_RACE_ELIM_MS, elimMs);
        b.putInt(ConfigBridgeProvider.KEY_RACE_KD, knockdown);
        b.putInt(ConfigBridgeProvider.KEY_RACE_TRAFFIC, traffic);
        b.putInt("ai_vehicle_type", vt);
        getBridgeHandler().post(new BridgeCallTask(ConfigBridgeProvider.METHOD_SET_RACE, b));
    }

    static void applyOverlayEngineVals(int[] values, boolean syncBridgeImmediate) {
        if (!sNativeLoaded || values == null) return;
        try {
            nativeApplyEngineConfigAndSave(values);
        } catch (Throwable t) {
            Log.w(TAG, "applyOverlayEngineVals error: " + t.getMessage());
        }
        postBridgeEngineSync(values, null, syncBridgeImmediate);
    }

    static void applyOverlayPreset(int[] values, String activePresetId) {
        if (!sNativeLoaded || values == null) return;
        try {
            nativeApplyEngineConfigAndSave(values);
        } catch (Throwable t) {
            Log.w(TAG, "applyOverlayPreset error: " + t.getMessage());
        }
        postBridgeEngineSync(values, activePresetId != null ? activePresetId : "", true);
    }

    static void saveOverlayPresets(String userPresetsJson, String activePresetId, int[] engineValsOrNull, long ts) {
        long effTs = (ts > 0L) ? ts : System.currentTimeMillis();
        // Write durable backup immediately so fast app-switching or ColorOS provider blocks never lose edits
        writeOverlayPresetsFile(userPresetsJson, activePresetId, effTs);
        if (sNativeLoaded && engineValsOrNull != null) {
            try {
                nativeApplyEngineConfigAndSave(engineValsOrNull);
            } catch (Throwable ignored) {}
        }
        Bundle b = new Bundle();
        b.putString(ConfigBridgeProvider.KEY_USER_PRESETS, userPresetsJson != null ? userPresetsJson : "[]");
        if (activePresetId != null) {
            b.putString(ConfigBridgeProvider.KEY_ACTIVE_PRESET_ID, activePresetId);
        }
        b.putLong(ConfigBridgeProvider.KEY_PRESETS_TS, effTs);
        if (engineValsOrNull != null) {
            int[] copy = new int[engineValsOrNull.length];
            System.arraycopy(engineValsOrNull, 0, copy, 0, engineValsOrNull.length);
            b.putIntArray(ConfigBridgeProvider.KEY_ENGINE_VALS, copy);
        }
        getBridgeHandler().post(new BridgeCallTask(ConfigBridgeProvider.METHOD_SET_PRESETS, b));
    }

    static void refreshOverlayFromBridgeAsync() {
        getBridgeHandler().post(new RefreshBridgeTask());
    }

    static void setTimeFrozenFromOverlay(boolean frozen) {
        if (!sNativeLoaded) return;
        try {
            nativeSetTimeFrozen(frozen);
        } catch (Throwable ignored) {}
        Bundle b = new Bundle();
        b.putBoolean(ConfigBridgeProvider.KEY_TIME_FROZEN, frozen);
        getBridgeHandler().post(new BridgeCallTask(ConfigBridgeProvider.METHOD_SET_TIME_FROZEN, b));
    }

    static void setStealthHideHudFromOverlay(boolean hidden) {
        if (!sNativeLoaded) return;
        try {
            nativeSetStealthHideHud(hidden);
        } catch (Throwable ignored) {}
    }

    static boolean isInRaceNative() {
        if (!sNativeLoaded) return false;
        try {
            return nativeIsInRace();
        } catch (Throwable ignored) {
            return false;
        }
    }

    static boolean isGamePausedNative() {
        if (!sNativeLoaded) return false;
        try {
            return nativeIsGamePaused();
        } catch (Throwable ignored) {
            return false;
        }
    }

    // Called from native a8pp_freecam.h when FreeCam/TimeFreeze is cleared natively
    @SuppressWarnings("unused")
    public static void onNativeFreeCamStateChanged(boolean freecam, boolean timeFrozen) {
        InGameOverlay.get().syncFreeCamAndFreezeFromNative(freecam, timeFrozen);
    }

    static boolean isSinglePlayerAllowedNative() {
        if (!sNativeLoaded) return false;
        try {
            return nativeIsSinglePlayerAllowed();
        } catch (Throwable ignored) {
            return false;
        }
    }

    static boolean isTimeFrozenNative() {
        if (!sNativeLoaded) return false;
        try {
            return nativeIsTimeFrozen();
        } catch (Throwable ignored) {
            return false;
        }
    }

    static void setFreeCamEnabledFromOverlay(boolean enabled) {
        if (!sNativeLoaded) return;
        try {
            nativeSetFreeCamEnabled(enabled);
        } catch (Throwable ignored) {}
    }

    static boolean isFreeCamEnabledNative() {
        if (!sNativeLoaded) return false;
        try {
            return nativeIsFreeCamEnabled();
        } catch (Throwable ignored) {
            return false;
        }
    }

    static void setFreeCamMoveFromOverlay(float fwd, float right, float up) {
        if (!sNativeLoaded) return;
        try {
            nativeSetFreeCamMove(fwd, right, up);
        } catch (Throwable ignored) {}
    }

    static void addFreeCamLookFromOverlay(float dyaw, float dpitch) {
        if (!sNativeLoaded) return;
        try {
            nativeAddFreeCamLook(dyaw, dpitch);
        } catch (Throwable ignored) {}
    }

    static void setFreeCamSpeedFromOverlay(float speedMps) {
        if (!sNativeLoaded) return;
        try {
            nativeSetFreeCamSpeed(speedMps);
        } catch (Throwable ignored) {}
    }

    static void setRangePreviewFromOverlay(int paramIndex, boolean dragging) {
        if (!sNativeLoaded) return;
        try {
            nativeSetRangePreview(paramIndex, dragging);
        } catch (Throwable ignored) {}
    }

    static void saveFreeCamSpeedFromOverlay(float speedMps) {
        setFreeCamSpeedFromOverlay(speedMps);
        Bundle b = new Bundle();
        b.putFloat(ConfigBridgeProvider.KEY_FREECAM_SPEED, speedMps);
        getBridgeHandler().post(new BridgeCallTask(ConfigBridgeProvider.METHOD_SET_FREECAM_SPEED, b));
    }

    static void requestRestartGameFromOverlay(int[] values) {
        if (sNativeLoaded) {
            try {
                nativeSetFreeCamEnabled(false);
                nativeSetTimeFrozen(false);
                if (values != null) nativeApplyEngineConfigAndSave(values);
            } catch (Throwable ignored) {}
        }
        Bundle b = new Bundle();
        if (values != null) {
            int[] copy = new int[values.length];
            System.arraycopy(values, 0, copy, 0, values.length);
            b.putIntArray(ConfigBridgeProvider.KEY_ENGINE_VALS, copy);
        }
        getBridgeHandler().post(new RestartGameBridgeTask(b));
    }

    private static Bundle queryBridgeGetAll() {
        Context ctx = getBridgeContext();
        if (ctx == null) return null;
        try {
            return ctx.getContentResolver().call(
                ConfigBridgeProvider.CONTENT_URI,
                ConfigBridgeProvider.METHOD_GET_ALL,
                null,
                null);
        } catch (Throwable t) {
            return null;
        }
    }

    private static void syncPrefsToNative() {
        if (!sNativeLoaded) return;
        try {
            int[] values = null;
            String userPresetsJson = "";
            String activePresetId = "";
            long presetsTs = 0L;
            String langMode = GuiLang.MODE_AUTO;
            float fcSpeed = 35.0f;
            boolean hasFcSpeed = false;
            long guiTs = 0L;
            int racers = 0, laps = 0, elimMs = 0, knockdown = 0, traffic = 0;

            // 1. Prefer live ContentProvider bridge (always freshest, reflects both App & Overlay edits)
            Bundle b = queryBridgeGetAll();
            if (b != null) {
                values = EngineConfigSchema.upgradeBridgeValues(
                    b.getIntArray(ConfigBridgeProvider.KEY_ENGINE_VALS));
                userPresetsJson = b.getString(ConfigBridgeProvider.KEY_USER_PRESETS, "");
                activePresetId = b.getString(ConfigBridgeProvider.KEY_ACTIVE_PRESET_ID, "");
                presetsTs = b.getLong(ConfigBridgeProvider.KEY_PRESETS_TS, 0L);
                langMode = b.getString(ConfigBridgeProvider.KEY_UI_LANG, GuiLang.MODE_AUTO);
                if (b.containsKey(ConfigBridgeProvider.KEY_FREECAM_SPEED)) {
                    fcSpeed = b.getFloat(ConfigBridgeProvider.KEY_FREECAM_SPEED, 35.0f);
                    hasFcSpeed = true;
                }
                guiTs = b.getLong(ConfigBridgeProvider.KEY_RACE_TS, 0L);
                racers = b.getInt(ConfigBridgeProvider.KEY_RACE_RACERS, 0);
                laps = b.getInt(ConfigBridgeProvider.KEY_RACE_LAPS, 0);
                elimMs = b.getInt(ConfigBridgeProvider.KEY_RACE_ELIM_MS, 0);
                knockdown = b.getInt(ConfigBridgeProvider.KEY_RACE_KD, 0);
                traffic = b.getInt(ConfigBridgeProvider.KEY_RACE_TRAFFIC, 0);
            }

            // 2. Fallback to XSharedPreferences (e.g. early handleLoadPackage before Activity exists)
            if (values == null || values.length < EngineConfigSchema.ENGINE_PARAM_COUNT) {
                if (sXPrefs == null) {
                    sXPrefs = new XSharedPreferences(EngineConfigSchema.MODULE_PKG, EngineConfigSchema.PREFS_NAME);
                }
                sXPrefs.reload();
                File f = sXPrefs.getFile();
                if (f != null && !f.canRead()) {
                    return;
                }
                if (sXPrefs.getAll() == null || sXPrefs.getAll().isEmpty()) {
                    return;
                }
                values = EngineConfigSchema.readEngineArray(sXPrefs);
                userPresetsJson = sXPrefs.getString(UserPresetStore.KEY_USER_PRESETS, "");
                activePresetId = sXPrefs.getString(UserPresetStore.KEY_ACTIVE_PRESET_ID, "");
                presetsTs = sXPrefs.getLong(EngineConfigSchema.KEY_PRESETS_TS, 0L);
                langMode = GuiLang.readMode(sXPrefs);
                if (sXPrefs.contains(EngineConfigSchema.KEY_FREECAM_SPEED)) {
                    fcSpeed = sXPrefs.getFloat(EngineConfigSchema.KEY_FREECAM_SPEED, 35.0f);
                    hasFcSpeed = true;
                }
                guiTs = sXPrefs.getLong(EngineConfigSchema.KEY_RACE_TS, 0L);
                racers = sXPrefs.getInt(EngineConfigSchema.KEY_RACE_RACERS, 0);
                laps = sXPrefs.getInt(EngineConfigSchema.KEY_RACE_LAPS, 0);
                elimMs = sXPrefs.getInt(EngineConfigSchema.KEY_RACE_ELIM_MS, 0);
                knockdown = sXPrefs.getInt(EngineConfigSchema.KEY_RACE_KD, 0);
                traffic = sXPrefs.getInt(EngineConfigSchema.KEY_RACE_TRAFFIC, 0);
            }

            nativeApplyEngineConfig(values);

            boolean isEn = GuiLang.isEnglish(langMode);
            sUiIsEn = isEn;
            try { nativeSetUiLang(isEn); } catch (Throwable ignored) {}
            InGameOverlay ov = InGameOverlay.get();
            ov.setLanguageEnglish(isEn);
            if (hasFcSpeed) {
                setFreeCamSpeedFromOverlay(fcSpeed);
                ov.syncFreeCamSpeed(fcSpeed);
            }
            OverlayPresetFileData filePresets = readOverlayPresetsFile();
            if (filePresets != null && filePresets.ts > presetsTs) {
                userPresetsJson = filePresets.userPresetsJson;
                activePresetId = filePresets.activePresetId;
                presetsTs = filePresets.ts;
                Bundle push = new Bundle();
                push.putString(ConfigBridgeProvider.KEY_USER_PRESETS, userPresetsJson);
                push.putString(ConfigBridgeProvider.KEY_ACTIVE_PRESET_ID, activePresetId);
                push.putLong(ConfigBridgeProvider.KEY_PRESETS_TS, presetsTs);
                getBridgeHandler().post(new BridgeCallTask(ConfigBridgeProvider.METHOD_SET_PRESETS, push));
            }
            ov.syncPresets(userPresetsJson, activePresetId, presetsTs);
            ov.syncEngineVals(values);

            boolean overlayOn = (values.length > 68 && values[68] != 0);
            sOverlayEnabled = overlayOn;
            ov.setEnabled(sCurrentActivity.get(), overlayOn);

            ov.syncRaceConfig(racers, laps, elimMs, knockdown, traffic, guiTs);
            if (guiTs > 0L) {
                nativeApplyRaceConfig(guiTs, racers, laps, elimMs, knockdown, traffic);
            }
        } catch (Throwable t) {
            Log.w(TAG, "syncPrefsToNative warning: " + t.getMessage());
        }
    }

    private static final class GameControlReceiver extends BroadcastReceiver {
        @Override
        public void onReceive(Context context, Intent intent) {
            if (intent == null || intent.getAction() == null) return;
            String action = intent.getAction();
            if (EngineConfigSchema.ACTION_FORCE_KILL.equals(action)) {
                Log.i(TAG, "Received ACTION_FORCE_KILL from module GUI -> terminating game process immediately");
                Activity act = sCurrentActivity.get();
                if (act != null) {
                    try {
                        act.finishAndRemoveTask();
                    } catch (Throwable ignored) {}
                }
                Process.killProcess(Process.myPid());
                Runtime.getRuntime().halt(0);
            } else if (EngineConfigSchema.ACTION_TIME_FREEZE.equals(action)) {
                boolean frozen = intent.getBooleanExtra("frozen", false);
                if (frozen && isInRaceNative() && !isSinglePlayerAllowedNative()) {
                    Log.w(TAG, "Blocked ACTION_TIME_FREEZE in Multiplayer/Online race");
                    frozen = false;
                }
                Log.i(TAG, "Received ACTION_TIME_FREEZE -> frozen=" + frozen);
                if (sNativeLoaded) {
                    try { nativeSetTimeFrozen(frozen); } catch (Throwable ignored) {}
                }
                InGameOverlay.get().syncTimeFrozenFromExternal(frozen);
            } else if (EngineConfigSchema.ACTION_OVERLAY_STATE.equals(action)) {
                boolean enabled = intent.getBooleanExtra("enabled", false);
                Log.i(TAG, "Received ACTION_OVERLAY_STATE -> enabled=" + enabled);
                sOverlayEnabled = enabled;
                InGameOverlay.get().setEnabled(sCurrentActivity.get(), enabled);
            } else if (EngineConfigSchema.ACTION_LIVE_SYNC.equals(action)) {
                refreshOverlayFromBridgeAsync();
            }
        }
    }

    private static void ensureControlReceivers(Activity act) {
        if (sReceiversRegistered || act == null) return;
        sReceiversRegistered = true;
        try {
            Context appCtx = act.getApplicationContext();
            if (appCtx == null) appCtx = act;
            IntentFilter filter = new IntentFilter();
            filter.addAction(EngineConfigSchema.ACTION_FORCE_KILL);
            filter.addAction(EngineConfigSchema.ACTION_TIME_FREEZE);
            filter.addAction(EngineConfigSchema.ACTION_OVERLAY_STATE);
            filter.addAction(EngineConfigSchema.ACTION_LIVE_SYNC);
            GameControlReceiver receiver = new GameControlReceiver();
            if (Build.VERSION.SDK_INT >= 33) {
                appCtx.registerReceiver(receiver, filter, Context.RECEIVER_EXPORTED);
            } else {
                appCtx.registerReceiver(receiver, filter);
            }
            Log.i(TAG, "Registered live game control receivers in game process");
        } catch (Throwable t) {
            sReceiversRegistered = false;
            Log.w(TAG, "Failed to register control receivers: " + t.getMessage());
        }
    }

    private static void dismissActiveDialog() {
        AlertDialog dlg = sActiveDialog.get();
        if (dlg != null) {
            try {
                if (dlg.isShowing()) dlg.dismiss();
            } catch (Throwable ignored) {}
            sActiveDialog = new WeakReference<>(null);
        }
    }

    private static final class ActivityResumeHook extends XC_MethodHook {
        @Override
        protected void afterHookedMethod(MethodHookParam param) {
            Activity act = (Activity) param.thisObject;
            if (act != null && !act.isFinishing() && !act.isDestroyed()) {
                sCurrentActivity = new WeakReference<>(act);
                Context appCtx = act.getApplicationContext();
                if (appCtx != null) sAppContext = appCtx;
                ensureControlReceivers(act);
                File ext = act.getExternalFilesDir(null);
                if (ext != null) {
                    String path = ext.getAbsolutePath();
                    if (!path.equals(sConfigDir)) {
                        sConfigDir = path;
                        try {
                            nativeSetConfigDir(path);
                        } catch (Throwable ignored) {}
                    }
                }
                syncPrefsToNative();
                InGameOverlay.get().onActivityResumed(act);
            }
        }
    }

    private static final class ActivityPauseHook extends XC_MethodHook {
        @Override
        protected void beforeHookedMethod(MethodHookParam param) {
            Activity act = (Activity) param.thisObject;
            InGameOverlay.get().onActivityPaused(act);
            Activity cur = sCurrentActivity.get();
            if (act != null && act == cur) {
                sCurrentActivity = new WeakReference<>(null);
            }
        }
    }

    private static final class ActivityDestroyHook extends XC_MethodHook {
        @Override
        protected void beforeHookedMethod(MethodHookParam param) {
            Activity act = (Activity) param.thisObject;
            InGameOverlay.get().onActivityDestroyed(act);
            Activity cur = sCurrentActivity.get();
            if (act != null && act == cur) {
                dismissActiveDialog();
                sCurrentActivity = new WeakReference<>(null);
            }
        }
    }

    private static final class ActivityCreateHook extends XC_MethodHook {
        @Override
        protected void afterHookedMethod(MethodHookParam param) {
            if (param.thisObject instanceof Activity) {
                Activity act = (Activity) param.thisObject;
                sCurrentActivity = new WeakReference<>(act);
                Context appCtx = act.getApplicationContext();
                if (appCtx != null) sAppContext = appCtx;
                ensureControlReceivers(act);
            }
            if (!sEngineHooked && param.thisObject != null) {
                String cls = param.thisObject.getClass().getName();
                if (cls.contains("MainActivity")) {
                    sEngineHooked = true;
                    Log.i(TAG, "MainActivity.onCreate -> notifying nativeOnLibraryLoaded");
                    try {
                        nativeOnLibraryLoaded();
                        syncPrefsToNative();
                    } catch (Throwable t) {
                        Log.e(TAG, "nativeOnLibraryLoaded failed", t);
                    }
                }
            }
        }
    }

    // Intercept Android hardware/gesture Back while Free Cam / Floating Panel / native popup is open
    private static final class DispatchKeyEventHook extends XC_MethodHook {
        @Override
        protected void beforeHookedMethod(MethodHookParam param) {
            if (!sNativeLoaded || param.args == null || param.args.length < 1) return;
            KeyEvent ev = (KeyEvent) param.args[0];
            if (ev == null || ev.getKeyCode() != KeyEvent.KEYCODE_BACK) return;
            AlertDialog dlg = sActiveDialog.get();
            if (dlg != null && dlg.isShowing()) return;
            try {
                if (ev.getAction() == KeyEvent.ACTION_UP) {
                    if (InGameOverlay.get().handleBackKey()) {
                        param.setResult(Boolean.TRUE);
                        return;
                    }
                }
                if (nativeIsPopupOpen()) {
                    if (ev.getAction() == KeyEvent.ACTION_UP) {
                        nativeRequestClosePopup();
                    }
                    param.setResult(Boolean.TRUE);
                }
            } catch (Throwable ignored) {}
        }
    }

    private static String normalizeSeconds(String text) {
        StringBuilder result = new StringBuilder(text.length());
        for (int i = 0; i < text.length(); ++i) {
            char ch = text.charAt(i);
            if (ch >= '\uFF10' && ch <= '\uFF19') ch = (char) ('0' + ch - '\uFF10');
            if (ch == ',' || ch == '\uFF0C' || ch == '\u3002' || ch == '\uFF0E') ch = '.';
            result.append(ch);
        }
        return result.toString();
    }

    private static final class OkClickListener implements DialogInterface.OnClickListener {
        private final long sessionId;
        private final int paramId;
        private final EditText input;

        OkClickListener(long sessionId, int paramId, EditText input) {
            this.sessionId = sessionId;
            this.paramId = paramId;
            this.input = input;
        }

        @Override
        public void onClick(DialogInterface dialog, int which) {
            String txt = input.getText().toString().trim();
            long val = 0;
            if (paramId == PARAM_ELIM_SEC) {
                try {
                    txt = normalizeSeconds(txt);
                    if (!txt.matches("[0-9]+([.][0-9]*)?|[.][0-9]+")) throw new NumberFormatException();
                    double sec = Double.parseDouble(txt);
                    if (Double.isInfinite(sec) || sec > Integer.MAX_VALUE / 1000.0)
                        throw new NumberFormatException();
                    if (sec > 0) val = Math.max(50L, Math.round(sec * 1000.0));
                } catch (NumberFormatException ignored) {
                    input.setError(sUiIsEn
                        ? "Enter seconds from 0 to 2147483.647 (e.g. 0.125)"
                        : "请输入 0 ~ 2147483.647 秒（如 0.125）");
                    return;
                }
            } else if (!txt.isEmpty()) {
                try {
                    val = Math.max(0L, Long.parseLong(txt));
                } catch (NumberFormatException ignored) {
                    val = Integer.MAX_VALUE;
                }
            }
            nativeOnNumberEntered(sessionId, paramId, val);
            dialog.dismiss();
        }
    }

    private static final class DefaultClickListener implements DialogInterface.OnClickListener {
        private final long sessionId;
        private final int paramId;

        DefaultClickListener(long sessionId, int paramId) {
            this.sessionId = sessionId;
            this.paramId = paramId;
        }

        @Override
        public void onClick(DialogInterface dialog, int which) {
            nativeOnNumberEntered(sessionId, paramId, 0);
        }
    }

    private static final class DialogDismissListener implements DialogInterface.OnDismissListener {
        @Override
        public void onDismiss(DialogInterface dialog) {
            if (sActiveDialog.get() == dialog) {
                sActiveDialog = new WeakReference<>(null);
            }
        }
    }

    private static final class DecimalShortcut implements android.view.View.OnClickListener {
        private final EditText input;
        private final String value;

        DecimalShortcut(EditText input, String value) {
            this.input = input;
            this.value = value;
        }

        @Override public void onClick(android.view.View view) {
            if (value.equals(".")) {
                int start = Math.max(0, input.getSelectionStart());
                int end = Math.max(0, input.getSelectionEnd());
                input.getText().replace(Math.min(start, end), Math.max(start, end), ".");
            } else {
                input.setText(value);
                input.setSelection(input.length());
            }
            input.setError(null);
            input.requestFocus();
        }
    }

    private static final class BindPositiveButton implements DialogInterface.OnShowListener,
            android.view.View.OnClickListener {
        private final AlertDialog dialog;
        private final OkClickListener ok;

        BindPositiveButton(AlertDialog dialog, OkClickListener ok) {
            this.dialog = dialog;
            this.ok = ok;
        }

        @Override public void onShow(DialogInterface ignored) {
            dialog.getButton(AlertDialog.BUTTON_POSITIVE).setOnClickListener(this);
        }

        @Override public void onClick(android.view.View view) {
            ok.onClick(dialog, AlertDialog.BUTTON_POSITIVE);
        }
    }

    private static final class ShowPromptRunnable implements Runnable {
        private final long sessionId;
        private final int paramId;
        private final String title;
        private final long currentValue;
        private final String hint;

        ShowPromptRunnable(long sessionId, int paramId, String title, long currentValue, String hint) {
            this.sessionId = sessionId;
            this.paramId = paramId;
            this.title = title;
            this.currentValue = currentValue;
            this.hint = hint;
        }

        @Override
        public void run() {
            final Activity act = sCurrentActivity.get();
            if (act == null || act.isFinishing() || act.isDestroyed()) {
                Log.w(TAG, "showNumberPrompt: no active Activity");
                return;
            }
            dismissActiveDialog();
            try {
                final boolean isElimDecimal = (paramId == PARAM_ELIM_SEC);

                LinearLayout layout = new LinearLayout(act);
                layout.setOrientation(LinearLayout.VERTICAL);
                int pad = (int) (18 * act.getResources().getDisplayMetrics().density);
                layout.setPadding(pad, pad / 2, pad, pad / 2);
                layout.setBackgroundColor(Color.parseColor("#0D1829"));

                final boolean en = sUiIsEn;
                TextView sub = new TextView(act);
                sub.setText(hint != null ? hint : (isElimDecimal
                    ? (en ? "Enter seconds (0 = Default; decimals supported, e.g. 0.5)" : "输入秒数（0 = 默认；支持小数，如 0.5）")
                    : (en ? "Input any positive integer (0 = Default)" : "输入任意非负整数（0 = 默认）")));
                sub.setTextColor(Color.parseColor("#88C8FF"));
                sub.setTextSize(13f);
                layout.addView(sub);

                final EditText input = new EditText(act);
                input.setSingleLine(true);
                if (isElimDecimal) {
                    input.setKeyListener(android.text.method.DigitsKeyListener.getInstance(
                        "0123456789.,\uFF0C\u3002\uFF0E\uFF10\uFF11\uFF12\uFF13\uFF14\uFF15\uFF16\uFF17\uFF18\uFF19"));
                    input.setRawInputType(InputType.TYPE_CLASS_NUMBER | InputType.TYPE_NUMBER_FLAG_DECIMAL);
                } else {
                    input.setInputType(InputType.TYPE_CLASS_NUMBER);
                }
                input.setTextColor(Color.WHITE);
                input.setHintTextColor(Color.parseColor("#667799"));
                input.setTypeface(Typeface.MONOSPACE, Typeface.BOLD);
                input.setTextSize(20f);
                if (currentValue > 0) {
                    if (isElimDecimal) {
                        String secStr;
                        if (currentValue % 1000 == 0) {
                            secStr = String.valueOf(currentValue / 1000);
                        } else if (currentValue % 100 == 0) {
                            secStr = (currentValue / 1000) + "." + ((currentValue % 1000) / 100);
                        } else {
                            secStr = String.format(Locale.US, "%.3f", currentValue / 1000.0)
                                .replaceAll("0+$", "").replaceAll("\\.$", "");
                        }
                        input.setText(secStr);
                    } else {
                        input.setText(String.valueOf(currentValue));
                    }
                    input.selectAll();
                } else {
                    input.setHint(isElimDecimal
                        ? (en ? "0 = Default (e.g. 0.5 or 30)" : "0 = 默认（如 0.5 或 30）")
                        : (en ? "0 = Default" : "0 = 默认"));
                }
                layout.addView(input);
                if (isElimDecimal) {
                    LinearLayout shortcuts = new LinearLayout(act);
                    shortcuts.setOrientation(LinearLayout.HORIZONTAL);
                    for (final String value : new String[]{".", "0.1", "0.333", "0.5", "1.5", "5"}) {
                        android.widget.Button button = new android.widget.Button(act);
                        button.setAllCaps(false);
                        button.setText(value.equals(".") ? value : value + "s");
                        button.setPadding(0, 0, 0, 0);
                        button.setOnClickListener(new DecimalShortcut(input, value));
                        shortcuts.addView(button, new LinearLayout.LayoutParams(0, -2, 1f));
                    }
                    layout.addView(shortcuts);
                }
                AlertDialog.Builder b = new AlertDialog.Builder(act, android.R.style.Theme_DeviceDefault_Dialog_Alert);
                b.setTitle(title != null ? title : (en ? "Input Number" : "输入数值"));
                b.setView(layout);
                b.setPositiveButton(en ? "OK" : "确定", null);
                b.setNeutralButton(en ? "DEFAULT" : "恢复默认", new DefaultClickListener(sessionId, paramId));
                b.setNegativeButton(en ? "CANCEL" : "取消", null);

                final AlertDialog dlg = b.create();
                final OkClickListener ok = new OkClickListener(sessionId, paramId, input);
                dlg.setOnShowListener(new BindPositiveButton(dlg, ok));
                dlg.setOnDismissListener(new DialogDismissListener());
                if (dlg.getWindow() != null) {
                    dlg.getWindow().setSoftInputMode(WindowManager.LayoutParams.SOFT_INPUT_STATE_ALWAYS_VISIBLE);
                }
                sActiveDialog = new WeakReference<>(dlg);
                dlg.show();
                input.requestFocus();
            } catch (Throwable t) {
                Log.e(TAG, "showNumberPrompt error", t);
            }
        }
    }

    @Override
    public void initZygote(StartupParam startupParam) {
        sModulePath = startupParam.modulePath;
    }

    @Override
    public void handleLoadPackage(XC_LoadPackage.LoadPackageParam lpparam) {
        if (lpparam == null || !TARGET_PKG.equals(lpparam.packageName)) return;
        if (lpparam.processName != null && !TARGET_PKG.equals(lpparam.processName)) return;

        Log.i(TAG, "Attaching to " + lpparam.packageName + " (64bit=" + Process.is64Bit() + ")");
        if (!Process.is64Bit()) {
            Log.e(TAG, "Expected 64-bit process for A8++");
            return;
        }
        if (!ensureNativeLoaded()) {
            Log.e(TAG, "Failed to load liba8pp_racetweaks.so");
            return;
        }

        try {
            nativeInit(sConfigDir);
            syncPrefsToNative();
        } catch (Throwable t) {
            Log.e(TAG, "nativeInit failed", t);
            XposedBridge.log(t);
            return;
        }

        try {
            XposedBridge.hookAllMethods(Activity.class, "onResume", new ActivityResumeHook());
            XposedBridge.hookAllMethods(Activity.class, "onPause", new ActivityPauseHook());
            XposedBridge.hookAllMethods(Activity.class, "onDestroy", new ActivityDestroyHook());
            XposedBridge.hookAllMethods(Activity.class, "onCreate", new ActivityCreateHook());
            XposedBridge.hookAllMethods(Activity.class, "dispatchKeyEvent", new DispatchKeyEventHook());
        } catch (Throwable t) {
            Log.w(TAG, "Activity lifecycle hook warning: " + t.getMessage());
        }
    }

    @SuppressWarnings("unused")
    public static void showNumberPrompt(long sessionId, int paramId, String title, long currentValue, String hint) {
        new Handler(Looper.getMainLooper()).post(
            new ShowPromptRunnable(sessionId, paramId, title, currentValue, hint));
    }

    private static boolean ensureNativeLoaded() {
        if (sNativeLoaded) return true;
        if (sModulePath == null) return false;

        File apkFile = new File(sModulePath);
        File parentDir = apkFile.getParentFile();
        if (parentDir != null) {
            File extracted = new File(parentDir, "lib/arm64/liba8pp_racetweaks.so");
            if (extracted.exists()) {
                try {
                    System.load(extracted.getAbsolutePath());
                    sNativeLoaded = true;
                    Log.i(TAG, "Loaded native lib from extracted: " + extracted.getAbsolutePath());
                    return true;
                } catch (Throwable t) {
                    Log.w(TAG, "Extracted load failed: " + t.getMessage());
                }
            }
        }

        String zipLibPath = sModulePath + "!/lib/arm64-v8a/liba8pp_racetweaks.so";
        try {
            System.load(zipLibPath);
            sNativeLoaded = true;
            Log.i(TAG, "Loaded native lib from APK: " + zipLibPath);
            return true;
        } catch (Throwable t) {
            Log.e(TAG, "APK load failed: " + zipLibPath, t);
            XposedBridge.log(t);
        }
        return false;
    }
}
