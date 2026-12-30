package com.a8pp.racetweaks;

import android.content.SharedPreferences;

import java.util.Locale;

public final class GuiLang {
    public static final String KEY_UI_LANG = "ui_lang";
    public static final String MODE_AUTO   = "auto";
    public static final String MODE_ZH     = "zh";
    public static final String MODE_EN     = "en";

    private GuiLang() {}

    public static String normalizeMode(String raw) {
        if (MODE_ZH.equals(raw)) return MODE_ZH;
        if (MODE_EN.equals(raw)) return MODE_EN;
        return MODE_AUTO;
    }

    public static String readMode(SharedPreferences prefs) {
        if (prefs == null) return MODE_AUTO;
        return normalizeMode(prefs.getString(KEY_UI_LANG, MODE_AUTO));
    }

    public static void saveMode(SharedPreferences prefs, String mode) {
        if (prefs == null) return;
        prefs.edit().putString(KEY_UI_LANG, normalizeMode(mode)).commit();
    }

    public static boolean isSystemChinese() {
        Locale loc = Locale.getDefault();
        if (loc == null) return false;
        String lang = loc.getLanguage();
        return lang != null && lang.toLowerCase(Locale.ROOT).startsWith("zh");
    }

    public static boolean isEnglish(String mode) {
        String m = normalizeMode(mode);
        if (MODE_EN.equals(m)) return true;
        if (MODE_ZH.equals(m)) return false;
        return !isSystemChinese();
    }

    public static int modeToIndex(String mode) {
        String m = normalizeMode(mode);
        if (MODE_ZH.equals(m)) return 1;
        if (MODE_EN.equals(m)) return 2;
        return 0;
    }

    public static String indexToMode(int index) {
        if (index == 1) return MODE_ZH;
        if (index == 2) return MODE_EN;
        return MODE_AUTO;
    }
}
