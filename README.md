# A8++ MassiveRace

**v3.1.1 — 10,000+ Cars & Bikes On-Screen, Real-Time 3D Range-Sphere Preview & Anti-Auto-Pause!**

An open-source LSPosed native tuning & massive-race engine module for **Asphalt 8++ v4.0.0** (`com.gameloft.asphalt8plusplus`, ARM64 / `arm64-v8a`), scaling the engine from 8 racers up to **10,000+ racers (up to 16,384 tracked AI + 4,096 live traffic cars)** with an independent **GLES 3.1 GPU Instancing renderer**, full-resolution track & vehicle visuals (`texLod = 0`), custom Quick Race overrides, dynamic multi-digit HUD ranks, live 3D distance-range preview spheres, and a bilingual (EN / 简体中文) tuning GUI & in-game floating overlay.

> [!IMPORTANT]
> **Root + LSPosed Required (Current Version)**
> - The current release **requires a rooted Android device with LSPosed** installed. Please do **not** open issues asking how to root your device — rooting support is not provided here.
> - **A rootless version is currently in development.**
> - Contributions & community forks are welcome! Feel free to **fork this repository** to develop a rootless version (e.g., LSPatch / `ContentProvider` config channel / APK injection) or add new features and submit Pull Requests.

---

## What's New in v3.1.1

- **In-Game System Back Key Pause Fix**: Removed the misidentified `GS_InGame` `OnBackKey` vtable hooks (`0x02800b40` / `0x0280b170`) that were suppressing manual Back-key pausing during a race, while keeping OS auto-pause suppression (`GameApp::OnSuspend`) fully intact.

## Highlights from v3.1.0

- **Real-Time 3D Range-Sphere Preview (`jni/a8pp_range_preview.h`)**
  - Dragging or editing any of the **13 distance sliders** in the in-game floating overlay now renders a real-time **GLES 3.0 3D holographic sphere** (and 3D forward-corridor capsule at high speeds) directly inside the 3D race scene, with world-level depth occlusion (`GL_LEQUAL`), paired hysteresis reference spheres, an always-visible exact-center player beacon, and a live color-coded legend pill.
  - Added Advanced option **`range_ring_player_center`** (*Center Range Sphere on Player*, default ON) so you can inspect player-centered ranges from FreeCam or switch to each parameter's live camera/reference point.
- **Far-Bike GPU Instancing & 3-Mode AI Vehicle Filter**
  - Extended GPU instancing to distant AI motorcycles (`>140 m`) so massive all-bike stress tests run smoothly alongside cars.
  - Added **AI Vehicle Type** filter (`All` / `Cars Only` / `Bikes Only`), live-synced across the Companion App, Floating Overlay, and bilingual long-press `Select` Quick Race popup.
- **500% / Unlimited Top Speed, Handling-Safe Accel & Forward-Corridor Fade**
  - Expanded **Top Speed Multiplier** up to **500%** + **∞ Unlimited** overdrive with Autopilot sync.
  - Reworked **Accel & Nitro Thrust** to apply clean center-of-mass boost, preserving vanilla steering and drift grip.
  - Upgraded **No-Collision Vehicle Fade** to an anisotropic forward-corridor capsule that scales ahead at 500–2500+ km/h while keeping adjacent lane density intact.
  - Full bilingual (EN / 简体中文) support for the native Quick Race long-press `Select` popup.
- **System Auto-Pause Suppression & FreeCam Pause Safety**
  - Suppresses OS-triggered auto-pause (screen recording start, Quick Settings / Game Assistant sidebar, transient focus loss) across all modes while keeping manual Pause / Back / controller Pause 100% functional.
  - Resets FreeCam movement input on Activity pause, prevents entering FreeCam while paused, and syncs native FreeCam/TimeFreeze exits back to the overlay so FreeCam HUD never blocks the pause menu.

## Highlights from v3.0.0

- **10,000+ Cars Simultaneously On-Screen (`up to 16,384 Racers + 4,096 Live Traffic`)**
  - Expanded all native tracking tables, scene culling/sort buffers, fade caches, HUD markers, and FreeCam tracking to **16,384 racers** while preserving all 281+ models and `texLod = 0`.
