# Overcooked · 胡闹厨房

Cocos2d-x 4.0 + C++ 实现的俯视角限时厨房游戏，程序设计范式期末小组项目（选题二「限时餐厅」）。
两位厨师在一间小厨房里分工：拿菜、切菜、煎肉、烤面包、装盘、出餐，在倒计时结束前攒够目标分。支持**单人**、**同屏双人**和**局域网联机**。

![厨房画面](docs/screenshots/kitchen.png)

## 快速开始

Windows 下安装 Visual Studio 2022 的 C++ 桌面开发工作负载、Windows SDK、CMake 和 Python 3。将完整的 Cocos2d-x 4.0 引擎放在项目根目录的 cocos2d 文件夹中。克隆仓库后需单独准备引擎。

在项目根目录使用 PowerShell。当前引擎已验证的游戏目标平台为 Win32，详见[环境配置指南](docs/环境配置指南.md)。

~~~powershell
$python = (Get-Command python.exe).Source
cmake -S . -B out/vs2022-win32 -G "Visual Studio 17 2022" -A Win32 "-DPYTHON_COMMAND=$python"
cmake --build out/vs2022-win32 --config Debug --target Overcooked --parallel 4
.\out\vs2022-win32\bin\Overcooked\Debug\Overcooked.exe
~~~

~~~

## 玩法速览

1. 在**取料箱**拿食材：面包胚、生菜、番茄、肉饼、芝士。
2. 加工：
   - **砧板**：生菜、番茄放上去自动切，3 秒切好（切好的才能装盘）；切的过程中拿不走，要等它切完。
   - **炉灶**：肉饼放上去自动煎，5 秒煎熟；一直不管它，从下锅算起 10 秒会烧焦（烧焦的只能扔）。
   - **烤箱**：面包胚放上去自动烤，4 秒烤香；从放进去算起 9 秒烤焦。
   - **芝士**不用加工，拿出来就能直接装盘。
3. **装盘**：空手对着**装盘台**按交互就能领一个空盘（装盘台是不限量的盘子堆，台上有盘子也能再领）。手里拿着做好的食材，对着装盘台或者放着盘子的普通台面按交互，就把食材装进盘里；装齐一道菜要的所有配料就成菜了。
4. 也可以**端着盘子直接装**：手里端着盘子，对着切菜台、炉灶、烤箱、普通台面上做好的食材按交互，食材直接装进手里的盘子；对着取料箱按交互，直接把这种食材取进盘子（芝士这类不用加工的一下就装进去）。还在切 / 煎 / 烤的东西装不了，会提示「还在加工」。
5. 装好的菜拿到**出餐口**按交互交付：和当前某张订单对得上就得分，盘子和食材一起被收走（手变空）；对不上、没做完或者订单超时都不收。
6. 订单在右侧栏：每单写着菜名、几分、还剩多少秒（从出单开始倒计时），下面列着要哪些食材。时间到了没交就作废。
7. **连续出餐奖励**：30 秒内连着交单，从第 2 单起额外加分（第 2 连 +5、第 3 连 +10、第 4 连 +15、第 5 连起 +20）。
8. 倒计时最后 10 秒数字会变红提醒；倒计时归零、**或者订单已经全部交完 / 全部过期**，本局立刻结束并弹出结算：达到目标分是「达成目标！」，可以点「再来一局」或「选择关卡」。如果稍后还有一张计划订单，暂时空栏时会继续计时。
9. 按右侧栏底部的「暂停」按钮可以暂停（「继续游戏」/「重新开始本局」/「选择关卡」）。

想扔东西：拿着东西对着**垃圾桶**按交互。

## 操作方式

### 键位

| 玩家 | 移动 | 交互（拿 / 放 / 切 / 装盘 / 出餐） |
|---|---|---|
| 1 号（蓝色） | `W` `A` `S` `D` | `空格` |
| 2 号（橙色） | `↑` `↓` `←` `→` | `回车` |

