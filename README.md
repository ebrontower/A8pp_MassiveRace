# A8++ MassiveRace

**v3.0.0 — Now Supporting 10,000+ Cars Simultaneously On-Screen (True 3D, Full 281+ Car Models)!**

An open-source LSPosed native tuning & massive-race engine module for **Asphalt 8++ v4.0.0** (`com.gameloft.asphalt8plusplus`, ARM64 / `arm64-v8a`), scaling the engine from 8 racers up to **10,000+ racers (up to 16,384 tracked AI + 4,096 live traffic cars)** with an independent **GLES 3.1 GPU Instancing renderer**, full-resolution track & vehicle visuals (`texLod = 0`), custom Quick Race overrides, dynamic multi-digit HUD ranks, and a bilingual (EN / 简体中文) tuning GUI & in-game floating overlay.

> [!IMPORTANT]
> **Root + LSPosed Required (Current Version)**
> - The current release **requires a rooted Android device with LSPosed** installed. Please do **not** open issues asking how to root your device — rooting support is not provided here.
> - **A rootless version is currently in development.**
> - Contributions & community forks are welcome! Feel free to **fork this repository** to develop a rootless version (e.g., LSPatch / `ContentProvider` config channel / APK injection) or add new features and submit Pull Requests.

---

## What's New in v3.0.0

- **10,000+ Cars Simultaneously On-Screen (`up to 16,384 Racers + 4,096 Live Traffic`)**
  - Expanded all native tracking tables, scene culling/sort buffers, fade caches, HUD markers, and FreeCam tracking to **16,384 racers**.
  - On Snapdragon 8 Elite (Adreno 840), renders **9,999+ true 3D racers** (281+ models, ~2.7M triangles, `texLod = 0`) simultaneously in sky-view FreeCam and dense race packs smoothly at **24–28+ FPS** with zero dropped cars.
- **Independent GLES 3.1 GPU Instancing Renderer (`jni/a8pp_car_shader.h`, `a8pp_car_pipeline.h`, `a8pp_car_renderer.h`, `a8pp_traffic_inst.h`)**
  - Clean independent GLSL ES 3.10 instanced car shaders & VAOs (supports diffuse, dual-tone paint Fresnel, GI, dirt, reflection, matte, decal, normal map, ETC1 `_a_l_p_h_a` split samplers, and MRT linear depth) — zero global shader patching on cars.
  - Compresses **10,000+ draw calls down to ~390 batches (~1.2 ms GPU draw)** with full per-instance matrices & paint/GI material blocks (`160 B/car`), NEON SIMD + 4-core parallel prep, and 3-layer hot asset caching.
  - Works across **Race Camera, Cinema Mode (Finish Cam), and FreeCam**, with live GUI toggle (`gpu_inst_game_cam`) and adjustable minimum distance (`gpu_inst_min_dist_m`, `0–500 m`).
  - **Traffic GPU Instancing**: selectively instances opaque car-paint bodies of traffic vehicles while preserving native transparent glass (`glass.xml`), collisions, wrecks, and proximity fade.
- **10K+ Multi-Core CPU & Update Engine (`jni/a8pp_update_fast.h`, `a8pp_mt.h`, `a8pp_relays.h`)**
  - 4-core futex worker pool for parallel interpolation, matrix packing, scene frustum culling, distance scoring, and sound scanning.
  - Exact Top-64 prefix visual budget allocator (`setupVis`), parallelized sound scan, TrackPos merged fast path & redundant rank-write skip, compact `E0`/`Post` entry caches, `O(1)` GameMode row lookup, and per-tick lockless config snapshots.
- **High-Density Adjustable Traffic System (Up to 4,096 Live Pool / 8,192 Presets)**
  - Expanded `TrafficManager` object pool from 16 → **4,096** with deferred physics bubble (`0..256` physical traffic cars) and 5-lane road-width-aware lateral spread.
  - New **Traffic Spawn Density** slider (`25%–500%`, default `100%`) so you can keep the organic default spacing or pack 5 lanes bumper-to-bumper.
- **FreeCam & Overview Minimap Fixes**
  - Fixed occasional missing map chunks when exiting FreeCam (complete camera frustum restore, `VisibilityZone` sentinel reset, and PVS cell restoration).
  - Restored edge-fade removal for Overview Minimap (`hud_map` / `hud_map_icon`) and improved track-bounds auto-centering.

---

## Core Features

- **Massive-Race 3-Tier Optimization Engine (`jni/a8pp_1024_engine.h`)**
  - Preserves all 281+ car models and full native track/car texture resolution (`texLod = 0`).
  - Dynamic **Active Bullet Physics Bubble** + lightweight **Rail Mode** scheduling, true 6-plane frustum culling, progressive model LOD, smooth no-collision proximity fade, and FX/shadow/reflection/light budgets.
  - Fixes A8++ `O(N^3)` close-overtake bottleneck, `O(N^2)` HUD updates, `O(N^2)` Infected checks, AI Name Pool exhaustion, Decal Pool OOB, and Bullet physics pool limits.
- **Unrestricted Quick Race Overrides**
  - Custom **Racers** (`1..16384`), **Laps**, **Decimal Elimination Interval** (millisecond precision, e.g. `0.1s` / `0.333s`), **Knockdown Target**, and **Traffic Density** (`1..8192+`).
  - Accessible in the standalone **A8++ MassiveRace** app, the **in-game floating overlay**, and the **native Quick Race popup** (long-press the bottom-right `Select` button).
- **Dynamic Floating HUD & Post-Race Leaderboard (`jni/a8pp_hud_ext.h`, `jni/a8pp_leaderboard.h`)**
  - Supports dynamic multi-digit golden rank markers beyond 32 racers (`1..999999+`) and prevents post-race leaderboard freezes.
