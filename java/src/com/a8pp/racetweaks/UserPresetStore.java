package com.a8pp.racetweaks;

import android.content.SharedPreferences;

import org.json.JSONArray;
import org.json.JSONObject;

import java.util.ArrayList;
import java.util.List;

public final class UserPresetStore {

    public static final String KEY_USER_PRESETS = "user_presets_v1";
    public static final String KEY_ACTIVE_PRESET_ID = "active_preset_id";

    public static final class UserPreset {
        public String id;
        public String name;
        public boolean includeRace;
        public int[] engineVals;
        public int raceRacers;
        public int raceLaps;
        public int raceElimMs;
        public int raceKnockdown;
        public int raceTraffic;
        public long updatedAt;

        public UserPreset() {
            this.engineVals = defaultEngineVals();
        }

        public String summaryText() {
            return summaryText(false);
        }

        public String summaryText(boolean en) {
            int maxVis = engineVals[0];
            int farM   = engineVals[3];
            int rMin   = engineVals[4];
            int rMax   = engineVals[5];
            int phys   = engineVals[10];
            if (en) {
                String railStr = (rMax <= 0) ? (rMin + "~Follow") : (rMin + "~" + rMax + "m");
                String base = "Vis " + maxVis + " · Horizon " + farM + "m · Rail " + railStr + " · Phys " + phys;
                if (includeRace) {
                    base += " · Race(" + (raceRacers > 0 ? raceRacers + " racers" : "Def") + ")";
                }
                return base;
            }
            String railStr = (rMax <= 0) ? (rMin + "~跟随") : (rMin + "~" + rMax + "m");
            String base = "渲染 " + maxVis + " 辆 · 视距 " + farM + "m · 轨道 " + railStr + " · 物理 " + phys;
            if (includeRace) {
                base += " · 含赛事(" + (raceRacers > 0 ? raceRacers + "人" : "默认") + ")";
            }
            return base;
        }
    }

    public static final class BuiltinPreset {
        public final int id;
        public final String name;
        public final String nameEn;
        public final int accentColor;
        public final int[] engineVals;

        public BuiltinPreset(int id, String name, String nameEn, int accentColor, int[] engineVals) {
            this.id = id;
            this.name = name;
            this.nameEn = nameEn;
            this.accentColor = accentColor;
            this.engineVals = engineVals;
        }

        public String getName(boolean en) {
            return en ? nameEn : name;
        }

        public String summaryText() {
            return summaryText(false);
        }

        public String summaryText(boolean en) {
            int maxVis = engineVals[0];
            int farM   = engineVals[3];
            int rMin   = engineVals[4];
            int rMax   = engineVals[5];
            int phys   = engineVals[10];
            if (en) {
                return "Vis " + maxVis + " · Horizon " + farM + "m · Rail " + rMin + "~" + rMax + "m · Phys " + phys;
            }
            return "渲染 " + maxVis + " 辆 · 视距 " + farM + "m · 轨道 " + rMin + "~" + rMax + "m · 物理 " + phys;
        }
    }

    public static int[] defaultEngineVals() {
        int[] arr = new int[EngineConfigSchema.ENGINE_PARAM_COUNT];
        arr[6] = 1;  // rail_ground_snap (always ON)
        arr[7] = 1;  // detach_rail_bullet (always ON)
        arr[51] = 1; // rail_smooth_motion (always ON)
        for (int i = 0; i < EngineConfigSchema.PARAMS.length; ++i) {
            EngineConfigSchema.ParamDef d = EngineConfigSchema.PARAMS[i];
            arr[d.index] = d.defVal;
        }
        return arr;
    }

