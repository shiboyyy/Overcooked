# Overcooked · 胡闹厨房（程序设计范式期末项目）

基于 **C++ / Cocos2d-x 4.0** 的俯视角厨房协作游戏：在限时厨房里取食材、切配、加热、装盘，
按订单交付换取分数。选题二「限时餐厅」（参考《胡闹厨房》）。

> 本文档面向两类读者：
> **玩家 / 验收者**看第 1～5 节（怎么跑、怎么玩）；
> **组员 / 后续维护者**看第 6 节之后（代码结构、约定、协作流程）。

---

## 1. 当前进度

| 模块 | 负责人 | 状态 |
|---|---|---|
| 公共接口层（编号、玩家、地图、工位类型） | A | ✅ 完成 |
| 角色移动、碰撞、交互判定、厨房场景 | A | ✅ 完成（绘图暂用色块） |
| 单元测试（可脱机运行） | A | ✅ 完成，36 项全通过 |
| 食材状态、切配/加热/装盘、菜谱 | B | ⬜ 未开始 |
| 订单、计分、关卡流程、界面 | C | 🟡 只交付了接口声明，实现未开始 |

**现在能看到的**：进入游戏后直接显示厨房地图，可以用 WASD 控制厨师走动，
撞墙和撞工位走不过去，走到工位旁边会黄色高亮（表示能操作）。
**还不能做的**：拾取食材、加工、交付、订单和计分（等 B 和 C）。

---

## 2. 运行环境

| 需要 | 版本 / 说明 |
|---|---|
| Windows | 本项目只在 Windows 上验证过 |
| Visual Studio | 2022 或 2026（需勾选「使用 C++ 的桌面开发」） |
| CMake | 3.31 以上；VS 自带的也可以 |
| Cocos2d-x | **4.0 完整发行包**（含第三方依赖，约 645 MB） |
| Python | 3.x，**构建时引擎要用它同步资源文件**，缺了会报错 |
| Git | 任意较新版本 |

**引擎不放仓库**（体积太大），需要自己下载并放到指定位置，见下一节。

---

## 3. 首次构建步骤

### 3.1 克隆代码

```cmd
git clone -b develop https://github.com/shiboyyy/Overcooked.git
cd Overcooked
```

开发自己的功能时，从 `develop` 建个人分支：

```cmd
git switch -c feature/your-module
```

### 3.2 放置引擎

把 Cocos2d-x 4.0 完整包里**包含 `cocos`、`external`、`cmake`、`CMakeLists.txt` 的那一层目录**
整体复制到项目根目录，并命名为 `cocos2d`：

```text
Overcooked\
├── Classes\
├── Interface\
├── Resources\
├── tests\
├── cocos2d\          ← 引擎放这里
│   ├── cocos\
│   ├── cmake\
│   ├── external\
│   └── CMakeLists.txt
├── CMakeLists.txt
└── proj.win32\
```

⚠️ 常见错误：多套一层同名文件夹（`cocos2d\cocos2d-x-4.0\cocos\`），会导致 CMake 找不到引擎。

### 3.3 生成工程并编译

在 **Developer Command Prompt**（或已经把 cmake 加入 PATH 的终端）里执行：

```cmd
cmake -S . -B win32-build -G "Visual Studio 18 2026" -A Win32 ^
      -DPYTHON_COMMAND="<你的 python.exe 完整路径>"
