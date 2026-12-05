# 《破营》上架 Steam 全流程实操指南（C++ 免费 Demo → 新品节 → UE5 正式版）

本指南专为你的双阶段发行路线定制：**第一阶段用当前极速、高帧率的原生 C++ 版发布免费 Steam Demo 验证核心手感并积累愿望单；第二阶段直接在同一主游戏 AppID 下用 Unreal Engine 5.4 版本发布正式版，玩家愿望单 100% 继承，无需二次交费！**

---

## 第一步：注册 Steamworks 开发者账号（预计 3～7 个工作日过审）

1. **访问入口**：打开 [partner.steamgames.com](https://partner.steamgames.com) 登录你的个人 Steam 账号（建议开启 Steam 手机令牌）。
2. **准备材料（中国大陆个人或公司均可）**：
   - **个人名义**：身份证正反面照片、本人名下支持接收美元电汇（USD Wire Transfer）的国内储蓄卡（推荐招商银行、中国银行或工商银行一类卡，查好分行的 **SWIFT Code**）。
   - **公司名义**：营业执照、对公美元账户及法人身份证明。
3. **填写美国税务问卷（W-8BEN 表格 — 非常关键！）**：
   - 在税表向导中选择 **非美国居民（Non-US）**。
   - **TIN（纳税人识别号）**：勾选“使用本国税号（Foreign TIN）”，个人直接填 **18 位中国身份证号**，公司填统一社会信用代码。
   - **申请中美税收协定优惠（Claim Tax Treaty Benefits）**：国家选 `China` -> 勾选版税条款 -> 预扣税率会从默认的 **30% 降至 10%**！
4. **缴纳 Steam Direct 发行费**：
   - 费用为 **$100 美元**（支持支付宝 / 微信 / Visa 支付），付款后获得 **1 个主游戏 App Credit（应用额度）**。
   - *注：未来你的正式版在 Steam 销售额满 $1,000 美元后，Valve 会将这 $100 美元原路退回或计入结算款。*

---

## 第二步：创建“主游戏 AppID”与免费的“Demo AppID”

这是“先上 C++ Demo、后发 UE5 正式版”最关键的一步：

1. 使用你的 1 个应用额度创建**主游戏（Base Game）**，命名为 `破营 Poying`（假设分配到的主 AppID 为 `3000000`）。
   - 主游戏的发布状态设为 **“即将推出（Coming Soon）”**，这样玩家从第一天起就能点击 **【添加至愿望单】**！
2. 进入主游戏的 Steamworks 管理页，在右侧点击 **“所有相关程序包、DLC、试用版和工具” → “创建试用版（Create Demo）”**：
   - **创建 Demo 完全免费**，无需再交 $100！
   - 系统会为你生成一个独立的 **Demo AppID**（例如 `3000010`）和一个对应的 Windows **Depot ID**（例如 `3000011`）。
   - 自 2024 年底 Valve 新规起，你还可以勾选让 **Demo 拥有独立商店页与玩家评测区**，这样玩过 C++ Demo 的玩家可以直接写好评帮你冲曝光，同时所有“添加愿望单”按钮都会自动指向你的主游戏 AppID！

---

## 第三步：上传本仓库已为你准备好的商店美术与截图

仓库已为你生成全套严格符合 **Steamworks 最新像素规范** 的美术图与实机截图，无需 PS 即可直接上传先过商店审核（后续有新原画随时可替换）：

1. **商店图形资产（位于 `Steam/store_assets/`）**：
   - 页眉胶囊图（Header Capsule）：`header_capsule_920x430.png`（`920 × 430`）
   - 小型胶囊图（Small Capsule）：`small_capsule_462x174.png`（`462 × 174`）
   - 主胶囊图（Main Capsule）：`main_capsule_1232x706.png`（`1232 × 706`）
   - 垂直胶囊图（Vertical Capsule）：`vertical_capsule_748x896.png`（`748 × 896`）
   - 商店背景图（Page Background）：`page_background_1438x810.png`（`1438 × 810`）
2. **游戏库资产（Library Assets，同样位于 `Steam/store_assets/`）**：
   - 库胶囊图：`library_capsule_600x900.png`（`600 × 900`）
   - 库页眉图：`library_header_920x430.png`（`920 × 430`）
   - 库英雄横幅（已按 Valve 规定去除一切文字）：`library_hero_3840x1240.png`（`3840 × 1240`）
   - 库透明标题徽标：`library_logo_1280x720.png`（`1280 × 720` 透明底 PNG）
   - 客户端应用图标：`app_icon_184x184.jpg`
3. **5 张 1080p 实机截图（位于 `Steam/screenshots/`，Steam 强制要求至少 5 张纯实机画面）**：
   - 直接拖入 `screenshot_01_gate_sweep_1920x1080.png` 至 `screenshot_05_general_boss_duel_1920x1080.png`。
4. **商店文案、配置、云存档与成就**：
   - 打开 [商店双语文案与配置表](../Steam/store_copy_zh_en.md) 按表逐项复制粘贴即可。
   - **内容调查问卷（Content Survey）**：勾选“卡通化/风格化冷兵器战斗（无写实断肢、无血液飞溅、无成人内容）”，即可自动生成全年龄/轻度动作分级。

---

## 第四步：打包并上传 C++ Demo 程序包（SteamPipe）

本轮已为 PC 版补齐全部 **Valve 人工审核必检项**：
- 完整的标题主菜单、演武/战役入口与 **【退出桌面】** 按钮（不依赖 `Alt+F4`）。
- 原生 **XInput 手柄操控 + 双马达打击震动**（暂停/失焦自动停震，过审必检！），原生兼容 **Steam Deck (Proton)**。
- **F11 / Alt+Enter 无边框全屏切换**（完美兼容 `Shift+Tab` Steam 社区界面覆盖层）。
- **简体中文 / English 双语实时切换**（与商店页勾选语言一致，过审必检！）。
- 本地存档自动写入 `%LOCALAPPDATA%\Poying\save_v1.cfg`（原生对接 Steam Auto-Cloud）。
- 内置 8 项成就及弹窗，并内置 **`steam_api64.dll` 动态加载桥接（`Preview/SteamBridge.h`）**。

### 上传操作只需 4 步：
1. 双击运行 `Steam\stage_depot.cmd`，脚本会自动编译、跑冒烟与 30 人压测，并在 `Steam\depot\` 生成正式的 `Poying.exe`。
2. *(可选，启用 Steam 平台成就与覆盖层)* 从 Steamworks 后台下载最新版 **Steamworks SDK**，将 `redistributable_bin\win64\steam_api64.dll` 复制一份放进 `Steam\depot\`（与 `Poying.exe` 同目录，无需改任何代码，`Poying.exe` 启动时会自动识别并挂载 SteamAPI！）。
3. 打开 `Steam\steamworks_configs\app_build_demo.vdf` 和 `depot_build_windows.vdf`，把里面的 `1000001` 改成你的 **Demo AppID**，把 `1000002` 改成你的 **Demo Depot ID**。
4. 在 Steamworks SDK 的 `tools\ContentBuilder\builder\` 目录下运行 `steamcmd.exe`：
   ```bat
   steamcmd.exe +login 你的Steam账号 +run_app_build "E:\workspace\code\wushuang\Steam\steamworks_configs\app_build_demo.vdf" +quit
   ```
5. 回到 Steamworks 网页后台 → **SteamPipe → 生成版本（Builds）**，将刚上传的版本设为 `default` 分支并点击发布，然后提交 **商店页审核 + Demo 版本审核**（Valve 通常 **2～5 个工作日** 审核完毕！）。

---

## 第五步：流量推广与后续无缝升级 UE5 正式版

1. **参加 Steam 新品节（Steam Next Fest）**：
   - 每年 2 月、6 月、10 月各有一场，每款游戏**一生只能参加一次新品节**！
   - 建议先让 C++ Demo 上线测试 2～4 周，根据第一批玩家评论微调连段手感和 Boss 节奏；等准备冲刺愿望单（或换上第一批 UE5 角色模型）时报名最近一届新品节，可免费获得海量自然曝光。
2. **无缝发布 UE5 正式版**：
   - 本仓库的 `Poying.uproject` 与 `Source/Poying/` 已经与 C++ Demo **100% 共享同一份 `Training.h` 战斗逻辑**。
   - 未来在 UE 5.4 中替换好写实武将骨骼网格、Animation Montage 与 Niagara 刀光特效后，打包出 Windows x64 包，直接上传到你的 **主游戏 AppID（Base Game Depot）** 即可正式发售，所有在 Demo 阶段积累的愿望单玩家都会收到 Steam 邮件与弹窗推送！

> 延伸阅读：关于从当前原型打磨至 Steam 商业发布品质的具体设计与研发路线，详见 [Steam 正式版品质演进规划](./Steam正式版品质演进规划.md)。
