package com.a8pp.racetweaks;

import android.content.ContentProvider;
import android.content.ContentValues;
import android.content.Context;
import android.content.SharedPreferences;
import android.database.Cursor;
import android.net.Uri;
import android.os.Bundle;
import android.os.Handler;
import android.os.Looper;

import java.lang.ref.WeakReference;

/**
 * Exported ContentProvider bridge enabling synchronous bidirectional sync between
 * the in-game floating overlay (running inside Asphalt 8++, targetSdk=28) and
 * the module's SharedPreferences / MainActivity.
 * No Java 8 lambdas or method references (d8 --no-desugaring compatible).
 */
public final class ConfigBridgeProvider extends ContentProvider {

    public static final String AUTHORITY = "com.a8pp.racetweaks.bridge";
    public static final Uri CONTENT_URI  = Uri.parse("content://" + AUTHORITY);

    public static final String METHOD_GET_ALL         = "get_all";
    public static final String METHOD_SET_ENGINE      = "set_engine";
    public static final String METHOD_SET_RACE        = "set_race";
    public static final String METHOD_SET_PRESETS     = "set_presets";
    public static final String METHOD_SET_TIME_FROZEN   = "set_time_frozen";
    public static final String METHOD_SET_FREECAM_SPEED = "set_freecam_speed";
    public static final String METHOD_RESTART_GAME      = "restart_game";
    public static final String KEY_HANDLED              = "handled";

    public static final String KEY_ENGINE_VALS      = "engine_vals";
    public static final String KEY_USER_PRESETS     = "user_presets";
    public static final String KEY_ACTIVE_PRESET_ID = "active_preset_id";
    public static final String KEY_PRESETS_TS       = "presets_ts";
    public static final String KEY_UI_LANG          = "ui_lang";
    public static final String KEY_TIME_FROZEN      = "time_frozen";
    public static final String KEY_FREECAM_SPEED    = "freecam_speed_mps";
    public static final String KEY_RACE_TS          = "race_ts";
    public static final String KEY_RACE_RACERS      = "race_racers";
    public static final String KEY_RACE_LAPS        = "race_laps";
    public static final String KEY_RACE_ELIM_MS     = "race_elim_ms";
    public static final String KEY_RACE_KD          = "race_kd";
    public static final String KEY_RACE_TRAFFIC     = "race_traffic";

    private static final Handler sMain = new Handler(Looper.getMainLooper());
    private static volatile WeakReference<Runnable> sLiveListener = new WeakReference<>(null);

    public static void setLiveListener(Runnable listener) {
        sLiveListener = new WeakReference<>(listener);
    }

    private static void notifyLiveListener() {
        Runnable r = sLiveListener.get();
        if (r != null) {
            sMain.post(r);
        }
    }

    private static int runSuCommand(String cmd) {
        Process p = null;
        try {
            p = Runtime.getRuntime().exec(new String[]{"su", "-c", cmd});
            return p.waitFor();
        } catch (Throwable t) {
            return -1;
        } finally {
            if (p != null) p.destroy();
        }
    }

    private static final class RootRestartGameTask implements Runnable {
        private final int[] engineVals;
        RootRestartGameTask(int[] engineVals) {
            this.engineVals = engineVals;
        }
        @Override
        public void run() {
            try {
                Thread.sleep(120L);
            } catch (InterruptedException ignored) {}
            if (engineVals != null && engineVals.length > 0) {
                String engText = EngineConfigSchema.buildEngineCfgText(engineVals);
                String syncCmd = "mkdir -p " + EngineConfigSchema.GAME_CFG_DIR
                    + " && cat <<'A8ENG_EOF' > " + EngineConfigSchema.GAME_ENGINE_CFG + "\n"
                    + engText + "A8ENG_EOF\n"
                    + "chmod 666 " + EngineConfigSchema.GAME_ENGINE_CFG + " 2>/dev/null || true";
                runSuCommand(syncCmd);
            }
            runSuCommand("am force-stop " + EngineConfigSchema.TARGET_PKG);
            try {
                Thread.sleep(260L);
            } catch (InterruptedException ignored) {}
            int rc = runSuCommand(
                "am start -a android.intent.action.MAIN -c android.intent.category.LAUNCHER -n "
                + EngineConfigSchema.TARGET_ACTIVITY);
            if (rc != 0) {
                runSuCommand("monkey -p " + EngineConfigSchema.TARGET_PKG
                    + " -c android.intent.category.LAUNCHER 1");
            }
        }
    }

