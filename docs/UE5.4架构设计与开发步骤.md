# 《破营》UE 5.4 国风写实路线 · 工程架构设计与分步落地手册

配套文档：[首版项目计划](./项目计划.md) · [试玩版技术方案](./技术方案.md) · [Steam 正式版品质演进规划](./Steam正式版品质演进规划.md) · [Steam 上架全流程指南](./Steam上架全流程指南.md)

---

## 一、技术路线正式定案（唯一主线）

即日起工程**正式锁死 UE 5.4 国风写实 / 半写实动作路线**，不再摇摆维护多套自研渲染端。仓库内现有四套工程目录的职责重新划定如下：

| 目录 / 入口 | 定案后定位 | 维护策略 |
|---|---|---|
| `Poying.uproject` + `Source/Poying/` + `Content/Poying/` | **唯一商业正式版主线（Windows x64 & Steam Deck）** | **100% 研发重心投入**：承载写实骨骼角色、Animation Montage、Niagara 特效、国风 UMG 与多章节关卡 |
| `Source/Poying/Core/`（由 `Training.h` 抽离演进） | **纯 C++17 战斗规则与数值内核** | 无 `UObject` 头文件强耦合，同时被 UE 5.4 模块与命令行回归测试直接调用 |
| `Preview/`（`CombatChecks.cpp` / `Windows.cpp`） | **毫秒级战斗规则回归测试器 & 早期白盒对照沙盒** | 保留 `CombatChecks.cpp` 作为每次修改数值/状态机后的 1 秒自动化断言门禁；不再投入渲染与 UI 新功能 |
| `Android/`（`Poying.apk`） | **历史原型归档** | **正式冻结**，不再同步新增特性，避免跨端分散精力 |
| `Steam/` | **SteamPipe 打包脚本、商店资产与多语言文案** | 随 UE 5.4 垂直切片进度更新实机截图、宣传片与主游戏 Depot 构建配置 |

---

## 二、目标工程目录架构（`Source` 与 `Content` 标准分层）

告别当前将全部地形、敌我几何体塞进单个 `ACampPawn` 每帧重建 `ProceduralMesh` 的原型做法，按 **“纯 C++ 规则内核 + UE 5.4 原生角色/组件/数据资产 + 模块化关卡”** 重组目录：

