package com.a8pp.racetweaks;

import android.content.SharedPreferences;

public final class EngineConfigSchema {
    public static final String MODULE_PKG           = "com.a8pp.racetweaks";
    public static final String TARGET_PKG           = "com.gameloft.asphalt8plusplus";
    public static final String TARGET_ACTIVITY      = "com.gameloft.asphalt8plusplus/com.hlx.a8pp.SetupActivity";
    public static final String PREFS_NAME           = "a8pp_engine_prefs";
    public static final String ACTION_FORCE_KILL    = "com.a8pp.racetweaks.ACTION_FORCE_KILL";
    public static final String ACTION_TIME_FREEZE   = "com.a8pp.racetweaks.ACTION_TIME_FREEZE";
    public static final String ACTION_OVERLAY_STATE = "com.a8pp.racetweaks.ACTION_OVERLAY_STATE";
    public static final String ACTION_LIVE_SYNC     = "com.a8pp.racetweaks.ACTION_LIVE_SYNC";
    public static final String GAME_CFG_DIR         = "/sdcard/Android/data/com.gameloft.asphalt8plusplus/files";
    public static final String GAME_RACE_CFG        = GAME_CFG_DIR + "/a8pp_racetweaks.cfg";
    public static final String GAME_ENGINE_CFG      = GAME_CFG_DIR + "/a8pp_engine.cfg";
    public static final String GAME_PRESETS_SYNC    = GAME_CFG_DIR + "/a8pp_presets_overlay.json";

    public static final int ENGINE_PARAM_COUNT = 82;

    // Quick Race preference keys (synced with a8pp_racetweaks.cfg)
    public static final String KEY_RACE_RACERS     = "race_racers";
    public static final String KEY_RACE_LAPS       = "race_laps";
    public static final String KEY_RACE_ELIM_MS    = "race_elim_ms";
    public static final String KEY_RACE_KD         = "race_knockdown";
    public static final String KEY_RACE_TRAFFIC    = "race_traffic";
    public static final String KEY_RACE_TS         = "race_override_ts";

    // Live control & baseline snapshot keys
    public static final String KEY_TIME_FROZEN     = "live_time_frozen";
    public static final String KEY_FREECAM_SPEED   = "freecam_speed_mps";
    public static final String KEY_BASELINE_ENGINE = "baseline_engine_v1";
    public static final String KEY_BASELINE_RACE   = "baseline_race_v1";
    public static final String KEY_PRESETS_TS      = "user_presets_ts";

    public static final int CAT_RENDER   = 0;
    public static final int CAT_PHYSICS  = 1;
    public static final int CAT_QUALITY  = 2;
    public static final int CAT_HUD      = 3;
    public static final int CAT_TRAFFIC  = 4;
    public static final int CAT_ADVANCED = 5;
    public static final int CAT_CHEAT    = 6;
    public static final int TOP_SPEED_UNLIMITED = 505;
    public static final int CAT_UTILITY  = 7;
    public static final int CAT_RACE     = 8;

    public static final String[] CATEGORY_TITLES = {
        "渲染与轨道车视距",
        "物理气泡与碰撞引擎",
        "画质、LOD 与视觉特效",
        "HUD 悬浮标、小地图与排行榜",
        "交通车系统",
        "高级引擎与诊断",
        "作弊与物理趣味（仅单机）",
        "实用功能与视角控制",
        "赛事规则与对手车辆"
    };

    public static final String[] CATEGORY_TITLES_EN = {
        "Render & Rail Draw Range",
        "Active Physics Bubble",
        "Quality, LOD & Visual FX",
        "Floating HUD, Minimap & Leaderboard",
        "Traffic System",
        "Advanced Engine & Diagnostics",
        "Cheats & Physics Fun (SP Only)",
        "Tools, Camera & Skip",
        "Race Rules & Opponents"
    };

    public static final String[] CATEGORY_SUBTITLES = {
        "最大渲染车辆数、最大视距、轨道车显示范围与波次",
        "Bullet 实车物理上限、唤醒/退回距离、防重叠与物理刷新率",
        "高模上限、LOD 距离、阴影/反射/氮气/车灯与通道开关",
        "头顶悬浮名次标、小地图全景/缩放、完赛排行榜与按钮延迟",
        "大赛事交通车上限、交通物理气泡与多车道散开",
        "大赛事阈值、AI 交互上限、追帧限流与贴花并行数",
        "仅离线单机模式可用，多人联机与线上杯赛自动禁用（无敌、无限氮气、车重、极速/加速等）",
        "悬浮窗、电影模式、自动驾驶与跳过赛前过场/倒计时（均即时生效）",
        "单机赛事 AI 对手选车限制（开局/重开生效）"
    };

    public static final String[] CATEGORY_SUBTITLES_EN = {
        "Max visible cars, draw horizon, rail display range & launch waves",
        "Bullet rigid-body car cap, wake/demote range, separation & physics Hz",
        "High-poly cap, LOD distance, shadows/reflections/nitro/lights & passes",
        "Overhead rank markers, overview minimap & dot size, leaderboard & Next delay",
        "Large-race traffic cap, traffic physics bubble & multi-lane spread",
        "Large-race threshold, AI interact cap, catch-up guard & decal workers",
        "Offline Single-Player only; auto-disabled in Multiplayer & Online TLE events",
        "Floating Overlay, Cinema Mode, Autopilot & Skip Pre-Race Cutscene/Countdown (all live)",
        "Single-player AI opponent vehicle filters (applies on race start/restart)"
    };

    public static String getCategoryTitle(int category, boolean en) {
        return en ? CATEGORY_TITLES_EN[category] : CATEGORY_TITLES[category];
    }

    public static String getCategorySubtitle(int category, boolean en) {
        return en ? CATEGORY_SUBTITLES_EN[category] : CATEGORY_SUBTITLES[category];
    }