- **Independent GLES 3.1 GPU Instancing Renderer (`jni/a8pp_car_shader.h`, `a8pp_car_pipeline.h`, `a8pp_car_renderer.h`, `a8pp_traffic_inst.h`)**
  - Independent GLSL ES 3.10 instanced car shaders & VAOs compressing **10,000+ draw calls down to ~390 batches (~1.2 ms GPU draw)** across Race, Cinema, and FreeCam views, plus selective traffic body instancing (keeping native `glass.xml`).
- **10K+ Multi-Core CPU Engine & 4,096 Traffic Pool (`jni/a8pp_update_fast.h`, `a8pp_mt.h`, `a8pp_relays.h`)**
  - 4-core futex worker pool, Top-64 exact prefix visual budget, parallel sound scan, TrackPos fast path, compact `E0`/`Post` caches, 4,096 traffic pool, and adjustable **Traffic Spawn Density** (`25%–500%`).

---

## Core Features

- **Massive-Race 3-Tier Optimization Engine (`jni/a8pp_1024_engine.h`)**
  - Preserves all 281+ car models and full native track/car texture resolution (`texLod = 0`).
  - Dynamic **Active Bullet Physics Bubble** + lightweight **Rail Mode** scheduling, true 6-plane frustum culling, progressive model LOD, smooth no-collision proximity fade, and FX/shadow/reflection/light budgets.
  - Fixes A8++ `O(N^3)` close-overtake bottleneck, `O(N^2)` HUD updates, `O(N^2)` Infected checks, AI Name Pool exhaustion, Decal Pool OOB, and Bullet physics pool limits.
- **Unrestricted Quick Race Overrides**
  - Custom **Racers** (`1..16384`), **Laps**, **Decimal Elimination Interval** (millisecond precision, e.g. `0.1s` / `0.333s`), **Knockdown Target**, **Traffic Density** (`1..8192+`), and **AI Vehicle Type**.
  - Accessible in the standalone **A8++ MassiveRace** app, the **in-game floating overlay**, and the **native Quick Race popup** (long-press the bottom-right `Select` button).
- **Dynamic Floating HUD & Post-Race Leaderboard (`jni/a8pp_hud_ext.h`, `jni/a8pp_leaderboard.h`)**
  - Supports dynamic multi-digit golden rank markers beyond 32 racers (`1..999999+`) and prevents post-race leaderboard freezes.
- **Bilingual Tuning Console (`java/src/com/a8pp/racetweaks/`)**
  - **80 engine config parameters** grouped into categories with swipeable tabs, built-in & custom user presets, 1-tap Undo, bilingual search, in-game live floating overlay with 3D range preview, and 1-tap force-stop & relaunch.
  - Automatic language detection (`Follow System` / `English` / `简体中文`) with an instant top-bar switcher.

> [!NOTE]
> **Offline Single-Player Only for Cheats & Fair-Play Safeguard**
> - All cheats (God Mode, Infinite Nitro, Weight, Instant Takedown, Top Speed/Accel, Gravity, AI Speed), Time Freeze, Free Camera, Cinema Mode, Autopilot, and Pre-Race/Countdown Skip are strictly gated at the native level to **offline Single-Player** modes (`RaceSetupSP` + offline `launch_type`).
> - Entering **Multiplayer** (World Series / Ranked / Wi-Fi / Tournament MP) or **Online Leaderboard Events** (TLE) automatically disables and restores these modifications.

## Requirements & Usage

1. Install **Asphalt 8++ v4.0.0** (`com.gameloft.asphalt8plusplus`, 64-bit ARM64).
2. Install `A8pp_MassiveRace.apk` from [Releases](../../releases).
3. Enable **A8++_MassiveRace** in **LSPosed Manager** and check **Asphalt 8++** (`com.gameloft.asphalt8plusplus`) in scope.
4. Open **A8++_MassiveRace** to tune presets/parameters, then tap **Restart & Launch**.
5. In-game: go to **Quick Race** and **long-press** the bottom-right **Select** button to open the native race-parameter popup, or use the floating overlay button during a race.