- 交互是「按一下算一次」，按住不会连发。
- 移动是按住一直走；斜着走速度不会变快。
- 单人和同屏双人都是这两个键位；同屏双人在选关界面点「双人同屏」切换。
- 屏幕左下角还有一行状态提示（键位、所在格子、目标工位、手里拿着什么）；右侧栏分别用「1P」「2P」两行显示手里拿着什么。

### 主菜单

| 按钮 | 作用 |
|---|---|
| `开始游戏`（橙色大按钮） | 进选关界面（再选单人 / 同屏双人） |
| `局域网联机`（青色按钮） | 进局域网联机菜单（创建房间 / 加入房间） |
| `关卡编辑器` | 选择内置地图并编辑出单规则，可保存、读档与试玩 |
| `退出游戏`（灰色按钮） | 退出游戏 |

### 选关界面

- 标题「选择厨房」；上面的「单人游戏」/「双人同屏」两个按钮切换模式（选中的那个亮、另一个变暗），中间的金色小标签同步显示该模式的按键。
- 4 张关卡卡片：关卡名、「时长 ｜ 目标 N 分 ｜ 地图号」、本关会出现的菜的图标和名字（一行排不下就不显示后面的了）。
- 鼠标移到卡片上卡片会高亮；点卡片开局；底部「返回」回主菜单。

### 局域网联机（两个人两台电脑）

1. 两台 Windows 电脑连接**同一个局域网**，运行同一构建版本（联机协议 2）。
2. 两台都打开游戏，主菜单点「局域网联机」：
   - **主机**点「创建房间（你是 1 号玩家）」，屏幕会显示本机 IP 和端口 `27420`；
   - **客户端**点「加入房间（你是 2 号玩家）」，用键盘把默认的 `127.0.0.1` 改成主机的 IP（数字键输入数字、`.` 输入点、`Backspace` 删除、`Enter` 或点「连接」连接）。
3. 客户端显示「已连接！等待房主选择厨房…」；主机会自动进入选关界面，主机点一张关卡卡片，两边同时进厨房（固定 2 人）。
4. 主机控 1 号（`WASD` + `空格`），客户端控 2 号（`方向键` + `回车`）。
5. **一台电脑自己试**：开两个游戏窗口，一个当主机（创建房间），另一个点「加入房间」后直接点「连接」（`127.0.0.1` 就是本机）。

联机使用 Windows TCP，仅限可信局域网。支持一台主机和一台客户端，断线后需重新加入。

## 目录结构

| 路径 | 内容 |
|---|---|
| [Interface](Interface/) | 公共类型、接口和跨模块约定 |
| [Classes](Classes/) | 场景、地图、玩家、烹饪和网络实现 |
| [Classes/Required](Classes/Required/) | 对局、订单、UI、关卡配置与编辑器 |
| [Resources](Resources/) | 食物、界面和工位图标等运行资源 |
| [tests](tests/) | 逻辑测试与引擎替身 |
| [tools](tools/) | 测试、界面检查与素材生成脚本 |
| [docs](docs/) | 使用指南、模块说明、截图和历史记录 |
| [CMakeLists.txt](CMakeLists.txt) | CMake 构建入口 |

## 成员分工

| 成员 | 负责 | 对应文档 |
|---|---|---|
| **A 汪舒琪** | 角色移动 / 碰撞 / 交互判定、输入、地图与厨房场景；最终优化：联机、同屏双人、新地图/关卡、动态工位、连击、图标、测试 | [模块说明](docs/modules/A-玩家与地图.md) |
| **B shiboyu** | 食材、加工工位、菜谱、餐盘与出餐消耗、食物图标 | [模块说明](docs/modules/B-食材与烹饪.md) |
| **C YangNing** | 订单与计分、关卡流程、游戏界面、关卡规则编辑、Windows 联机联调 | [模块说明](docs/modules/C-订单与游戏会话.md) |

## 测试与验收

在 Windows Git Bash 中准备支持 C++17 的 MinGW-w64，进入项目根目录后执行以下命令。

~~~bash
bash tools/run_tests.sh
~~~

脚本包含 13 套测试。游戏窗口、资源同步与真实双机体验需要单独验收。测试范围和已有结果见[测试说明](tests/README.md)。