```text
wushuang/
├── Poying.uproject                      # UE 5.4 工程描述（启用 EnhancedInput, Niagara, MotionWarping）
├── Config/
│   ├── DefaultEngine.ini                # 碰撞通道(WeaponTrace/Projectile)、Lumen/CSM 画质分档、PSO 预热
│   ├── DefaultInput.ini                 # EnhancedInput 默认配置与用户改键存档开启
│   ├── DefaultGame.ini                  # 版本信息、默认启动地图(L_Title / L_DrillArena)
│   └── DefaultScalability.ini           # 1080p 甜点卡 / 4K / Steam Deck(1280x800) 分档参数
├── Source/
│   ├── Poying.Target.cs
│   ├── PoyingEditor.Target.cs
│   └── Poying/
│       ├── Poying.Build.cs              # 模块依赖：Core, Engine, EnhancedInput, UMG, Niagara, AIModule, NavigationSystem, GameplayTags
│       ├── Core/                        # 【纯 C++17 规则层】零 UObject 依赖，可独立跑单元测试
│       │   ├── PoyingCombatTypes.h      # 兵种、招式枚举、伤害/破防/硬直上下文结构体
│       │   ├── PoyingMoveRules.h        # 连段派生图(J/K/AirSlam/Parry/JustDodge)、取消窗与顿帧上限计算
│       │   ├── PoyingCrowdRules.h       # 群战进攻名额分配(MaxActiveAttackers=2)、环绕站位槽位数学计算
│       │   ├── PoyingBoonRules.h        # 局内三选一兵法词条(Musou Roguelite)数值修正与触发器契约
│       │   └── PoyingRankEvaluator.h    # 战段快照数据结构与 S/A/B 战功评级公式
│       ├── Data/                        # 【数据资产层】策划/动作师在编辑器零编译调参
│       │   ├── PoyingWeaponDataAsset.h  # 兵器配置(青龙长刀/烈风双戟/重锤)：移速、模组招式表、插槽名、无双段数
│       │   ├── PoyingMoveDataAsset.h    # 单招配置：Montage、输入缓存、顿帧(Base/Cap)、击退力、破盾、音效与刀光资产
│       │   ├── PoyingEnemyDataAsset.h   # 兵种配置(步兵/盾兵/弓手/队长/守将)：血量、霸体、AI 距离、蒙太奇集
│       │   └── PoyingBoonDataAsset.h    # 兵法战策配置：图标、双语文本、词条 Tag、叠加上限、附加特效
│       ├── Characters/                  # 【角色实体层】统一继承 ACharacter 与共用 UE5 Manny 人形骨架
│       │   ├── PoyingCharacterBase.h/.cpp   # 骨骼网格、武器/盾牌挂点、局部顿帧(CustomTimeDilation)、受击闪白材质参数
│       │   ├── PoyingHeroCharacter.h/.cpp   # 玩家武将：360° SpringArm 相机、软/硬锁定、双兵器实时切换
│       │   └── PoyingEnemyCharacter.h/.cpp  # 敌军实体：受击硬直/浮空/击飞物理、头顶破盾/破绽状态指示
│       ├── Combat/                      # 【战斗与动画通知层】对齐刀路与帧窗口
│       │   ├── PoyingCombatComponent.h/.cpp     # 输入缓存队列、派生状态机、无双槽、看破瞬闪/铁壁弹反判定
│       │   ├── PoyingBladeTraceComponent.h/.cpp # 刀根/刀中/刀尖三点帧间插值扫掠、单挥去重、墙后遮挡剔除、半空劈箭
│       │   ├── AnimNotifyState_BladeSweep.h/.cpp    # 标记有效挥砍帧区间
│       │   ├── AnimNotifyState_ComboWindow.h/.cpp   # 标记允许提前消费下一击/命中早闪(EarlyDodge)窗口
│       │   ├── AnimNotifyState_Steering.h/.cpp      # 标记起手允许微调朝向与软锁定吸附窗口
│       │   └── AnimNotifyState_AttackTelegraph.h/.cpp # 敌兵/守将红圈与蓄力寒光预警窗口
│       ├── AI/                          # 【群战调度与守将 AI 层】
│       │   ├── PoyingCrowdSubsystem.h/.cpp  # UWorldSubsystem：全局进攻名额池、弓手齐射错峰、30 人动画/Tick 降频预算
│       │   └── PoyingAIController.h/.cpp    # NavMesh 寻路接近、持牌进攻、无牌侧移列阵、守将二阶段狂暴状态机
│       ├── World/                       # 【关卡控制与战场交互物层】
│       │   ├── PoyingStageDirector.h/.cpp   # 战段推进器：刷兵波次、营旗断援、检查点快照保存/恢复、斩将慢动作演出
│       │   ├── PoyingCampGate.h/.cpp        # 可开关营门碰撞与开门动画
│       │   ├── PoyingDestructibleProp.h/.cpp# 火油瓮(挥砍或被击飞敌兵撞击连环引爆) & 补给木箱
│       │   ├── PoyingPickupActor.h/.cpp     # 行军肉包 / 战意烈酒
│       │   └── PoyingProjectile.h/.cpp      # 敌军箭矢(带弹道拖尾，可被 WeaponTrace 半空劈碎)
│       ├── UI/                          # 【国风自适应 UMG 界面层】
│       │   ├── PoyingHUDWidget.h/.cpp       # C++ 绑定底座(避免蓝图 Tick 轮询)：血条、无双、Boss 条、锁定准星、连击与提示词
│       │   └── PoyingMenuWidgets.h/.cpp     # 主菜单、兵法三选一面板、暂停/改键/画质设置面板、S/A/B 战功结算页
│       └── Platform/                    # 【存档与 Steamworks 平台层】
│           ├── PoyingSaveGame.h/.cpp        # USaveGame 持久化战绩、设置、局外养成与按键映射
│           └── PoyingPlatformSubsystem.h/.cpp # UGameInstanceSubsystem：集成 SteamBridge 8 项成就、手柄双马达震动与统计
└── Content/
    └── Poying/
        ├── Core/                        # GameMode、PlayerController、InputMappingContext(IMC_Default)、InputActions
        ├── DataAssets/                  # Weapons/、Moves/、Enemies/、Boons/
        ├── Characters/                  # CommonSkeleton(SK_Mannequin)、Hero/、Enemies/、Weapons/
        ├── Animations/                  # Montages/、BlendSpaces/、HitReacts/、Retargeters/
        ├── VFX/                         # NS_BladeTrail、NS_ShieldSpark、NS_OilExplosion、NS_BossTelegraph
        ├── Audio/                       # MetaSounds/、SFX_Foley/、BGM_Layers/
        ├── UI/                          # WBP_HUD、WBP_Title、WBP_Settings、WBP_BoonSelect、WBP_Result、Fonts/
        └── Maps/
            ├── L_DrillArena.umap        # 营门练刀场（6 人基准场 + 30 人压测场，手感调校唯一标准场）
            ├── L_TitleCamp.umap         # 动态篝火军营主菜单背景图
            └── L_Ch1_Poying.umap        # 第一章《破营》完整写实三段式古军营关卡
```