## Building from Source

Requires **Android SDK (API 34 + Build-Tools 34)**, **Android NDK r27+**, **JDK 8+**, and **Python 3**.

- **Linux / macOS**:
  ```bash
  export ANDROID_SDK_ROOT=/path/to/android-sdk
  export ANDROID_NDK_HOME=/path/to/android-ndk
  ./build.sh
  ```
- **Windows (PowerShell)**:
  ```powershell
  $env:ANDROID_SDK_ROOT = "C:\path\to\android-sdk"
  $env:ANDROID_NDK_HOME = "C:\path\to\android-ndk"
  .\build.ps1
  ```

Note: Java bytecode is compiled with `d8 --no-desugaring --min-api 21`, so avoid Java 8 lambdas/method references in `java/src/`.

---

# A8++ MassiveRace（中文说明）

**v3.1.1 —— 万人汽车/摩托同屏、悬浮窗实时 3D 范围指示球 & 防系统自动暂停！**

面向 **Asphalt 8++ v4.0.0**（`com.gameloft.asphalt8plusplus`，ARM64）开源的 LSPosed 原生引擎优化与超大规模赛事控制台模块，将原生 8 车引擎深度扩展至 **10,000+ 人同屏（最高支持 16,384 辆参赛车 + 4,096 辆在场路人车）**，内置独立 **GLES 3.1 GPU 实例化渲染器**、完整保留原版 281+ 全车型与全分辨率贴图（`texLod = 0`）、无限制快速比赛参数修改、动态多位数头顶名次标、局内 3D 距离指示球，以及中英双语图形控制台与局内实时悬浮窗。

> [!IMPORTANT]
> **重要说明（Root 要求 & 无 Root 开发计划）**
> - **当前版本需要 Root + LSPosed 环境**。请勿在 Issue / 评论区询问如何 Root，作者不负责解决 Root 问题。
> - **无 Root 版本正在开发中。**
> - 欢迎社区开发者 **Fork 本仓库源码** 自行开发无 Root 版本（如适配 LSPatch、`ContentProvider` 配置通道或直装注入版）以及添加更多新功能，欢迎提交 Pull Request！

## v3.1.1 修复更新

- **修复局内系统返回键无法暂停**：移除了误挂到 `GS_InGame` 返回键处理槽位（`0x02800b40` / `0x0280b170`）的钩子，恢复局内按系统返回键手动暂停功能，同时完整保留 `GameApp::OnSuspend` 屏蔽录屏/下拉通知栏等系统自动暂停的能力。

## v3.1.0 核心更新

- **悬浮窗实时 3D 范围指示球（`jni/a8pp_range_preview.h`）**
  - 在局内悬浮窗拖动或输入任意 **13 项距离类参数** 时，3D 场景内实时渲染对应半径的 **GLES 3.0 三维全息球体**（高速渐隐参数实时呈前向走廊 3D 胶囊体），与游戏世界同级深度遮挡（`GL_LEQUAL`），同步显示配对参考球、不被遮挡的精确球心光点及左上角配色图例条。
  - 新增高级选项 **「指示圈以玩家车辆为中心」**（`range_ring_player_center`，默认开启），自由视角高空俯瞰也能固定以玩家车辆为中心直观调参，关闭则按各参数实时生效基准点显示。
- **远景摩托 GPU 实例化 & AI 对手车型三模式筛选**
  - 远景 AI 摩托车（`>140 m`）接入 GPU 实例化，全员摩托万人极限压测同样丝滑。
  - 新增 **AI 使用车辆类型**（`全部` / `仅汽车` / `仅摩托`），支持主 App、局内悬浮窗与长按 `Select` 弹窗三端实时同步。
