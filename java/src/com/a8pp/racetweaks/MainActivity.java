package com.a8pp.racetweaks;

import android.app.Activity;
import android.app.ActivityManager;
import android.app.AlertDialog;
import android.content.Context;
import android.content.DialogInterface;
import android.content.Intent;
import android.content.SharedPreferences;
import android.content.pm.PackageManager;
import android.content.res.ColorStateList;
import android.graphics.Color;
import android.graphics.Typeface;
import android.graphics.drawable.GradientDrawable;
import android.os.Build;
import android.os.Bundle;
import android.os.Handler;
import android.os.Looper;
import android.text.Editable;
import android.text.InputType;
import android.text.TextWatcher;
import android.util.TypedValue;
import android.view.Gravity;
import android.view.View;
import android.view.ViewGroup;
import android.view.Window;
import android.view.WindowInsets;
import android.view.WindowManager;
import android.widget.Button;
import android.widget.CheckBox;
import android.widget.CompoundButton;
import android.widget.EditText;
import android.widget.HorizontalScrollView;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.SeekBar;
import android.widget.Switch;
import android.widget.TextView;
import android.widget.Toast;

import java.io.BufferedReader;
import java.io.InputStreamReader;
import java.util.ArrayList;
import java.util.List;
import java.util.Locale;

public final class MainActivity extends Activity {

    // Carbon & Nitro Cyan palette
    private static final int COL_BG          = 0xFF0B0F17;
    private static final int COL_SURFACE     = 0xFF131B2A;
    private static final int COL_SURFACE_ALT = 0xFF1A2438;
    private static final int COL_BORDER      = 0xFF23324D;
    private static final int COL_CYAN        = 0xFF00D4FF;
    private static final int COL_CYAN_BG     = 0xFF0B273A;
    private static final int COL_ORANGE_1    = 0xFFFF5E1A;
    private static final int COL_ORANGE_2    = 0xFFD92B04;
    private static final int COL_RED         = 0xFFEF4444;
    private static final int COL_GREEN       = 0xFF22C55E;
    private static final int COL_GREEN_BG    = 0xFF0D2B1D;
    private static final int COL_AMBER       = 0xFFF59E0B;
    private static final int COL_TEXT_PRI    = 0xFFF1F5F9;
    private static final int COL_TEXT_SEC    = 0xFF8FA3BF;
    private static final int COL_TEXT_DIM    = 0xFF5D718E;

    private final Handler mMainHandler = new Handler(Looper.getMainLooper());
    private SharedPreferences mPrefs;
    private boolean mWorldReadableOk = false;
    private volatile boolean mHasRoot = false;
    private volatile boolean mRootChecked = false;
    private volatile boolean mLaunching = false;

    private final int[] mEngineVals = new int[EngineConfigSchema.ENGINE_PARAM_COUNT];
    private int mRaceRacers = 0;
    private int mRaceLaps = 0;
    private int mRaceElimMs = 0;
    private int mRaceKnockdown = 0;
    private int mRaceTraffic = 0;
    private long mRaceTs = 0L;

    // Baseline snapshot (reset on Force Restart & Launch) to highlight modified params by color
    private final int[] mBaseEngineVals = new int[EngineConfigSchema.ENGINE_PARAM_COUNT];
    private int mBaseRacers = 0;
    private int mBaseLaps = 0;
    private int mBaseElimMs = 0;
    private int mBaseKnockdown = 0;
    private int mBaseTraffic = 0;
    private boolean mTimeFrozen = false;
    private boolean mRestoreApOnCinemaExit = false;
    private boolean mRestoreHudOnCinemaExit = false;
    private int mPreCinemaAutopilot = 0;
    private int mPreCinemaHideHud = 0;

    // User & built-in presets + 1-tap Undo snapshot
    private final UserPresetStore.BuiltinPreset[] mBuiltins = UserPresetStore.getBuiltinPresets();
    private final List<UserPresetStore.UserPreset> mUserPresets = new ArrayList<>();
    private String mActivePresetId = "";

    private String mLangMode = GuiLang.MODE_AUTO;
    private boolean mIsEn = false;

    private boolean mHasUndo = false;
    private String mUndoLabelZh = "";
    private String mUndoLabelEn = "";
    private final int[] mUndoEngineVals = new int[EngineConfigSchema.ENGINE_PARAM_COUNT];
    private boolean mUndoIncludeRace = false;
    private int mUndoRacers, mUndoLaps, mUndoElimMs, mUndoKnockdown, mUndoTraffic;

    private TextView mStatusXspBadge;
    private TextView mStatusRootBadge;
    private TextView mStatusGameBadge;
    private TextView mPresetActiveSub;
    private LinearLayout mUserPresetsRow;
    private TextView mUndoBanner;
    private ScrollView mMainScroll;
    private EditText mSearchBox;
    private String mSearchQuery = "";
    private Button mBtnLaunch;
    private Button mBtnSave;
    private TextView mBtnTimeFreeze;
    private TextView mBtnQuickCinema;
    private TextView mBtnQuickOverlay;
    private TextView mChangeLegend;
    private AlertDialog mManageDialog;
    private boolean mUiBuilt = false;
    private final BridgeSyncListener mBridgeListener = new BridgeSyncListener(this);

    private final List<ParamRowHolder> mParamRows = new ArrayList<>();
    private final List<CategoryCardHolder> mCategoryCards = new ArrayList<>();
    private CategoryCardHolder mRaceCard;
    private final List<RaceRowHolder> mRaceRows = new ArrayList<>();

    private float mDensity;

    // ------------------------------------------------------------------------
    // Named Listener / Runnable Classes (required for d8 --no-desugaring)
    // ------------------------------------------------------------------------
    private static final class BridgeSyncListener implements Runnable {
        private final MainActivity act;
        BridgeSyncListener(MainActivity act) { this.act = act; }
        @Override public void run() { act.reloadFromPrefsAndRefreshUi(); }
    }

    private static final class CategoryCardHolder {
        int category = -1;
        LinearLayout cardRoot;
        LinearLayout body;
        TextView arrow;
        boolean expanded;
    }

    private static final class ParamRowHolder {
        final EngineConfigSchema.ParamDef def;
        final CategoryCardHolder card;
        LinearLayout rowRoot;
        TextView titleView;
        TextView valuePill;
        SeekBar seekBar;
        Switch toggle;
        boolean suppressCallback;

        ParamRowHolder(EngineConfigSchema.ParamDef def, CategoryCardHolder card) {
            this.def = def;
            this.card = card;
        }
    }

    private static final class RaceRowHolder {
        final int fieldId;
        final String title;
        final String keywords;
        LinearLayout rowRoot;
        TextView titleView;
        TextView valuePill;

        RaceRowHolder(int fieldId, String title, String keywords) {
            this.fieldId = fieldId;
            this.title = title;
            this.keywords = keywords;
        }
    }

    private static final class SearchWatcher implements TextWatcher {
        private final MainActivity act;
        SearchWatcher(MainActivity act) { this.act = act; }
        @Override public void beforeTextChanged(CharSequence s, int start, int count, int after) {}
        @Override public void onTextChanged(CharSequence s, int start, int before, int count) {}
        @Override public void afterTextChanged(Editable s) {
            String q = s != null ? s.toString().trim() : "";
            act.mSearchQuery = q;
            act.applySearchFilter(q);
        }
    }

    private static final class InsetsApplier implements View.OnApplyWindowInsetsListener {
        private final MainActivity act;
        private final LinearLayout header;
        private final LinearLayout bottomBar;

        InsetsApplier(MainActivity act, LinearLayout header, LinearLayout bottomBar) {
            this.act = act;
            this.header = header;
            this.bottomBar = bottomBar;
        }

        @Override
        @SuppressWarnings("deprecation")
        public WindowInsets onApplyWindowInsets(View v, WindowInsets insets) {
            int topInset = 0;
            int botInset = 0;
            if (Build.VERSION.SDK_INT >= 30) {
                android.graphics.Insets sys = insets.getInsets(WindowInsets.Type.systemBars());
                topInset = sys.top;
                botInset = sys.bottom;
            } else {
                topInset = insets.getSystemWindowInsetTop();
                botInset = insets.getSystemWindowInsetBottom();
            }
            header.setPadding(act.dp(16), act.dp(12) + topInset, act.dp(16), act.dp(12));
            bottomBar.setPadding(act.dp(12), act.dp(10), act.dp(12), act.dp(12) + botInset);
            return insets;
        }
    }

    private static final class ActionButtonClick implements View.OnClickListener {
        private final MainActivity act;
        private final int actionId;
        ActionButtonClick(MainActivity act, int actionId) {
            this.act = act;
            this.actionId = actionId;
        }
        @Override
        public void onClick(View v) {
            if (actionId == 1) act.onSaveClicked();
            else if (actionId == 2) act.onForceRestartGameClicked();
            else if (actionId == 3) act.confirmResetAll();
            else if (actionId == 4) act.showCreatePresetDialog(null);
            else if (actionId == 5) act.showManagePresetsDialog();
            else if (actionId == 6) act.performUndo();
            else if (actionId == 7) act.showLanguagePickerDialog();
            else if (actionId == 8) act.onToggleTimeFreezeClicked();
            else if (actionId == 9) act.onToggleQuickOverlayClicked();
            else if (actionId == 20) act.onToggleQuickCinemaClicked();
            else if (actionId >= 10 && actionId < 20) act.confirmApplyBuiltinPreset(actionId - 10);
        }
    }

    private static final class LanguagePickClick implements DialogInterface.OnClickListener {
        private final MainActivity act;
        LanguagePickClick(MainActivity act) { this.act = act; }
        @Override
        public void onClick(DialogInterface dialog, int which) {
            dialog.dismiss();
            act.applyLanguageSelection(GuiLang.indexToMode(which));
        }
    }

    private static final class RestoreScrollTask implements Runnable {
        private final ScrollView sv;
        private final int scrollY;
        RestoreScrollTask(ScrollView sv, int scrollY) {
            this.sv = sv;
            this.scrollY = scrollY;
        }
        @Override
        public void run() {
            if (sv != null) sv.scrollTo(0, scrollY);
        }
    }

    private static final class BuiltinPresetLongClick implements View.OnLongClickListener {
        private final MainActivity act;
        private final int builtinIdx;
        BuiltinPresetLongClick(MainActivity act, int builtinIdx) {
            this.act = act;
            this.builtinIdx = builtinIdx;
        }
        @Override
        public boolean onLongClick(View v) {
            act.showCopyBuiltinDialog(builtinIdx);
            return true;
        }
    }

    private static final class UserPresetChipClick implements View.OnClickListener {
        private final MainActivity act;
        private final String presetId;
        UserPresetChipClick(MainActivity act, String presetId) {
            this.act = act;
            this.presetId = presetId;
        }
        @Override
        public void onClick(View v) {
            act.showUserPresetMenuDialog(presetId);
        }
    }

    private static final class BuiltinConfirmApplyClick implements DialogInterface.OnClickListener {
        private final MainActivity act;
        private final int builtinIdx;
        BuiltinConfirmApplyClick(MainActivity act, int builtinIdx) {
            this.act = act;
            this.builtinIdx = builtinIdx;
        }
        @Override
        public void onClick(DialogInterface dialog, int which) {
            act.applyBuiltinPresetNow(builtinIdx);
        }
    }

    private static final class SaveCurrentFirstClick implements DialogInterface.OnClickListener {
        private final MainActivity act;
        SaveCurrentFirstClick(MainActivity act) { this.act = act; }
        @Override
        public void onClick(DialogInterface dialog, int which) {
            act.showCreatePresetDialog(null);
        }
    }

    private static final class CreatePresetConfirm implements DialogInterface.OnClickListener {
        private final MainActivity act;
        private final EditText nameInput;
        private final CheckBox cbRace;
        private final UserPresetStore.UserPreset copySource;
        private final UserPresetStore.BuiltinPreset builtinSource;

        CreatePresetConfirm(MainActivity act, EditText nameInput, CheckBox cbRace,
                            UserPresetStore.UserPreset copySource,
                            UserPresetStore.BuiltinPreset builtinSource) {
            this.act = act;
            this.nameInput = nameInput;
            this.cbRace = cbRace;
            this.copySource = copySource;
            this.builtinSource = builtinSource;
        }

        @Override
        public void onClick(DialogInterface dialog, int which) {
            String name = nameInput.getText().toString().trim();
            if (name.isEmpty()) {
                name = act.tr("自定义预设 ", "Custom Preset ") + (act.mUserPresets.size() + 1);
            }
            UserPresetStore.UserPreset created;
            if (copySource != null) {
                created = UserPresetStore.duplicate(copySource, name);
                if (cbRace != null) created.includeRace = cbRace.isChecked();
            } else if (builtinSource != null) {
                created = UserPresetStore.createFromBuiltin(builtinSource, name);
            } else {
                boolean incRace = cbRace == null || cbRace.isChecked();
                created = UserPresetStore.createFromValues(
                    name, incRace, act.mEngineVals,
                    act.mRaceRacers, act.mRaceLaps, act.mRaceElimMs, act.mRaceKnockdown, act.mRaceTraffic);
            }
            act.mUserPresets.add(created);
            if (copySource == null && builtinSource == null) {
                act.setActivePresetId(created.id);
            }
            UserPresetStore.saveAll(act.mPrefs, act.mUserPresets);
            act.rebuildUserPresetChips();
            act.refreshManageDialogIfShowing();
            act.sendGameBroadcast(EngineConfigSchema.ACTION_LIVE_SYNC, null, false);
            Toast.makeText(act, act.tr("已保存预设「" + name + "」", "Saved preset \"" + name + "\""), Toast.LENGTH_SHORT).show();
        }
    }

    private static final class RenamePresetConfirm implements DialogInterface.OnClickListener {
        private final MainActivity act;
        private final String presetId;
        private final EditText nameInput;
        RenamePresetConfirm(MainActivity act, String presetId, EditText nameInput) {
            this.act = act;
            this.presetId = presetId;
            this.nameInput = nameInput;
        }
        @Override
        public void onClick(DialogInterface dialog, int which) {
            String name = nameInput.getText().toString().trim();
            if (name.isEmpty()) {
                Toast.makeText(act, act.tr("名称不能为空", "Name cannot be empty"), Toast.LENGTH_SHORT).show();
                return;
            }
            UserPresetStore.UserPreset p = act.findUserPreset(presetId);
            if (p != null) {
                p.name = name;
                p.updatedAt = System.currentTimeMillis();
                UserPresetStore.saveAll(act.mPrefs, act.mUserPresets);
                act.rebuildUserPresetChips();
                act.refreshManageDialogIfShowing();
                act.sendGameBroadcast(EngineConfigSchema.ACTION_LIVE_SYNC, null, false);
                Toast.makeText(act, act.tr("已重命名为「" + name + "」", "Renamed to \"" + name + "\""), Toast.LENGTH_SHORT).show();
            }
        }
    }

    private static final class DeletePresetConfirm implements DialogInterface.OnClickListener {
        private final MainActivity act;
        private final String presetId;
        DeletePresetConfirm(MainActivity act, String presetId) {
            this.act = act;
            this.presetId = presetId;
        }
        @Override
        public void onClick(DialogInterface dialog, int which) {
            act.deleteUserPresetNow(presetId);
        }
    }

    private static final class OverwritePresetConfirm implements DialogInterface.OnClickListener {
        private final MainActivity act;
        private final String presetId;
        private final CheckBox cbRace;
        OverwritePresetConfirm(MainActivity act, String presetId, CheckBox cbRace) {
            this.act = act;
            this.presetId = presetId;
            this.cbRace = cbRace;
        }
        @Override
        public void onClick(DialogInterface dialog, int which) {
            act.overwriteUserPresetNow(presetId, cbRace != null && cbRace.isChecked());
        }
    }

    private static final class UserPresetMenuAction implements DialogInterface.OnClickListener {
        private final MainActivity act;
        private final String presetId;
        UserPresetMenuAction(MainActivity act, String presetId) {
            this.act = act;
            this.presetId = presetId;
        }
        @Override
        public void onClick(DialogInterface dialog, int which) {
            if (which == 0) act.applyUserPresetNow(presetId);
            else if (which == 1) act.confirmOverwriteUserPreset(presetId);
            else if (which == 2) act.showDuplicateUserPresetDialog(presetId);
            else if (which == 3) act.showRenameUserPresetDialog(presetId);
            else if (which == 4) act.confirmDeleteUserPreset(presetId);
        }
    }

    private static final class ManageRowButtonClick implements View.OnClickListener {
        private final MainActivity act;
        private final int op; // 1=applyUser, 2=overwrite, 3=copyUser, 4=rename, 5=delete, 6=applyBuiltin, 7=copyBuiltin
        private final String presetId;
        private final int builtinIdx;

        ManageRowButtonClick(MainActivity act, int op, String presetId, int builtinIdx) {
            this.act = act;
            this.op = op;
            this.presetId = presetId;
            this.builtinIdx = builtinIdx;
        }