    @SuppressWarnings("deprecation")
    private SharedPreferences openPrefs() {
        Context ctx = getContext();
        if (ctx == null) return null;
        try {
            return ctx.getSharedPreferences(EngineConfigSchema.PREFS_NAME, Context.MODE_WORLD_READABLE);
        } catch (SecurityException e) {
            return ctx.getSharedPreferences(EngineConfigSchema.PREFS_NAME, Context.MODE_PRIVATE);
        }
    }

    @Override
    public boolean onCreate() {
        return true;
    }

    @Override
    public Bundle call(String method, String arg, Bundle extras) {
        SharedPreferences prefs = openPrefs();
        if (prefs == null || method == null) return null;

        if (METHOD_GET_ALL.equals(method)) {
            Bundle out = new Bundle();
            out.putIntArray(KEY_ENGINE_VALS, EngineConfigSchema.readEngineArray(prefs));
            out.putString(KEY_USER_PRESETS, prefs.getString(UserPresetStore.KEY_USER_PRESETS, ""));
            out.putString(KEY_ACTIVE_PRESET_ID, prefs.getString(UserPresetStore.KEY_ACTIVE_PRESET_ID, ""));
            out.putLong(KEY_PRESETS_TS, prefs.getLong(EngineConfigSchema.KEY_PRESETS_TS, 0L));
            out.putString(KEY_UI_LANG, GuiLang.readMode(prefs));
            out.putBoolean(KEY_TIME_FROZEN, prefs.getBoolean(EngineConfigSchema.KEY_TIME_FROZEN, false));
            out.putFloat(KEY_FREECAM_SPEED, prefs.getFloat(EngineConfigSchema.KEY_FREECAM_SPEED, 35.0f));
            out.putLong(KEY_RACE_TS, prefs.getLong(EngineConfigSchema.KEY_RACE_TS, 0L));
            out.putInt(KEY_RACE_RACERS, prefs.getInt(EngineConfigSchema.KEY_RACE_RACERS, 0));
            out.putInt(KEY_RACE_LAPS, prefs.getInt(EngineConfigSchema.KEY_RACE_LAPS, 0));
            out.putInt(KEY_RACE_ELIM_MS, prefs.getInt(EngineConfigSchema.KEY_RACE_ELIM_MS, 0));
            out.putInt(KEY_RACE_KD, prefs.getInt(EngineConfigSchema.KEY_RACE_KD, 0));
            out.putInt(KEY_RACE_TRAFFIC, prefs.getInt(EngineConfigSchema.KEY_RACE_TRAFFIC, 0));
            return out;
        }

        if (METHOD_SET_ENGINE.equals(method) && extras != null) {
            int[] vals = extras.getIntArray(KEY_ENGINE_VALS);
            if (vals != null && vals.length > 0) {
                SharedPreferences.Editor ed = prefs.edit();
                for (int i = 0; i < EngineConfigSchema.PARAMS.length; ++i) {
                    EngineConfigSchema.ParamDef def = EngineConfigSchema.PARAMS[i];
                    if (def.index < vals.length) {
                        int v = vals[def.index];
                        if (v < def.minVal) v = def.minVal;
                        if (v > def.maxVal) v = def.maxVal;
                        if (def.isBool) ed.putBoolean(def.key, v != 0);
                        else ed.putInt(def.key, v);
                    }
                }
                if (extras.containsKey(KEY_ACTIVE_PRESET_ID)) {
                    String pid = extras.getString(KEY_ACTIVE_PRESET_ID, "");
                    ed.putString(UserPresetStore.KEY_ACTIVE_PRESET_ID, pid != null ? pid : "");
                }
                ed.commit();
                notifyLiveListener();
            }
            Bundle ok = new Bundle();
            ok.putBoolean("ok", true);
            return ok;
        }

        if (METHOD_SET_PRESETS.equals(method) && extras != null) {
            long curTs = prefs.getLong(EngineConfigSchema.KEY_PRESETS_TS, 0L);
            long inTs = extras.getLong(KEY_PRESETS_TS, 0L);
            if (inTs <= 0L) {
                inTs = Math.max(System.currentTimeMillis(), curTs + 1L);
            }
            if (inTs >= curTs) {
                SharedPreferences.Editor ed = prefs.edit();
                if (extras.containsKey(KEY_USER_PRESETS)) {
                    String raw = extras.getString(KEY_USER_PRESETS, "");
                    ed.putString(UserPresetStore.KEY_USER_PRESETS, raw != null ? raw : "");
                }
                if (extras.containsKey(KEY_ACTIVE_PRESET_ID)) {
                    String pid = extras.getString(KEY_ACTIVE_PRESET_ID, "");
                    ed.putString(UserPresetStore.KEY_ACTIVE_PRESET_ID, pid != null ? pid : "");
                }
                int[] vals = extras.getIntArray(KEY_ENGINE_VALS);
                if (vals != null && vals.length > 0) {
                    for (int i = 0; i < EngineConfigSchema.PARAMS.length; ++i) {
                        EngineConfigSchema.ParamDef def = EngineConfigSchema.PARAMS[i];
                        if (def.index < vals.length) {
                            int v = vals[def.index];
                            if (v < def.minVal) v = def.minVal;
                            if (v > def.maxVal) v = def.maxVal;
                            if (def.isBool) ed.putBoolean(def.key, v != 0);
                            else ed.putInt(def.key, v);
                        }
                    }
                }
                ed.putLong(EngineConfigSchema.KEY_PRESETS_TS, inTs);
                ed.commit();
                notifyLiveListener();
            }
            Bundle ok = new Bundle();
            ok.putBoolean("ok", true);
            return ok;
        }

        if (METHOD_SET_RACE.equals(method) && extras != null) {
            long curTs = prefs.getLong(EngineConfigSchema.KEY_RACE_TS, 0L);
            long inTs = extras.getLong(KEY_RACE_TS, 0L);
            if (inTs <= curTs) {
                inTs = Math.max(System.currentTimeMillis(), curTs + 1L);
            }
            SharedPreferences.Editor ed = prefs.edit();
            ed.putInt(EngineConfigSchema.KEY_RACE_RACERS, Math.max(0, extras.getInt(KEY_RACE_RACERS, 0)));
            ed.putInt(EngineConfigSchema.KEY_RACE_LAPS, Math.max(0, extras.getInt(KEY_RACE_LAPS, 0)));
            ed.putInt(EngineConfigSchema.KEY_RACE_ELIM_MS, Math.max(0, extras.getInt(KEY_RACE_ELIM_MS, 0)));
            ed.putInt(EngineConfigSchema.KEY_RACE_KD, Math.max(0, extras.getInt(KEY_RACE_KD, 0)));
            ed.putInt(EngineConfigSchema.KEY_RACE_TRAFFIC, Math.max(0, extras.getInt(KEY_RACE_TRAFFIC, 0)));
            ed.putLong(EngineConfigSchema.KEY_RACE_TS, inTs);
            if (extras.containsKey("ai_vehicle_type")) {
                int vt = extras.getInt("ai_vehicle_type", 0);
                if (vt < 0) vt = 0;
                if (vt > 2) vt = 2;
                ed.putInt("ai_vehicle_type", vt);
            }
            ed.commit();
            notifyLiveListener();
            Bundle ok = new Bundle();
            ok.putBoolean("ok", true);
            return ok;
        }

        if (METHOD_SET_TIME_FROZEN.equals(method) && extras != null) {
            boolean frozen = extras.getBoolean(KEY_TIME_FROZEN, false);
            prefs.edit().putBoolean(EngineConfigSchema.KEY_TIME_FROZEN, frozen).commit();
            notifyLiveListener();
            Bundle ok = new Bundle();
            ok.putBoolean("ok", true);
            return ok;
        }

        if (METHOD_SET_FREECAM_SPEED.equals(method) && extras != null) {
            float spd = extras.getFloat(KEY_FREECAM_SPEED, 35.0f);
            if (Float.isNaN(spd) || Float.isInfinite(spd)) spd = 35.0f;
            if (spd < 2.0f) spd = 2.0f;
            if (spd > 250.0f) spd = 250.0f;
            prefs.edit().putFloat(EngineConfigSchema.KEY_FREECAM_SPEED, spd).commit();
            Bundle ok = new Bundle();
            ok.putBoolean("ok", true);
            return ok;
        }

        if (METHOD_RESTART_GAME.equals(method)) {
            int[] vals = (extras != null) ? extras.getIntArray(KEY_ENGINE_VALS) : null;
            int[] savedVals = EngineConfigSchema.readEngineArray(prefs);
            SharedPreferences.Editor ed = prefs.edit();
            if (vals != null && vals.length > 0) {
                for (int i = 0; i < EngineConfigSchema.PARAMS.length; ++i) {
                    EngineConfigSchema.ParamDef def = EngineConfigSchema.PARAMS[i];
                    if (def.index < vals.length) {
                        int v = vals[def.index];
                        if (v < def.minVal) v = def.minVal;
                        if (v > def.maxVal) v = def.maxVal;
                        savedVals[def.index] = v;
                        if (def.isBool) ed.putBoolean(def.key, v != 0);
                        else ed.putInt(def.key, v);
                    }
                }
            }
            StringBuilder eb = new StringBuilder(256);
            for (int i = 0; i < savedVals.length; ++i) {
                if (i > 0) eb.append(',');
                eb.append(savedVals[i]);
            }
            String rb = prefs.getInt(EngineConfigSchema.KEY_RACE_RACERS, 0) + ","
                + prefs.getInt(EngineConfigSchema.KEY_RACE_LAPS, 0) + ","
                + prefs.getInt(EngineConfigSchema.KEY_RACE_ELIM_MS, 0) + ","
                + prefs.getInt(EngineConfigSchema.KEY_RACE_KD, 0) + ","
                + prefs.getInt(EngineConfigSchema.KEY_RACE_TRAFFIC, 0);
            ed.putBoolean(EngineConfigSchema.KEY_TIME_FROZEN, false);
            ed.putString(EngineConfigSchema.KEY_BASELINE_ENGINE, eb.toString());
            ed.putString(EngineConfigSchema.KEY_BASELINE_RACE, rb);
            ed.commit();
            notifyLiveListener();

            boolean rootOk = (runSuCommand("id") == 0);
            if (rootOk) {
                new Thread(new RootRestartGameTask(savedVals)).start();
            }
            Bundle res = new Bundle();
            res.putBoolean("ok", true);
            res.putBoolean(KEY_HANDLED, rootOk);
            return res;
        }

        return null;
    }

    @Override public Cursor query(Uri uri, String[] projection, String selection, String[] selectionArgs, String sortOrder) { return null; }
    @Override public String getType(Uri uri) { return null; }
    @Override public Uri insert(Uri uri, ContentValues values) { return null; }
    @Override public int delete(Uri uri, String selection, String[] selectionArgs) { return 0; }
    @Override public int update(Uri uri, ContentValues values, String selection, String[] selectionArgs) { return 0; }
}
