# Overcooked · 胡闹厨房

[GitHub 仓库（develop）](https://github.com/shiboyyy/Overcooked/tree/develop) · 程序设计范式课程项目「限时餐厅」

在倒计时结束前，按订单取料、加工、装盘并交付汉堡，争取达到目标分。支持单人、同屏双人和双人局域网联机。游戏仅维护 **Windows Win32（32 位）** 版本。

![双人厨房与订单栏](docs/screenshots/kitchen.png)

## 项目功能

- 玩家与场景支持移动、碰撞、交互目标高亮和动态餐车，内置四张厨房地图。
- 食材、工位和餐盘系统支持切菜、煎肉、烤面包和七种汉堡配方。
- 游戏会话管理订单、倒计时、连击、暂停和结算。右侧栏显示配料、分值和手持物品。
- 关卡编辑器支持选择内置地图、修改出单规则、保存、读取和试玩。

## 开发环境与依赖

下表记录已验证的环境。具体版本用于复现，未注明最低要求的项目不强制锁定补丁版本。

| 项目 | 配置 |
|---|---|
| 操作系统 | Windows 11 24H2，内部版本 26100.3476 |
| IDE | Visual Studio 2022 Community，安装“使用 C++ 的桌面开发” |
| 编译器 | MSVC v143，工具集 14.44.35207，编译器 19.44.35217.0，需安装 x86 编译工具 |
| Windows SDK | 10.0.26100.0，包含 Winsock 开发库 |
| C++ | 游戏目标要求 C++17，见 [CMakeLists.txt](CMakeLists.txt) 的 `cxx_std_17` |
| CMake | 项目声明最低 3.12，VS 2022 生成器需要 [3.21 或以上](https://cmake.org/cmake/help/latest/generator/Visual%20Studio%2017%202022.html)，实测 3.31.8 |
| 游戏引擎 | Cocos2d-x 4.0 完整包，含 Win32 预编译依赖 |
| 其他工具 | Git 用于克隆，Python 3 用于构建时同步资源，实测 3.13.9 |

## 获取项目和配置引擎

在 Windows 命令提示符（CMD）中执行。仓库默认分支为 `main`，课程交付版本在 `develop`。

```bat
git clone https://github.com/shiboyyy/Overcooked.git
cd Overcooked
git switch develop
cmake --version
python --version
```

引擎未随仓库提交。可使用组内已有的完整包，也可从 [Cocos2d-x 4.0 发布页](https://github.com/cocos2d/cocos2d-x/releases/tag/cocos2d-x-4.0) 获取对应版本。将包含 `cocos`、`cmake`、`external` 和 `CMakeLists.txt` 的目录放到项目根目录，命名为 `cocos2d`。

> 只有源码时，按[引擎 4.0 说明](https://github.com/cocos2d/cocos2d-x/blob/cocos2d-x-4.0/README.md)准备依赖。下列命令从项目根目录执行，仅适用于尚无 `cocos2d` 目录且已安装 Python 2.7 和 Windows Python 启动器的情况。旧下载脚本要求 Python 2，游戏构建仍使用 Python 3。使用完整包时跳过此步骤。

```bat
git clone --branch cocos2d-x-4.0 https://github.com/cocos2d/cocos2d-x.git cocos2d
cd cocos2d
py -2.7 download-deps.py
git submodule update --init
cd ..
```

在项目根目录检查下列文件。若找不到文件，先检查目录是否多嵌套了一层或缺少预编译库。

```bat
dir cocos2d\CMakeLists.txt cocos2d\cocos\cocos2d.h
dir cocos2d\cmake\scripts\sync_folder.py cocos2d\external\win32-specific\gles\prebuilt\glew32.lib
```

## 构建与启动

以下命令均从项目根目录执行。每一步成功后再执行下一步。

### 1. 生成 Win32 工程

```bat
cmake -S . -B win32-build -G "Visual Studio 17 2022" -A Win32
```

CMake 在 `win32-build` 中生成 VS 工程。确认输出包含 `Configuring done` 和 `Generating done`。引擎和构建目录均保留在本地，无需提交。

### 2. 编译 Debug 版本

```bat
cmake --build win32-build --config Debug --target Overcooked --parallel 4
```

命令成功退出且输出指向 `win32-build/bin/Overcooked/Debug/Overcooked.exe` 即表示编译完成。

### 3. 启动游戏

在资源管理器中双击上述程序，或在项目根目录运行以下命令。

```bat
win32-build\bin\Overcooked\Debug\Overcooked.exe
```

引擎按程序所在目录查找资源，无需特定工作目录。请保留 EXE 同级的 `Resources\` 和全部 DLL。首次启动不需要自定义关卡存档。

### 常见问题

- **找不到生成器或编译工具**　检查 VS 2022 的 C++ 工作负载、MSVC v143、Windows SDK 和 CMake 版本。
- **资源同步失败**　用 `where python` 查找 Python 3，在配置命令末尾追加 `"-DPYTHON_COMMAND=实际的python.exe完整路径"`，再重新编译。
- **缺图或缺少 DLL**　确认输出目录含 `Resources\food`、`Resources\icons`、`Resources\ui`、`glew32.dll` 和 `zlib1.dll`。检查引擎依赖后重新编译，避免只复制 EXE。
- **缺少调试运行库**　若提示缺少 `MSVCP140D.dll`、`VCRUNTIME140D.dll` 或 `ucrtbased.dll`，在 Visual Studio Installer 中检查 C++ 工具和 SDK。Debug 版本用于开发环境。

## 游戏操作

用鼠标点击“开始游戏”，在“选择厨房”中选择“单人游戏”或“双人同屏”，再点击关卡。单人只控制玩家一，双人各用一组按键，游戏中无需切换角色。

| 操作 | 玩家一 | 玩家二 | 说明 |
|---|---|---|---|
| 移动 | W、A、S、D | ↑、←、↓、→ | 按住移动，可斜走 |
| 拾取、放置、加工 | 空格 | 回车 | 靠近工位，确认高亮目标后按一次 |
| 取盘、装盘、出餐 | 空格 | 回车 | 根据手持物品和目标自动选择动作，长按不连发 |

### 做一份基础汉堡

1. 空手在肉饼箱取料，放到炉灶上自动煎。第 5 秒煎熟，从放入算起第 10 秒烧焦。
2. 空手到空的装盘台取新盘。台面已有餐盘时会取回原盘。
3. 端盘在面包胚箱交互，再到炉灶把熟肉饼装进盘里。也可以先把盘放到装盘台或普通台面，再逐件加入食材。
4. 有有效的基础汉堡订单时，端盘到出餐口交付。成功后计分并收走整盘，玩家空手。错单或超时不消耗菜品。

其他配方中，生菜和番茄放到砧板后自动切 3 秒，芝士可以直接装盘。烤面包用烤箱，4 秒烤好，9 秒烤焦。加工中不能取走，烧焦后可拿到垃圾桶丢弃。

30 秒内连续成功出餐有额外奖励。点击右侧“暂停”可继续或重开。倒计时归零或全部计划订单结束时结算。

### 局域网与编辑器

- **局域网联机**　两台 Windows 电脑使用同一版本并连接可信局域网。房主创建房间，客机加入并输入房主 IPv4，按回车连接。房主选关后控制玩家一，客机控制玩家二。使用 TCP 端口 `27420`，本机双开可用 `127.0.0.1`。
- **关卡编辑器**　在主菜单进入，选择地图并调整时间、目标分及订单。可保存到 `custom-kitchen.oc`、读取或试玩。当前正式关卡未开放外带打包。

## 目录与项目文档

| 路径 | 内容 |
|---|---|
| [Classes](Classes/) · [Interface](Interface/) | 游戏实现与公共接口 |
| [Classes/Required](Classes/Required/) | 订单、会话、界面和关卡编辑器 |
| [proj.win32](proj.win32/) | Windows 入口、资源脚本和程序图标 |
| [Resources](Resources/) | 游戏图片与界面资源 |
| [tests](tests/) · [tools](tools/) | 测试、引擎替身与辅助脚本 |
| [docs](docs/) | 项目说明、模块文档与截图 |

[环境配置指南](docs/环境配置指南.md) · [项目功能说明](docs/项目功能说明.md) · [模块接口说明](docs/模块接口说明.md) · [开发与版本管理规范](docs/开发与版本管理规范.md)

部分旧说明使用其他构建目录。复现本版本请以本页的 `win32-build` 命令为准。

| 成员 | 分工与详细说明 |
|---|---|
| A 汪舒琪 | [玩家、地图、输入、场景与联机](docs/modules/A-玩家与地图.md)，参与新关卡、连击和界面优化 |
| B 石帛雨 | [食材、工位、餐盘、菜谱与出餐](docs/modules/B-食材与烹饪.md) |
| C 杨宁 | [订单、计分、游戏会话、UI 与关卡编辑](docs/modules/C-订单与游戏会话.md) |

可选测试需要 Windows Git Bash 和支持 C++17 的 MinGW-w64。在根目录运行 `bash tools/run_tests.sh` 执行 13 套测试，详见[测试说明](tests/README.md)。

## 素材与辅助说明

- 玩法参考 [Cooked Over](https://redfeng.itch.io/cooked-over)。[Twemoji](https://github.com/jdecked/twemoji) 图形版权归 Twitter, Inc. 和其他贡献者所有，按 [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/) 使用。项目直接使用其图标，并通过 `tools/make_food_icons.py` 合成或处理了 6 张食物图片。
- 其余 13 张食物图由 B 成员提供。界面贴图由项目组使用 `tools/make_ui_assets.py` 生成。
- Claude 辅助了联机、玩法扩展、界面与规则调整、测试和文档工作。Codex 辅助了 B 模块排版、构建配置清理、测试核对和文档整理。AI 对话记录按课程要求单独提交。