        @Override
        public void onClick(View v) {
            if (op == 1) {
                act.applyUserPresetNow(presetId);
                act.dismissManageDialog();
            } else if (op == 2) {
                act.confirmOverwriteUserPreset(presetId);
            } else if (op == 3) {
                act.showDuplicateUserPresetDialog(presetId);
            } else if (op == 4) {
                act.showRenameUserPresetDialog(presetId);
            } else if (op == 5) {
                act.confirmDeleteUserPreset(presetId);
            } else if (op == 6) {
                act.dismissManageDialog();
                act.confirmApplyBuiltinPreset(builtinIdx);
            } else if (op == 7) {
                act.showCopyBuiltinDialog(builtinIdx);
            }
        }
    }

    private static final class CardToggleClick implements View.OnClickListener {
        private final CategoryCardHolder holder;
        CardToggleClick(CategoryCardHolder holder) { this.holder = holder; }
        @Override
        public void onClick(View v) {
            holder.expanded = !holder.expanded;
            holder.body.setVisibility(holder.expanded ? View.VISIBLE : View.GONE);
            holder.arrow.setText(holder.expanded ? "▲" : "▼");
        }
    }

    private static final class ResetConfirmClick implements DialogInterface.OnClickListener {
        private final MainActivity act;
        ResetConfirmClick(MainActivity act) { this.act = act; }
        @Override
        public void onClick(DialogInterface dialog, int which) {
            act.performResetAll();
        }
    }

    private static final class BoolParamChange implements CompoundButton.OnCheckedChangeListener {
        private final MainActivity act;
        private final ParamRowHolder holder;
        BoolParamChange(MainActivity act, ParamRowHolder holder) {
            this.act = act;
            this.holder = holder;
        }
        @Override
        public void onCheckedChanged(CompoundButton buttonView, boolean isChecked) {
            if (holder.suppressCallback) return;
            if (holder.def.index == 71) {
                act.applyCinemaModeToggle(isChecked);
                return;
            }
            if (holder.def.index == 69) act.mRestoreApOnCinemaExit = false;
            else if (holder.def.index == 70) act.mRestoreHudOnCinemaExit = false;
            act.mEngineVals[holder.def.index] = isChecked ? 1 : 0;
            act.saveEngineToPrefs(true);
            act.onEngineParamEdited(holder.def.index);
        }
    }

    private static final class ParamPillClick implements View.OnClickListener {
        private final MainActivity act;
        private final ParamRowHolder holder;
        ParamPillClick(MainActivity act, ParamRowHolder holder) {
            this.act = act;
            this.holder = holder;
        }
        @Override
        public void onClick(View v) {
            act.showParamNumberDialog(holder);
        }
    }

    private static final class ParamSeekListener implements SeekBar.OnSeekBarChangeListener {
        private final MainActivity act;
        private final ParamRowHolder holder;
        ParamSeekListener(MainActivity act, ParamRowHolder holder) {
            this.act = act;
            this.holder = holder;
        }
        @Override
        public void onProgressChanged(SeekBar seekBar, int progress, boolean fromUser) {
            if (!fromUser || holder.suppressCallback) return;
            EngineConfigSchema.ParamDef def = holder.def;
            int val = def.minVal + progress * Math.max(1, def.step);
            if (val > def.maxVal) val = def.maxVal;
            if (val < def.minVal) val = def.minVal;
            if (def.index == 57 && val < act.mEngineVals[4]) {
                val = act.mEngineVals[4];
                holder.suppressCallback = true;
                seekBar.setProgress(act.valueToProgress(def, val));
                holder.suppressCallback = false;
            }
            act.mEngineVals[def.index] = val;
            holder.valuePill.setText(act.formatParamValue(def, val));
            act.updateParamRowStyle(holder);
            act.updateChangeLegend();
        }
        @Override public void onStartTrackingTouch(SeekBar seekBar) {}
        @Override
        public void onStopTrackingTouch(SeekBar seekBar) {
            act.enforceCoupledBounds(holder.def.index);
            act.saveEngineToPrefs(true);
            act.onEngineParamEdited(holder.def.index);
        }
    }

    private static final class ParamDialogOk implements DialogInterface.OnClickListener {
        private final MainActivity act;
        private final EngineConfigSchema.ParamDef def;
        private final EditText et;
        ParamDialogOk(MainActivity act, EngineConfigSchema.ParamDef def, EditText et) {
            this.act = act;
            this.def = def;
            this.et = et;
        }
        @Override
        public void onClick(DialogInterface dialog, int which) {
            try {
                int v = Integer.parseInt(et.getText().toString().trim());
                if (v < def.minVal) v = def.minVal;
                if (v > def.maxVal) v = def.maxVal;
                act.mEngineVals[def.index] = v;
                act.refreshSingleParamView(def.index);
                act.enforceCoupledBounds(def.index);
                act.saveEngineToPrefs(true);
                act.onEngineParamEdited(def.index);
            } catch (NumberFormatException ignored) {
                Toast.makeText(act, act.tr("请输入有效整数", "Please enter a valid integer"), Toast.LENGTH_SHORT).show();
            }
        }
    }

    private static final class ParamDialogDefault implements DialogInterface.OnClickListener {
        private final MainActivity act;
        private final EngineConfigSchema.ParamDef def;
        ParamDialogDefault(MainActivity act, EngineConfigSchema.ParamDef def) {
            this.act = act;
            this.def = def;
        }
        @Override
        public void onClick(DialogInterface dialog, int which) {
            act.mEngineVals[def.index] = def.defVal;
            act.refreshSingleParamView(def.index);
            act.enforceCoupledBounds(def.index);
            act.saveEngineToPrefs(true);
            act.onEngineParamEdited(def.index);
        }
    }

    private static final class RacePillClick implements View.OnClickListener {
        private final MainActivity act;
        private final int fieldId;
        private final String title;
        RacePillClick(MainActivity act, int fieldId, String title) {
            this.act = act;
            this.fieldId = fieldId;
            this.title = title;
        }
        @Override
        public void onClick(View v) {
            act.showRaceNumberDialog(fieldId, title);
        }
    }

    private static final class RacePresetClick implements View.OnClickListener {
        private final MainActivity act;
        private final int fieldId;
        private final int presetVal;
        RacePresetClick(MainActivity act, int fieldId, int presetVal) {
            this.act = act;
            this.fieldId = fieldId;
            this.presetVal = presetVal;
        }
        @Override
        public void onClick(View v) {
            act.setRaceField(fieldId, presetVal);
        }
    }

    private static final class RaceDialogOk implements DialogInterface.OnClickListener {
        private final MainActivity act;
        private final int fieldId;
        private final boolean isElim;
        private final EditText et;
        RaceDialogOk(MainActivity act, int fieldId, boolean isElim, EditText et) {
            this.act = act;
            this.fieldId = fieldId;
            this.isElim = isElim;
            this.et = et;
        }
        @Override
        public void onClick(DialogInterface dialog, int which) {
            String txt = et.getText().toString().trim().replace(',', '.');
            try {
                if (isElim) {
                    double sec = txt.isEmpty() ? 0.0 : Double.parseDouble(txt);
                    int ms = sec > 0.0 ? (int) Math.max(50L, Math.round(sec * 1000.0)) : 0;
                    act.setRaceField(fieldId, ms);
                } else {
                    int v = txt.isEmpty() ? 0 : Math.max(0, Integer.parseInt(txt));
                    act.setRaceField(fieldId, v);
                }
            } catch (NumberFormatException ignored) {
                Toast.makeText(act, act.tr("请输入有效数值", "Please enter a valid number"), Toast.LENGTH_SHORT).show();
            }
        }
    }

    private static final class RaceDialogDefault implements DialogInterface.OnClickListener {
        private final MainActivity act;
        private final int fieldId;
        RaceDialogDefault(MainActivity act, int fieldId) {
            this.act = act;
            this.fieldId = fieldId;
        }
        @Override
        public void onClick(DialogInterface dialog, int which) {
            act.setRaceField(fieldId, 0);
        }
    }

    private static final class ProbeEnvTask implements Runnable {
        private final MainActivity act;
        ProbeEnvTask(MainActivity act) { this.act = act; }
        @Override
        public void run() {
            final boolean rootOk = act.runSuCommand("id") == 0;
            act.mHasRoot = rootOk;
            act.mRootChecked = true;
            if (rootOk) {
                act.readGameRaceCfgViaRoot();
            }
            act.mMainHandler.post(new ProbeEnvResult(act, rootOk));
        }
    }

    private static final class ProbeEnvResult implements Runnable {
        private final MainActivity act;
        private final boolean rootOk;
        ProbeEnvResult(MainActivity act, boolean rootOk) {
            this.act = act;
            this.rootOk = rootOk;
        }
        @Override
        public void run() {
            act.updateRootBadgeUi(rootOk);
            act.refreshAllRaceViews();
        }
    }

    private static final class SaveSyncTask implements Runnable {
        private final MainActivity act;
        SaveSyncTask(MainActivity act) { this.act = act; }
        @Override
        public void run() {
            if (!act.mRootChecked) {
                act.mHasRoot = act.runSuCommand("id") == 0;
                act.mRootChecked = true;
            }
            act.syncFilesViaRootIfAvailable();
            act.mMainHandler.post(new SaveSyncResult(act));
        }
    }

    private static final class SaveSyncResult implements Runnable {
        private final MainActivity act;
        SaveSyncResult(MainActivity act) { this.act = act; }
        @Override
        public void run() {
            String msg = act.mWorldReadableOk
                ? act.tr("配置已保存（返回游戏或重启即刻生效）", "Settings saved (active on return or restart)")
                : (act.mHasRoot
                    ? act.tr("配置已通过 Root 同步到游戏目录", "Settings synced to game folder via Root")
                    : act.tr("已保存到本地（请在 LSPosed 启用本模块）", "Saved locally (enable this module in LSPosed)"));
            Toast.makeText(act, msg, Toast.LENGTH_SHORT).show();
        }
    }

    private static final class ForceRestartTask implements Runnable {
        private final MainActivity act;
        ForceRestartTask(MainActivity act) { this.act = act; }
        @Override
        public void run() {
            if (!act.mRootChecked) {
                act.mHasRoot = act.runSuCommand("id") == 0;
                act.mRootChecked = true;
            }
            act.syncFilesViaRootIfAvailable();

            boolean usedRootKill = false;
            if (act.mHasRoot) {
                int rc = act.runSuCommand("am force-stop " + EngineConfigSchema.TARGET_PKG);
                usedRootKill = (rc == 0);
            }

            if (!usedRootKill) {
                try {
                    Intent killIntent = new Intent(EngineConfigSchema.ACTION_FORCE_KILL);
                    killIntent.setPackage(EngineConfigSchema.TARGET_PKG);
                    act.sendBroadcast(killIntent);
                } catch (Throwable ignored) {}
                try {
                    ActivityManager am = (ActivityManager) act.getSystemService(Context.ACTIVITY_SERVICE);
                    if (am != null) {
                        am.killBackgroundProcesses(EngineConfigSchema.TARGET_PKG);
                    }
                } catch (Throwable ignored) {}
            }

            try {
                Thread.sleep(usedRootKill ? 220L : 420L);
            } catch (InterruptedException ignored) {}

            act.mMainHandler.post(new ForceRestartFinish(act, usedRootKill));
        }
    }

    private static final class RootStartFallbackTask implements Runnable {
        private final MainActivity act;
        RootStartFallbackTask(MainActivity act) { this.act = act; }
        @Override
        public void run() {
            act.runSuCommand("am start -a android.intent.action.MAIN -c android.intent.category.LAUNCHER -n "
                + EngineConfigSchema.TARGET_ACTIVITY);
        }
    }

    private static final class ForceRestartFinish implements Runnable {
        private final MainActivity act;
        private final boolean usedRootKill;
        ForceRestartFinish(MainActivity act, boolean usedRootKill) {
            this.act = act;
            this.usedRootKill = usedRootKill;
        }
        @Override
        public void run() {
            boolean started = act.launchTargetGame();
            if (!started && usedRootKill) {
                new Thread(new RootStartFallbackTask(act)).start();
                started = true;
            }
            act.mTimeFrozen = false;
            act.mPrefs.edit().putBoolean(EngineConfigSchema.KEY_TIME_FROZEN, false).apply();
            act.commitCurrentAsBaseline();
            act.updateQuickLiveControlsUi();
            act.mLaunching = false;
            act.mBtnLaunch.setEnabled(true);
            act.mBtnLaunch.setText(act.tr("⚡ 强退并启动游戏", "⚡ Restart & Launch"));
            if (!started) {
                Toast.makeText(act, act.tr("启动游戏失败，请检查游戏是否已安装", "Failed to launch game. Check if A8++ is installed."), Toast.LENGTH_LONG).show();
            }
        }
    }