## 文档导航

- [环境配置与常见问题](docs/环境配置指南.md)
- [关卡、食材、菜谱和计分](docs/项目功能说明.md)
- [模块调用和联机协议](docs/模块接口说明.md)
- [开发与版本管理规范](docs/开发与版本管理规范.md)
- [历史开发记录](docs/archive/)

## 素材来源与署名

- **`Resources/icons/` 的 29 个界面 / 工位图标**：来自 **Twemoji**（Twitter/X 开源、现由社区维护的 Emoji 图标集，<https://github.com/jdecked/twemoji>），许可 **CC-BY 4.0**（<https://creativecommons.org/licenses/by/4.0/>）。我们下载了 72×72 的 PNG 并原样使用（图形版权归 Twemoji 项目与 Twitter/X 所有，署名见下）。
- **`Resources/food/` 的 19 张食材 / 菜品图**：
  - 其中 13 张（`basic_burger`、`bun`、`burnt_patty`、`chopped_lettuce`、`chopped_tomato`、`cooked_patty`、`deluxe_burger`、`lettuce`、`lettuce_burger`、`patty`、`plate`、`tomato`、`tomato_burger`）是 B（shiboyu）在 `feature/cooking` 里加的；
  - 另外 6 张（`cheese`、`toasted_bun`、`burnt_bun`、`cheese_burger`、`toasted_burger`、`toasted_deluxe`）是用 `tools/make_food_icons.py` 把 Twemoji 原图合成出来的 192×192 PNG。
- **`Resources/ui/` 的 33 张界面贴图**（主菜单 / 选关背景、九宫格按钮与面板、弹窗、关卡卡片、侧栏底板、9 种工位底座、地板与墙、进度条、光晕 / 高亮 / 光环 / 影子）：本项目**原创**，由 `tools/make_ui_assets.py` 用 Python PIL 现画（圆角矩形、渐变、高光都是脚本里的几何图形），不来自任何第三方素材；`python tools/make_ui_assets.py` 可以整套重新生成。正版《胡闹厨房》的图片、图标、字体一概没有使用。
- **怎么换图、怎么改图标、新菜怎么配图**：见 `docs/archive/Enhancement.md` 8.3（找图 → 放哪个目录 → 改哪几处代码 → 重新编译 / 重跑脚本）；这一轮的新界面、新贴图和规则修正见 [`docs/archive/Polish-Log.md`](docs/archive/Polish-Log.md)。

**署名**：

> Graphics from Twemoji (<https://github.com/jdecked/twemoji>), licensed under CC-BY 4.0 (<https://creativecommons.org/licenses/by/4.0/>). Twemoji graphics are copyright Twitter, Inc and other contributors.

## AI 辅助说明

本项目在开发中使用了 AI 编程助手（Claude）辅助编写和修改代码。

- 最终优化阶段（联机、同屏双人、新地图/关卡、烤箱与芝士、动态餐车、连击奖励、图标、测试、文档）由 AI 辅助完成，涉及的文件就是 `docs/archive/Enhancement.md` 第 9 节列出的新增与修改文件。
- 界面美化、全中文化与规则修正（记录见 `docs/archive/Polish-Log.md`）同样由 AI 辅助完成：`Resources/ui/` 贴图与 `tools/make_ui_assets.py`、`Classes/Required/GameUi.cpp` 重写、`Classes/KitchenScene.cpp` 重做，以及 `StationManager` / `Kitchen` / `OrderSystem` / `GameSession` 里的规则修正。
- AI 对话记录按要求随作业单独提交。
- Codex 辅助完成了 B 模块排版、测试核对和项目文档整理。

## 参考

- 玩法参考：Cooked Over — <https://redfeng.itch.io/cooked-over>
- 引擎：Cocos2d-x 4.0 — <https://github.com/cocos2d/cocos2d-x/releases/tag/cocos2d-x-4.0>
- 图标：Twemoji — <https://github.com/jdecked/twemoji>（CC-BY 4.0）