---

## 三、核心系统架构映射（如何 100% 继承 `Training.h` 的扎实手感）

```mermaid
flowchart LR
    subgraph Input["输入与相机层"]
        EI["Enhanced Input<br/>(支持全键位重映射)"] --> CC["UPoyingCombatComponent<br/>220ms 输入缓存 & 派生决策"]
        CAM["360° SpringArm 相机"] --> LOCK["软锁定扇区吸附 /<br/>Boss 硬锁定绕步"]
    end

    subgraph Core["纯 C++17 规则内核 (Core/)"]
        RULES["PoyingMoveRules / BoonRules<br/>破盾 / 霸体 / 伤害 / 顿帧上限计算"]
        CROWD_MATH["PoyingCrowdRules<br/>双进攻名额与侧翼环绕槽位"]
    end

    subgraph AnimAndTrace["蒙太奇与三维刀路层"]
        CC --> MONTAGE["Animation Montage<br/>(Root Motion 踏步)"]
        MONTAGE --> ANS_SWEEP["ANS_BladeSweep<br/>刀根/刀中/刀尖帧间球体扫掠"]
        ANS_SWEEP --> OCC["Visibility 墙体遮挡检测<br/>(墙后目标不掉血)"]
    end

    subgraph WorldAndFeedback["结算与写实视听反馈层"]
        OCC --> RULES
        RULES --> HITSTOP["局部 CustomTimeDilation<br/>(单挥共享 68ms 顿帧上限)"]
        RULES --> ENEMY["APoyingEnemyCharacter<br/>受击蒙太奇 / 破盾硬直 / 击飞撞炸火油瓮"]
        RULES --> FX["Niagara 刀光火星 +<br/>MetaSounds 随机音高音效 + 手柄震动"]
        CROWD_MATH --> SUB["UPoyingCrowdSubsystem<br/>30人同屏 AI 调度 & 动画预算降频"]
    end
```

### 关键工程铁律（防止切入 UE5 后手感退化或帧率崩盘）

1. **三套自定义碰撞通道（在 `Config/DefaultEngine.ini` 中固化）**：
   - `ECC_GameTraceChannel1`（`WeaponTrace`）：主角武器扫掠专用，对敌兵胶囊体、可劈飞箭矢（`APoyingProjectile`）、可破坏机关（`APoyingDestructibleProp`）设为 `Overlap`，忽略友方与地面。
   - `ECC_Visibility`：挥砍命中任意目标前，必须从主角胸口向目标中心补发一条 `LineTraceSingleByChannel` 检测城墙与关闭的营门（`APoyingCampGate`），严格继承 [CombatChecks.cpp](../Preview/CombatChecks.cpp) 中**“墙后目标不掉血”**铁律。
   - `ECC_Camera`：仅城墙、营门、地面、大型帐篷阻挡相机弹簧臂，**所有小兵与守将胶囊体对 `ECC_Camera` 一律 `Ignore`**，彻底杜绝群战贴身时镜头疯狂抽搐拉近。
