# A8++ MassiveRace

An open-source LSPosed native tuning & massive-race engine module for **Asphalt 8++ v4.0.0** (`com.gameloft.asphalt8plusplus`, ARM64 / `arm64-v8a`), enabling 1,000+ AI racers at locked 60 FPS with full-resolution track & vehicle visuals, custom Quick Race parameters, dynamic multi-digit HUD ranks, and a bilingual (EN / 简体中文) tuning GUI.

> [!IMPORTANT]
> **Root + LSPosed Required (Current Version)**
> - The current release **requires a rooted Android device with LSPosed** installed. Please do **not** open issues asking how to root your device — rooting support is not provided here.
> - **A rootless version is currently in development.**
> - Contributions & community forks are welcome! Feel free to **fork this repository** to develop a rootless version (e.g., LSPatch / `ContentProvider` config channel / APK injection) or add new features and submit Pull Requests.

---

## Features

- **1,024+ / 2,048+ Racer 3-Tier Optimization Engine (`jni/a8pp_1024_engine.h`)**
  - Preserves all 281+ car models and full native track/car texture resolution (`texLod = 0`).
  - Dynamic **Active Bullet Physics Bubble** + lightweight **Rail Mode** scheduling, true 6-plane frustum culling, progressive model LOD, and FX/shadow/reflection/light budgets.
  - Fixes A8++ `O(N^3)` close-overtake bottleneck, `O(N^2)` HUD updates, `O(N^2)` Infected checks, and Bullet physics pool limits.
  - Multi-lane traffic spread & large-race traffic physics bubble.
- **Unrestricted Quick Race Overrides**
  - Custom **Racers** (`1..2048+`), **Laps**, **Decimal Elimination Interval** (millisecond precision, e.g. `0.1s` / `0.333s`), **Knockdown Target**, and **Traffic Density**.
  - Accessible both in the standalone **A8++ MassiveRace** app and via the **in-game native popup** (long-press the bottom-right `Select` button in Quick Race).
- **Dynamic Floating HUD & Post-Race Leaderboard (`jni/a8pp_hud_ext.h`, `jni/a8pp_leaderboard.h`)**
  - Supports dynamic multi-digit golden rank markers beyond 32 racers (`1..999999+`) and prevents post-race leaderboard freezes.
- **Bilingual Tuning Console (`java/src/com/a8pp/racetweaks/`)**
  - 46 runtime engine parameters grouped into 6 categories, built-in & custom user presets, 1-tap Undo, bilingual search, and 1-tap force-stop & relaunch.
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
5. In-game: go to **Quick Race** and **long-press** the bottom-right **Select** button to open the native race-parameter popup.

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

面向 **Asphalt 8++ v4.0.0**（`com.gameloft.asphalt8plusplus`，ARM64）开源的 LSPosed 原生引擎优化与千车大赛事控制台模块，支持千车同屏稳定 60 FPS、保留原版全分辨率贴图与全车型、无限制快速比赛参数修改、动态多位数头顶名次标，以及中英双语图形控制台。

> [!IMPORTANT]
> **重要说明（Root 要求 & 无 Root 开发计划）**
> - **当前版本需要 Root + LSPosed 环境**。请勿在 Issue / 评论区询问如何 Root，作者不负责解决 Root 问题。
> - **无 Root 版本正在开发中。**
> - 欢迎社区开发者 **Fork 本仓库源码** 自行开发无 Root 版本（如适配 LSPatch、`ContentProvider` 配置通道或直装注入版）以及添加更多新功能，欢迎提交 Pull Request！

## 主要功能

- **千车三层优化引擎**：保留全部 281+ 车型与原版高清画质，结合 Bullet 实车物理气泡、轻量轨道车调度、真六面视锥裁剪、多级 LOD 与特效预算，大幅提升超大规模赛事帧率。
- **快速比赛自由改参**：自定义车手数量（`1..2048+`）、圈数、毫秒级小数淘汰时间（如 `0.1s` / `0.333s`）、撞毁目标数、交通车密度；支持在独立控制台 App 或**游戏内快速比赛界面长按右下角 Select 按钮**呼出原生弹窗调节。
- **HUD 与结算修复**：支持超过 32 名车手的动态金字悬浮名次标（`1..999999+`）及千车完赛排行榜防卡死。
- **中英双语控制台**：提供 46 项引擎参数实时调节、内置与自定义预设管理、一键撤回、中英文混合搜索、一键强退重启，支持顶部一键切换语言（跟随系统 / 简体中文 / English）。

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

This project is an independent open-source technical modification for educational and personal use only. It does not include any proprietary game binaries, APKs, or assets.