```

> `-G` 后面的名字要和你本机装的 VS 版本对应：
> VS2022 用 `"Visual Studio 17 2022"`，VS2026 用 `"Visual Studio 18 2026"`。
> 不确定就跑一次 `cmake --help`，看最下面 Generators 列表里 Visual Studio 那几行。

`-DPYTHON_COMMAND` 这一项**不能省**，否则会在同步资源阶段失败：

```
'PYTHON_COMMAND-NOTFOUND' 不是内部或外部命令
error MSB3073 ... 已退出，代码为 9009
```

Python 路径可以用下面的命令查到：

```cmd
where python
```

编译：

```cmd
cmake --build win32-build --config Debug --target Overcooked --parallel 8
```

首次编译会把整个引擎编一遍，耗时较长。出现 `CMake Deprecation Warning`、`LNK4099`
属正常；若报 `error` 或构建失败，请把完整报错发给组长，**不要修改引擎源码**。

### 3.4 运行

```cmd
cd win32-build\bin\Overcooked\Debug
Overcooked.exe
```

排查用：找不到 exe 时，在项目根目录执行 `dir /s /b Overcooked.exe`。

### 3.5 改了文件之后

- 新增/删除 `.cpp`、`.h`：需要**重新执行 3.3 的 cmake 配置命令**，否则新文件不参与编译
- 只改已有文件内容：直接跑编译命令即可

---

## 4. 操作方式

| 按键 | 功能 |
|---|---|
| `W` `A` `S` `D` | 移动（支持斜向） |
| `空格` | 与前方/身边的工位交互（按一次算一次） |
| 方向键 + `回车` | 预留：2 号玩家（同屏双人，选做） |

画面上：**蓝色圆**是厨师，**黄色方框**是当前能操作的工位，
左上角文字显示当前格子坐标、目标工位编号和手上拿的东西（调试用，正式版会撤掉）。

---

## 5. 地图符号

地图用 ASCII 字符画在 `Classes/MapDefinition.cpp` 里，改布局只要改字符：

| 字符 | 含义 | 字符 | 含义 |
|---|---|---|---|
| `#` | 墙 | `.` | 地板 |
| `C` | 取料口 | `B` | 砧板（切配） |
| `S` | 炉灶（加热） | `P` | 装盘台 |
| `V` | 出餐口 | `X` | 垃圾桶（清理/丢弃） |
| `1` | 玩家 1 出生点 | `2` | 玩家 2 出生点 |

每行字符数必须一致，否则地图会错位。

---

## 6. 目录结构与文件职责

```text
Overcooked/
├── Interface/        公共接口层：只有类型定义和声明，全组共用，不含实现
├── Classes/          实现层：真正干活的代码
├── tests/            A 模块的单元测试（不依赖引擎，可单独运行）
├── Resources/        图片、字体等游戏资源
├── proj.win32/       Windows 平台入口
├── cocos2d/          引擎（不纳入版本控制）
└── CMakeLists.txt    构建脚本，新增源文件要在这里登记
```

### 6.1 `Interface/` 公共接口

| 文件 | 负责人 | 内容 |
|---|---|---|
| `Ids.h` | A | 全组共用的编号类型：玩家、地图、关卡、工位、物品、菜谱、订单、对局。**编号 0 一律表示「没有」**，空手就是 `kNoItem` |
| `Station.h` | B | 工位类型枚举 `StationKind`（取料/砧板/炉灶/装盘/出餐/垃圾桶），B 在此基础上扩充状态与操作入口 |
| `MapDefinition.h` | A | 地图数据结构、`GridPos` 格子坐标、`Facing` 朝向、格子与像素的换算规则 |
| `PlayerTypes.h` | A | `PlayerCommand`（想干什么）、`PlayerState`（现在什么样）、`InteractionTarget`（盯着哪个工位）、操作被拒原因 `PlayerDenialReason` |
| `PlayerManager.h` | A | 玩家管理员：重置、每帧更新、手持槽读写、能否操作某工位 |
| `InputMapper.h` | A | 键盘事件转成玩家命令；移动是持续输入，交互是单次动作 |
| `KitchenScene.h` | A | 厨房场景入口：`createWithMap()`、`attachHud()`、`SetPaused()`、`GetPlayers()` |
| `LevelConfig.h` `OrderTypes.h` `OrderSystem.h` `GameSession.h` `GameSnapshot.h` `GameUi.h` `OvercookedInterfaces.h` | C | 关卡、订单、对局流程、界面接口。`OvercookedInterfaces.h` 是总入口，把三方接口汇总 include |

### 6.2 `Classes/` 实现

| 文件 | 负责人 | 内容 |
|---|---|---|
| `MapDefinition.cpp` | A | 两张原创地图的 ASCII 数据 + 解析；地形、工位编号、朝向自动推断 |
| `PlayerManager.cpp` | A | 移动、墙体/工位/边界碰撞、朝向更新、交互目标计算、手持槽 |
| `InputMapper.cpp` | A | 键位表与按键状态，交互键边缘触发 |
| `KitchenScene.cpp` | A | 绘制地图与角色、高亮目标、每帧驱动更新、自适应缩放 |
| `AppDelegate.cpp` `HelloWorldScene.cpp` | C（暂由 A 临时改动） | 程序入口与启动场景。目前 `createScene()` 被临时改成直接进厨房，**C 做菜单时请替换** |

### 6.3 `tests/`

`test_player_manager.cpp` + `stub/cocos2d.h`（只提供 `Vec2` 的替身），
**不需要引擎、不需要窗口**即可运行，详见 `tests/README.md`。

---

## 7. 代码约定（新人必读）

1. **命名空间统一 `overcooked`。** 不要新起别的命名空间。
2. **`StationKind` 只有一份定义**，在 `Interface/Station.h`。地图里引用它，不要另建一份，
   否则两套枚举比较永远不相等。