2. **局部顿帧与输入采样完全解耦**：
   - 严禁用 `UGameplayStatics::SetGlobalTimeDilation` 做普通挥砍顿帧（会导致相机转动卡手、输入漏帧）。
   - 仅将出刀者 `Hero->CustomTimeDilation` 与当次受击敌兵 `Enemy->CustomTimeDilation` 设为 `0.02f`，由 `UPoyingCombatComponent` 用不受膨胀影响的真实 `DeltaTime` 倒计时恢复；同一次横扫扫中 5 人时，累计顿帧严格封顶在 `MaxSweepStopMs = 68ms`。全局慢镜头（`0.2x` 持续 `0.45s`）仅用于**斩杀营旗队长与中军守将最后一击**。
3. **1～3 人小团队写实美术防失控原则**：
   - **全员统一骨骼**：主角、步兵、盾兵、弓手、队长、守将统一基于 **UE5 标准人形骨架（`SK_Mannequin`）** 或通过 `IK Retargeter` 一次重定向烘焙，共用全套受击、格挡、破防、击飞倒地与起身动画库。
   - **Lumen 与阴影分档**：桌面中高配开启 `Lumen GI + Virtual Shadow Maps` 呈现写实火把军营光影；中低配与 Steam Deck 档位切换为 `Screen Space GI + CSM 级联阴影 + TSR 超分`，且外围小兵超过 12 米关闭动态投射阴影，确保 30 人混战稳锁 60 FPS。

---

## 四、分步执行路线与每一步验收标准（Step 0 ～ Step 6）

> **执行原则**：每一步结束时工程都必须处于**可编译、可进图游玩、可量化验收**的状态，严禁连续多周处于无法运行的半成品拆解态。

### Step 0：工程基线重构、模块拆分与通道配置（预计 2～3 天）
1. **目录与内核抽离**：
   - 创建 `Source/Poying/Core/`，将 [Training.h](../Source/Poying/Training.h) 中的枚举、招式数值表、连段转移规则、伤害/破盾公式、战段快照与评级逻辑整理为清晰的无引擎依赖头文件，并让 `Preview/CombatChecks.cpp` 继续编译通过（11 组断言全绿）。
2. **升级 UE 5.4 模块配置**：
   - 更新 [Poying.uproject](../Poying.uproject)（开启 `Niagara`、`MotionWarping` 插件）与 [Poying.Build.cs](../Source/Poying/Poying.Build.cs)（引入 `UMG`、`Slate`、`SlateCore`、`Niagara`、`AIModule`、`NavigationSystem`、`GameplayTags`、`PhysicsCore`）。
   - 更新 [DefaultEngine.ini](../Config/DefaultEngine.ini)：注册 `WeaponTrace` 碰撞预设，配置色域/曝光默认值，开启 `r.PSOPrecaching=1`。
3. **本步完成标志（DoD）**：
   - Visual Studio / UnrealBuildTool 零警告编译通过 `PoyingEditor Win64 Development`；
   - `Preview/CombatChecks.cpp` 自动化测试退出码为 `0`。

---

### Step 1：统一角色底座、360° 越肩自由镜头与标准输入系统（第 1 周）
1. **替换单 Pawn 白盒结构**：
   - 编写 `APoyingCharacterBase` 与 `APoyingHeroCharacter`，挂载标准人形 `USkeletalMeshComponent`（初期直接用 UE5 默认 Manny 骨骼网格跑通管线）及手部武器插槽 `hand_r_weapon`。