    public static final class ParamDef {
        public final int index;
        public final int category;
        public final String key;
        public final String title;
        public final String desc;
        public final String unit;
        public final String titleEn;
        public final String descEn;
        public final String unitEn;
        public final boolean isBool;
        public final int defVal;
        public final int minVal;
        public final int maxVal;
        public final int step;
        public final boolean experimental;
        public final boolean requiresRestart;

        public ParamDef(int index, int category, String key,
                        String title, String desc, String unit,
                        String titleEn, String descEn, String unitEn,
                        boolean isBool, int defVal, int minVal, int maxVal, int step) {
            this(index, category, key, title, desc, unit, titleEn, descEn, unitEn,
                 isBool, defVal, minVal, maxVal, step, false, false);
        }

        public ParamDef(int index, int category, String key,
                        String title, String desc, String unit,
                        String titleEn, String descEn, String unitEn,
                        boolean isBool, int defVal, int minVal, int maxVal, int step,
                        boolean experimental) {
            this(index, category, key, title, desc, unit, titleEn, descEn, unitEn,
                 isBool, defVal, minVal, maxVal, step, experimental, false);
        }

        public ParamDef(int index, int category, String key,
                        String title, String desc, String unit,
                        String titleEn, String descEn, String unitEn,
                        boolean isBool, int defVal, int minVal, int maxVal, int step,
                        boolean experimental, boolean requiresRestart) {
            this.index = index;
            this.category = category;
            this.key = key;
            this.title = title;
            this.desc = desc;
            this.unit = unit;
            this.titleEn = titleEn;
            this.descEn = descEn;
            this.unitEn = unitEn;
            this.isBool = isBool;
            this.defVal = defVal;
            this.minVal = minVal;
            this.maxVal = maxVal;
            this.step = step;
            this.experimental = experimental;
            this.requiresRestart = requiresRestart;
        }

        public String getTitle(boolean en) {
            return en ? titleEn : title;
        }

        public String getDesc(boolean en) {
            return en ? descEn : desc;
        }

        public String getUnit(boolean en) {
            return en ? unitEn : unit;
        }
    }

