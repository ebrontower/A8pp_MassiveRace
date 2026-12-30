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
import android.os.Handler;
import android.os.Looper;
import android.os.Process;
import android.text.InputType;
import android.util.Log;
import android.view.KeyEvent;
import android.view.WindowManager;
import android.widget.EditText;
import android.widget.LinearLayout;
import android.widget.TextView;

import java.io.File;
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
    private static volatile boolean sKillReceiverRegistered = false;
    private static XSharedPreferences sXPrefs = null;
    private static WeakReference<Activity> sCurrentActivity = new WeakReference<>(null);
    private static WeakReference<AlertDialog> sActiveDialog = new WeakReference<>(null);
    private static String sConfigDir = EngineConfigSchema.GAME_CFG_DIR;

    private static native void nativeInit(String configDir);
    private static native void nativeSetConfigDir(String configDir);
    private static native void nativeApplyEngineConfig(int[] values);
    private static native void nativeApplyRaceConfig(long guiTs, int racers, int laps, int elimMs, int knockdown, int traffic);
    private static native void nativeOnLibraryLoaded();
    private static native void nativeOnNumberEntered(long sessionId, int paramId, long value);
    private static native boolean nativeIsPopupOpen();
    private static native void nativeRequestClosePopup();

    private static void syncPrefsToNative() {
        if (!sNativeLoaded) return;
        try {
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
            int[] values = EngineConfigSchema.readEngineArray(sXPrefs);
            nativeApplyEngineConfig(values);

            long guiTs = sXPrefs.getLong(EngineConfigSchema.KEY_RACE_TS, 0L);
            if (guiTs > 0L) {
                int racers    = sXPrefs.getInt(EngineConfigSchema.KEY_RACE_RACERS, 0);
                int laps      = sXPrefs.getInt(EngineConfigSchema.KEY_RACE_LAPS, 0);
                int elimMs    = sXPrefs.getInt(EngineConfigSchema.KEY_RACE_ELIM_MS, 0);
                int knockdown = sXPrefs.getInt(EngineConfigSchema.KEY_RACE_KD, 0);
                int traffic   = sXPrefs.getInt(EngineConfigSchema.KEY_RACE_TRAFFIC, 0);
                nativeApplyRaceConfig(guiTs, racers, laps, elimMs, knockdown, traffic);
            }
        } catch (Throwable t) {
            Log.w(TAG, "syncPrefsToNative warning: " + t.getMessage());
        }
    }

    private static final class ForceKillReceiver extends BroadcastReceiver {
        @Override
        public void onReceive(Context context, Intent intent) {
            Log.i(TAG, "Received ACTION_FORCE_KILL from module GUI -> terminating game process immediately");
            Activity act = sCurrentActivity.get();
            if (act != null) {
                try {
                    act.finishAndRemoveTask();
                } catch (Throwable ignored) {}
            }
            Process.killProcess(Process.myPid());
            Runtime.getRuntime().halt(0);
        }
    }

    private static void ensureKillReceiver(Activity act) {
        if (sKillReceiverRegistered || act == null) return;
        sKillReceiverRegistered = true;
        try {
            Context appCtx = act.getApplicationContext();
            if (appCtx == null) appCtx = act;
            IntentFilter filter = new IntentFilter(EngineConfigSchema.ACTION_FORCE_KILL);
            ForceKillReceiver receiver = new ForceKillReceiver();
            if (Build.VERSION.SDK_INT >= 33) {
                appCtx.registerReceiver(receiver, filter, Context.RECEIVER_EXPORTED);
            } else {
                appCtx.registerReceiver(receiver, filter);
            }
            Log.i(TAG, "Registered ACTION_FORCE_KILL receiver in game process");
        } catch (Throwable t) {
            sKillReceiverRegistered = false;
            Log.w(TAG, "Failed to register kill receiver: " + t.getMessage());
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
                ensureKillReceiver(act);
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
            }
        }
    }

    private static final class ActivityPauseHook extends XC_MethodHook {
        @Override
        protected void beforeHookedMethod(MethodHookParam param) {
            Activity act = (Activity) param.thisObject;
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
                ensureKillReceiver((Activity) param.thisObject);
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

    // Intercept Android hardware/gesture Back while native Race Tweaks popup is visible
    // (only when our Android numeric dialog is NOT showing).
    private static final class DispatchKeyEventHook extends XC_MethodHook {
        @Override
        protected void beforeHookedMethod(MethodHookParam param) {
            if (!sNativeLoaded || param.args == null || param.args.length < 1) return;
            KeyEvent ev = (KeyEvent) param.args[0];
            if (ev == null || ev.getKeyCode() != KeyEvent.KEYCODE_BACK) return;
            AlertDialog dlg = sActiveDialog.get();
            if (dlg != null && dlg.isShowing()) return;
            try {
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
                    input.setError("Enter seconds from 0 to 2147483.647 (e.g. 0.125)");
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

                TextView sub = new TextView(act);
                sub.setText(hint != null ? hint : (isElimDecimal
                    ? "Enter seconds (0 = Default; decimals supported, e.g. 0.5)"
                    : "Input any positive integer (0 = Default)"));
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
                    input.setHint(isElimDecimal ? "0 = Default (e.g. 0.5 or 30)" : "0 = Default");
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
                b.setTitle(title != null ? title : "Input Number");
                b.setView(layout);
                b.setPositiveButton("OK", null);
                b.setNeutralButton("DEFAULT", new DefaultClickListener(sessionId, paramId));
                b.setNegativeButton("CANCEL", null);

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