    public static BuiltinPreset[] getBuiltinPresets() {
        int[] def = defaultEngineVals();

        int[] fast = defaultEngineVals();
        fast[0]  = 360;
        fast[1]  = 1;
        fast[2]  = 200;
        fast[3]  = 800;
        fast[4]  = 70;
        fast[5]  = 700;
        fast[56] = 1;
        fast[57] = 110;
        fast[9]  = 32;
        fast[10] = 64;
        fast[11] = 40;
        fast[12] = 120;
        fast[13] = 160;
        fast[16] = 16;
        fast[22] = 10;
        fast[23] = 2;
        fast[24] = 6;
        fast[25] = 4;
        fast[28] = 0;
        fast[29] = 0;
        fast[33] = 16;
        fast[37] = 48;
        fast[38] = 10;
        fast[46] = 125;
        fast[47] = 5;
        fast[80] = 175;
        fast[81] = 160;

        int[] epic = defaultEngineVals();
        epic[0]  = 1200;
        epic[1]  = 1;
        epic[2]  = 600;
        epic[3]  = 1600;
        epic[4]  = 25;
        epic[5]  = 1600;
        epic[56] = 1;
        epic[57] = 65;
        epic[10] = 144;
        epic[11] = 80;
        epic[12] = 200;
        epic[13] = 260;
        epic[16] = 64;
        epic[17] = 20;
        epic[18] = 50;
        epic[19] = 48;
        epic[20] = 120;
        epic[22] = 32;
        epic[23] = 10;
        epic[24] = 18;
        epic[25] = 16;
        epic[33] = 32;
        epic[46] = 200;
        epic[47] = 3;

        int[] max = defaultEngineVals();
        max[0]  = 4096;
        max[1]  = 0;
        max[2]  = 4096;
        max[3]  = 3000;
        max[4]  = 0;
        max[5]  = 3000;
        max[56] = 1;
        max[57] = 40;
        max[9]  = 4;
        max[10] = 192;
        max[11] = 96;
        max[12] = 220;
        max[13] = 280;
        max[16] = 128;
        max[17] = 32;
        max[18] = 80;
        max[19] = 80;
        max[20] = 200;
        max[21] = 160;
        max[22] = 48;
        max[23] = 16;
        max[24] = 32;
        max[25] = 24;
        max[33] = 48;
        max[37] = 256;
        max[38] = 32;
        max[46] = 300;
        max[47] = 2;
        max[80] = 350;
        max[81] = 300;

        return new BuiltinPreset[] {
            new BuiltinPreset(0, "均衡默认", "Balanced",    0xFF00D4FF, def),
            new BuiltinPreset(1, "极速流畅", "Performance", 0xFF22C55E, fast),
            new BuiltinPreset(2, "千车震撼", "1000+ Epic",  0xFFF59E0B, epic),
            new BuiltinPreset(3, "极限拉满", "Ultra Max",   0xFFFF5E1A, max)
        };
    }

    public static List<UserPreset> loadAll(SharedPreferences prefs) {
        if (prefs == null) return new ArrayList<>();
        return parseJson(prefs.getString(KEY_USER_PRESETS, ""));
    }

    public static List<UserPreset> parseJson(String raw) {
        List<UserPreset> list = new ArrayList<>();
        if (raw == null || raw.isEmpty()) return list;
        try {
            JSONArray arr = new JSONArray(raw);
            for (int i = 0; i < arr.length(); ++i) {
                JSONObject o = arr.optJSONObject(i);
                if (o == null) continue;
                UserPreset p = new UserPreset();
                p.id = o.optString("id", "u_" + i);
                p.name = o.optString("name", "Preset " + (i + 1));
                p.includeRace = o.optBoolean("includeRace", true);
                p.updatedAt = o.optLong("updatedAt", 0L);

                int[] vals = defaultEngineVals();
                JSONObject eng = o.optJSONObject("engine");
                if (eng != null) {
                    for (int k = 0; k < EngineConfigSchema.PARAMS.length; ++k) {
                        EngineConfigSchema.ParamDef def = EngineConfigSchema.PARAMS[k];
                        if (eng.has(def.key)) {
                            int v = eng.optInt(def.key, def.defVal);
                            if (v < def.minVal) v = def.minVal;
                            if (v > def.maxVal) v = def.maxVal;
                            vals[def.index] = v;
                        }
                    }
                }
                if (vals[57] < vals[4]) vals[57] = vals[4];
                p.engineVals = vals;

                JSONObject race = o.optJSONObject("race");
                if (race != null) {
                    p.raceRacers    = Math.max(0, race.optInt("racers", 0));
                    p.raceLaps      = Math.max(0, race.optInt("laps", 0));
                    p.raceElimMs    = Math.max(0, race.optInt("elim_ms", 0));
                    p.raceKnockdown = Math.max(0, race.optInt("knockdown", 0));
                    p.raceTraffic   = Math.max(0, race.optInt("traffic", 0));
                }
                list.add(p);
            }
        } catch (Throwable ignored) {}
        return list;
    }