2. **实现 360° 动作相机与双模锁定**：
   - `USpringArmComponent` + `UCameraComponent`：鼠标 / 右摇杆自由旋转水平与俯仰角（`-35° ~ +55°`），WASD / 左摇杆按当前镜头朝向移动。
   - **群战软锁定（Soft-Lock）**：未硬锁定时，轻重攻击起手在前方扇区（`4.2m`、`±55°`）自动吸附最近无遮挡敌兵。
   - **守将硬锁定（Hard Lock-On）**：按 `F / 鼠标中键 / RS` 锁定队长或守将，镜头自动构图保持敌我同框，角色切换为面向目标的八向战术垫步（Strafe BlendSpace）。
3. **升级数据化输入与改键底座**：
   - 将 [CampControls.cpp](../Source/Poying/CampControls.cpp) 中的临时 `NewObject<UInputAction>` 迁移为 `Content/Poying/Core/Input/` 下的 `IMC_Combat` 与 `IA_*` 资产，开启 `EnhancedInputUserSettings` 支持后续键鼠全键位自定义。
4. **本步完成标志（DoD）**：
   - 在测试空地操控人形武将 360° 奔跑、闪避、切换软/硬锁定绕桩顺滑，贴墙转视角不穿模、不卡死。

---

### Step 2：蒙太奇战斗管线、三维刀路采样与《营门练刀场》验收（第 2～3 周 · 核心攻坚）
1. **数据资产驱动双兵器招式表**：
   - 建立 `UPoyingWeaponDataAsset`（`DA_Weapon_Guandao` 青龙长刀、`DA_Weapon_TwinHalberd` 烈风双戟）与对应 `UPoyingMoveDataAsset`，配齐：三段轻斩（`Light -> Return -> Chop`）、起手横扫（`Sweep`）、破盾挑斩（`J->K Lift`）、浮空裂地重劈（`AirSlam`）、300° 转身大横扫（`J->J->K Whirl`）、格挡/铁壁弹反（`Guard/Parry`）、看破瞬闪与破军突刺（`JustDodge -> Surge`）、多段推进无双（`Musou`）。
2. **实现动画通知与帧间刀弧扫掠**：
   - 实现 `UAnimNotifyState_BladeSweep`：在武器模型设置 `blade_root`、`blade_mid`、`blade_tip` 三个 Socket，每帧从上一帧世界坐标向当前帧做多球体扫掠（当单帧转角 `> 25°` 时自动加密插值子步，确保 30 FPS 下大横扫也绝不漏判），按接触先后顺序结算。
   - 实现 `UAnimNotifyState_ComboWindow` 与 `220ms` 输入缓存、命中后提前闪避取消（`EarlyDodge`）、局部顿帧（单挥上限 `68ms`）。
3. **搭建写实测试基准图 `L_DrillArena`（营门练刀场）**：
   - 摆放 5 名排成弧线的步兵 + 1 名正面举盾兵 + 1 名远处测试弓手，支持按 `R` 毫秒级原地重置、按 `F3` 绘制三维红色/绿色实时刀弧轨迹网格。
4. **本步完成标志（DoD）**：
   - 在 `L_DrillArena` 逐项通过五大硬指标：**① 一记横扫依次扫飞 5 人且每人仅扣血一次；② 轻斩敲在正面盾牌上弹刀火星并短停顿；③ `J→K` 挑碎正面盾防并将小兵挑空接 `K` 砸地；④ 挥刀半空劈碎来袭箭矢；⑤ 迎击瞬间按 `E` 弹反震晕周围敌兵、按 `Space` 触发看破瞬闪强化下一击**。

---

### Step 3：群战名额 AI、战场机关与《破营》写实三段式关卡（第 4～5 周）
1. **群战调度子系统与全兵种 AI**：
   - 实现 `UPoyingCrowdSubsystem` 与 `APoyingAIController`：30 名敌兵利用 NavMesh 寻路围拢，全局仅发放 **2 个主动出刀名额**（阵亡/受击立即回收重发），无名额单位在 `2.2m~3.8m` 圈层左右环绕列阵，留出玩家侧闪切入缺口。
   - 实装五大基础敌军：`步兵`、`持盾兵`、`弓箭手`（红线瞄准预警 + 抛物/高速箭矢）、`营旗队长`、`中军守将`（一阶段重劈/大横扫霸体，半血狂暴召唤亲兵并解锁**裂地突进斩**地面红框预警 + 收招金色破绽圈）。