    public static final ParamDef[] PARAMS = new ParamDef[] {
        // Group 1: Render & Rail Display Range (0..9, 46..48, 51, 56..57)
        new ParamDef(0,  CAT_RENDER, "max_vis_cars",
            "最大渲染车辆数", "同屏最多渲染的 AI 车辆上限（原默认 720，最高可达 16384）", "辆",
            "Max Rendered Cars", "Max AI cars rendered on screen simultaneously (default 720, up to 16384)", "cars",
            false, 720, 16, 16384, 16),
        new ParamDef(1,  CAT_RENDER, "adaptive_vis_enabled",
            "动态帧率自适应降载", "帧率低于 ~33 FPS 时自动温和降低可见车数与物理数，关闭则严格锁定上限", "",
            "Adaptive FPS Load Scaling", "Gently lowers visible & physical cars below ~33 FPS; disable to enforce hard caps", "",
            true, 1, 0, 1, 1),
        new ParamDef(2,  CAT_RENDER, "min_vis_cars",
            "自适应保底渲染车数", "开启动态降载时，同屏渲染车辆数不会低于此下限", "辆",
            "Adaptive Min Rendered Cars", "Minimum rendered car floor when Adaptive FPS Load Scaling is enabled", "cars",
            false, 360, 16, 16384, 16),
        new ParamDef(3,  CAT_RENDER, "far_horizon_m",
            "最大渲染距离", "AI 车辆最远裁剪视距（远景高架/直道可见范围，最高 4000m）", "m",
            "Max Draw Distance", "Furthest AI car culling horizon (visibility on long straights & overpasses, up to 4000m)", "m",
            false, 1200, 0, 4000, 50),
        new ParamDef(4,  CAT_RENDER, "rail_min_vis_m",
            "轨道车最近显示距离", "非物理轨道车距离小于此值时隐藏（0 = 不隐藏；亦作无碰撞车辆完全隐形距离；超高速行驶时前方视野会自动按车速动态前推）", "m",
            "Rail Car Min Distance", "Hide non-physical rail cars closer than this distance (0 = always show; auto-scales ahead at high speeds to keep sightlines clear)", "m",
            false, 60, 0, 300, 5),
        new ParamDef(56, CAT_RENDER, "rail_fade_enabled",
            "无碰撞车辆渐隐", "开启后，非物理轨道车、无敌状态物理车与无碰撞路人车靠近玩家时会随距离平滑透明渐隐，到达最近显示距离彻底隐形，防止突兀穿模或闪现", "",
            "No-Collision Vehicle Fade", "Smoothly fades rail cars, invincible physical cars & ghost traffic between Fade Range and Min Distance to prevent pass-through & pop-in", "",
            true, 1, 0, 1, 1),
        new ParamDef(57, CAT_RENDER, "rail_fade_dist_m",
            "无碰撞车辆渐隐范围", "无碰撞车辆开始透明渐隐的基准距离（自动保持 ≥ 最近显示距离；超高速行驶时前方自动按车速等比提前渐隐，低速不变）", "m",
            "No-Collision Fade Range", "Baseline distance where no-collision vehicles start fading out (auto-scales ahead at high speeds while keeping low-speed density intact)", "m",
            false, 100, 0, 400, 5),
        new ParamDef(5,  CAT_RENDER, "rail_max_vis_m",
            "轨道车最远显示距离", "轨道车最远显示距离（0 = 跟随最大渲染距离，最高 4000m）", "m",
            "Rail Car Max Distance", "Furthest draw distance for rail cars (0 = follow Max Draw Distance, up to 4000m)", "m",
            false, 1200, 0, 4000, 50),
        new ParamDef(8,  CAT_RENDER, "wave_release_ms",
            "发车波次释放间隔", "超大规模发车时每波车队进入赛道的错峰释放间隔（>2048人自动加宽单波数量）", "ms",
            "Launch Wave Release Interval", "Staggered release delay per wave during massive grid starts (auto-scales wave batch past 2048)", "ms",
            false, 60, 5, 500, 5, false, true),
        new ParamDef(9,  CAT_RENDER, "hidden_rail_div",
            "隐藏轨道车模拟降频", "屏幕外不可见轨道车的模拟分频倍率（1 = 全帧率模拟，>2048人自动适度倍增至最高 128x）", "x",
            "Off-Screen Rail Sim Divider", "Simulation divider for off-screen rail cars (1 = full rate; auto-scales up to 128x past 2048)", "x",
            false, 16, 1, 128, 1),
        new ParamDef(46, CAT_RENDER, "vis_rail_far_m",
            "远景可见轨道车降频距离", "屏幕内超过此距离的非物理轨道车启用分帧更新（0m = 全部非物理轨道车立即分频；>0 时 3 倍距离外自动再降半）", "m",
            "Distant Visible Rail Throttle Dist", "On-screen non-physics rail cars beyond this distance use staggered updates (0m = throttle all; >0 doubles divider past 3x dist)", "m",
            false, 200, 0, 1000, 25),
        new ParamDef(47, CAT_RENDER, "vis_rail_div",
            "远景可见轨道车更新分频", "远景可见轨道车每 N 帧更新一次位置/AI（1 = 关/60Hz，3 = 20Hz，不降海量车数且大幅省 CPU）", "x",
            "Distant Visible Rail Update Divider", "Update distant visible rail cars every N ticks (1 = off/60Hz, 3 = 20Hz; saves CPU at massive car counts)", "x",
            false, 3, 1, 16, 1),
        new ParamDef(48, CAT_RENDER, "vis_rail_tween",
            "远景轨道车平滑补间", "为降频更新的可见轨道车自动进行 60Hz 两点位置/朝向插值，中近景开 4x～8x 高分频也能丝滑不顿挫", "",
            "Rail Throttle Interpolation", "60Hz two-point position & rotation tweening for throttled visible rail cars — smooth even at 4x–8x divider", "",
            true, 1, 0, 1, 1),

        // Group 2: Active Physics Bubble (10..15, 49)
        new ParamDef(10, CAT_PHYSICS, "max_phys_cars",
            "最大实车物理数量", "玩家周围同时启用真实 Bullet 刚体碰撞的 AI 车辆上限", "辆",
            "Max Active Physics Cars", "Max nearby AI cars running full Bullet rigid-body collisions", "cars",
            false, 112, 8, 256, 4),
        new ParamDef(11, CAT_PHYSICS, "launch_phys_cars",
            "发车 1.5s 物理保护上限", "起步前 1.5 秒内的实车物理上限，避免起步瞬间严重堆叠掉帧", "辆",
            "Launch 1.5s Physics Cap", "Physics car cap during the first 1.5s of launch to prevent start pile-up lag", "cars",
            false, 64, 8, 256, 4, false, true),
        new ParamDef(12, CAT_PHYSICS, "phys_wake_dist_m",
            "实车物理唤醒距离", "前方视野内轨道车进入此距离后切换为真实物理车", "m",
            "Physics Wake Distance", "Distance ahead where rail cars promote into full physical cars", "m",
            false, 165, 30, 300, 5),
        new ParamDef(13, CAT_PHYSICS, "phys_demote_dist_m",
            "实车退回轨道距离", "实车超出此距离后切回轻量轨道模式（自动保持大于唤醒距离）", "m",
            "Physics Demote Distance", "Distance beyond which physical cars return to rail mode (stays > wake dist)", "m",
            false, 215, 50, 500, 5),
        new ParamDef(14, CAT_PHYSICS, "behind_demote_dist_m",
            "后方视野外退回距离", "处于镜头后方盲区的实车超过此距离即退回轨道模式", "m",
            "Behind-Camera Demote Distance", "Physical cars behind the camera demote to rail mode beyond this distance", "m",
            false, 38, 10, 150, 2),
        new ParamDef(15, CAT_PHYSICS, "phys_separation",
            "实车拥挤横向推开", "自动给互相重叠的物理 AI 施加横向斥力，减少卡死与持续闪烁", "",
            "Crowd Lateral Separation", "Applies gentle lateral push to overlapping physical AI to reduce jams & blinking", "",
            true, 1, 0, 1, 1),
        new ParamDef(49, CAT_PHYSICS, "exp_phys_hz",
            "物理刷新率", "调整 Bullet 物理世界固定步进频率（默认 60Hz；30Hz = 隔帧步进 + 引擎 60Hz 插值）。调低可大幅节省物理 CPU 开销，过低可能影响高速碰撞与漂移手感", "Hz",
            "Physics Refresh Rate", "Adjusts Bullet fixed physics step rate (default 60Hz; 30Hz = half-rate step + engine 60Hz interpolation). Lower rates save physics CPU; very low rates may affect high-speed collisions or drift feel", "Hz",
            false, 60, 15, 60, 5, false, false),

        // Group 3: Quality, LOD & FX (16..32)
        new ParamDef(16, CAT_QUALITY, "high_poly_ai_limit",
            "建车高模 AI 上限", "比赛加载时使用高精模型的 AI 数量（超过用低模；需新开比赛生效）", "辆",
            "High-Poly AI Spawn Cap", "Number of AI cars built with high-poly models on race load (rest low-poly; next race)", "cars",
            false, 31, 0, 512, 1, false, true),
        new ParamDef(17, CAT_QUALITY, "lod1_max_cars",
            "近景 LOD1 车数上限", "最近处渲染最高精度 LOD1 网格的 AI 车辆数量", "辆",
            "Near LOD1 Car Cap", "Max closest AI cars rendered with highest-detail LOD1 mesh", "cars",
            false, 12, 0, 128, 2),
        new ParamDef(18, CAT_QUALITY, "lod1_dist_m",
            "近景 LOD1 生效距离", "在此距离内的近景车辆使用 LOD1 网格", "m",
            "Near LOD1 Distance", "Distance range within which nearby cars use LOD1 meshes", "m",
            false, 35, 5, 200, 5),
        new ParamDef(19, CAT_QUALITY, "lod2_max_cars",
            "中景 LOD2 车数上限", "中景渲染 LOD2 网格的 AI 车辆数量上限", "辆",
            "Mid LOD2 Car Cap", "Max mid-range AI cars rendered with LOD2 mesh", "cars",
            false, 32, 0, 256, 4),
        new ParamDef(20, CAT_QUALITY, "lod2_dist_m",
            "中景 LOD2 生效距离", "超出此距离后切换为最低烘焙 LOD 网格", "m",
            "Mid LOD2 Distance", "Cars beyond this distance switch to lowest baked LOD mesh", "m",
            false, 75, 10, 350, 5),
        new ParamDef(21, CAT_QUALITY, "wheel_anim_dist_m",
            "车轮旋转动画距离", "超出此距离的 AI 冻结车轮骨骼更新以节省 CPU", "m",
            "Wheel Spin Anim Distance", "AI cars beyond this distance freeze wheel bone updates to save CPU", "m",
            false, 75, 0, 300, 5),
        new ParamDef(22, CAT_QUALITY, "shadow_max_cars",
            "AI 车身阴影数量", "允许渲染实时车身投影与玻璃覆盖层的近景 AI 上限", "辆",
            "AI Body Shadow Cap", "Max nearby AI cars rendering real-time body shadows & glass overlays", "cars",
            false, 20, 0, 128, 2),
        new ParamDef(23, CAT_QUALITY, "refl_max_cars",
            "AI 车身反射数量", "允许渲染车身倒影模型的最近 AI 上限", "辆",
            "AI Reflection Cap", "Max closest AI cars rendering planar reflection models", "cars",
            false, 6, 0, 64, 1),
        new ParamDef(24, CAT_QUALITY, "fx_max_cars",
            "AI 氮气/尾焰特效数", "允许渲染氮气喷火与排气尾焰的近景 AI 上限", "辆",
            "AI Nitro / Exhaust FX Cap", "Max nearby AI cars rendering nitro flames & exhaust fire", "cars",
            false, 10, 0, 128, 2),
        new ParamDef(25, CAT_QUALITY, "lights_max_cars",
            "AI 车灯辉光特效数", "允许渲染前大灯/刹车灯公告板特效的近景 AI 上限", "辆",
            "AI Headlight / Glow FX Cap", "Max nearby AI cars rendering headlight & brake-light billboards", "cars",
            false, 8, 0, 128, 2),
        new ParamDef(26, CAT_QUALITY, "decal_ai_limit",
            "AI 贴花数量上限", "允许加载自定义涂装贴花的 AI 上限（引擎槽位硬上限 26，0=最快加载）", "辆",
            "AI Custom Decal Cap", "Max AI cars loading custom livery decals (hard slot cap 26; 0 = fastest load)", "cars",
            false, 26, 0, 26, 1, false, true),
        new ParamDef(27, CAT_QUALITY, "sound_ai_limit",
            "AI 引擎音效并发数", "加载完整引擎声源的 AI 数量（过多会占音频通道与内存）", "辆",
            "AI Engine Sound Voices", "Number of AI cars with full engine audio (high values use channels & RAM)", "cars",
            false, 4, 0, 32, 1, false, true),
        new ParamDef(28, CAT_QUALITY, "pass_road_refl",
            "赛道地面反射通道", "开启原版路面镜面反射（关闭可降低 GPU 负载）", "",
            "Road Reflection Pass", "Enable native wet/glossy road reflections (disable to reduce GPU load)", "",
            true, 1, 0, 1, 1),
        new ParamDef(29, CAT_QUALITY, "pass_para_refract",
            "环境倒影与水面折射", "开启抛物面环境反射与水面/冰面折射通道", "",
            "Env Paraboloid & Refraction", "Enable paraboloid environment reflections & water/ice refraction pass", "",
            true, 1, 0, 1, 1),
        new ParamDef(30, CAT_QUALITY, "pass_shadow_map",
            "全局实时阴影贴图", "开启赛道与车辆全局实时阴影渲染通道", "",
            "Global Real-Time Shadow Map", "Enable global real-time track & vehicle shadow map pass", "",
            true, 1, 0, 1, 1),
        new ParamDef(31, CAT_QUALITY, "ai_blink_max_ms",
            "AI 无敌闪烁时长上限", "AI 重生无敌视觉闪烁最大时长（0 = 关闭 AI 闪烁）", "ms",
            "AI Invincible Blink Max Time", "Max respawn invincibility blink duration for AI (0 = disable AI blinking)", "ms",
            false, 1500, 0, 10000, 100),
        new ParamDef(32, CAT_QUALITY, "blink_fast_shimmer",
            "30Hz 平滑半透明闪烁", "用 30Hz 柔和半透明闪烁替代原版 7.5Hz 刺眼频闪（同时适用于赛车无敌、路人车与障碍物消失闪烁）", "",
            "30Hz Smooth Translucent Shimmer", "Replaces harsh vanilla 7.5Hz flashing with smooth 30Hz translucent shimmer (applies to racers, traffic cars & obstacles)", "",
            true, 1, 0, 1, 1),

        // Group 4: HUD, Minimap & Leaderboard (33..36, 52..55, 70)
        new ParamDef(70, CAT_HUD, "hide_game_hud",
            "隐藏全部游戏 HUD", "彻底隐藏时速表、氮气条、小地图、对手头标及操作按键（按返回键仍可暂停；截图/录屏与电影模式用），即时生效", "",
            "Hide All Game HUD", "Completely hides speedometer, nitro bar, minimap, opponent markers & touch buttons (Back still opens Pause), live effect", "",
            true, 0, 0, 1, 1),
        new ParamDef(52, CAT_HUD, "minimap_overview",
            "小地图显示赛道全景", "固定北上视角显示完整赛道全景（不随玩家旋转，关闭边缘淡出以看清赛道边界，图标等比例缩小）", "",
            "Full-Track Overview Minimap", "Fixed non-rotating full-circuit minimap (disables edge alpha fade so track edges stay crisp, scales icons proportionally)", "",
            true, 0, 0, 1, 1),
        new ParamDef(54, CAT_HUD, "minimap_size_pct",
            "小地图显示尺寸", "等比例调整屏幕左上角小地图的显示大小（全景与非全景模式均实时生效）", "%",
            "Minimap Display Size", "Scale on-screen minimap viewport size proportionally (works live in both normal and overview modes)", "%",
            false, 100, 50, 250, 5),
        new ParamDef(53, CAT_HUD, "minimap_dot_scale",
            "小地图对手图标大小", "缩放小地图上 AI 对手圆点尺寸（默认 50%，避免人多挤成一团；全景模式下自动再等比例缩小）", "%",
            "Minimap Opponent Dot Scale", "Scale AI opponent dots on the minimap (default 50% to prevent crowding; auto-scaled further in overview)", "%",
            false, 50, 20, 100, 5),
        new ParamDef(55, CAT_HUD, "minimap_max_dots",
            "小地图对手点数上限", "大赛事中小地图最多显示的 AI 圆点数量（默认 128 省性能；最高 16384 可全员显示，点数越多渲染开销越大）", "个",
            "Minimap Opponent Dot Cap", "Max AI opponent dots drawn on the minimap in large races (default 128 for speed; up to 16384 for all racers)", "dots",
            false, 128, 16, 16384, 16),
        new ParamDef(33, CAT_HUD, "max_hud_markers",
            "头顶悬浮名次标上限", "同屏最多显示的对手头顶金字名次与箭头数量（0 = 隐藏所有）", "个",
            "Max Floating Rank Markers", "Max opponent overhead rank numbers & arrows on screen (0 = hide all)", "",
            false, 24, 0, 64, 1),
        new ParamDef(34, CAT_HUD, "hud_marker_scale_pct",
            "头顶名次标缩放比例", "调整对手头顶名次标大小（原默认 58%，越大越醒目）", "%",
            "Floating Marker Scale", "Resize opponent overhead rank markers (default 58%; larger = clearer)", "%",
            false, 58, 20, 120, 2),
        new ParamDef(35, CAT_HUD, "leaderboard_limit",
            "完赛排行榜显示行数", "结算界面排行榜最多构建的行数，防止千车结算卡死", "行",
            "Finish Leaderboard Rows", "Max rows built on the post-race leaderboard to prevent 1000-car freeze", "rows",
            false, 32, 8, 128, 4),
        new ParamDef(36, CAT_HUD, "hud_next_delay_ms",
            "完赛“下一步”自动显示延迟", "冲线后自动恢复“下一步”按钮的等待时间（0 = 关闭自动修复）", "ms",
            "Post-Race 'Next' Button Delay", "Auto-restore wait time for the 'Next' button after finishing (0 = disable)", "ms",
            false, 3100, 0, 15000, 100),

        // Group 5: Traffic System (37..40)
        new ParamDef(37, CAT_TRAFFIC, "traffic_max_vis",
            "最大可见交通车", "自定义车流的在场车辆上限（对象池最多 4096 辆），实际数量取决于道路和视距", "辆",
            "Max Visible Traffic", "Live car limit for custom traffic (pool up to 4096), subject to paths and view distance", "cars",
            false, 80, 0, 4096, 8),
        new ParamDef(38, CAT_TRAFFIC, "traffic_max_phys",
            "交通车物理气泡上限", "玩家周围启用 Bullet 碰撞物理的交通车数量上限", "辆",
            "Traffic Physics Bubble Cap", "Max nearby traffic cars with active Bullet collisions", "cars",
            false, 16, 0, 256, 2),
        new ParamDef(39, CAT_TRAFFIC, "traffic_wake_dist_m",
            "交通车物理唤醒距离", "交通车靠近玩家到此距离内开启碰撞，更远处为轻量幽灵轨道", "m",
            "Traffic Physics Wake Distance", "Traffic enables collision within this range; further away runs as light rails", "m",
            false, 95, 20, 250, 5),
        new ParamDef(40, CAT_TRAFFIC, "traffic_multilane",
            "交通车多车道智能散开", "自动探测路宽并将交通车分散至最多 5 条并行车道", "",
            "Multi-Lane Traffic Spread", "Auto-detects road width and spreads traffic across up to 5 parallel lanes", "",
            true, 1, 0, 1, 1, false, true),
        new ParamDef(77, CAT_TRAFFIC, "traffic_density_pct",
            "交通车生成密度倍率", "调整路人车生成紧密程度（默认 100% 保持原观感；拉高配合 5 车道可密排大堵车，开局/重开生效）", "%",
            "Traffic Spawn Density", "Scales traffic spawn packing density (100% keeps default feel; higher packs 5 lanes bumper-to-bumper on race start/restart)", "%",
            false, 100, 25, 500, 25, false, true),

        // Group 6: Advanced & Diagnostics (41..45, 50)
        new ParamDef(41, CAT_ADVANCED, "large_race_threshold",
            "大赛事引擎触发阈值", "参赛人数超过此值时自动激活千车三层调度引擎", "人",
            "Large-Race Engine Threshold", "Racer count above which the 3-tier massive-race scheduler activates", "racers",
            false, 24, 4, 64, 2, false, true),
        new ParamDef(42, CAT_ADVANCED, "ai_interact_cap",
            "AI 交互列表上限", "AiDirector 避让交互列表最大车数（防止加载 O(N^2) 冻结）", "人",
            "AI Interaction List Cap", "Max cars in AiDirector avoidance list (prevents O(N^2) load freeze)", "racers",
            false, 24, 4, 64, 2, false, true),
        new ParamDef(50, CAT_ADVANCED, "ai_equal_forks",
            "AI 分叉路口等概率选路", "让物理 AI 与轨道 AI 在每个分叉口按真实出口数 1/K 等概率分流，告别全员扎堆走主路", "",
            "AI Equal-Probability Fork Routing", "Splits both Physics and Rail AI uniformly (1/K) across every track fork instead of crowding one route", "",
            true, 1, 0, 1, 1),
        new ParamDef(43, CAT_ADVANCED, "sim_catchup_guard",
            "模拟追帧限流保护", "卡顿或降频后限制单帧多次模拟追帧，防止雪崩掉帧", "",
            "Sim Catch-Up Throttling", "Limits multi-step sim catch-up after stutters to prevent FPS death spirals", "",
            true, 1, 0, 1, 1),
        new ParamDef(44, CAT_ADVANCED, "decal_max_inflight",
            "贴花并行烘焙任务数", "加载界面并行烘焙 AI 涂装贴花的后台任务并发数", "个",
            "Parallel Decal Bake Jobs", "Concurrent background jobs baking AI livery decals on the loading screen", "jobs",
            false, 6, 1, 12, 1, false, true),
        new ParamDef(45, CAT_ADVANCED, "diag_log_enabled",
            "输出性能诊断日志", "将帧率与加载耗时写入游戏目录 a8pp_diag.log", "",
            "Write Diagnostics Log", "Logs FPS & loading timings to game directory a8pp_diag.log", "",
            true, 1, 0, 1, 1),
        new ParamDef(73, CAT_ADVANCED, "mt_worker_enabled",
            "多核并行加速", "启用 3 个后台工作线程（共 4 核并行）处理远景车辆插值矩阵、视锥剔除、场景裁剪与渲染队列排序（避开主线程核心，空闲即休眠）", "",
            "Multi-Core Worker Pool", "Uses 3 background workers (+main = 4 cores, avoiding main thread's core) for parallel rail tween/node matrices, frustum culling, Scene::RenderPass pre-cull & RenderItem sorting", "",
            true, 1, 0, 1, 1, false, false),
        new ParamDef(74, CAT_ADVANCED, "gpu_instancing",
            "3D GPU 实例化总开关", "批量绘制符合条件的参赛车和路人车。关闭后所有视角恢复原生绘制，局内实时生效。", "",
            "3D GPU Instancing", "Batch eligible racers and traffic. Turn off to restore native drawing in all views. Applies live.", "",
            true, 1, 0, 1, 1, false, false),

        new ParamDef(75, CAT_ADVANCED, "gpu_inst_game_cam",
            "游戏与电影视角 GPU 实例化", "总开关开启时，允许竞速和电影镜头批量绘制参赛车。需要至少 32 辆 AI 且启用大规模比赛优化。局内实时生效，不影响自由视角和路人车。", "",
            "Race & Cinema Instancing", "With the master switch on, batch racers in race and cinematic views. Requires large-race mode and at least 32 AI. Applies live. Free camera and traffic are unaffected.", "",
            true, 1, 0, 1, 1, false, false),
        new ParamDef(76, CAT_ADVANCED, "gpu_inst_min_dist_m",
            "GPU 实例化最小生效距离", "参赛车距当前镜头达到此距离才可批量绘制。竞速、电影和自由视角均实时生效。设为 0 仍保留物理车、近景高模和渐隐车的原生绘制。", "m",
            "Minimum Instancing Distance", "Minimum racer distance from the active camera. Applies live in race, cinema and free camera. At 0 m, physics cars, high-detail models and fading cars still use native drawing.", "m",
            false, 60, 0, 500, 5, false, false),
        new ParamDef(80, CAT_ADVANCED, "gpu_proxy_dist_m",
            "远景车辆代理合批距离", "汽车与摩托车距当前镜头达到此距离后，分别合并为 1 次 Draw Call 的极简无贴图代理（保留原车涂装主色、真实车型比例与风挡/尾灯轮廓），大幅削减远景批次与 GPU/CPU 开销。0 = 关闭，局内实时生效。", "m",
            "Far Vehicle Proxy Batch Distance", "Cars and motorbikes beyond this camera distance merge into single-draw-call untextured proxy meshes (one for cars, one for bikes) preserving paint color, AABB proportions, glass & taillights. 0 = Off. Applies live.", "m",
            false, 250, 0, 2000, 25, false, false),
        new ParamDef(81, CAT_ADVANCED, "bike_cull_dist_m",
            "远景摩托车剔除距离", "非物理摩托车距当前镜头超出此距离时直接完全隐藏，不占用渲染车数名额并省去几乎看不见的远景摩托绘制与开销。0 = 不隐藏，局内实时生效。", "m",
            "Far Motorbike Cull Distance", "Completely hides non-physical motorbikes beyond this camera distance, freeing visible-car slots and eliminating sub-pixel distant bike draws. 0 = Off. Applies live.", "m",
            false, 220, 0, 2000, 10, false, false),
        new ParamDef(79, CAT_ADVANCED, "range_ring_player_center",
            "指示圈以玩家车辆为中心", "开启后，调节距离参数时 3D 范围指示球固定以玩家车辆为中心（自由视角高空俯瞰更直观）；关闭则按各参数实际生效基准点显示（自由视角下多数以镜头为中心）", "",
            "Center Range Sphere on Player", "When enabled, 3D distance preview spheres stay centered on the player vehicle even in Free Cam or Cinema Mode; when off, uses each parameter's live reference point (camera-centered in Free Cam)", "",
            true, 1, 0, 1, 1),

        // Group 7: Cheats, Overlay, Cutscene Skip, Autopilot & Cinema Mode (58..71)
        new ParamDef(68, CAT_UTILITY, "floating_overlay_enabled",
            "悬浮窗", "开启后游戏内自带一个可拖动悬浮球，点开可实时调节参数预览效果、时间停止/恢复与开启自由视角", "",
            "Floating Overlay", "Shows a draggable in-game floating ball for live parameter preview, Time Freeze/Resume, and Free Camera", "",
            true, 0, 0, 1, 1),
        new ParamDef(71, CAT_UTILITY, "cinema_mode",
            "电影模式（冲线运镜）", "切换为原版冲线后的动态电影运镜；进入时自动隐藏游戏 HUD 并开启自动驾驶，退出时自动恢复原状态", "",
            "Cinema Mode (Finish Cam)", "Switches to vanilla post-finish cinematic camera; automatically hides Game HUD and enables Autopilot, restoring on exit", "",
            true, 0, 0, 1, 1),
        new ParamDef(69, CAT_UTILITY, "autopilot_enabled",
            "自动驾驶（冲线 AI）", "复用原版冲线后的自动驾驶逻辑接管玩家车辆，仅单机生效（联机与线上赛事自动禁用）", "",
            "Autopilot (Finish AI)", "Reuses vanilla post-finish autopilot AI in offline Single-Player only (auto-disabled in MP & online events)", "",
            true, 0, 0, 1, 1),
        new ParamDef(66, CAT_UTILITY, "skip_prerace_cinematic",
            "跳过赛前过场动画", "加载完成或重开比赛时跳过开场赛道巡游过场动画，直接进入 3-2-1 倒计时（仅离线单机生效，联机与线上杯赛自动禁用）", "",
            "Skip Pre-Race Cutscene", "Skips the pre-race track flyby intro cutscene on start & restart (offline SP only; auto-disabled in MP & online TLE)", "",
            true, 0, 0, 1, 1),
        new ParamDef(67, CAT_UTILITY, "skip_countdown",
            "跳过 3-2-1 倒计时", "跳过赛前 3-2-1 倒计时镜头直接起步 GO！仅离线单机生效（多人联机与线上杯赛自动禁用）", "",
            "Skip 3-2-1 Countdown", "Skips the 3-2-1 countdown camera cuts into GO! Offline SP only (auto-disabled in MP & online TLE)", "",
            true, 0, 0, 1, 1),
        new ParamDef(72, CAT_UTILITY, "freecam_clean_filters",
            "自由视角屏蔽镜头滤镜", "自由视角下屏蔽撞翻闪黑、传送门畸变、水滴/油渍与氮气径向模糊等瞬态镜头特效，同时完整保留赛道与各区域环境色滤镜(LUT)/光柱/HDR/雾效", "",
            "Clean FreeCam Filters", "Blocks transient lens effects (wreck flash-black, portal/droplet/oil distortion, nitro blur) in Free Cam while preserving track & zone environmental LUTs, tone mapping, lightshafts & fog", "",
            true, 1, 0, 1, 1),
        new ParamDef(58, CAT_CHEAT, "cheat_god_mode",
            "无敌防撞毁", "免疫撞墙、撞车、翻车、被对手撞翻与感染过载爆炸（飞出赛道坠落仍可正常自动复位，仅玩家生效）", "",
            "God Mode (No Wreck)", "Immune to wall/traffic crashes, bad landings, rival takedowns & infection overload (out-of-bounds respawn still works; player only)", "",
            true, 0, 0, 1, 1),
        new ParamDef(59, CAT_CHEAT, "cheat_inf_nitro",
            "无限氮气", "玩家氮气条始终满格不消耗（支持 1/2/3 级氮气、完美氮气及摩托车满充能紫氮）", "",
            "Infinite Nitro", "Keeps player nitro permanently full (supports Level 1/2/3, Perfect Nitro & Bike Supercharge)", "",
            true, 0, 0, 1, 1),
        new ParamDef(60, CAT_CHEAT, "cheat_mass_pct",
            "车辆重量倍率", "调整玩家车辆物理质量（默认 100%；调高至 500%~5000% 可化身为重型坦克一路把对手与交通车撞飞且几乎不减速；悬架与驱动力自动等比补偿）", "%",
            "Vehicle Weight Multiplier", "Scales player rigid-body mass (default 100%; raise to 500%~5000% to plow through & launch opponents/traffic flying; suspension & torque auto-compensated)", "%",
            false, 100, 10, 5000, 10),
        new ParamDef(61, CAT_CHEAT, "cheat_instant_kd",
            "一碰即撞翻", "碰触任何物理对手车辆即直接触发原版撞翻（Takedown），获得撞翻奖励、分数与氮气；配合高车重体验割草快感", "",
            "Instant Takedown", "Touching any physical AI opponent immediately triggers a native Takedown with full credit & bonus", "",
            true, 0, 0, 1, 1),
        new ParamDef(62, CAT_CHEAT, "cheat_top_speed_pct",
            "最高速度倍率", "调整玩家车辆最高极速上限并平滑突破红线，同步生效于自动驾驶（默认 100%，最高 500%，拉至最右为 ∞ 完全不限速）", "%",
            "Top Speed Multiplier", "Scales player vehicle top speed cap with smooth overdrive and Autopilot sync (default 100%, up to 500%, rightmost = ∞ Unlimited)", "%",
            false, 100, 50, TOP_SPEED_UNLIMITED, 5),
        new ParamDef(63, CAT_CHEAT, "cheat_accel_pct",
            "加速与氮气推力", "调整玩家车辆加速与氮气爆发推力（质心直推不抢抓地力，保持原版转向与漂移手感；默认 100%，最高 500%）", "%",
            "Accel & Nitro Thrust", "Scales player acceleration & nitro thrust via clean center-of-mass boost, preserving vanilla steering & drift handling (default 100%, up to 500%)", "%",
            false, 100, 50, 500, 10),
        new ParamDef(64, CAT_CHEAT, "cheat_gravity_pct",
            "玩家重力倍率", "调整玩家车辆重力（默认 100%；调低如 30%~50% 飞坡超远滞空，调高如 200% 紧贴路面过弯稳如轨道）", "%",
            "Player Gravity Scale", "Scales gravity on the player vehicle (default 100%; lower for moon jumps, higher for extreme downforce)", "%",
            false, 100, 20, 300, 5),
        new ParamDef(65, CAT_CHEAT, "cheat_ai_speed_pct",
            "对手 AI 速度倍率", "调整所有对手 AI 车速（物理车与轨道车同步生效；默认 100%，0% 近乎停滞，最高 500% 超音速狂飙）", "%",
            "AI Opponent Speed Scale", "Scales all AI opponent speeds for both Physics & Rail cars (default 100%, 0% nearly frozen, up to 500% supersonic)", "%",
            false, 100, 0, 500, 5),

        // Group 8: Race Rules & Opponents (78)
        new ParamDef(78, CAT_RACE, "ai_vehicle_type",
            "AI 使用车辆类型", "控制单机赛事中 AI 对手使用的车辆类型（全部 / 仅汽车 / 仅摩托，支持全员摩托极限测试；下一局或重开生效）", "",
            "AI Vehicle Type", "Controls AI opponent vehicle type in SP races (All / Cars Only / Bikes Only, supports all-bikes stress test; applies on race start/restart)", "",
            false, 0, 0, 2, 1, false, true)
    };