    public static String toJson(List<UserPreset> list) {
        if (list == null) return "[]";
        try {
            JSONArray arr = new JSONArray();
            for (int i = 0; i < list.size(); ++i) {
                UserPreset p = list.get(i);
                JSONObject o = new JSONObject();
                o.put("id", p.id);
                o.put("name", p.name);
                o.put("includeRace", p.includeRace);
                o.put("updatedAt", p.updatedAt);

                JSONObject eng = new JSONObject();
                for (int k = 0; k < EngineConfigSchema.PARAMS.length; ++k) {
                    EngineConfigSchema.ParamDef def = EngineConfigSchema.PARAMS[k];
                    int v = (p.engineVals != null && def.index < p.engineVals.length)
                        ? p.engineVals[def.index] : def.defVal;
                    eng.put(def.key, v);
                }
                o.put("engine", eng);

                JSONObject race = new JSONObject();
                race.put("racers", p.raceRacers);
                race.put("laps", p.raceLaps);
                race.put("elim_ms", p.raceElimMs);
                race.put("knockdown", p.raceKnockdown);
                race.put("traffic", p.raceTraffic);
                o.put("race", race);

                arr.put(o);
            }
            return arr.toString();
        } catch (Throwable ignored) {
            return "[]";
        }
    }

    public static void saveAll(SharedPreferences prefs, List<UserPreset> list) {
        if (prefs == null) return;
        prefs.edit().putString(KEY_USER_PRESETS, toJson(list)).commit();
    }

    public static UserPreset createFromValues(String name, boolean includeRace, int[] engineVals,
                                              int racers, int laps, int elimMs, int knockdown, int traffic) {
        UserPreset p = new UserPreset();
        p.id = "u_" + System.currentTimeMillis() + "_" + (int) (Math.random() * 10000);
        p.name = name;
        p.includeRace = includeRace;
        // Keep constructor defaults for fields missing in older snapshots.
        System.arraycopy(engineVals, 0, p.engineVals, 0, Math.min(engineVals.length, p.engineVals.length));
        p.raceRacers = racers;
        p.raceLaps = laps;
        p.raceElimMs = elimMs;
        p.raceKnockdown = knockdown;
        p.raceTraffic = traffic;
        p.updatedAt = System.currentTimeMillis();
        return p;
    }

    public static UserPreset duplicate(UserPreset src, String newName) {
        return createFromValues(
            newName,
            src.includeRace,
            src.engineVals,
            src.raceRacers,
            src.raceLaps,
            src.raceElimMs,
            src.raceKnockdown,
            src.raceTraffic
        );
    }

    public static UserPreset createFromBuiltin(BuiltinPreset bp, String newName) {
        return createFromValues(newName, false, bp.engineVals, 0, 0, 0, 0, 0);
    }

    public static String makeUniqueCopyName(List<UserPreset> existing, String baseName) {
        return makeUniqueCopyName(existing, baseName, false);
    }

    public static String makeUniqueCopyName(List<UserPreset> existing, String baseName, boolean en) {
        String suffix = en ? " Copy" : " 副本";
        String candidate = baseName + suffix;
        if (!nameExists(existing, candidate)) return candidate;
        for (int n = 2; n < 100; ++n) {
            String c = baseName + suffix + " " + n;
            if (!nameExists(existing, c)) return c;
        }
        return baseName + " " + System.currentTimeMillis();
    }

    private static boolean nameExists(List<UserPreset> existing, String name) {
        for (int i = 0; i < existing.size(); ++i) {
            if (name.equals(existing.get(i).name)) return true;
        }
        return false;
    }
}