3. **编号从 1 开始，0 表示「没有」。** 空手 = `kNoItem`，没有目标 = `kNoStation`。
   不要用 `std::optional` 之类的东西表达「空」。
4. **坐标规则**：格子用 `(col, row)`，左上角是 `(0,0)`，col 向右增、row 向下增。
   换成 cocos 像素坐标（原点在左下、Y 轴朝上）要翻转行号：
   ```text
   pixelX = (col + 0.5) * kTileSize
   pixelY = (rows - row - 0.5) * kTileSize
   ```
   不翻转会导致整张地图上下颠倒。
5. **时间单位是秒**，浮点数。加工、订单、关卡统一用 C 推过来的同一份有效经过时间，
   暂停时三者一起停。
6. **同一个物品只有一个编号。** 角色手上和工位上引用的是同一个 `ItemId`，
   不要各存一份副本，否则会出现「手上一个、台面又一个」。
7. **读写分离**：每个模块只管自己的状态。别的模块通过公共入口请求操作、通过只读接口取状态。
8. **编码**：源文件统一 UTF-8（带 BOM），MSVC 已通过 `/utf-8` 编译选项保证一致。
   注释用中文，界面文字暂用英文，等界面文案统一存资源文件后再换中文。
9. 代码风格接近 Google C++ Style：4 空格缩进、`static_cast` 等 C++ 风格转换、适当 `const`。

---

## 8. 分工

| 成员 | 负责模块 | 独立验收点 |
|---|---|---|
| **A** | 角色移动、碰撞、面向工位的交互判定、拾取/放置接口、两张厨房地图、厨房场景 | 角色能在两张地图移动；一次只拿一件；能对工位发起交互；无法操作时给出原因 |
| **B** | 食材状态、切配/加热/装盘工位、加热进度与烧焦、清理丢弃、菜谱判定 | 能从取料到完成菜品；至少一道菜组合两种食材，一道菜依次经过两类工位 |
| **C** | 订单与倒计时、交付匹配与计分、总计时、暂停/重开、关卡选择、结果界面与 HUD | 一局能从菜单开始、交单、结算并重开；暂停后订单和加热计时都不走 |

---

## 9. 协作流程

- **分支**：`main` 稳定版，`develop` 公共集成分支，个人用 `feature/xxx`。
  不要直接往 `main` 提交，不要强推（`git push -f`）。
- **提交**：改完一小块就提交一次，说明写清楚做了什么，例如
  `实现角色斜向移动的速度归一化`。**每次提交都会作为个人贡献的依据。**
- **合并**：在 GitHub 建 Pull Request，目标分支选 `develop`，组员看过再合并。
- **新增源文件**：把路径加进根目录 `CMakeLists.txt` 的 `GAME_SOURCE`，
  否则不参与编译，会报链接错误。

常用命令：

```cmd
git status
git add Classes/ Interface/
git commit -m "说明这次改了什么"
git push
```

---

## 10. 待办

- [ ] B：`ActionResult.h`（操作结果与失败原因，A 和 C 都在等）
- [ ] B：`ItemTypes.h`（物品、餐盘、成菜判定）
- [ ] B：`Recipe.h`（菜谱定义与查询）
- [ ] B：`Station.h` 扩充 `StationState` 与工位操作入口
- [ ] C：`GameSession` / `OrderSystem` / `GameUi` 的实现
- [ ] C：主菜单、关卡选择、暂停与结算界面，替换 `HelloWorldScene` 里的临时入口
- [ ] 全组：美术素材（现在全部是色块）、README 补充、项目文档与类图

---

## 11. 关于 AI 生成代码

按课程要求：**凡使用 AI 生成的代码，须提交相关对话记录，并在项目文档中注明对应文件或模块。**
本项目 A 模块的公共接口（`Ids.h`、`PlayerTypes.h`、`MapDefinition.*`、`PlayerManager.*`、
`InputMapper.*`、`KitchenScene.*`、`tests/`）在 AI 辅助下完成，
相关对话记录与文件清单另行归档并在项目文档中登记。负责该模块的成员能解释其中每一处的设计取舍。

---

## 12. 参考

- 玩法参考：Cooked Over — https://redfeng.itch.io/cooked-over
- 引擎：Cocos2d-x 4.0 — https://github.com/cocos2d/cocos2d-x/releases/tag/cocos2d-x-4.0
- 课程项目说明：《2026 年〈程序设计范式〉期末项目说明》，选题二「限时餐厅」