    public static int[] readEngineArray(SharedPreferences prefs) {
        int[] arr = new int[ENGINE_PARAM_COUNT];
        arr[6] = 1;  // rail_ground_snap (always ON)
        arr[7] = 1;  // detach_rail_bullet (always ON)
        arr[51] = 1; // rail_smooth_motion (always ON)
        for (int i = 0; i < PARAMS.length; ++i) {
            ParamDef d = PARAMS[i];
            int val = d.defVal;
            if (prefs != null) {
                try {
                    if (d.isBool) {
                        val = prefs.getBoolean(d.key, d.defVal != 0) ? 1 : 0;
                    } else {
                        val = prefs.getInt(d.key, d.defVal);
                    }
                } catch (ClassCastException ignored) {
                    try {
                        val = prefs.getInt(d.key, d.defVal);
                    } catch (Throwable ignored2) {
                        val = d.defVal;
                    }
                }
            }
            if (val < d.minVal) val = d.minVal;
            if (val > d.maxVal) val = d.maxVal;
            arr[d.index] = val;
        }
        if (arr[57] < arr[4]) arr[57] = arr[4];
        return arr;
    }

    // During an upgrade the other process can still return the previous schema.
    static int[] upgradeBridgeValues(int[] values) {
        if (values == null || values.length < 75 || values.length >= ENGINE_PARAM_COUNT) return values;
        int[] upgraded = readEngineArray(null);
        System.arraycopy(values, 0, upgraded, 0, values.length);
        return upgraded;
    }