    // ------------------------------------------------------------------------
    // Activity Lifecycle & UI Construction
    // ------------------------------------------------------------------------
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
        if (strokeDp > 0) {
            d.setStroke(dp(strokeDp), stroke);
        }
        return d;
    }

    private GradientDrawable gradientPill(int startCol, int endCol, int radiusDp) {
        GradientDrawable d = new GradientDrawable(
            GradientDrawable.Orientation.LEFT_RIGHT, new int[]{startCol, endCol});
        d.setCornerRadius(dp(radiusDp));
        return d;
    }

    private String tr(String zh, String en) {
        return mIsEn ? en : zh;
    }

    private void updateRootBadgeUi(boolean rootOk) {
        if (mStatusRootBadge == null) return;
        mStatusRootBadge.setText(rootOk
            ? tr("● Root 强退已就绪", "● Root Ready")
            : tr("● 无 Root (IPC 强退)", "● No Root (IPC Kill)"));
        mStatusRootBadge.setTextColor(rootOk ? COL_GREEN : COL_CYAN);
    }

    private void showLanguagePickerDialog() {
        boolean sysZh = GuiLang.isSystemChinese();
        String sysLabel = sysZh ? "简体中文" : "English";
        String[] items = new String[] {
            tr("跟随系统 (" + sysLabel + ")", "Follow System (" + sysLabel + ")"),
            "简体中文",
            "English"
        };
        int checked = GuiLang.modeToIndex(mLangMode);
        AlertDialog.Builder b = new AlertDialog.Builder(this, android.R.style.Theme_DeviceDefault_Dialog_Alert);
        b.setTitle(tr("界面语言 / Language", "Language / 界面语言"));
        b.setSingleChoiceItems(items, checked, new LanguagePickClick(this));
        b.setNegativeButton(tr("取消", "Cancel"), null);
        b.show();
    }

    private void applyLanguageSelection(String newMode) {
        String norm = GuiLang.normalizeMode(newMode);
        GuiLang.saveMode(mPrefs, norm);
        boolean newIsEn = GuiLang.isEnglish(norm);
        boolean changed = !norm.equals(mLangMode) || (newIsEn != mIsEn);
        mLangMode = norm;
        mIsEn = newIsEn;
        if (!changed) return;

        boolean[] savedCatExpanded = new boolean[EngineConfigSchema.CATEGORY_TITLES.length];
        for (int i = 0; i < mCategoryCards.size(); ++i) {
            CategoryCardHolder c = mCategoryCards.get(i);
            if (c.category >= 0 && c.category < savedCatExpanded.length) {
                savedCatExpanded[c.category] = c.expanded;
            }
        }
        boolean savedRaceExpanded = (mRaceCard == null) || mRaceCard.expanded;
        int savedScrollY = (mMainScroll != null) ? mMainScroll.getScrollY() : 0;

        dismissManageDialog();
        buildUi(savedCatExpanded, Boolean.valueOf(savedRaceExpanded));
        if (mMainScroll != null && savedScrollY > 0) {
            mMainScroll.post(new RestoreScrollTask(mMainScroll, savedScrollY));
        }
    }

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        mDensity = getResources().getDisplayMetrics().density;

        Window w = getWindow();
        if (w != null) {
            w.addFlags(WindowManager.LayoutParams.FLAG_DRAWS_SYSTEM_BAR_BACKGROUNDS);
            w.setStatusBarColor(COL_BG);
            w.setNavigationBarColor(0xFF0E1420);
        }

        initPreferences();
        loadValuesFromPrefs();
        buildUi(null, null);
        mUiBuilt = true;
        ConfigBridgeProvider.setLiveListener(mBridgeListener);
        probeEnvironmentAsync();
    }

    @Override
    protected void onResume() {
        super.onResume();
        if (mUiBuilt) {
            reloadFromPrefsAndRefreshUi();
        }
    }

    @Override
    protected void onDestroy() {
        ConfigBridgeProvider.setLiveListener(null);
        dismissManageDialog();
        super.onDestroy();
    }

    private void reloadFromPrefsAndRefreshUi() {
        if (mPrefs == null || !mUiBuilt || isFinishing() || isDestroyed()) return;
        int[] loaded = EngineConfigSchema.readEngineArray(mPrefs);
        System.arraycopy(loaded, 0, mEngineVals, 0, mEngineVals.length);
        mRaceRacers    = mPrefs.getInt(EngineConfigSchema.KEY_RACE_RACERS, 0);
        mRaceLaps      = mPrefs.getInt(EngineConfigSchema.KEY_RACE_LAPS, 0);
        mRaceElimMs    = mPrefs.getInt(EngineConfigSchema.KEY_RACE_ELIM_MS, 0);
        mRaceKnockdown = mPrefs.getInt(EngineConfigSchema.KEY_RACE_KD, 0);
        mRaceTraffic   = mPrefs.getInt(EngineConfigSchema.KEY_RACE_TRAFFIC, 0);
        mRaceTs        = mPrefs.getLong(EngineConfigSchema.KEY_RACE_TS, 0L);
        mUserPresets.clear();
        mUserPresets.addAll(UserPresetStore.loadAll(mPrefs));
        mActivePresetId = mPrefs.getString(UserPresetStore.KEY_ACTIVE_PRESET_ID, "");
        mTimeFrozen = mPrefs.getBoolean(EngineConfigSchema.KEY_TIME_FROZEN, false);
        refreshAllParamViews();
        refreshAllRaceViews();
        rebuildUserPresetChips();
        refreshManageDialogIfShowing();
    }

    @SuppressWarnings("deprecation")
    private void initPreferences() {
        try {
            mPrefs = getSharedPreferences(EngineConfigSchema.PREFS_NAME, Context.MODE_WORLD_READABLE);
            mWorldReadableOk = true;
        } catch (SecurityException e) {
            mPrefs = getSharedPreferences(EngineConfigSchema.PREFS_NAME, Context.MODE_PRIVATE);
            mWorldReadableOk = false;
        }
    }

    private void loadValuesFromPrefs() {
        int[] loaded = EngineConfigSchema.readEngineArray(mPrefs);
        System.arraycopy(loaded, 0, mEngineVals, 0, mEngineVals.length);
        mRaceRacers    = mPrefs.getInt(EngineConfigSchema.KEY_RACE_RACERS, 0);
        mRaceLaps      = mPrefs.getInt(EngineConfigSchema.KEY_RACE_LAPS, 0);
        mRaceElimMs    = mPrefs.getInt(EngineConfigSchema.KEY_RACE_ELIM_MS, 0);
        mRaceKnockdown = mPrefs.getInt(EngineConfigSchema.KEY_RACE_KD, 0);
        mRaceTraffic   = mPrefs.getInt(EngineConfigSchema.KEY_RACE_TRAFFIC, 0);
        mRaceTs        = mPrefs.getLong(EngineConfigSchema.KEY_RACE_TS, 0L);

        mUserPresets.clear();
        mUserPresets.addAll(UserPresetStore.loadAll(mPrefs));
        mActivePresetId = mPrefs.getString(UserPresetStore.KEY_ACTIVE_PRESET_ID, "");

        mLangMode = GuiLang.readMode(mPrefs);
        mIsEn = GuiLang.isEnglish(mLangMode);
        mTimeFrozen = mPrefs.getBoolean(EngineConfigSchema.KEY_TIME_FROZEN, false);
        loadOrInitBaseline();
    }

    private void loadOrInitBaseline() {
        String engRaw = mPrefs.getString(EngineConfigSchema.KEY_BASELINE_ENGINE, "");
        String raceRaw = mPrefs.getString(EngineConfigSchema.KEY_BASELINE_RACE, "");
        if (engRaw == null || engRaw.isEmpty()) {
            commitCurrentAsBaselineInternal(false);
            return;
        }
        System.arraycopy(mEngineVals, 0, mBaseEngineVals, 0, mBaseEngineVals.length);
        String[] parts = engRaw.split(",");
        for (int i = 0; i < parts.length && i < mBaseEngineVals.length; ++i) {
            try {
                mBaseEngineVals[i] = Integer.parseInt(parts[i].trim());
            } catch (NumberFormatException ignored) {}
        }
        mBaseRacers = mRaceRacers;
        mBaseLaps = mRaceLaps;
        mBaseElimMs = mRaceElimMs;
        mBaseKnockdown = mRaceKnockdown;
        mBaseTraffic = mRaceTraffic;
        if (raceRaw != null && !raceRaw.isEmpty()) {
            String[] rp = raceRaw.split(",");
            if (rp.length >= 5) {
                try {
                    mBaseRacers = Integer.parseInt(rp[0].trim());
                    mBaseLaps = Integer.parseInt(rp[1].trim());
                    mBaseElimMs = Integer.parseInt(rp[2].trim());
                    mBaseKnockdown = Integer.parseInt(rp[3].trim());
                    mBaseTraffic = Integer.parseInt(rp[4].trim());
                } catch (NumberFormatException ignored) {}
            }
        }
    }

    private void commitCurrentAsBaselineInternal(boolean refreshUi) {
        System.arraycopy(mEngineVals, 0, mBaseEngineVals, 0, mBaseEngineVals.length);
        mBaseRacers = mRaceRacers;
        mBaseLaps = mRaceLaps;
        mBaseElimMs = mRaceElimMs;
        mBaseKnockdown = mRaceKnockdown;
        mBaseTraffic = mRaceTraffic;

        StringBuilder eb = new StringBuilder(256);
        for (int i = 0; i < mBaseEngineVals.length; ++i) {
            if (i > 0) eb.append(',');
            eb.append(mBaseEngineVals[i]);
        }
        String rb = mBaseRacers + "," + mBaseLaps + "," + mBaseElimMs + "," + mBaseKnockdown + "," + mBaseTraffic;
        mPrefs.edit()
            .putString(EngineConfigSchema.KEY_BASELINE_ENGINE, eb.toString())
            .putString(EngineConfigSchema.KEY_BASELINE_RACE, rb)
            .apply();
        if (refreshUi) {
            updateAllModifiedStyles();
        }
    }

    private void commitCurrentAsBaseline() {
        commitCurrentAsBaselineInternal(true);
    }

    private void sendGameBroadcast(String action, String extraKey, boolean extraVal) {
        try {
            Intent it = new Intent(action);
            it.setPackage(EngineConfigSchema.TARGET_PKG);
            if (extraKey != null) it.putExtra(extraKey, extraVal);
            sendBroadcast(it);
        } catch (Throwable ignored) {}
    }

    private void onEngineParamEdited(int idx) {
        updateAllModifiedStyles();
        if (idx == 68 || idx == 71) {
            updateQuickLiveControlsUi();
            if (idx == 68) {
                sendGameBroadcast(EngineConfigSchema.ACTION_OVERLAY_STATE, "enabled", mEngineVals[68] != 0);
            }
        }
        sendGameBroadcast(EngineConfigSchema.ACTION_LIVE_SYNC, null, false);
    }

    private void applyCinemaModeToggle(boolean enable) {
        if (enable) {
            mPreCinemaAutopilot = mEngineVals[69];
            mPreCinemaHideHud   = mEngineVals[70];
            mRestoreApOnCinemaExit  = (mEngineVals[69] == 0);
            mRestoreHudOnCinemaExit = (mEngineVals[70] == 0);
            mEngineVals[71] = 1;
            mEngineVals[69] = 1;
            mEngineVals[70] = 1;
        } else {
            mEngineVals[71] = 0;
            if (mRestoreApOnCinemaExit) {
                mEngineVals[69] = mPreCinemaAutopilot;
                mRestoreApOnCinemaExit = false;
            }
            if (mRestoreHudOnCinemaExit) {
                mEngineVals[70] = mPreCinemaHideHud;
                mRestoreHudOnCinemaExit = false;
            }
        }
        refreshSingleParamView(71);
        refreshSingleParamView(69);
        refreshSingleParamView(70);
        saveEngineToPrefs(true);
        onEngineParamEdited(71);
    }

    private void onToggleQuickCinemaClicked() {
        applyCinemaModeToggle(mEngineVals[71] == 0);
    }

    private void onToggleTimeFreezeClicked() {
        mTimeFrozen = !mTimeFrozen;
        mPrefs.edit().putBoolean(EngineConfigSchema.KEY_TIME_FROZEN, mTimeFrozen).commit();
        updateQuickLiveControlsUi();
        sendGameBroadcast(EngineConfigSchema.ACTION_TIME_FREEZE, "frozen", mTimeFrozen);
        Toast.makeText(this, mTimeFrozen
            ? tr("已发送：时间停止", "Sent: Time Frozen")
            : tr("已发送：恢复时间", "Sent: Time Resumed"), Toast.LENGTH_SHORT).show();
    }

    private void onToggleQuickOverlayClicked() {
        mEngineVals[68] = (mEngineVals[68] == 0) ? 1 : 0;
        refreshSingleParamView(68);
        saveEngineToPrefs(true);
        onEngineParamEdited(68);
    }

    private void updateQuickLiveControlsUi() {
        if (mBtnTimeFreeze != null) {
            if (mTimeFrozen) {
                mBtnTimeFreeze.setText(tr("恢复时间（已停时）", "Resume Time (Frozen)"));
                mBtnTimeFreeze.setTextColor(0xFFFFD580);
                mBtnTimeFreeze.setBackground(roundRect(0xFF331D08, COL_AMBER, 1, 10));
                mBtnTimeFreeze.setCompoundDrawables(
                    InGameOverlay.makeSymbolDrawable(false, 0xFFFFD580, dp(13)), null, null, null);
                mBtnTimeFreeze.setCompoundDrawablePadding(dp(6));
            } else {
                mBtnTimeFreeze.setText(tr("时间停止", "Freeze Time"));
                mBtnTimeFreeze.setTextColor(COL_CYAN);
                mBtnTimeFreeze.setBackground(roundRect(COL_CYAN_BG, COL_CYAN, 1, 10));
                mBtnTimeFreeze.setCompoundDrawables(
                    InGameOverlay.makeSymbolDrawable(true, COL_CYAN, dp(13)), null, null, null);
                mBtnTimeFreeze.setCompoundDrawablePadding(dp(6));
            }
        }
        if (mBtnQuickCinema != null) {
            boolean on = mEngineVals[71] != 0;
            if (on) {
                mBtnQuickCinema.setText(tr("● 电影：开", "● Cinema: ON"));
                mBtnQuickCinema.setTextColor(0xFFFFD580);
                mBtnQuickCinema.setBackground(roundRect(0xFF331D08, COL_AMBER, 1, 10));
            } else {
                mBtnQuickCinema.setText(tr("○ 电影模式", "○ Cinema"));
                mBtnQuickCinema.setTextColor(COL_TEXT_SEC);
                mBtnQuickCinema.setBackground(roundRect(COL_SURFACE_ALT, COL_BORDER, 1, 10));
            }
        }
        if (mBtnQuickOverlay != null) {
            boolean on = mEngineVals[68] != 0;
            if (on) {
                mBtnQuickOverlay.setText(tr("● 悬浮窗：开", "● Overlay: ON"));
                mBtnQuickOverlay.setTextColor(COL_GREEN);
                mBtnQuickOverlay.setBackground(roundRect(COL_GREEN_BG, COL_GREEN, 1, 10));
            } else {
                mBtnQuickOverlay.setText(tr("○ 悬浮窗：关", "○ Overlay: OFF"));
                mBtnQuickOverlay.setTextColor(COL_TEXT_SEC);
                mBtnQuickOverlay.setBackground(roundRect(COL_SURFACE_ALT, COL_BORDER, 1, 10));
            }
        }
    }

    private void setActivePresetId(String id) {
        mActivePresetId = (id != null) ? id : "";
        mPrefs.edit().putString(UserPresetStore.KEY_ACTIVE_PRESET_ID, mActivePresetId).commit();
    }

    private void saveEngineToPrefs(boolean syncCommit) {
        SharedPreferences.Editor ed = mPrefs.edit();
        for (int i = 0; i < EngineConfigSchema.PARAMS.length; ++i) {
            EngineConfigSchema.ParamDef def = EngineConfigSchema.PARAMS[i];
            if (def.isBool) {
                ed.putBoolean(def.key, mEngineVals[def.index] != 0);
            } else {
                ed.putInt(def.key, mEngineVals[def.index]);
            }
        }
        if (syncCommit) ed.commit();
        else ed.apply();
    }

    private void saveRaceToPrefs(boolean syncCommit) {
        mRaceTs = System.currentTimeMillis();
        SharedPreferences.Editor ed = mPrefs.edit();
        ed.putInt(EngineConfigSchema.KEY_RACE_RACERS, mRaceRacers);
        ed.putInt(EngineConfigSchema.KEY_RACE_LAPS, mRaceLaps);
        ed.putInt(EngineConfigSchema.KEY_RACE_ELIM_MS, mRaceElimMs);
        ed.putInt(EngineConfigSchema.KEY_RACE_KD, mRaceKnockdown);
        ed.putInt(EngineConfigSchema.KEY_RACE_TRAFFIC, mRaceTraffic);
        ed.putLong(EngineConfigSchema.KEY_RACE_TS, mRaceTs);
        if (syncCommit) ed.commit();
        else ed.apply();
    }

    private void buildUi(boolean[] savedCatExpanded, Boolean savedRaceExpanded) {
        mParamRows.clear();
        mCategoryCards.clear();
        mRaceRows.clear();
        mRaceCard = null;

        LinearLayout root = new LinearLayout(this);
        root.setOrientation(LinearLayout.VERTICAL);
        root.setBackgroundColor(COL_BG);

        // 1. Header
        LinearLayout header = new LinearLayout(this);
        header.setOrientation(LinearLayout.VERTICAL);
        header.setBackgroundColor(0xFF0E1420);
        header.setPadding(dp(16), dp(14), dp(16), dp(12));

        LinearLayout titleRow = new LinearLayout(this);
        titleRow.setOrientation(LinearLayout.HORIZONTAL);
        titleRow.setGravity(Gravity.CENTER_VERTICAL);

        TextView tvTitle = new TextView(this);
        tvTitle.setText("A8++ MassiveRace");
        tvTitle.setTextColor(COL_TEXT_PRI);
        tvTitle.setTextSize(TypedValue.COMPLEX_UNIT_SP, 20f);
        tvTitle.setTypeface(Typeface.DEFAULT_BOLD);
        titleRow.addView(tvTitle, new LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 1f));

        TextView btnLang = new TextView(this);
        btnLang.setText(mIsEn ? "🌐 EN ▾" : "🌐 中文 ▾");
        btnLang.setTextColor(COL_TEXT_PRI);
        btnLang.setTextSize(TypedValue.COMPLEX_UNIT_SP, 11f);
        btnLang.setTypeface(Typeface.DEFAULT_BOLD);
        btnLang.setBackground(roundRect(COL_SURFACE_ALT, COL_CYAN, 1, 10));
        btnLang.setPadding(dp(8), dp(3), dp(8), dp(3));
        btnLang.setOnClickListener(new ActionButtonClick(this, 7));
        titleRow.addView(btnLang);

        addHSpacer(titleRow, 6);

        TextView tvVer = new TextView(this);
        tvVer.setText(tr("v2.3 控制台", "v2.3 Panel"));
        tvVer.setTextColor(COL_CYAN);
        tvVer.setTextSize(TypedValue.COMPLEX_UNIT_SP, 11f);
        tvVer.setTypeface(Typeface.MONOSPACE, Typeface.BOLD);
        tvVer.setBackground(roundRect(COL_CYAN_BG, COL_CYAN, 1, 10));
        tvVer.setPadding(dp(8), dp(3), dp(8), dp(3));
        titleRow.addView(tvVer);
        header.addView(titleRow);

        TextView tvSub = new TextView(this);
        tvSub.setText(tr(
            "Asphalt 8++ 渲染、轨道车、物理气泡与赛事参数调节",
            "Asphalt 8++ Render, Rail, Physics Bubble & Quick Race Tuning"));
        tvSub.setTextColor(COL_TEXT_SEC);
        tvSub.setTextSize(TypedValue.COMPLEX_UNIT_SP, 12f);
        LinearLayout.LayoutParams subLp = new LinearLayout.LayoutParams(
            ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT);
        subLp.topMargin = dp(2);
        header.addView(tvSub, subLp);

        // Status badges row
        HorizontalScrollView badgeScroll = new HorizontalScrollView(this);
        badgeScroll.setHorizontalScrollBarEnabled(false);
        LinearLayout.LayoutParams badgeRowLp = new LinearLayout.LayoutParams(
            ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT);
        badgeRowLp.topMargin = dp(10);

        LinearLayout badgeRow = new LinearLayout(this);
        badgeRow.setOrientation(LinearLayout.HORIZONTAL);

        mStatusXspBadge = makeStatusBadge(
            mWorldReadableOk
                ? tr("● LSPosed 共享配置已激活", "● LSPosed SharedPrefs Active")
                : tr("● LSPosed 未激活 (仅本地)", "● LSPosed Inactive (Local Only)"),
            mWorldReadableOk ? COL_GREEN : COL_AMBER);
        mStatusRootBadge = makeStatusBadge(tr("● 检测 Root...", "● Checking Root..."), COL_TEXT_SEC);
        if (mRootChecked) {
            updateRootBadgeUi(mHasRoot);
        }
        mStatusGameBadge = makeStatusBadge(
            isGameInstalled()
                ? tr("● A8++ 已安装", "● A8++ Installed")
                : tr("● 未找到 A8++", "● A8++ Not Found"),
            isGameInstalled() ? COL_CYAN : COL_AMBER);

        badgeRow.addView(mStatusXspBadge);
        addHSpacer(badgeRow, 6);
        badgeRow.addView(mStatusRootBadge);
        addHSpacer(badgeRow, 6);
        badgeRow.addView(mStatusGameBadge);
        badgeScroll.addView(badgeRow);
        header.addView(badgeScroll, badgeRowLp);

        // Quick live actions row: Time Freeze/Resume + Floating Overlay toggle
        LinearLayout quickBar = new LinearLayout(this);
        quickBar.setOrientation(LinearLayout.HORIZONTAL);
        LinearLayout.LayoutParams qbLp = new LinearLayout.LayoutParams(
            ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT);
        qbLp.topMargin = dp(9);

        mBtnTimeFreeze = new TextView(this);
        mBtnTimeFreeze.setGravity(Gravity.CENTER);
        mBtnTimeFreeze.setTextSize(TypedValue.COMPLEX_UNIT_SP, 12.5f);
        mBtnTimeFreeze.setTypeface(Typeface.DEFAULT_BOLD);
        mBtnTimeFreeze.setPadding(dp(10), dp(8), dp(10), dp(8));
        mBtnTimeFreeze.setOnClickListener(new ActionButtonClick(this, 8));
        quickBar.addView(mBtnTimeFreeze, new LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 1.05f));

        addHSpacer(quickBar, 6);

        mBtnQuickCinema = new TextView(this);
        mBtnQuickCinema.setGravity(Gravity.CENTER);
        mBtnQuickCinema.setTextSize(TypedValue.COMPLEX_UNIT_SP, 12f);
        mBtnQuickCinema.setTypeface(Typeface.DEFAULT_BOLD);
        mBtnQuickCinema.setPadding(dp(6), dp(8), dp(6), dp(8));
        mBtnQuickCinema.setOnClickListener(new ActionButtonClick(this, 20));
        quickBar.addView(mBtnQuickCinema, new LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 0.95f));

        addHSpacer(quickBar, 6);

        mBtnQuickOverlay = new TextView(this);
        mBtnQuickOverlay.setGravity(Gravity.CENTER);
        mBtnQuickOverlay.setTextSize(TypedValue.COMPLEX_UNIT_SP, 12f);
        mBtnQuickOverlay.setTypeface(Typeface.DEFAULT_BOLD);
        mBtnQuickOverlay.setPadding(dp(6), dp(8), dp(6), dp(8));
        mBtnQuickOverlay.setOnClickListener(new ActionButtonClick(this, 9));
        quickBar.addView(mBtnQuickOverlay, new LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 0.95f));

        header.addView(quickBar, qbLp);
        updateQuickLiveControlsUi();

        // Modified parameter color legend (visible whenever params differ from last game launch)
        mChangeLegend = new TextView(this);
        mChangeLegend.setTextSize(TypedValue.COMPLEX_UNIT_SP, 11f);
        mChangeLegend.setPadding(dp(10), dp(5), dp(10), dp(5));
        mChangeLegend.setBackground(roundRect(0xFF111827, COL_BORDER, 1, 8));
        mChangeLegend.setVisibility(View.GONE);
        LinearLayout.LayoutParams clLp = new LinearLayout.LayoutParams(
            ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT);
        clLp.topMargin = dp(7);
        header.addView(mChangeLegend, clLp);

        // Search box
        mSearchBox = new EditText(this);
        mSearchBox.setSingleLine(true);
        mSearchBox.setHint(tr(
            "搜索参数（例如：无敌、氮气、重量、撞飞、轨道、渲染、HUD）",
            "Search params (e.g. god, nitro, weight, speed, rail, render, HUD)"));
        mSearchBox.setHintTextColor(COL_TEXT_DIM);
        mSearchBox.setTextColor(COL_TEXT_PRI);
        mSearchBox.setTextSize(TypedValue.COMPLEX_UNIT_SP, 13f);
        mSearchBox.setBackground(roundRect(COL_SURFACE, COL_BORDER, 1, 10));
        mSearchBox.setPadding(dp(12), dp(8), dp(12), dp(8));
        if (!mSearchQuery.isEmpty()) {
            mSearchBox.setText(mSearchQuery);
            mSearchBox.setSelection(mSearchQuery.length());
        }
        LinearLayout.LayoutParams searchLp = new LinearLayout.LayoutParams(
            ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT);
        searchLp.topMargin = dp(10);
        header.addView(mSearchBox, searchLp);
        mSearchBox.addTextChangedListener(new SearchWatcher(this));

        root.addView(header, new LinearLayout.LayoutParams(
            ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT));

        View topDiv = new View(this);
        topDiv.setBackgroundColor(COL_BORDER);
        root.addView(topDiv, new LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, dp(1)));

        // 2. Scrollable content
        mMainScroll = new ScrollView(this);
        mMainScroll.setFillViewport(true);
        LinearLayout content = new LinearLayout(this);
        content.setOrientation(LinearLayout.VERTICAL);
        content.setPadding(dp(12), dp(12), dp(12), dp(18));

        // Preset Management Card (User presets + Anti-misclick System presets + Undo)
        content.addView(buildPresetManagementCard());

        int[] catOrder = new int[] {
            EngineConfigSchema.CAT_UTILITY,
            EngineConfigSchema.CAT_CHEAT,
            EngineConfigSchema.CAT_RENDER,
            EngineConfigSchema.CAT_PHYSICS,
            EngineConfigSchema.CAT_QUALITY,
            EngineConfigSchema.CAT_HUD,
            EngineConfigSchema.CAT_TRAFFIC,
            EngineConfigSchema.CAT_ADVANCED
        };
        for (int ci = 0; ci < catOrder.length; ++ci) {
            int cat = catOrder[ci];
            boolean expandDefault = (savedCatExpanded != null && cat < savedCatExpanded.length)
                ? savedCatExpanded[cat]
                : (cat == EngineConfigSchema.CAT_UTILITY || cat == EngineConfigSchema.CAT_CHEAT || cat == EngineConfigSchema.CAT_RENDER);
            CategoryCardHolder card = buildEngineCategoryCard(cat, expandDefault);
            mCategoryCards.add(card);
            content.addView(card.cardRoot);
            if (cat == EngineConfigSchema.CAT_CHEAT) {
                boolean raceExp = (savedRaceExpanded != null) ? savedRaceExpanded.booleanValue() : true;
                mRaceCard = buildQuickRaceCard(raceExp);
                content.addView(mRaceCard.cardRoot);
            }
        }

        mMainScroll.addView(content, new ViewGroup.LayoutParams(
            ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT));
        root.addView(mMainScroll, new LinearLayout.LayoutParams(
            ViewGroup.LayoutParams.MATCH_PARENT, 0, 1f));

        // 3. Pinned bottom bar
        View botDiv = new View(this);
        botDiv.setBackgroundColor(COL_BORDER);
        root.addView(botDiv, new LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, dp(1)));

        LinearLayout bottomBar = new LinearLayout(this);
        bottomBar.setOrientation(LinearLayout.HORIZONTAL);
        bottomBar.setGravity(Gravity.CENTER_VERTICAL);
        bottomBar.setBackgroundColor(0xFF0E1420);
        bottomBar.setPadding(dp(12), dp(10), dp(12), dp(12));

        mBtnSave = new Button(this);
        mBtnSave.setAllCaps(false);
        mBtnSave.setText(tr("保存配置", "Save"));
        mBtnSave.setTextColor(COL_CYAN);
        mBtnSave.setTextSize(TypedValue.COMPLEX_UNIT_SP, 14f);
        mBtnSave.setTypeface(Typeface.DEFAULT_BOLD);
        mBtnSave.setBackground(roundRect(COL_SURFACE_ALT, COL_CYAN, 1, 12));
        mBtnSave.setPadding(dp(14), dp(12), dp(14), dp(12));
        mBtnSave.setOnClickListener(new ActionButtonClick(this, 1));
        bottomBar.addView(mBtnSave, new LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 1f));

        addHSpacer(bottomBar, 10);

        mBtnLaunch = new Button(this);
        mBtnLaunch.setAllCaps(false);
        mBtnLaunch.setEnabled(!mLaunching);
        mBtnLaunch.setText(mLaunching
            ? tr("正在强退并重启...", "Restarting game...")
            : tr("⚡ 强退并启动游戏", "⚡ Restart & Launch"));
        mBtnLaunch.setTextColor(Color.WHITE);
        mBtnLaunch.setTextSize(TypedValue.COMPLEX_UNIT_SP, 15f);
        mBtnLaunch.setTypeface(Typeface.DEFAULT_BOLD);
        mBtnLaunch.setBackground(gradientPill(COL_ORANGE_1, COL_ORANGE_2, 12));
        mBtnLaunch.setPadding(dp(16), dp(12), dp(16), dp(12));
        mBtnLaunch.setOnClickListener(new ActionButtonClick(this, 2));
        bottomBar.addView(mBtnLaunch, new LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 2.2f));

        root.addView(bottomBar, new LinearLayout.LayoutParams(
            ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT));

        root.setOnApplyWindowInsetsListener(new InsetsApplier(this, header, bottomBar));
        setContentView(root);

        updateChangeLegend();
        if (!mSearchQuery.isEmpty()) {
            applySearchFilter(mSearchQuery);
        }
    }

    private TextView makeStatusBadge(String text, int color) {
        TextView tv = new TextView(this);
        tv.setText(text);
        tv.setTextColor(color);
        tv.setTextSize(TypedValue.COMPLEX_UNIT_SP, 10.5f);
        tv.setTypeface(Typeface.DEFAULT_BOLD);
        tv.setBackground(roundRect(COL_SURFACE, COL_BORDER, 1, 8));
        tv.setPadding(dp(8), dp(4), dp(8), dp(4));
        return tv;
    }

    private void addHSpacer(LinearLayout parent, int widthDp) {
        View sp = new View(this);
        parent.addView(sp, new LinearLayout.LayoutParams(dp(widthDp), dp(1)));
    }

    // ------------------------------------------------------------------------
    // Preset Management Card (User Presets + Protected System Presets + Undo)
    // ------------------------------------------------------------------------
    private View buildPresetManagementCard() {
        LinearLayout card = new LinearLayout(this);
        card.setOrientation(LinearLayout.VERTICAL);
        card.setBackground(roundRect(COL_SURFACE, COL_BORDER, 1, 14));
        card.setPadding(dp(14), dp(12), dp(14), dp(12));
        LinearLayout.LayoutParams cardLp = new LinearLayout.LayoutParams(
            ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT);
        cardLp.bottomMargin = dp(10);
        card.setLayoutParams(cardLp);

        // Top header row: title + [+ 新建预设] + [管理]
        LinearLayout topRow = new LinearLayout(this);
        topRow.setOrientation(LinearLayout.HORIZONTAL);
        topRow.setGravity(Gravity.CENTER_VERTICAL);

        LinearLayout titleCol = new LinearLayout(this);
        titleCol.setOrientation(LinearLayout.VERTICAL);

        TextView tvTitle = new TextView(this);
        tvTitle.setText(tr("我的预设与方案管理", "Presets & Profiles"));
        tvTitle.setTextColor(COL_TEXT_PRI);
        tvTitle.setTextSize(TypedValue.COMPLEX_UNIT_SP, 15f);
        tvTitle.setTypeface(Typeface.DEFAULT_BOLD);
        titleCol.addView(tvTitle);

        mPresetActiveSub = new TextView(this);
        mPresetActiveSub.setTextColor(COL_TEXT_SEC);
        mPresetActiveSub.setTextSize(TypedValue.COMPLEX_UNIT_SP, 11f);
        titleCol.addView(mPresetActiveSub);

        topRow.addView(titleCol, new LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 1f));

        TextView btnNew = new TextView(this);
        btnNew.setText(tr("+ 新建预设", "+ New"));
        btnNew.setTextColor(COL_GREEN);
        btnNew.setTextSize(TypedValue.COMPLEX_UNIT_SP, 12f);
        btnNew.setTypeface(Typeface.DEFAULT_BOLD);
        btnNew.setBackground(roundRect(COL_GREEN_BG, COL_GREEN, 1, 14));
        btnNew.setPadding(dp(10), dp(5), dp(10), dp(5));
        btnNew.setOnClickListener(new ActionButtonClick(this, 4));
        topRow.addView(btnNew);

        addHSpacer(topRow, 6);

        TextView btnManage = new TextView(this);
        btnManage.setText(tr("管理", "Manage"));
        btnManage.setTextColor(COL_CYAN);
        btnManage.setTextSize(TypedValue.COMPLEX_UNIT_SP, 12f);
        btnManage.setTypeface(Typeface.DEFAULT_BOLD);
        btnManage.setBackground(roundRect(COL_CYAN_BG, COL_CYAN, 1, 14));
        btnManage.setPadding(dp(10), dp(5), dp(10), dp(5));
        btnManage.setOnClickListener(new ActionButtonClick(this, 5));
        topRow.addView(btnManage);

        card.addView(topRow);

        // Undo Banner (hidden until a preset switch or reset happens)
        mUndoBanner = new TextView(this);
        mUndoBanner.setTextColor(COL_AMBER);
        mUndoBanner.setTextSize(TypedValue.COMPLEX_UNIT_SP, 12f);
        mUndoBanner.setTypeface(Typeface.DEFAULT_BOLD);
        mUndoBanner.setGravity(Gravity.CENTER_VERTICAL);
        mUndoBanner.setBackground(roundRect(0xFF2B210B, COL_AMBER, 1, 10));
        mUndoBanner.setPadding(dp(10), dp(7), dp(10), dp(7));
        mUndoBanner.setOnClickListener(new ActionButtonClick(this, 6));
        if (mHasUndo) {
            mUndoBanner.setText(tr(
                "↩ 撤回「" + mUndoLabelZh + "」，恢复切换前的参数",
                "↩ Undo \"" + mUndoLabelEn + "\" & restore previous settings"));
            mUndoBanner.setVisibility(View.VISIBLE);
        } else {
            mUndoBanner.setVisibility(View.GONE);
        }
        LinearLayout.LayoutParams undoLp = new LinearLayout.LayoutParams(
            ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT);
        undoLp.topMargin = dp(8);
        card.addView(mUndoBanner, undoLp);

        // User presets horizontal strip
        HorizontalScrollView userHsv = new HorizontalScrollView(this);
        userHsv.setHorizontalScrollBarEnabled(false);
        LinearLayout.LayoutParams userHsvLp = new LinearLayout.LayoutParams(
            ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT);
        userHsvLp.topMargin = dp(9);
        mUserPresetsRow = new LinearLayout(this);
        mUserPresetsRow.setOrientation(LinearLayout.HORIZONTAL);
        mUserPresetsRow.setGravity(Gravity.CENTER_VERTICAL);
        userHsv.addView(mUserPresetsRow);
        card.addView(userHsv, userHsvLp);

        rebuildUserPresetChips();

        // Divider + System presets label
        View div = new View(this);
        div.setBackgroundColor(0xFF1D2940);
        LinearLayout.LayoutParams divLp = new LinearLayout.LayoutParams(
            ViewGroup.LayoutParams.MATCH_PARENT, dp(1));
        divLp.topMargin = dp(9);
        divLp.bottomMargin = dp(7);
        card.addView(div, divLp);

        TextView sysLabel = new TextView(this);
        sysLabel.setText(tr(
            "系统预设（点击需二次确认防误触 · 长按可复制为我的预设）",
            "Built-in Presets (tap confirms before apply · long-press to copy)"));
        sysLabel.setTextColor(COL_TEXT_DIM);
        sysLabel.setTextSize(TypedValue.COMPLEX_UNIT_SP, 10.5f);
        card.addView(sysLabel);

        HorizontalScrollView sysHsv = new HorizontalScrollView(this);
        sysHsv.setHorizontalScrollBarEnabled(false);
        LinearLayout.LayoutParams sysHsvLp = new LinearLayout.LayoutParams(
            ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT);
        sysHsvLp.topMargin = dp(6);

        LinearLayout sysRow = new LinearLayout(this);
        sysRow.setOrientation(LinearLayout.HORIZONTAL);

        for (int i = 0; i < mBuiltins.length; ++i) {
            if (i > 0) addHSpacer(sysRow, 7);
            UserPresetStore.BuiltinPreset bp = mBuiltins[i];
            TextView chip = new TextView(this);
            chip.setText(bp.getName(mIsEn));
            chip.setTextColor(bp.accentColor);
            chip.setTextSize(TypedValue.COMPLEX_UNIT_SP, 12f);
            chip.setTypeface(Typeface.DEFAULT_BOLD);
            chip.setBackground(roundRect(COL_SURFACE_ALT, bp.accentColor, 1, 16));
            chip.setPadding(dp(11), dp(6), dp(11), dp(6));
            chip.setOnClickListener(new ActionButtonClick(this, 10 + i));
            chip.setOnLongClickListener(new BuiltinPresetLongClick(this, i));
            sysRow.addView(chip);
        }

        addHSpacer(sysRow, 7);
        TextView resetChip = new TextView(this);
        resetChip.setText(tr("重置全部", "Reset All"));
        resetChip.setTextColor(COL_TEXT_SEC);
        resetChip.setTextSize(TypedValue.COMPLEX_UNIT_SP, 12f);
        resetChip.setBackground(roundRect(COL_SURFACE_ALT, COL_BORDER, 1, 16));
        resetChip.setPadding(dp(11), dp(6), dp(11), dp(6));
        resetChip.setOnClickListener(new ActionButtonClick(this, 3));
        sysRow.addView(resetChip);

        sysHsv.addView(sysRow);
        card.addView(sysHsv, sysHsvLp);

        return card;
    }

    private void rebuildUserPresetChips() {
        if (mUserPresetsRow == null) return;
        mUserPresetsRow.removeAllViews();

        UserPresetStore.UserPreset activeP = findUserPreset(mActivePresetId);
        if (mPresetActiveSub != null) {
            if (activeP != null) {
                mPresetActiveSub.setText(tr(
                    "已保存 " + mUserPresets.size() + " 个 · 当前参照：「" + activeP.name + "」",
                    mUserPresets.size() + " saved · Active: \"" + activeP.name + "\""));
            } else {
                mPresetActiveSub.setText(tr(
                    "已保存 " + mUserPresets.size() + " 个自定义预设（点击预设可应用/覆盖/复制/删除）",
                    mUserPresets.size() + " custom presets (tap to apply / overwrite / copy / delete)"));
            }
        }

        if (mUserPresets.isEmpty()) {
            TextView empty = new TextView(this);
            empty.setText(tr(
                "暂无自定义预设 — 调好参数后点击「+ 新建预设」保存，防止手滑丢失",
                "No custom presets yet — tap \"+ New\" to save your tuned settings"));
            empty.setTextColor(COL_TEXT_DIM);
            empty.setTextSize(TypedValue.COMPLEX_UNIT_SP, 11.5f);
            empty.setPadding(dp(2), dp(4), dp(2), dp(4));
            mUserPresetsRow.addView(empty);
            return;
        }

        for (int i = 0; i < mUserPresets.size(); ++i) {
            if (i > 0) addHSpacer(mUserPresetsRow, 7);
            UserPresetStore.UserPreset p = mUserPresets.get(i);
            boolean isActive = p.id != null && p.id.equals(mActivePresetId);
            TextView chip = new TextView(this);
            chip.setText((isActive ? "★ " : "") + p.name);
            chip.setTextColor(isActive ? Color.WHITE : COL_CYAN);
            chip.setTextSize(TypedValue.COMPLEX_UNIT_SP, 12.5f);
            chip.setTypeface(Typeface.DEFAULT_BOLD);
            chip.setBackground(roundRect(isActive ? 0xFF10496B : COL_CYAN_BG, COL_CYAN, 1, 16));
            chip.setPadding(dp(12), dp(6), dp(12), dp(6));
            chip.setOnClickListener(new UserPresetChipClick(this, p.id));
            mUserPresetsRow.addView(chip);
        }
    }

    private UserPresetStore.UserPreset findUserPreset(String id) {
        if (id == null || id.isEmpty()) return null;
        for (int i = 0; i < mUserPresets.size(); ++i) {
            UserPresetStore.UserPreset p = mUserPresets.get(i);
            if (id.equals(p.id)) return p;
        }
        return null;
    }

    private void recordUndoSnapshot(String reasonLabelZh, String reasonLabelEn, boolean includeRace) {
        System.arraycopy(mEngineVals, 0, mUndoEngineVals, 0, mEngineVals.length);
        mUndoIncludeRace = includeRace;
        mUndoRacers = mRaceRacers;
        mUndoLaps = mRaceLaps;
        mUndoElimMs = mRaceElimMs;
        mUndoKnockdown = mRaceKnockdown;
        mUndoTraffic = mRaceTraffic;
        mUndoLabelZh = reasonLabelZh;
        mUndoLabelEn = reasonLabelEn;
        mHasUndo = true;
        if (mUndoBanner != null) {
            mUndoBanner.setText(tr(
                "↩ 撤回「" + reasonLabelZh + "」，恢复切换前的参数",
                "↩ Undo \"" + reasonLabelEn + "\" & restore previous settings"));
            mUndoBanner.setVisibility(View.VISIBLE);
        }
    }

    private void performUndo() {
        if (!mHasUndo) return;
        System.arraycopy(mUndoEngineVals, 0, mEngineVals, 0, mEngineVals.length);
        refreshAllParamViews();
        saveEngineToPrefs(true);
        if (mUndoIncludeRace) {
            mRaceRacers = mUndoRacers;
            mRaceLaps = mUndoLaps;
            mRaceElimMs = mUndoElimMs;
            mRaceKnockdown = mUndoKnockdown;
            mRaceTraffic = mUndoTraffic;
            refreshAllRaceViews();
            saveRaceToPrefs(true);
        }
        mHasUndo = false;
        if (mUndoBanner != null) mUndoBanner.setVisibility(View.GONE);
        onEngineParamEdited(68);
        Toast.makeText(this, tr("已恢复切换前的参数", "Restored previous settings"), Toast.LENGTH_SHORT).show();
    }

    private void confirmApplyBuiltinPreset(int builtinIdx) {
        if (builtinIdx < 0 || builtinIdx >= mBuiltins.length) return;
        UserPresetStore.BuiltinPreset bp = mBuiltins[builtinIdx];
        String bpName = bp.getName(mIsEn);
        AlertDialog.Builder b = new AlertDialog.Builder(this, android.R.style.Theme_DeviceDefault_Dialog_Alert);
        b.setTitle(tr("应用系统预设「" + bpName + "」？", "Apply Built-in Preset \"" + bpName + "\"?"));
        b.setMessage(tr(
            "参数摘要：" + bp.summaryText(false)
                + "\n\n应用后会覆盖当前引擎参数（快速比赛赛事参数保持不变），且支持点击顶部「撤回」恢复。",
            "Summary: " + bp.summaryText(true)
                + "\n\nOverwrites current engine parameters (Quick Race overrides remain unchanged). Tap Undo at the top to revert."));
        b.setPositiveButton(tr("应用预设", "Apply"), new BuiltinConfirmApplyClick(this, builtinIdx));
        b.setNeutralButton(tr("先另存当前配置", "Save Current First"), new SaveCurrentFirstClick(this));
        b.setNegativeButton(tr("取消", "Cancel"), null);
        b.show();
    }

    private void applyBuiltinPresetNow(int builtinIdx) {
        if (builtinIdx < 0 || builtinIdx >= mBuiltins.length) return;
        UserPresetStore.BuiltinPreset bp = mBuiltins[builtinIdx];
        recordUndoSnapshot("系统预设：" + bp.name, "Built-in: " + bp.nameEn, false);
        System.arraycopy(bp.engineVals, 0, mEngineVals, 0, mEngineVals.length);
        setActivePresetId("");
        refreshAllParamViews();
        rebuildUserPresetChips();
        saveEngineToPrefs(true);
        onEngineParamEdited(68);
        Toast.makeText(this, tr(
            "已应用系统预设「" + bp.name + "」（可撤回）",
            "Applied built-in \"" + bp.nameEn + "\" (Undo available)"), Toast.LENGTH_SHORT).show();
    }

    private void applyUserPresetNow(String presetId) {
        UserPresetStore.UserPreset p = findUserPreset(presetId);
        if (p == null) return;
        recordUndoSnapshot("预设：" + p.name, "Preset: " + p.name, p.includeRace);
        System.arraycopy(p.engineVals, 0, mEngineVals, 0, Math.min(p.engineVals.length, mEngineVals.length));
        refreshAllParamViews();
        saveEngineToPrefs(true);
        if (p.includeRace) {
            mRaceRacers = p.raceRacers;
            mRaceLaps = p.raceLaps;
            mRaceElimMs = p.raceElimMs;
            mRaceKnockdown = p.raceKnockdown;
            mRaceTraffic = p.raceTraffic;
            refreshAllRaceViews();
            saveRaceToPrefs(true);
        }
        setActivePresetId(p.id);
        rebuildUserPresetChips();
        onEngineParamEdited(68);
        Toast.makeText(this, tr("已应用预设「" + p.name + "」", "Applied preset \"" + p.name + "\""), Toast.LENGTH_SHORT).show();
    }

    private void showCreatePresetDialog(UserPresetStore.UserPreset copySource) {
        LinearLayout box = new LinearLayout(this);
        box.setOrientation(LinearLayout.VERTICAL);
        box.setPadding(dp(18), dp(12), dp(18), dp(6));

        TextView hint = new TextView(this);
        hint.setText(copySource != null
            ? tr("复制「" + copySource.name + "」为新的自定义预设：", "Duplicate \"" + copySource.name + "\" as a new custom preset:")
            : tr("将当前所有调节好的参数保存为自定义预设：", "Save all current settings as a custom preset:"));
        hint.setTextColor(COL_TEXT_SEC);
        hint.setTextSize(TypedValue.COMPLEX_UNIT_SP, 12.5f);
        box.addView(hint);

        EditText et = new EditText(this);
        et.setSingleLine(true);
        et.setTextColor(COL_TEXT_PRI);
        et.setTextSize(TypedValue.COMPLEX_UNIT_SP, 16f);
        String defaultName = (copySource != null)
            ? UserPresetStore.makeUniqueCopyName(mUserPresets, copySource.name, mIsEn)
            : (tr("我的配置 ", "My Preset ") + (mUserPresets.size() + 1));
        et.setText(defaultName);
        et.selectAll();
        box.addView(et);

        CheckBox cbRace = new CheckBox(this);
        cbRace.setText(tr(
            "同时包含快速比赛参数（人数/圈数/淘汰/撞毁/交通）",
            "Include Quick Race overrides (racers/laps/elim/KD/traffic)"));
        cbRace.setTextColor(COL_TEXT_SEC);
        cbRace.setTextSize(TypedValue.COMPLEX_UNIT_SP, 12.5f);
        cbRace.setChecked(copySource != null ? copySource.includeRace : true);
        LinearLayout.LayoutParams cbLp = new LinearLayout.LayoutParams(
            ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT);
        cbLp.topMargin = dp(8);
        box.addView(cbRace, cbLp);

        AlertDialog.Builder b = new AlertDialog.Builder(this, android.R.style.Theme_DeviceDefault_Dialog_Alert);
        b.setTitle(copySource != null
            ? tr("复制预设", "Duplicate Preset")
            : tr("新建自定义预设", "New Custom Preset"));
        b.setView(box);
        b.setPositiveButton(tr("保存", "Save"), new CreatePresetConfirm(this, et, cbRace, copySource, null));
        b.setNegativeButton(tr("取消", "Cancel"), null);
        AlertDialog dlg = b.create();
        if (dlg.getWindow() != null) {
            dlg.getWindow().setSoftInputMode(WindowManager.LayoutParams.SOFT_INPUT_STATE_ALWAYS_VISIBLE);
        }
        dlg.show();
        et.requestFocus();
    }

    private void showCopyBuiltinDialog(int builtinIdx) {
        if (builtinIdx < 0 || builtinIdx >= mBuiltins.length) return;
        UserPresetStore.BuiltinPreset bp = mBuiltins[builtinIdx];
        String bpName = bp.getName(mIsEn);
        LinearLayout box = new LinearLayout(this);
        box.setOrientation(LinearLayout.VERTICAL);
        box.setPadding(dp(18), dp(12), dp(18), dp(6));

        TextView hint = new TextView(this);
        hint.setText(tr(
            "将系统预设「" + bpName + "」复制为你的自定义预设，方便后续修改保存：",
            "Copy built-in preset \"" + bpName + "\" to your custom presets for editing:"));
        hint.setTextColor(COL_TEXT_SEC);
        hint.setTextSize(TypedValue.COMPLEX_UNIT_SP, 12.5f);
        box.addView(hint);

        EditText et = new EditText(this);
        et.setSingleLine(true);
        et.setTextColor(COL_TEXT_PRI);
        et.setTextSize(TypedValue.COMPLEX_UNIT_SP, 16f);
        et.setText(UserPresetStore.makeUniqueCopyName(mUserPresets, bpName, mIsEn));
        et.selectAll();
        box.addView(et);

        AlertDialog.Builder b = new AlertDialog.Builder(this, android.R.style.Theme_DeviceDefault_Dialog_Alert);
        b.setTitle(tr("复制系统预设", "Copy Built-in Preset"));
        b.setView(box);
        b.setPositiveButton(tr("复制保存", "Save Copy"), new CreatePresetConfirm(this, et, null, null, bp));
        b.setNegativeButton(tr("取消", "Cancel"), null);
        AlertDialog dlg = b.create();
        if (dlg.getWindow() != null) {
            dlg.getWindow().setSoftInputMode(WindowManager.LayoutParams.SOFT_INPUT_STATE_ALWAYS_VISIBLE);
        }
        dlg.show();
        et.requestFocus();
    }

    private void showDuplicateUserPresetDialog(String presetId) {
        UserPresetStore.UserPreset p = findUserPreset(presetId);
        if (p != null) {
            showCreatePresetDialog(p);
        }
    }

    private void showUserPresetMenuDialog(String presetId) {
        UserPresetStore.UserPreset p = findUserPreset(presetId);
        if (p == null) return;
        String[] items = new String[] {
            tr("▶ 应用此预设", "▶ Apply Preset"),
            tr("💾 用当前参数覆盖保存", "💾 Overwrite with Current"),
            tr("📋 复制为新预设", "📋 Duplicate as New"),
            tr("✏️ 重命名", "✏️ Rename"),
            tr("🗑 删除此预设", "🗑 Delete Preset")
        };
        AlertDialog.Builder b = new AlertDialog.Builder(this, android.R.style.Theme_DeviceDefault_Dialog_Alert);
        b.setTitle(tr("预设「" + p.name + "」", "Preset \"" + p.name + "\""));
        b.setItems(items, new UserPresetMenuAction(this, presetId));
        b.setNegativeButton(tr("取消", "Cancel"), null);
        b.show();
    }

    private void confirmOverwriteUserPreset(String presetId) {
        UserPresetStore.UserPreset p = findUserPreset(presetId);
        if (p == null) return;
        LinearLayout box = new LinearLayout(this);
        box.setOrientation(LinearLayout.VERTICAL);
        box.setPadding(dp(18), dp(12), dp(18), dp(6));

        TextView tv = new TextView(this);
        tv.setText(tr(
            "确定用当前界面上的参数覆盖预设「" + p.name + "」吗？",
            "Overwrite preset \"" + p.name + "\" with current settings?"));
        tv.setTextColor(COL_TEXT_PRI);
        tv.setTextSize(TypedValue.COMPLEX_UNIT_SP, 13.5f);
        box.addView(tv);

        CheckBox cbRace = new CheckBox(this);
        cbRace.setText(tr("同时更新快速比赛参数", "Also update Quick Race overrides"));
        cbRace.setTextColor(COL_TEXT_SEC);
        cbRace.setTextSize(TypedValue.COMPLEX_UNIT_SP, 12.5f);
        cbRace.setChecked(p.includeRace);
        LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(
            ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT);
        lp.topMargin = dp(8);
        box.addView(cbRace, lp);

        AlertDialog.Builder b = new AlertDialog.Builder(this, android.R.style.Theme_DeviceDefault_Dialog_Alert);
        b.setTitle(tr("覆盖保存预设", "Overwrite Preset"));
        b.setView(box);
        b.setPositiveButton(tr("覆盖保存", "Overwrite"), new OverwritePresetConfirm(this, presetId, cbRace));
        b.setNegativeButton(tr("取消", "Cancel"), null);
        b.show();
    }

    private void overwriteUserPresetNow(String presetId, boolean includeRace) {
        UserPresetStore.UserPreset p = findUserPreset(presetId);
        if (p == null) return;
        System.arraycopy(mEngineVals, 0, p.engineVals, 0, mEngineVals.length);
        p.includeRace = includeRace;
        p.raceRacers = mRaceRacers;
        p.raceLaps = mRaceLaps;
        p.raceElimMs = mRaceElimMs;
        p.raceKnockdown = mRaceKnockdown;
        p.raceTraffic = mRaceTraffic;
        p.updatedAt = System.currentTimeMillis();
        setActivePresetId(p.id);
        UserPresetStore.saveAll(mPrefs, mUserPresets);
        commitCurrentAsBaseline();
        rebuildUserPresetChips();
        refreshManageDialogIfShowing();
        sendGameBroadcast(EngineConfigSchema.ACTION_LIVE_SYNC, null, false);
        Toast.makeText(this, tr("已更新预设「" + p.name + "」", "Updated preset \"" + p.name + "\""), Toast.LENGTH_SHORT).show();
    }

    private void showRenameUserPresetDialog(String presetId) {
        UserPresetStore.UserPreset p = findUserPreset(presetId);
        if (p == null) return;
        LinearLayout box = new LinearLayout(this);
        box.setOrientation(LinearLayout.VERTICAL);
        box.setPadding(dp(18), dp(12), dp(18), dp(6));

        EditText et = new EditText(this);
        et.setSingleLine(true);
        et.setText(p.name);
        et.selectAll();
        et.setTextColor(COL_TEXT_PRI);
        et.setTextSize(TypedValue.COMPLEX_UNIT_SP, 16f);
        box.addView(et);

        AlertDialog.Builder b = new AlertDialog.Builder(this, android.R.style.Theme_DeviceDefault_Dialog_Alert);
        b.setTitle(tr("重命名预设", "Rename Preset"));
        b.setView(box);
        b.setPositiveButton(tr("确定", "OK"), new RenamePresetConfirm(this, presetId, et));
        b.setNegativeButton(tr("取消", "Cancel"), null);
        AlertDialog dlg = b.create();
        if (dlg.getWindow() != null) {
            dlg.getWindow().setSoftInputMode(WindowManager.LayoutParams.SOFT_INPUT_STATE_ALWAYS_VISIBLE);
        }
        dlg.show();
        et.requestFocus();
    }

    private void confirmDeleteUserPreset(String presetId) {
        UserPresetStore.UserPreset p = findUserPreset(presetId);
        if (p == null) return;
        AlertDialog.Builder b = new AlertDialog.Builder(this, android.R.style.Theme_DeviceDefault_Dialog_Alert);
        b.setTitle(tr("删除预设", "Delete Preset"));
        b.setMessage(tr(
            "确定删除自定义预设「" + p.name + "」吗？删除后无法恢复。",
            "Delete custom preset \"" + p.name + "\"? This cannot be undone."));
        b.setPositiveButton(tr("删除", "Delete"), new DeletePresetConfirm(this, presetId));
        b.setNegativeButton(tr("取消", "Cancel"), null);
        b.show();
    }

    private void deleteUserPresetNow(String presetId) {
        String removedName = null;
        for (int i = 0; i < mUserPresets.size(); ++i) {
            if (presetId.equals(mUserPresets.get(i).id)) {
                removedName = mUserPresets.get(i).name;
                mUserPresets.remove(i);
                break;
            }
        }
        if (removedName != null) {
            if (presetId.equals(mActivePresetId)) {
                setActivePresetId("");
            }
            UserPresetStore.saveAll(mPrefs, mUserPresets);
            rebuildUserPresetChips();
            refreshManageDialogIfShowing();
            sendGameBroadcast(EngineConfigSchema.ACTION_LIVE_SYNC, null, false);
            Toast.makeText(this, tr("已删除预设「" + removedName + "」", "Deleted preset \"" + removedName + "\""), Toast.LENGTH_SHORT).show();
        }
    }

    private void dismissManageDialog() {
        if (mManageDialog != null && mManageDialog.isShowing()) {
            mManageDialog.dismiss();
        }
        mManageDialog = null;
    }

    private void refreshManageDialogIfShowing() {
        if (mManageDialog != null && mManageDialog.isShowing()) {
            mManageDialog.dismiss();
            mManageDialog = null;
            showManagePresetsDialog();
        }
    }

    private TextView makeSmallActionBtn(String text, int textColor, int bgColor, View.OnClickListener l) {
        TextView tv = new TextView(this);
        tv.setText(text);
        tv.setTextColor(textColor);
        tv.setTextSize(TypedValue.COMPLEX_UNIT_SP, 11.5f);
        tv.setTypeface(Typeface.DEFAULT_BOLD);
        tv.setBackground(roundRect(bgColor, textColor, 1, 8));
        tv.setPadding(dp(9), dp(5), dp(9), dp(5));
        tv.setOnClickListener(l);
        return tv;
    }

    private void showManagePresetsDialog() {
        dismissManageDialog();
        ScrollView sv = new ScrollView(this);
        LinearLayout container = new LinearLayout(this);
        container.setOrientation(LinearLayout.VERTICAL);
        container.setPadding(dp(14), dp(10), dp(14), dp(10));

        // Header action: + 新建当前配置为预设
        TextView btnNew = new TextView(this);
        btnNew.setText(tr("+ 将当前参数另存为新预设", "+ Save Current Settings as New Preset"));
        btnNew.setGravity(Gravity.CENTER);
        btnNew.setTextColor(COL_GREEN);
        btnNew.setTextSize(TypedValue.COMPLEX_UNIT_SP, 13.5f);
        btnNew.setTypeface(Typeface.DEFAULT_BOLD);
        btnNew.setBackground(roundRect(COL_GREEN_BG, COL_GREEN, 1, 10));
        btnNew.setPadding(dp(12), dp(10), dp(12), dp(10));
        btnNew.setOnClickListener(new ActionButtonClick(this, 4));
        LinearLayout.LayoutParams newLp = new LinearLayout.LayoutParams(
            ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT);
        newLp.bottomMargin = dp(12);
        container.addView(btnNew, newLp);

        // Section 1: User Presets
        TextView secUser = new TextView(this);
        secUser.setText(tr(
            "我的自定义预设 (" + mUserPresets.size() + ")",
            "My Custom Presets (" + mUserPresets.size() + ")"));
        secUser.setTextColor(COL_CYAN);
        secUser.setTextSize(TypedValue.COMPLEX_UNIT_SP, 13f);
        secUser.setTypeface(Typeface.DEFAULT_BOLD);
        container.addView(secUser);

        if (mUserPresets.isEmpty()) {
            TextView empty = new TextView(this);
            empty.setText(tr(
                "还没有自定义预设，点击上方按钮即可新增，或从下方系统预设复制一份。",
                "No custom presets yet. Tap above to create one, or copy a built-in preset below."));
            empty.setTextColor(COL_TEXT_SEC);
            empty.setTextSize(TypedValue.COMPLEX_UNIT_SP, 12f);
            empty.setPadding(0, dp(6), 0, dp(10));
            container.addView(empty);
        } else {
            for (int i = 0; i < mUserPresets.size(); ++i) {
                UserPresetStore.UserPreset p = mUserPresets.get(i);
                LinearLayout item = new LinearLayout(this);
                item.setOrientation(LinearLayout.VERTICAL);
                item.setBackground(roundRect(COL_SURFACE_ALT, COL_BORDER, 1, 10));
                item.setPadding(dp(10), dp(9), dp(10), dp(9));
                LinearLayout.LayoutParams iLp = new LinearLayout.LayoutParams(
                    ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT);
                iLp.topMargin = dp(7);

                TextView tName = new TextView(this);
                tName.setText((p.id.equals(mActivePresetId) ? "★ " : "") + p.name);
                tName.setTextColor(COL_TEXT_PRI);
                tName.setTextSize(TypedValue.COMPLEX_UNIT_SP, 14f);
                tName.setTypeface(Typeface.DEFAULT_BOLD);
                item.addView(tName);

                TextView tSum = new TextView(this);
                tSum.setText(p.summaryText(mIsEn));
                tSum.setTextColor(COL_TEXT_SEC);
                tSum.setTextSize(TypedValue.COMPLEX_UNIT_SP, 11f);
                item.addView(tSum);

                HorizontalScrollView actScroll = new HorizontalScrollView(this);
                actScroll.setHorizontalScrollBarEnabled(false);
                LinearLayout actRow = new LinearLayout(this);
                actRow.setOrientation(LinearLayout.HORIZONTAL);
                actRow.addView(makeSmallActionBtn(tr("应用", "Apply"), COL_CYAN, COL_CYAN_BG,
                    new ManageRowButtonClick(this, 1, p.id, -1)));
                addHSpacer(actRow, 6);
                actRow.addView(makeSmallActionBtn(tr("覆盖", "Overwrite"), COL_GREEN, COL_GREEN_BG,
                    new ManageRowButtonClick(this, 2, p.id, -1)));
                addHSpacer(actRow, 6);
                actRow.addView(makeSmallActionBtn(tr("复制", "Copy"), COL_AMBER, 0xFF2B210B,
                    new ManageRowButtonClick(this, 3, p.id, -1)));
                addHSpacer(actRow, 6);
                actRow.addView(makeSmallActionBtn(tr("重命名", "Rename"), COL_TEXT_PRI, COL_SURFACE,
                    new ManageRowButtonClick(this, 4, p.id, -1)));
                addHSpacer(actRow, 6);
                actRow.addView(makeSmallActionBtn(tr("删除", "Delete"), COL_RED, 0xFF331418,
                    new ManageRowButtonClick(this, 5, p.id, -1)));
                actScroll.addView(actRow);

                LinearLayout.LayoutParams aLp = new LinearLayout.LayoutParams(
                    ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT);
                aLp.topMargin = dp(7);
                item.addView(actScroll, aLp);

                container.addView(item, iLp);
            }
        }

        // Section 2: System Presets (Apply / Copy to Mine)
        TextView secSys = new TextView(this);
        secSys.setText(tr("系统预设（只读 · 可复制为我的预设）", "Built-in Presets (Read-only · Copy to customize)"));
        secSys.setTextColor(COL_AMBER);
        secSys.setTextSize(TypedValue.COMPLEX_UNIT_SP, 13f);
        secSys.setTypeface(Typeface.DEFAULT_BOLD);
        LinearLayout.LayoutParams sLp = new LinearLayout.LayoutParams(
            ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT);
        sLp.topMargin = dp(14);
        container.addView(secSys, sLp);

        for (int i = 0; i < mBuiltins.length; ++i) {
            UserPresetStore.BuiltinPreset bp = mBuiltins[i];
            LinearLayout item = new LinearLayout(this);
            item.setOrientation(LinearLayout.VERTICAL);
            item.setBackground(roundRect(COL_SURFACE, COL_BORDER, 1, 10));
            item.setPadding(dp(10), dp(9), dp(10), dp(9));
            LinearLayout.LayoutParams iLp = new LinearLayout.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT);
            iLp.topMargin = dp(7);

            TextView tName = new TextView(this);
            tName.setText(bp.getName(mIsEn));
            tName.setTextColor(bp.accentColor);
            tName.setTextSize(TypedValue.COMPLEX_UNIT_SP, 14f);
            tName.setTypeface(Typeface.DEFAULT_BOLD);
            item.addView(tName);

            TextView tSum = new TextView(this);
            tSum.setText(bp.summaryText(mIsEn));
            tSum.setTextColor(COL_TEXT_SEC);
            tSum.setTextSize(TypedValue.COMPLEX_UNIT_SP, 11f);
            item.addView(tSum);

            LinearLayout actRow = new LinearLayout(this);
            actRow.setOrientation(LinearLayout.HORIZONTAL);
            actRow.addView(makeSmallActionBtn(tr("应用", "Apply"), bp.accentColor, COL_SURFACE_ALT,
                new ManageRowButtonClick(this, 6, null, i)));
            addHSpacer(actRow, 8);
            actRow.addView(makeSmallActionBtn(tr("复制为我的预设", "Copy to Mine"), COL_CYAN, COL_CYAN_BG,
                new ManageRowButtonClick(this, 7, null, i)));

            LinearLayout.LayoutParams aLp = new LinearLayout.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT);
            aLp.topMargin = dp(7);
            item.addView(actRow, aLp);

            container.addView(item, iLp);
        }

        sv.addView(container);

        AlertDialog.Builder b = new AlertDialog.Builder(this, android.R.style.Theme_DeviceDefault_Dialog_Alert);
        b.setTitle(tr("预设方案管理", "Manage Presets"));
        b.setView(sv);
        b.setNegativeButton(tr("关闭", "Close"), null);
        mManageDialog = b.create();
        mManageDialog.show();
    }

    private void confirmResetAll() {
        AlertDialog.Builder b = new AlertDialog.Builder(this, android.R.style.Theme_DeviceDefault_Dialog_Alert);
        b.setTitle(tr("恢复默认参数", "Reset All to Default"));
        b.setMessage(tr(
            "确定将所有引擎参数和快速比赛参数重置为默认值吗？（自定义预设不会被删除，且可撤回）",
            "Reset all engine and Quick Race parameters to defaults? (Custom presets are kept, and Undo is available.)"));
        b.setPositiveButton(tr("重置", "Reset"), new ResetConfirmClick(this));
        b.setNeutralButton(tr("先另存当前配置", "Save Current First"), new SaveCurrentFirstClick(this));
        b.setNegativeButton(tr("取消", "Cancel"), null);
        b.show();
    }

    private void performResetAll() {
        recordUndoSnapshot("重置全部默认", "Reset All", true);
        for (int i = 0; i < EngineConfigSchema.PARAMS.length; ++i) {
            EngineConfigSchema.ParamDef d = EngineConfigSchema.PARAMS[i];
            mEngineVals[d.index] = d.defVal;
        }
        mRaceRacers = 0;
        mRaceLaps = 0;
        mRaceElimMs = 0;
        mRaceKnockdown = 0;
        mRaceTraffic = 0;
        setActivePresetId("");
        refreshAllParamViews();
        refreshAllRaceViews();
        rebuildUserPresetChips();
        saveEngineToPrefs(true);
        saveRaceToPrefs(true);
        onEngineParamEdited(68);
        Toast.makeText(this, tr("已重置全部参数为默认（可撤回）", "Reset all settings to default (Undo available)"), Toast.LENGTH_SHORT).show();
    }

    // ------------------------------------------------------------------------
    // Category Cards & Parameter Rows
    // ------------------------------------------------------------------------
    private CategoryCardHolder createCardShell(String title, String subtitle, boolean expandedDefault) {
        CategoryCardHolder h = new CategoryCardHolder();
        h.expanded = expandedDefault;

        LinearLayout card = new LinearLayout(this);
        card.setOrientation(LinearLayout.VERTICAL);
        card.setBackground(roundRect(COL_SURFACE, COL_BORDER, 1, 14));
        LinearLayout.LayoutParams cardLp = new LinearLayout.LayoutParams(
            ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT);
        cardLp.bottomMargin = dp(10);
        card.setLayoutParams(cardLp);

        LinearLayout hdr = new LinearLayout(this);
        hdr.setOrientation(LinearLayout.HORIZONTAL);
        hdr.setGravity(Gravity.CENTER_VERTICAL);
        hdr.setPadding(dp(14), dp(13), dp(14), dp(13));

        LinearLayout texts = new LinearLayout(this);
        texts.setOrientation(LinearLayout.VERTICAL);

        TextView tvTitle = new TextView(this);
        tvTitle.setText(title);
        tvTitle.setTextColor(COL_TEXT_PRI);
        tvTitle.setTextSize(TypedValue.COMPLEX_UNIT_SP, 15.5f);
        tvTitle.setTypeface(Typeface.DEFAULT_BOLD);
        texts.addView(tvTitle);

        TextView tvSub = new TextView(this);
        tvSub.setText(subtitle);
        tvSub.setTextColor(COL_TEXT_SEC);
        tvSub.setTextSize(TypedValue.COMPLEX_UNIT_SP, 11.5f);
        LinearLayout.LayoutParams sLp = new LinearLayout.LayoutParams(
            ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT);
        sLp.topMargin = dp(2);
        texts.addView(tvSub, sLp);

        hdr.addView(texts, new LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 1f));

        TextView arrow = new TextView(this);
        arrow.setText(expandedDefault ? "▲" : "▼");
        arrow.setTextColor(COL_CYAN);
        arrow.setTextSize(TypedValue.COMPLEX_UNIT_SP, 12f);
        arrow.setPadding(dp(8), dp(4), dp(4), dp(4));
        hdr.addView(arrow);

        LinearLayout body = new LinearLayout(this);
        body.setOrientation(LinearLayout.VERTICAL);
        body.setPadding(dp(14), 0, dp(14), dp(10));
        body.setVisibility(expandedDefault ? View.VISIBLE : View.GONE);

        h.cardRoot = card;
        h.body = body;
        h.arrow = arrow;

        hdr.setOnClickListener(new CardToggleClick(h));
        card.addView(hdr);
        card.addView(body);
        return h;
    }

    private CategoryCardHolder buildEngineCategoryCard(int category, boolean expandedDefault) {
        CategoryCardHolder card = createCardShell(
            EngineConfigSchema.getCategoryTitle(category, mIsEn),
            EngineConfigSchema.getCategorySubtitle(category, mIsEn),
            expandedDefault);
        card.category = category;
        if (category == EngineConfigSchema.CAT_UTILITY) {
            card.cardRoot.setBackground(roundRect(0xFF101C2C, 0xFF1E6E99, 1, 14));
        } else if (category == EngineConfigSchema.CAT_CHEAT) {
            card.cardRoot.setBackground(roundRect(0xFF171324, 0xFF8B5CF6, 1, 14));
        }

        boolean first = true;
        for (int i = 0; i < EngineConfigSchema.PARAMS.length; ++i) {
            EngineConfigSchema.ParamDef def = EngineConfigSchema.PARAMS[i];
            if (def.category != category) continue;
            if (!first) {
                View div = new View(this);
                div.setBackgroundColor(0xFF1D2940);
                card.body.addView(div, new LinearLayout.LayoutParams(
                    ViewGroup.LayoutParams.MATCH_PARENT, dp(1)));
            }
            first = false;
            ParamRowHolder row = buildParamRow(def, card);
            mParamRows.add(row);
            card.body.addView(row.rowRoot);
        }
        return card;
    }

    private String formatParamValue(EngineConfigSchema.ParamDef def, int val) {
        return EngineConfigSchema.formatParamValue(def, val, mEngineVals, mIsEn);
    }

    private ParamRowHolder buildParamRow(EngineConfigSchema.ParamDef def, CategoryCardHolder card) {
        ParamRowHolder holder = new ParamRowHolder(def, card);
        LinearLayout row = new LinearLayout(this);
        row.setOrientation(LinearLayout.VERTICAL);
        if (def.experimental) {
            row.setBackground(roundRect(0xFF241708, COL_AMBER, 1, 10));
            row.setPadding(dp(10), dp(10), dp(10), dp(10));
            LinearLayout.LayoutParams rLp = new LinearLayout.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT);
            rLp.topMargin = dp(8);
            rLp.bottomMargin = dp(4);
            row.setLayoutParams(rLp);
        } else {
            row.setPadding(0, dp(10), 0, dp(10));
        }
        holder.rowRoot = row;

        LinearLayout top = new LinearLayout(this);
        top.setOrientation(LinearLayout.HORIZONTAL);
        top.setGravity(Gravity.CENTER_VERTICAL);

        LinearLayout labelBox = new LinearLayout(this);
        labelBox.setOrientation(LinearLayout.VERTICAL);

        if (def.experimental) {
            LinearLayout titleRow = new LinearLayout(this);
            titleRow.setOrientation(LinearLayout.HORIZONTAL);
            titleRow.setGravity(Gravity.CENTER_VERTICAL);

            TextView tvTitle = new TextView(this);
            tvTitle.setText(def.getTitle(mIsEn));
            tvTitle.setTextColor(0xFFFFE4B5);
            tvTitle.setTextSize(TypedValue.COMPLEX_UNIT_SP, 14f);
            tvTitle.setTypeface(Typeface.DEFAULT_BOLD);
            holder.titleView = tvTitle;
            titleRow.addView(tvTitle);

            TextView badge = new TextView(this);
            badge.setText(tr("实验性", "EXPERIMENTAL"));
            badge.setTextColor(0xFF1A0D00);
            badge.setTextSize(TypedValue.COMPLEX_UNIT_SP, 10f);
            badge.setTypeface(Typeface.DEFAULT_BOLD);
            badge.setBackground(roundRect(COL_AMBER, COL_ORANGE_1, 1, 6));
            badge.setPadding(dp(6), dp(2), dp(6), dp(2));
            LinearLayout.LayoutParams bLp = new LinearLayout.LayoutParams(
                ViewGroup.LayoutParams.WRAP_CONTENT, ViewGroup.LayoutParams.WRAP_CONTENT);
            bLp.leftMargin = dp(7);
            titleRow.addView(badge, bLp);

            labelBox.addView(titleRow);
        } else {
            TextView tvTitle = new TextView(this);
            tvTitle.setText(def.getTitle(mIsEn));
            tvTitle.setTextColor(COL_TEXT_PRI);
            tvTitle.setTextSize(TypedValue.COMPLEX_UNIT_SP, 14f);
            tvTitle.setTypeface(Typeface.DEFAULT_BOLD);
            holder.titleView = tvTitle;
            labelBox.addView(tvTitle);
        }

        TextView tvDesc = new TextView(this);
        tvDesc.setText(def.getDesc(mIsEn));
        tvDesc.setTextColor(def.experimental ? 0xFFD9B67A : COL_TEXT_SEC);
        tvDesc.setTextSize(TypedValue.COMPLEX_UNIT_SP, 11.5f);
        LinearLayout.LayoutParams dLp = new LinearLayout.LayoutParams(
            ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT);
        dLp.topMargin = dp(2);
        labelBox.addView(tvDesc, dLp);

        top.addView(labelBox, new LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 1f));
        addHSpacer(top, 8);

        if (def.isBool) {
            Switch sw = new Switch(this);
            sw.setChecked(mEngineVals[def.index] != 0);
            if (Build.VERSION.SDK_INT >= 23) {
                sw.setThumbTintList(makeSwitchThumbTint());
                sw.setTrackTintList(makeSwitchTrackTint(def.experimental ? COL_AMBER : COL_CYAN));
            }
            sw.setOnCheckedChangeListener(new BoolParamChange(this, holder));
            holder.toggle = sw;
            top.addView(sw);
            row.addView(top);
        } else {
            TextView pill = new TextView(this);
            pill.setText(formatParamValue(def, mEngineVals[def.index]));
            pill.setTextColor(def.experimental ? COL_AMBER : COL_CYAN);
            pill.setTextSize(TypedValue.COMPLEX_UNIT_SP, 12.5f);
            pill.setTypeface(Typeface.MONOSPACE, Typeface.BOLD);
            pill.setBackground(def.experimental
                ? roundRect(0xFF332106, COL_AMBER, 1, 8)
                : roundRect(COL_CYAN_BG, 0xFF1A4F73, 1, 8));
            pill.setPadding(dp(10), dp(5), dp(10), dp(5));
            pill.setOnClickListener(new ParamPillClick(this, holder));
            holder.valuePill = pill;
            top.addView(pill);
            row.addView(top);

            SeekBar sb = new SeekBar(this);
            int maxSteps = Math.max(1, (def.maxVal - def.minVal) / Math.max(1, def.step));
            sb.setMax(maxSteps);
            sb.setProgress(valueToProgress(def, mEngineVals[def.index]));
            if (Build.VERSION.SDK_INT >= 21) {
                int accent = def.experimental ? COL_AMBER : COL_CYAN;
                sb.setProgressTintList(ColorStateList.valueOf(accent));
                sb.setThumbTintList(ColorStateList.valueOf(accent));
                sb.setProgressBackgroundTintList(ColorStateList.valueOf(def.experimental ? 0xFF473114 : 0xFF283A57));
            }
            sb.setOnSeekBarChangeListener(new ParamSeekListener(this, holder));
            holder.seekBar = sb;
            LinearLayout.LayoutParams sbLp = new LinearLayout.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT);
            sbLp.topMargin = dp(6);
            row.addView(sb, sbLp);
        }

        updateParamRowStyle(holder);
        return holder;
    }

    private boolean isParamModified(int idx) {
        return idx >= 0 && idx < mEngineVals.length && mEngineVals[idx] != mBaseEngineVals[idx];
    }

    private boolean isRaceFieldModified(int fieldId) {
        switch (fieldId) {
            case 0: return mRaceRacers != mBaseRacers;
            case 1: return mRaceLaps != mBaseLaps;
            case 2: return mRaceElimMs != mBaseElimMs;
            case 3: return mRaceKnockdown != mBaseKnockdown;
            case 4: return mRaceTraffic != mBaseTraffic;
            default: return false;
        }
    }

    private void updateParamRowStyle(ParamRowHolder h) {
        if (h == null || h.rowRoot == null) return;
        EngineConfigSchema.ParamDef def = h.def;
        boolean mod = isParamModified(def.index);
        boolean needRestart = def.requiresRestart;

        if (mod) {
            int accent = needRestart ? 0xFFFF8C2E : COL_GREEN;
            int bg     = needRestart ? 0xFF2A1608 : 0xFF0A2318;
            int pillBg = needRestart ? 0xFF3D200A : 0xFF0E3422;
            h.rowRoot.setBackground(roundRect(bg, accent, 1, 9));
            h.rowRoot.setPadding(dp(8), dp(10), dp(8), dp(10));
            if (h.titleView != null) h.titleView.setTextColor(accent);
            if (h.valuePill != null) {
                h.valuePill.setTextColor(accent);
                h.valuePill.setBackground(roundRect(pillBg, accent, 1, 8));
            }
            if (h.toggle != null && Build.VERSION.SDK_INT >= 23) {
                h.toggle.setThumbTintList(makeSwitchThumbTint());
                h.toggle.setTrackTintList(makeSwitchTrackTint(accent));
            }
            if (h.seekBar != null && Build.VERSION.SDK_INT >= 21) {
                h.seekBar.setProgressTintList(ColorStateList.valueOf(accent));
                h.seekBar.setThumbTintList(ColorStateList.valueOf(accent));
            }
        } else {
            if (def.experimental) {
                h.rowRoot.setBackground(roundRect(0xFF241708, COL_AMBER, 1, 10));
                h.rowRoot.setPadding(dp(10), dp(10), dp(10), dp(10));
            } else {
                h.rowRoot.setBackground(null);
                h.rowRoot.setPadding(0, dp(10), 0, dp(10));
            }
            if (h.titleView != null) h.titleView.setTextColor(def.experimental ? 0xFFFFE4B5 : COL_TEXT_PRI);
            if (h.valuePill != null) {
                h.valuePill.setTextColor(def.experimental ? COL_AMBER : COL_CYAN);
                h.valuePill.setBackground(def.experimental
                    ? roundRect(0xFF332106, COL_AMBER, 1, 8)
                    : roundRect(COL_CYAN_BG, 0xFF1A4F73, 1, 8));
            }
            if (h.toggle != null && Build.VERSION.SDK_INT >= 23) {
                h.toggle.setThumbTintList(makeSwitchThumbTint());
                h.toggle.setTrackTintList(makeSwitchTrackTint(def.experimental ? COL_AMBER : COL_CYAN));
            }
            if (h.seekBar != null && Build.VERSION.SDK_INT >= 21) {
                int accent = def.experimental ? COL_AMBER : COL_CYAN;
                h.seekBar.setProgressTintList(ColorStateList.valueOf(accent));
                h.seekBar.setThumbTintList(ColorStateList.valueOf(accent));
            }
        }
    }

    private void updateRaceRowStyle(RaceRowHolder h) {
        if (h == null || h.rowRoot == null) return;
        boolean mod = isRaceFieldModified(h.fieldId);
        if (mod) {
            int accent = 0xFFFF8C2E;
            h.rowRoot.setBackground(roundRect(0xFF2A1608, accent, 1, 9));
            h.rowRoot.setPadding(dp(8), dp(10), dp(8), dp(10));
            if (h.titleView != null) h.titleView.setTextColor(accent);
            if (h.valuePill != null) {
                h.valuePill.setTextColor(accent);
                h.valuePill.setBackground(roundRect(0xFF3D200A, accent, 1, 8));
            }
        } else {
            h.rowRoot.setBackground(null);
            h.rowRoot.setPadding(0, dp(10), 0, dp(10));
            if (h.titleView != null) h.titleView.setTextColor(COL_TEXT_PRI);
            if (h.valuePill != null) {
                h.valuePill.setTextColor(COL_AMBER);
                h.valuePill.setBackground(roundRect(0xFF2B210B, 0xFF755718, 1, 8));
            }
        }
    }

    private void updateChangeLegend() {
        int liveCnt = 0;
        int restartCnt = 0;
        for (int i = 0; i < EngineConfigSchema.PARAMS.length; ++i) {
            EngineConfigSchema.ParamDef def = EngineConfigSchema.PARAMS[i];
            if (isParamModified(def.index)) {
                if (def.requiresRestart) ++restartCnt;
                else ++liveCnt;
            }
        }
        for (int f = 0; f < 5; ++f) {
            if (isRaceFieldModified(f)) ++restartCnt;
        }
        if (mChangeLegend != null) {
            if (liveCnt == 0 && restartCnt == 0) {
                mChangeLegend.setVisibility(View.GONE);
            } else {
                mChangeLegend.setVisibility(View.VISIBLE);
                String text = mIsEn
                    ? ("Modified — Green: Live (" + liveCnt + ")  ·  Orange: Restart Needed (" + restartCnt + ")")
                    : ("已改动 — 绿色: 即时生效 (" + liveCnt + ")  ·  橙色: 需重启生效 (" + restartCnt + ")");
                mChangeLegend.setText(text);
                mChangeLegend.setTextColor(restartCnt > 0 ? 0xFFFFB86B : COL_GREEN);
                mChangeLegend.setBackground(roundRect(
                    restartCnt > 0 ? 0xFF24160A : 0xFF0A2016,
                    restartCnt > 0 ? 0xFFFF8C2E : COL_GREEN, 1, 8));
            }
        }
    }

    private void updateAllModifiedStyles() {
        for (int i = 0; i < mParamRows.size(); ++i) {
            updateParamRowStyle(mParamRows.get(i));
        }
        for (int i = 0; i < mRaceRows.size(); ++i) {
            updateRaceRowStyle(mRaceRows.get(i));
        }
        updateChangeLegend();
    }

    private int valueToProgress(EngineConfigSchema.ParamDef def, int val) {
        int step = Math.max(1, def.step);
        int p = (val - def.minVal) / step;
        int maxP = Math.max(1, (def.maxVal - def.minVal) / step);
        if (p < 0) p = 0;
        if (p > maxP) p = maxP;
        return p;
    }

    private void enforceCoupledBounds(int changedIdx) {
        if (changedIdx == 0 && mEngineVals[2] > mEngineVals[0]) {
            mEngineVals[2] = mEngineVals[0];
            refreshSingleParamView(2);
        } else if (changedIdx == 2 && mEngineVals[2] > mEngineVals[0]) {
            mEngineVals[0] = mEngineVals[2];
            refreshSingleParamView(0);
        }
        if (changedIdx == 12 && mEngineVals[13] < mEngineVals[12] + 15) {
            mEngineVals[13] = Math.min(500, mEngineVals[12] + 15);
            refreshSingleParamView(13);
        } else if (changedIdx == 13 && mEngineVals[13] < mEngineVals[12] + 15) {
            mEngineVals[12] = Math.max(30, mEngineVals[13] - 15);
            refreshSingleParamView(12);
        }
        if (changedIdx == 4) {
            if (mEngineVals[57] < mEngineVals[4]) {
                mEngineVals[57] = mEngineVals[4];
            }
            refreshSingleParamView(57);
        } else if (changedIdx == 57 && mEngineVals[57] < mEngineVals[4]) {
            mEngineVals[57] = mEngineVals[4];
            refreshSingleParamView(57);
        }
        if (changedIdx == 18 && mEngineVals[20] < mEngineVals[18]) {
            mEngineVals[20] = mEngineVals[18];
            refreshSingleParamView(20);
        }
    }

    private void refreshSingleParamView(int paramIndex) {
        for (int i = 0; i < mParamRows.size(); ++i) {
            ParamRowHolder h = mParamRows.get(i);
            if (h.def.index == paramIndex) {
                h.suppressCallback = true;
                if (h.def.isBool && h.toggle != null) {
                    h.toggle.setChecked(mEngineVals[paramIndex] != 0);
                } else {
                    if (h.valuePill != null) h.valuePill.setText(formatParamValue(h.def, mEngineVals[paramIndex]));
                    if (h.seekBar != null) h.seekBar.setProgress(valueToProgress(h.def, mEngineVals[paramIndex]));
                }
                h.suppressCallback = false;
                updateParamRowStyle(h);
                break;
            }
        }
    }

    private void refreshAllParamViews() {
        for (int i = 0; i < mParamRows.size(); ++i) {
            ParamRowHolder h = mParamRows.get(i);
            int val = mEngineVals[h.def.index];
            h.suppressCallback = true;
            if (h.def.isBool && h.toggle != null) {
                h.toggle.setChecked(val != 0);
            } else {
                if (h.valuePill != null) h.valuePill.setText(formatParamValue(h.def, val));
                if (h.seekBar != null) h.seekBar.setProgress(valueToProgress(h.def, val));
            }
            h.suppressCallback = false;
            updateParamRowStyle(h);
        }
        updateQuickLiveControlsUi();
        updateChangeLegend();
    }

    private void showParamNumberDialog(ParamRowHolder holder) {
        EngineConfigSchema.ParamDef def = holder.def;
        LinearLayout box = new LinearLayout(this);
        box.setOrientation(LinearLayout.VERTICAL);
        box.setPadding(dp(18), dp(12), dp(18), dp(6));

        TextView hint = new TextView(this);
        String unit = def.getUnit(mIsEn);
        String unitSuffix = unit.isEmpty() ? "" : (" " + unit);
        hint.setText(tr(
            "有效范围：" + def.minVal + " ~ " + def.maxVal + unitSuffix + "（默认 " + def.defVal + "）",
            "Valid range: " + def.minVal + " ~ " + def.maxVal + unitSuffix + " (Default " + def.defVal + ")"));
        hint.setTextColor(COL_TEXT_SEC);
        hint.setTextSize(TypedValue.COMPLEX_UNIT_SP, 12.5f);
        box.addView(hint);

        EditText et = new EditText(this);
        et.setSingleLine(true);
        et.setInputType(InputType.TYPE_CLASS_NUMBER);
        et.setText(String.valueOf(mEngineVals[def.index]));
        et.selectAll();
        et.setTextColor(COL_TEXT_PRI);
        et.setTypeface(Typeface.MONOSPACE, Typeface.BOLD);
        et.setTextSize(TypedValue.COMPLEX_UNIT_SP, 18f);
        box.addView(et);

        AlertDialog.Builder b = new AlertDialog.Builder(this, android.R.style.Theme_DeviceDefault_Dialog_Alert);
        b.setTitle(def.getTitle(mIsEn));
        b.setView(box);
        b.setPositiveButton(tr("确定", "OK"), new ParamDialogOk(this, def, et));
        b.setNeutralButton(tr("恢复默认", "Default"), new ParamDialogDefault(this, def));
        b.setNegativeButton(tr("取消", "Cancel"), null);
        AlertDialog dlg = b.create();
        if (dlg.getWindow() != null) {
            dlg.getWindow().setSoftInputMode(WindowManager.LayoutParams.SOFT_INPUT_STATE_ALWAYS_VISIBLE);
        }
        dlg.show();
        et.requestFocus();
    }

    // ------------------------------------------------------------------------
    // Quick Race Parameters Card
    // ------------------------------------------------------------------------
    private CategoryCardHolder buildQuickRaceCard(boolean expandedDefault) {
        CategoryCardHolder card = createCardShell(
            tr("快速比赛赛事参数", "Quick Race Overrides"),
            tr("与游戏内长按 Select 弹窗互通（0 = 跟随原版默认）",
               "Synced with in-game long-press Select popup (0 = Vanilla Default)"),
            expandedDefault);

        String defLabel = tr("默认", "Def");
        addRaceRow(card, 0,
            tr("参赛车手总数", "Total Racers"),
            tr("支持 1 ~ 2048+ 车手同场竞技", "Supports 1 ~ 2048+ racers on track"),
            "参赛车手总数 racers count ai",
            new int[]{0, 32, 128, 512, 1024, 2048},
            new String[]{defLabel, "32", "128", "512", "1024", "2048"});
        addRaceRow(card, 1,
            tr("比赛圈数", "Race Laps"),
            tr("自定义快速比赛圈数（1 ~ 99）", "Custom Quick Race lap count (1 ~ 99)"),
            "比赛圈数 laps race",
            new int[]{0, 1, 2, 3, 5, 10},
            mIsEn
                ? new String[]{"Def", "1L", "2L", "3L", "5L", "10L"}
                : new String[]{"默认", "1圈", "2圈", "3圈", "5圈", "10圈"});
        addRaceRow(card, 2,
            tr("淘汰赛间隔时间", "Elimination Interval"),
            tr("支持毫秒级小数，如 0.1s / 0.333s", "Millisecond precision supported, e.g. 0.1s / 0.333s"),
            "淘汰赛间隔时间 elimination elim interval timer",
            new int[]{0, 100, 333, 1000, 5000, 15000},
            new String[]{defLabel, "0.1s", "0.33s", "1s", "5s", "15s"});
        addRaceRow(card, 3,
            tr("撞毁模式目标数", "Knockdown Target"),
            tr("Knockdown 撞毁数量上限", "Knockdown mode target cap"),
            "撞毁模式目标数 knockdown takedown target",
            new int[]{0, 15, 50, 100, 500, 1000},
            new String[]{defLabel, "15", "50", "100", "500", "1000"});
        addRaceRow(card, 4,
            tr("交通车密度", "Traffic Density"),
            tr("快速比赛赛道交通车分布总数", "Total traffic vehicles spawned in Quick Race"),
            "交通车密度 traffic density cars",
            new int[]{0, 32, 128, 512, 1024, 2048},
            new String[]{defLabel, "32", "128", "512", "1024", "2048"});

        return card;
    }

    private String formatRaceField(int fieldId) {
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

    private void setRaceField(int fieldId, int val) {
        if (val < 0) val = 0;
        switch (fieldId) {
            case 0: mRaceRacers = val; break;
            case 1: mRaceLaps = val; break;
            case 2: mRaceElimMs = val; break;
            case 3: mRaceKnockdown = val; break;
            case 4: mRaceTraffic = val; break;
        }
        refreshAllRaceViews();
        saveRaceToPrefs(false);
    }

    private void refreshAllRaceViews() {
        for (int i = 0; i < mRaceRows.size(); ++i) {
            RaceRowHolder h = mRaceRows.get(i);
            if (h.valuePill != null) {
                h.valuePill.setText(formatRaceField(h.fieldId));
            }
            updateRaceRowStyle(h);
        }
        updateChangeLegend();
    }

    private void addRaceRow(CategoryCardHolder card, int fieldId, String title,
                            String desc, String extraKeywords, int[] presetVals, String[] presetLabels) {
        if (card.body.getChildCount() > 0) {
            View div = new View(this);
            div.setBackgroundColor(0xFF1D2940);
            card.body.addView(div, new LinearLayout.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT, dp(1)));
        }

        RaceRowHolder holder = new RaceRowHolder(fieldId, title, title + " " + desc + " " + extraKeywords);
        LinearLayout row = new LinearLayout(this);
        row.setOrientation(LinearLayout.VERTICAL);
        row.setPadding(0, dp(10), 0, dp(10));
        holder.rowRoot = row;

        LinearLayout top = new LinearLayout(this);
        top.setOrientation(LinearLayout.HORIZONTAL);
        top.setGravity(Gravity.CENTER_VERTICAL);

        LinearLayout labels = new LinearLayout(this);
        labels.setOrientation(LinearLayout.VERTICAL);
        TextView tvT = new TextView(this);
        tvT.setText(title);
        tvT.setTextColor(COL_TEXT_PRI);
        tvT.setTextSize(TypedValue.COMPLEX_UNIT_SP, 14f);
        tvT.setTypeface(Typeface.DEFAULT_BOLD);
        holder.titleView = tvT;
        labels.addView(tvT);

        TextView tvD = new TextView(this);
        tvD.setText(desc);
        tvD.setTextColor(COL_TEXT_SEC);
        tvD.setTextSize(TypedValue.COMPLEX_UNIT_SP, 11.5f);
        labels.addView(tvD);

        top.addView(labels, new LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 1f));
        addHSpacer(top, 8);

        TextView pill = new TextView(this);
        pill.setText(formatRaceField(fieldId));
        pill.setTextColor(COL_AMBER);
        pill.setTextSize(TypedValue.COMPLEX_UNIT_SP, 12.5f);
        pill.setTypeface(Typeface.MONOSPACE, Typeface.BOLD);
        pill.setBackground(roundRect(0xFF2B210B, 0xFF755718, 1, 8));
        pill.setPadding(dp(10), dp(5), dp(10), dp(5));
        pill.setOnClickListener(new RacePillClick(this, fieldId, title));
        holder.valuePill = pill;
        top.addView(pill);
        row.addView(top);

        LinearLayout chips = new LinearLayout(this);
        chips.setOrientation(LinearLayout.HORIZONTAL);
        LinearLayout.LayoutParams chipsLp = new LinearLayout.LayoutParams(
            ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT);
        chipsLp.topMargin = dp(7);

        for (int i = 0; i < presetVals.length; ++i) {
            TextView c = new TextView(this);
            c.setText(presetLabels[i]);
            c.setGravity(Gravity.CENTER);
            c.setTextColor(COL_TEXT_SEC);
            c.setTextSize(TypedValue.COMPLEX_UNIT_SP, 11.5f);
            c.setBackground(roundRect(COL_SURFACE_ALT, COL_BORDER, 1, 7));
            c.setPadding(dp(4), dp(5), dp(4), dp(5));
            c.setOnClickListener(new RacePresetClick(this, fieldId, presetVals[i]));
            LinearLayout.LayoutParams cLp = new LinearLayout.LayoutParams(
                0, ViewGroup.LayoutParams.WRAP_CONTENT, 1f);
            if (i > 0) cLp.leftMargin = dp(5);
            chips.addView(c, cLp);
        }
        row.addView(chips, chipsLp);

        updateRaceRowStyle(holder);
        mRaceRows.add(holder);
        card.body.addView(row);
    }

    private void showRaceNumberDialog(int fieldId, String title) {
        boolean isElim = (fieldId == 2);
        LinearLayout box = new LinearLayout(this);
        box.setOrientation(LinearLayout.VERTICAL);
        box.setPadding(dp(18), dp(12), dp(18), dp(6));

        TextView hint = new TextView(this);
        hint.setText(isElim
            ? tr("输入淘汰间隔秒数（0 = 默认 30s，支持小数如 0.333）",
                 "Enter elimination interval in seconds (0 = default 30s; decimals ok, e.g. 0.333)")
            : tr("输入任意正整数（0 = 恢复原版默认）",
                 "Enter any positive integer (0 = vanilla default)"));
        hint.setTextColor(COL_TEXT_SEC);
        hint.setTextSize(TypedValue.COMPLEX_UNIT_SP, 12.5f);
        box.addView(hint);

        EditText et = new EditText(this);
        et.setSingleLine(true);
        if (isElim) {
            et.setInputType(InputType.TYPE_CLASS_NUMBER | InputType.TYPE_NUMBER_FLAG_DECIMAL);
            if (mRaceElimMs > 0) {
                String s = String.format(Locale.US, "%.3f", mRaceElimMs / 1000.0)
                    .replaceAll("0+$", "").replaceAll("\\.$", "");
                et.setText(s);
            } else {
                et.setText("0");
            }
        } else {
            et.setInputType(InputType.TYPE_CLASS_NUMBER);
            int cur = fieldId == 0 ? mRaceRacers : fieldId == 1 ? mRaceLaps : fieldId == 3 ? mRaceKnockdown : mRaceTraffic;
            et.setText(String.valueOf(cur));
        }
        et.selectAll();
        et.setTextColor(COL_TEXT_PRI);
        et.setTypeface(Typeface.MONOSPACE, Typeface.BOLD);
        et.setTextSize(TypedValue.COMPLEX_UNIT_SP, 18f);
        box.addView(et);

        AlertDialog.Builder b = new AlertDialog.Builder(this, android.R.style.Theme_DeviceDefault_Dialog_Alert);
        b.setTitle(title);
        b.setView(box);
        b.setPositiveButton(tr("确定", "OK"), new RaceDialogOk(this, fieldId, isElim, et));
        b.setNeutralButton(tr("默认 (0)", "Default (0)"), new RaceDialogDefault(this, fieldId));
        b.setNegativeButton(tr("取消", "Cancel"), null);
        AlertDialog dlg = b.create();
        if (dlg.getWindow() != null) {
            dlg.getWindow().setSoftInputMode(WindowManager.LayoutParams.SOFT_INPUT_STATE_ALWAYS_VISIBLE);
        }
        dlg.show();
        et.requestFocus();
    }

    // ------------------------------------------------------------------------
    // Search / Filter
    // ------------------------------------------------------------------------
    private void applySearchFilter(String rawQuery) {
        String q = rawQuery.toLowerCase(Locale.ROOT);
        boolean filtering = !q.isEmpty();

        for (int c = 0; c < mCategoryCards.size(); ++c) {
            CategoryCardHolder card = mCategoryCards.get(c);
            int visibleCount = 0;
            for (int i = 0; i < mParamRows.size(); ++i) {
                ParamRowHolder row = mParamRows.get(i);
                if (row.card != card) continue;
                boolean match = !filtering
                    || row.def.title.toLowerCase(Locale.ROOT).contains(q)
                    || row.def.desc.toLowerCase(Locale.ROOT).contains(q)
                    || row.def.titleEn.toLowerCase(Locale.ROOT).contains(q)
                    || row.def.descEn.toLowerCase(Locale.ROOT).contains(q)
                    || row.def.key.toLowerCase(Locale.ROOT).contains(q)
                    || (row.def.experimental && (q.contains("实验") || q.contains("exp")));
                row.rowRoot.setVisibility(match ? View.VISIBLE : View.GONE);
                if (match) ++visibleCount;
            }
            card.cardRoot.setVisibility(visibleCount > 0 ? View.VISIBLE : View.GONE);
            if (filtering && visibleCount > 0) {
                card.body.setVisibility(View.VISIBLE);
                card.arrow.setText("▲");
            } else if (!filtering) {
                card.body.setVisibility(card.expanded ? View.VISIBLE : View.GONE);
                card.arrow.setText(card.expanded ? "▲" : "▼");
            }
        }

        if (mRaceCard != null) {
            int visibleRace = 0;
            for (int i = 0; i < mRaceRows.size(); ++i) {
                RaceRowHolder r = mRaceRows.get(i);
                boolean match = !filtering || r.keywords.toLowerCase(Locale.ROOT).contains(q);
                r.rowRoot.setVisibility(match ? View.VISIBLE : View.GONE);
                if (match) ++visibleRace;
            }
            mRaceCard.cardRoot.setVisibility(visibleRace > 0 ? View.VISIBLE : View.GONE);
            if (filtering && visibleRace > 0) {
                mRaceCard.body.setVisibility(View.VISIBLE);
                mRaceCard.arrow.setText("▲");
            } else if (!filtering) {
                mRaceCard.body.setVisibility(mRaceCard.expanded ? View.VISIBLE : View.GONE);
                mRaceCard.arrow.setText(mRaceCard.expanded ? "▲" : "▼");
            }
        }
    }

    // ------------------------------------------------------------------------
    // Root Check, Config File Dual-Sync & Force-Stop + Relaunch Game
    // ------------------------------------------------------------------------
    private boolean isGameInstalled() {
        try {
            getPackageManager().getPackageInfo(EngineConfigSchema.TARGET_PKG, 0);
            return true;
        } catch (PackageManager.NameNotFoundException e) {
            return false;
        }
    }

    private void probeEnvironmentAsync() {
        new Thread(new ProbeEnvTask(this)).start();
    }

    private void readGameRaceCfgViaRoot() {
        Process p = null;
        try {
            p = Runtime.getRuntime().exec(new String[]{"su", "-c", "cat " + EngineConfigSchema.GAME_RACE_CFG});
            BufferedReader br = new BufferedReader(new InputStreamReader(p.getInputStream()));
            String line;
            int r = mRaceRacers, l = mRaceLaps, e = mRaceElimMs, k = mRaceKnockdown, t = mRaceTraffic;
            long fileTs = 0L;
            boolean any = false;
            while ((line = br.readLine()) != null) {
                line = line.trim();
                int eq = line.indexOf('=');
                if (eq <= 0) continue;
                String key = line.substring(0, eq).trim();
                String valStr = line.substring(eq + 1).trim();
                try {
                    long v = Long.parseLong(valStr);
                    if ("racers".equals(key))         { r = (int) Math.max(0, v); any = true; }
                    else if ("laps".equals(key))      { l = (int) Math.max(0, v); any = true; }
                    else if ("elim_ms".equals(key))   { e = (int) Math.max(0, v); any = true; }
                    else if ("knockdown".equals(key)) { k = (int) Math.max(0, v); any = true; }
                    else if ("traffic".equals(key))   { t = (int) Math.max(0, v); any = true; }
                    else if ("gui_ts".equals(key))    { fileTs = v; }
                } catch (NumberFormatException ignored) {}
            }
            p.waitFor();
            if (any && fileTs >= mRaceTs) {
                mRaceRacers = r;
                mRaceLaps = l;
                mRaceElimMs = e;
                mRaceKnockdown = k;
                mRaceTraffic = t;
            }
        } catch (Throwable ignored) {
        } finally {
            if (p != null) p.destroy();
        }
    }

    private int runSuCommand(String cmd) {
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

    private void syncFilesViaRootIfAvailable() {
        if (!mHasRoot) return;
        String engText = EngineConfigSchema.buildEngineCfgText(mEngineVals);
        StringBuilder raceText = new StringBuilder();
        raceText.append("racers=").append(mRaceRacers).append('\n')
                .append("laps=").append(mRaceLaps).append('\n')
                .append("elim_ms=").append(mRaceElimMs).append('\n')
                .append("knockdown=").append(mRaceKnockdown).append('\n')
                .append("traffic=").append(mRaceTraffic).append('\n')
                .append("gui_ts=").append(mRaceTs).append('\n');

        String cmd = "mkdir -p " + EngineConfigSchema.GAME_CFG_DIR
            + " && cat <<'A8ENG_EOF' > " + EngineConfigSchema.GAME_ENGINE_CFG + "\n"
            + engText + "A8ENG_EOF\n"
            + (mRaceTs > 0L
                ? ("cat <<'A8RACE_EOF' > " + EngineConfigSchema.GAME_RACE_CFG + "\n" + raceText + "A8RACE_EOF\n")
                : "")
            + "chmod 666 " + EngineConfigSchema.GAME_ENGINE_CFG + " 2>/dev/null || true";
        runSuCommand(cmd);
    }

    private void onSaveClicked() {
        saveEngineToPrefs(true);
        if (mRaceTs > 0L) saveRaceToPrefs(true);
        commitCurrentAsBaseline();
        new Thread(new SaveSyncTask(this)).start();
    }

    private void onForceRestartGameClicked() {
        if (mLaunching) return;
        if (!isGameInstalled()) {
            Toast.makeText(this, tr(
                "未检测到游戏包：" + EngineConfigSchema.TARGET_PKG,
                "Game package not found: " + EngineConfigSchema.TARGET_PKG), Toast.LENGTH_LONG).show();
            return;
        }
        mLaunching = true;
        mBtnLaunch.setEnabled(false);
        mBtnLaunch.setText(tr("正在强退并重启...", "Restarting game..."));

        saveEngineToPrefs(true);
        if (mRaceTs > 0L) saveRaceToPrefs(true);
        new Thread(new ForceRestartTask(this)).start();
    }

    private boolean launchTargetGame() {
        try {
            Intent launch = getPackageManager().getLaunchIntentForPackage(EngineConfigSchema.TARGET_PKG);
            if (launch != null) {
                launch.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK | Intent.FLAG_ACTIVITY_CLEAR_TASK);
                startActivity(launch);
                return true;
            }
        } catch (Throwable ignored) {}
        return false;
    }
}