- **Bilingual Tuning Console (`java/src/com/a8pp/racetweaks/`)**
  - **78 runtime engine parameters** grouped into categories with swipeable tabs, built-in & custom user presets, 1-tap Undo, bilingual search, in-game live floating overlay, and 1-tap force-stop & relaunch.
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

**v3.0.0 —— 正式支持万人同屏真 3D 竞速与高空全景俯瞰（保留全 281+ 车型与原画质贴图）！**

面向 **Asphalt 8++ v4.0.0**（`com.gameloft.asphalt8plusplus`，ARM64）开源的 LSPosed 原生引擎优化与超大规模赛事控制台模块，将原生 8 车引擎深度扩展至 **10,000+ 人同屏（最高支持 16,384 辆参赛车 + 4,096 辆在场路人车）**，内置独立 **GLES 3.1 GPU 实例化渲染器**、完整保留原版 281+ 全车型与全分辨率贴图（`texLod = 0`）、无限制快速比赛参数修改、动态多位数头顶名次标，以及中英双语图形控制台与局内实时悬浮窗。

> [!IMPORTANT]
> **重要说明（Root 要求 & 无 Root 开发计划）**
> - **当前版本需要 Root + LSPosed 环境**。请勿在 Issue / 评论区询问如何 Root，作者不负责解决 Root 问题。
> - **无 Root 版本正在开发中。**
> - 欢迎社区开发者 **Fork 本仓库源码** 自行开发无 Root 版本（如适配 LSPatch、`ContentProvider` 配置通道或直装注入版）以及添加更多新功能，欢迎提交 Pull Request！

## v3.0.0 核心更新

- **正式支持万人同屏真 3D（最高 16,384 参赛车 + 4,096 路人车）**
  - 全链路引擎追踪表、多核场景裁剪/排序缓冲、渐隐缓存、悬浮 HUD 与自由视角追踪全面扩容至 **16,384 人**。
  - 在骁龙 8 Elite（Adreno 840）上，高空俯瞰 **9,999+ 辆全真 3D 赛车**（281+ 车型、~270 万三角形、`texLod = 0`）及正常视角钻大车堆均可流畅稳定运行（**24–28+ FPS**），零巨车、零丢车。
- **独立 GLES 3.1 GPU 实例化渲染引擎（`a8pp_car_shader.h` / `a8pp_car_pipeline.h` / `a8pp_car_renderer.h` / `a8pp_traffic_inst.h`）**
  - 独立编写 GLSL ES 3.10 车漆实例化着色器与 VAO（完整复现漫反射、双色车漆 Fresnel、区域 GI、污渍、反射、哑光、贴花、法线贴图、ETC1 `_a_l_p_h_a` 分离透明采样与 MRT 线性深度），彻底不改写原游戏车辆着色器。
  - 将 **10,000+ 次 DrawCall 压缩为 ~390 批（GPU 绘制仅 ~1.2 ms）**，配合 NEON SIMD、四核并行打包与三层热缓存。
  - 全面支持 **正常游戏视角、电影视角（终点镜头）与自由视角**，支持 GUI/悬浮窗实时开关与调整最小生效距离（`0–500 m`）。
  - **路人车 GPU 实例化**：按部件选择性接管车漆车身进行实例化绘制，同时保留原版透明车窗玻璃（`glass.xml`）、物理碰撞、撞毁闪烁与近身渐隐。
- **万人级多核 CPU 与 Update 深度加速（`a8pp_update_fast.h` / `a8pp_mt.h` / `a8pp_relays.h`）**
  - 4 核 futex 线程池驱动并行轨道插值、矩阵打包、场景视锥裁剪、距离预算与声音状态扫描。
  - 落地 Top-64 精确视觉预算前缀、并行声音扫描、TrackPos 合并快路与冗余排名写回跳过、紧凑 `E0`/`Post` 列表缓存、GameMode `O(1)` 行查找及无锁帧配置快照。
- **高密度可调路人车系统（4,096 对象池 / 8,192 流量预设）**
  - 将 `TrafficManager` 对象池由原版 16 扩至 **4,096**，配合延迟物理气泡（`0..256` 物理路人车）与 5 车道智能路宽散开。
  - 新增 **「交通车生成密度倍率」** 滑块（`25%–500%`，默认 `100%` 保持自然观感，拉高配合 5 车道可一键开启史诗级大堵车）。
- **自由视角与全景小地图修复**
  - 修复退出自由视角回正常视角偶发赛道地图残缺不全的问题（完整恢复相机视锥、可见区哨兵与 PVS 单元）。
  - 恢复全景小地图去边缘渐隐补丁并优化赛道自动居中缩放。

## 主要功能

- **万人三层优化引擎**：保留全部 281+ 车型与原版高清画质（`texLod = 0`），结合 Bullet 实车物理气泡、轻量轨道车调度、真六面视锥裁剪、多级 LOD、无碰撞近身平滑渐隐与特效预算，突破老引擎人数天花板。
- **快速比赛自由改参**：自定义车手数量（`1..16384`）、圈数、毫秒级小数淘汰时间（如 `0.1s` / `0.333s`）、撞毁目标数、交通车密度（`1..8192+`）；支持在独立控制台 App、**局内实时悬浮窗**或**游戏内快速比赛界面长按右下角 Select 按钮**调节。
- **HUD 与结算修复**：支持超过 32 名车手的动态金字悬浮名次标（`1..999999+`）及万人完赛排行榜防卡死。
- **中英双语控制台**：提供 **78 项引擎参数**实时调节、滑动分类页签、内置与自定义预设管理、一键撤回、中英文混合搜索、一键强退重启，支持顶部一键切换语言（跟随系统 / 简体中文 / English）。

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