    public static String buildEngineCfgText(int[] values) {
        StringBuilder sb = new StringBuilder(1536);
        for (int i = 0; i < PARAMS.length; ++i) {
            ParamDef d = PARAMS[i];
            if (d.index >= 0 && d.index < values.length) {
                sb.append(d.key).append('=').append(values[d.index]).append('\n');
            }
        }
        return sb.toString();
    }

    public static String formatParamValue(ParamDef def, int val, int[] allVals, boolean en) {
        if (def.index == 4 && val == 0) return en ? "0 m (Always Show)" : "0 m (不隐藏)";
        if (def.index == 57 && allVals != null && allVals.length > 4 && val <= allVals[4]) {
            return val + (en ? " m (=Min Dist)" : " m (=最近距离)");
        }
        if (def.index == 5 && val == 0) return en ? "Follow Horizon" : "跟随渲染距离";
        if (def.index == 47 && val == 1) return en ? "1 x (Full)" : "1 x (全速)";
        if (def.index == 49) {
            if (val >= 60) return en ? "60 Hz (Def)" : "60 Hz (默认)";
            return val + " Hz";
        }
        if (def.index == 80 && val == 0) return en ? "0 m (Off)" : "0 m (关闭)";
        if (def.index == 81 && val == 0) return en ? "0 m (Always Show)" : "0 m (不隐藏)";
        if ((def.index == 31 || def.index == 33 || def.index == 36) && val == 0) return en ? "Off" : "关闭";
        if (def.index == 60) {
            if (val == 100) return en ? "100% (Def)" : "100% (默认)";
            if (val >= 200 && val % 100 == 0) return val + "% (" + (val / 100) + "x)";
            return val + "%";
        }
        if (def.index == 62) {
            if (val >= TOP_SPEED_UNLIMITED) return en ? "∞ (Unlimited)" : "∞ (不限速)";
            if (val == 100) return en ? "100% (Def)" : "100% (默认)";
            if (val >= 200 && val % 100 == 0) return val + "% (" + (val / 100) + "x)";
            return val + "%";
        }
        if (def.index == 63 || def.index == 64) {
            if (val == 100) return en ? "100% (Def)" : "100% (默认)";
            return val + "%";
        }
        if (def.index == 78) {
            if (val == 1) return en ? "Cars Only" : "仅汽车";
            if (val == 2) return en ? "Bikes Only" : "仅摩托";
            return en ? "All" : "全部";
        }
        if (def.index == 65) {
            if (val == 100) return en ? "100% (Def)" : "100% (默认)";
            if (val == 0) return en ? "0% (Frozen)" : "0% (停滞)";
            if (val >= 200 && val % 100 == 0) return val + "% (" + (val / 100) + "x)";
            return val + "%";
        }
        String unit = def.getUnit(en);
        if (unit != null && !unit.isEmpty()) {
            return val + " " + unit;
        }
        return String.valueOf(val);
    }

    public static String formatElimMs(int ms) {
        return formatElimMs(ms, false);
    }

    public static String formatElimMs(int ms, boolean en) {
        if (ms <= 0) return en ? "Def (30s)" : "默认 (30s)";
        if (ms % 1000 == 0) return (ms / 1000) + " s";
        if (ms % 100 == 0) return (ms / 1000) + "." + ((ms % 1000) / 100) + " s";
        return String.format(java.util.Locale.US, "%.3f s", ms / 1000.0)
            .replaceAll("0+ s$", " s").replaceAll("\\. s$", " s");
    }
}