2. **战场交互机关与三段关卡控制器**：
   - 实现 `APoyingDestructibleProp`：火油瓮既可挥刀砍爆，也可**将小兵击飞撞上火油瓮或引诱守将突进撞爆**，造成范围破盾与灼烧击飞；木箱击碎掉落行军肉包（回血）与战意烈酒（+35 无双）。
   - 实现 `APoyingStageDirector`：完整串起 **第一段：营门突破 → 第二段：争夺营旗（斩队长断援兵开内门） → 第三段：中军决战**，支持战段检查点快照无加载秒级重试（`Enter` 本段重试 / `R` 全关重开）。
3. **国风写实场景、Niagara 特效与多变体写实音画换装**：
   - 用写实古军营资产（夯土战道、原木拒马寨墙、城门楼、中军帅帐、随风飘动旌旗、篝火火盆）搭建 `L_Ch1_Poying`。
   - 接入 Niagara 刀锋寒光拖尾、铁盾崩裂火星、火油爆燃浓烟、看破金光残影与守将裂地碎石。
   - 淘汰正弦波合成音：用 MetaSounds 接入多变体真实采样 WAV（破风、入肉/切甲、木盾碎裂、金石弹刀、武将怒喝、士兵惊呼）及随战段推进无缝切入的四层动态古风战鼓配乐，实装斩杀队长/守将 **0.45 秒慢动作特写**。
4. **本步完成标志（DoD）**：
   - 新玩家可从营门一路顺畅打通至击败中军守将，战败可从当前战段秒级重试，关掉 UI 仅凭动作、光影预警和音效即可清晰判断场上威胁。

---

### Step 4：国风自适应 UMG、完整系统设置与 Steam 平台贯通（第 6 周）
1. **全分辨率自适应国风 UMG 界面**：
   - 制作玄铁、赤旗、鎏金与水墨笔触风格的 `WBP_Title`（动态军营背景主菜单）、`WBP_HUD`（血条、分段/环形无双槽、双兵器图标、守将大血条、水墨“看破 / 铁壁弹反 / 敌将讨取”横幅、可开关伤害跳字）、`WBP_Pause` 与 `WBP_Result`（S/A/B 战功印章结算页）。
   - 统一使用 `1920×1080` 基准 DPI 缩放曲线，逐一校验 `1280×800`（Steam Deck 16:10）、`1920×1080`、`2560×1440`、`3840×2160` 及 `21:9` 带鱼屏锚点不裁切、字号清晰。
2. **商业级 PC 系统设置面板**：
   - 显示设置：窗口 / 无边框全屏 / 独占全屏、分辨率列表、帧率上限（60 / 120 / 144 / 无限制）、垂直同步、整体画质与阴影特效四档切换（实时写入 `UGameUserSettings`）。
   - 控制与辅助：鼠标灵敏度、反转镜头轴、软锁定开关、镜头震动与手柄震动强度滑块、中英双语实时切换（`FInternationalization` StringTable）、键鼠全键位重映射。
3. **存档与 SteamAPI 无缝继承**：
   - 实现 `UPoyingPlatformSubsystem`：战绩与设置保存至 `Saved/SaveGames/PoyingSave_v1.sav`；直接复用 [SteamBridge.h](../Preview/SteamBridge.h) 的 `DynamicSteamClient`（或接入 `OnlineSubsystemSteam`），原封不动对齐仓库已配置好的 **8 项 Steam 成就（`ACH_FIRST_SWEEP` ～ `ACH_RANK_S`）**。
4. **本步完成标志（DoD）**：
   - 打包出独立 `Windows x64 Shipping / Development` 包，不依赖编辑器即可完成启动、改设置、改键、手柄即插即用震动、通关结算、解锁 Steam 成就与安全退出桌面全闭环。

---