- **500%/不限速极速、保手感加速 & 高速前向走廊渐隐**
  - **最高速度倍率** 提升至 **500%** 并在最右端新增 **∞ 完全不限速**，同步生效于自动驾驶。
  - **加速与氮气推力** 改为质心直推方案，飙高倍率也不破坏原版转向与漂移抓地手感。
  - **无碰撞车辆渐隐** 升级为各向异性前向走廊胶囊，500–2500+ km/h 超高速下提前清空前方车道视野的同时保留侧方车流密度。
  - 游戏内快速比赛长按 `Select` 弹窗全面支持中英双语。
- **屏蔽系统自动暂停 & 自由视角防暂停冲突**
  - 屏蔽录屏启动、下拉通知栏/游戏助手侧边栏、瞬态失焦等系统触发的自动暂停（正常竞速/电影模式/时停/自由视角全覆盖），手动点击暂停按钮、返回键与手柄暂停仍完全正常。
  - 切后台自动复位自由视角摇杆输入、暂停态拦截误开自由视角，并将底层状态退出同步回 Java 悬浮窗，杜绝自由视角 UI 挡住暂停界面。

## v3.0.0 里程碑特性

- **万人同屏真 3D（最高 16,384 参赛车 + 4,096 路人车）**：保留全部 281+ 车型与原画质贴图（`texLod = 0`）。
- **独立 GLES 3.1 GPU 实例化渲染引擎**：将 **10,000+ 次 DrawCall 压至 ~390 批（绘制仅 ~1.2 ms）**，全面支持竞速/电影/自由视角及路人车选择性车身实例化（保留原版透明车窗）。
- **万人级多核 CPU 加速 & 4,096 路人车池**：4 核 futex 线程池、Top-64 精确预算前缀、并行声音扫描、TrackPos 快路及可调 **交通车生成密度倍率**（`25%–500%`）。

## 主要功能

- **万人三层优化引擎**：保留全部 281+ 车型与原版高清画质（`texLod = 0`），结合 Bullet 实车物理气泡、轻量轨道车调度、真六面视锥裁剪、多级 LOD、无碰撞近身平滑渐隐与特效预算，突破老引擎人数天花板。
- **快速比赛自由改参**：自定义车手数量（`1..16384`）、圈数、毫秒级小数淘汰时间（如 `0.1s` / `0.333s`）、撞毁目标数、交通车密度（`1..8192+`）与 AI 车型筛选；支持在独立控制台 App、**局内实时悬浮窗**或**游戏内快速比赛界面长按右下角 Select 按钮**调节。
- **HUD 与结算修复**：支持超过 32 名车手的动态金字悬浮名次标（`1..999999+`）及万人完赛排行榜防卡死。
- **中英双语控制台**：提供 **80 项引擎参数**实时调节、滑动分类页签、内置与自定义预设管理、一键撤回、中英文混合搜索、局内 3D 距离指示球预览、一键强退重启，支持顶部一键切换语言（跟随系统 / 简体中文 / English）。

> [!NOTE]
> **单机限定与防联机开挂说明**
> - 所有作弊功能（无敌、无限氮气、车重、一碰撞翻、极速/加速、重力、AI 调速）以及时间冻结、自由视角、电影模式、自动驾驶、跳过赛前过场/倒计时，均在底层严格限制为**仅离线单机模式可用**（校验 `RaceSetupSP` 与离线赛事类型白名单）。
> - 进入**多人联机**（世界系列赛 / 排位 / 局域网 / 联机锦标赛）或**线上排行榜杯赛（TLE）**时将自动禁用并还原相关修改。

## 使用方法

1. 手机需已 **Root** 并安装 **LSPosed**，同时已安装 64 位 **Asphalt 8++ v4.0.0**。
2. 前往 [Releases](../../releases) 下载并安装 `A8pp_MassiveRace.apk`。
3. 在 **LSPosed 管理器** 中启用 **A8++_MassiveRace**，作用域勾选 **Asphalt 8++**（`com.gameloft.asphalt8plusplus`）。
4. 打开 **A8++_MassiveRace** 控制台调整参数或选择预设，点击底部 **「强退并启动游戏」** 即可生效。

## 免责声明 / Disclaimer

This project is an independent open-source mod for offline single-player experimentation and educational purposes. It does not include any copyrighted game assets or binaries from Gameloft.
