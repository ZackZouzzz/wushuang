# 《破营》UE 5.4 编辑器首启与《营门练刀场》15 分钟配置清单

当前仓库的 UE 5.4 全部 C++ 分层（`Core/`、`Data/`、`Characters/`、`Combat/`、`AI/`、`World/`、`UI/`、`Platform/`）已编写就绪。装好 **Unreal Engine 5.4** 后，按本清单操作即可把第一张写实练刀场 `L_DrillArena` 跑起来。

---

## 一、安装与首次编译（约 5 分钟）

1. 打开 **Epic Games Launcher → Unreal Engine → 库（Library）**，点击 **+ 引擎版本** 安装 **Unreal Engine 5.4**（确保勾选“核心组件”与“目标平台：Windows”）。
2. 本机已安装 Visual Studio 2022 Community（MSVC 14.41），无需额外安装编译器。
3. 在资源管理器右键 [Poying.uproject](../Poying.uproject) → 选择 **Generate Visual Studio project files**。
4. 打开生成的 `Poying.sln`，选择 `Development Editor | Win64`，按 `Ctrl+Shift+B` 编译通过后按 `F5` 启动 UE 5.4 编辑器。

---

## 二、创建最小输入与兵器数据资产（约 5 分钟）

在 Content Browser 中新建目录 `Content/Poying/Core/Input/` 与 `Content/Poying/DataAssets/`：

1. **Enhanced Input 资产（`Content/Poying/Core/Input/`）**：
   - 新建 `IA_Move`（`Axis2D`）、`IA_Look`（`Axis2D`）及 8 个 `Digital (Bool)` 动作：`IA_Light`、`IA_Heavy`、`IA_Dodge`、`IA_Guard`、`IA_Musou`、`IA_LockOn`、`IA_SwitchWeapon`、`IA_DebugBlade`。
   - 新建 `IMC_Combat`，按默认键位映射：`WASD` / 左摇杆 → `IA_Move`；鼠标 XY / 右摇杆 → `IA_Look`；`J / 左键 / X` → `IA_Light`；`K / 右键 / Y` → `IA_Heavy`；`Space / A` → `IA_Dodge`；`E / RB` → `IA_Guard`；`L / U / B` → `IA_Musou`；`F / 中键 / RS` → `IA_LockOn`；`Q / LB` → `IA_SwitchWeapon`；`F3` → `IA_DebugBlade`。
2. **双兵器 DataAsset（`Content/Poying/DataAssets/Weapons/`）**：
   - 右键 → Miscellaneous → Data Asset，分别基于 `UPoyingWeaponDataAsset` 创建 `DA_Weapon_Guandao`（移速 `400`、无双 `5` 段）与 `DA_Weapon_TwinHalberd`（移速 `445`、无双 `8` 段）。
   - 在武器静态网格上添加 3 个 Socket：`blade_root`、`blade_mid`、`blade_tip`。
   - 为每招创建 `UPoyingMoveDataAsset` 填入 `MoveTable`，在对应 Animation Montage 时间轴上添加：
     - 有效挥砍区间：`Poying Blade Sweep`（`UAnimNotifyState_BladeSweep`）
     - 连段/早闪取消窗：`Poying Combo Window`（`UAnimNotifyState_ComboWindow`）
     - 起手转向微调窗：`Poying Attack Steering Window`（`UAnimNotifyState_Steering`）

---

## 三、装配主角蓝图与《营门练刀场》（约 5 分钟）

1. **主角蓝图 `BP_PoyingHero`**（继承自 `APoyingHeroCharacter`）：
   - 给 `Mesh` 指定 UE5 默认 Manny 骨骼网格，在右手骨骼添加 `hand_r_weapon` Socket（双戟副手添加 `hand_l_weapon`）。
   - 在 Details 面板填入 `CombatMappingContext = IMC_Combat`、全部 `IA_*` 动作，以及 `GuandaoWeaponData` / `TwinHalberdWeaponData`。
2. **敌兵蓝图 `BP_Enemy_Infantry` / `BP_Enemy_Shield`**（继承自 `APoyingEnemyCharacter`）：
   - 指定 `AIControllerClass = APoyingAIController`，绑定对应的 `UPoyingEnemyDataAsset`（盾兵勾选 `bHasFrontalShield = true`、`MaxHP = 6`）。
3. **主线模式 `BP_PoyingGameMode`**（继承自 `APoyingGameMode`）：
   - `DefaultPawnClass` 设为 `BP_PoyingHero`，`HUDWidgetClass` 设为继承自 `UPoyingHUDWidget` 的 `WBP_HUD`。
4. **搭建 `Content/Poying/Maps/L_DrillArena.umap`**：
   - 放一块平地 + `NavMeshBoundsVolume`（按 `P` 确认绿色导航网格覆盖全场）+ 5 名弧形站位 `BP_Enemy_Infantry` + 1 名正面 `BP_Enemy_Shield` + 1 个 `APoyingDestructibleProp`（`OilJar`）。
   - 将 World Settings 的 `GameMode Override` 设为 `BP_PoyingGameMode`，点击 **Play** 即可开始实机调校，按 `F3` 可直接查看三维红色/绿色刀弧轨迹！