### Step 5：30 人同屏性能压测与 UE 5.4 版 Steam Demo / 新品节上线（第 7～8 周）
1. **Unreal Insights 逐项压测与优化**：
   - 在 `L_DrillArena`（30 人围攻模式）与 `L_Ch1_Poying` 最密集混战段录制 Unreal Insights Trace：
     - 开启 **Animation Budget Allocator**，对距离主角 `> 10m` 或屏幕外小兵自动降低骨骼更新频率与关闭布料模拟；
     - 池化（Pooling）箭矢、伤害跳字与高频受击 Niagara 粒子；
     - 收集并打包全套材质与特效的 **PSO 缓存（Shader Pipeline Cache）**，彻底消除首发无双与首次引爆火油瓮时的着色器编译卡顿。
2. **更新 Steam 宣传物料并上线写实版 Demo**：
   - 基于写实画面重拍 5～8 张 1080p 高冲击力实机截图替换 `Steam/screenshots/`，剪辑 **45～60 秒前 5 秒直入高潮**（横扫掀飞五人 → 挥刀断矢 → 炸瓮破盾 → 瞬闪弹反守将放无双）的实机宣传片。
   - 将《破营》第一章扩充夜间侧翼突袭支线与“普通 / 修罗”双难度（可玩体量达 **30～45 分钟**），通过 SteamPipe 更新至免费 Demo AppID，报名最近一届 **Steam 新品节**冲刺愿望单。
3. **本步完成标志（DoD）**：
   - 甜点级配置 1080p 下连续 3 次 30 人混战 **`P95 帧耗时 ≤ 16.7 ms`（稳定 60 FPS）**，Steam Deck `1280×800` 中画质稳定流畅；5 名以上外部动作玩家盲测 30 分钟好评率 `≥ 80%`。

---

### Step 6：局内兵法肉鸽构筑（Musou Roguelite）与多章节正式版发售（第 9 周起）
1. **上线局内三选一兵法战策系统（`UPoyingBoonComponent`）**：
   - 每攻破一道营门或斩杀敌方队长/副将后弹出国风竹简三选一（首批实装 15～24 个高协同词条，如 *【疾风刀气】横扫附带穿透剑气*、*【雷霆看破】瞬闪原地落雷震晕*、*【铁壁反震】弹反引爆真气破甲*、*【连环火计】灼烧击败敌兵二次爆燃*、*【嗜血连斩】高连击加速回无双*），以极低美术边际成本把重玩深度拉满。
2. **扩充正式版内容体量（跨过 Steam 2 小时退款线，达成 6～15 小时可玩时长）**：
   - 新增第 3 把重型破阵兵器（如 **霸王重锤 / 丈八蛇矛**）与局外武魂/兵器锻造天赋树；
   - 新增特色编制兵种（**结阵长枪兵、连弩齐射手、重甲大斧兵、冲阵骑兵**）；
   - 按模块化军营与山关资产包扩展 **第 2～4 章战役与多阶段守将 Boss**（如《夜袭乌巢》《断桥死守》《雄关决战》）。
3. **正式版商业发布**：
   - 将完整 UE 5.4 Shipping 包上传至 Steam **主游戏 AppID** 正式商业发售，100% 承接免费 Demo 与新品节期间积累的全部愿望单转化。

---

## 五、立即开工的第一件事（Next Action Checklist）

下一次打开工程开始写代码时，严格从 **Step 0** 按以下顺序推进，不跳步：
- [ ] **0.1** 创建 `Source/Poying/Core/`，把 `Training.h` 拆解为纯规则头文件组，跑通 `Preview/CombatChecks.cpp` 验证零回归；
- [ ] **0.2** 修改 `Poying.uproject`、`Source/Poying/Poying.Build.cs` 与 `Config/DefaultEngine.ini`，配齐 `UMG`、`Niagara`、`AIModule`、`NavigationSystem` 模块依赖与 `WeaponTrace` 碰撞通道；
- [ ] **0.3** 新建 `Source/Poying/Characters/PoyingCharacterBase.h/.cpp` 与 `PoyingHeroCharacter.h/.cpp`，先把 360° 自由相机与标准人形移动在 UE 5.4 中跑起来。
