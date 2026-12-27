# Overcooked · B 模块：食材与烹饪

程序设计范式课程项目「限时餐厅」 · 负责人：石帛雨

`feature/cooking` 用于开发和验证食材、工位、餐盘、菜谱与出餐逻辑。需要运行完整游戏时，请使用 [main 分支](https://github.com/shiboyyy/Overcooked/tree/main)。

**本分支的窗口直接进入厨房调试场景。** 可以用 WASD 移动、靠近工位查看高亮、按空格触发交互检查。场景尚未接入完整的烹饪、订单和计分流程。验证 B 模块请优先运行下方测试。

## 模块功能

| 组件 | 职责 |
|---|---|
| [ItemManager](Interface/ItemManager.h) | 管理食材、餐盘、物品编号和盘内引用 |
| [StationManager](Interface/StationManager.h) | 处理取料、放置、切配、煎烤、烧焦、装盘及出餐检查 |
| [Recipe](Interface/Recipe.h) | 定义七种汉堡配方，校验配料和加工状态，消费已交付的整盘菜 |
| [FoodPresentation](Interface/FoodPresentation.h) | 为食材和菜品提供中文名称、图标及带分值的订单标题 |

`ClearPlate` 清除盘内食材并保留餐盘。订单匹配成功时调用 `ConsumeServedDish`，删除餐盘和食材，将手持编号置为 `kNoItem`。具体调用顺序见 [B 模块说明](docs/modules/B-食材与烹饪.md)。

## 快速验证烹饪逻辑

安装 Visual Studio 2022 的“使用 C++ 的桌面开发”工作负载，包含 MSVC v143、x86 编译工具和 Windows SDK。打开 **x86 Native Tools Command Prompt for VS 2022**，使用 Git 获取本分支。

```bat
git clone --branch feature/cooking --single-branch https://github.com/shiboyyy/Overcooked.git Overcooked-cooking
cd Overcooked-cooking
```

已有本分支工作区时，直接进入项目根目录。以下命令在临时目录编译单人基础汉堡流程测试，使用 C++17 和 [引擎替身](tests/stub/cocos2d.h)，无需安装 Cocos2d-x。

```bat
set "W=%TEMP%\Cooking-%RANDOM%-%RANDOM%"
mkdir "%W%"
cl /nologo /std:c++17 /EHsc /utf-8 /Itests\stub /IInterface /Fo"%W%\\" /Fe"%W%\SinglePlayerCooking.exe" tests\SinglePlayerCookingTest.cpp Classes\PlayerManager.cpp Classes\MapDefinition.cpp Classes\ItemManager.cpp Classes\Recipe.cpp Classes\StationManager.cpp Classes\FoodPresentation.cpp
"%W%\SinglePlayerCooking.exe"
```

成功时输出 `PASS`，其中 `clears=1` 表示消费一次，`hand=0` 表示交付后空手。分数来自测试用的单笔订单替身。

[测试说明](tests/README.md)提供全部六套 B 模块测试的执行命令。请在项目根目录运行，确保出餐测试能读取 [Resources/food](Resources/food/) 中的图片，并保留断言。

## 可选：构建 Windows 调试场景

使用 Visual Studio 2022、CMake 3.21 或以上、Python 3 和 Cocos2d-x 4.0 完整包。唯一维护的游戏目标为 Win32。将引擎放在项目根目录的 `cocos2d/` 下，确认包含 `CMakeLists.txt`、`cocos/`、`cmake/` 以及带 Win32 预编译库的 `external/`。

在项目根目录依次执行以下命令。

```bat
cmake -S . -B win32-build -G "Visual Studio 17 2022" -A Win32
cmake --build win32-build --config Debug --target Overcooked --parallel 4
win32-build\bin\Overcooked\Debug\Overcooked.exe
```

运行时保留程序同目录的 DLL 和 `Resources`。本地引擎及构建目录不提交到 Git。

## 目录与依赖

- [Interface](Interface/) 和 [Classes](Classes/) 分别存放公共声明和实现。B 模块使用 A 提供的地图与玩家接口，出餐流程依赖 C 的订单约定。
- [proj.win32](proj.win32/) 包含 Windows 入口和程序图标。[HelloWorldScene](Classes/HelloWorldScene.cpp) 创建厨房场景，并在初始化失败时提供备用画面。
- [Resources](Resources/) 存放运行资源。[tests](tests/) 包含逻辑测试和模拟依赖。

玩法参考 [Cooked Over](https://redfeng.itch.io/cooked-over)。引擎使用 [Cocos2d-x 4.0](https://github.com/cocos2d/cocos2d-x/releases/tag/cocos2d-x-4.0)。部分食物图标基于 [Twemoji](https://github.com/jdecked/twemoji) 合成或调整，原图版权归 Twitter, Inc. 和其他贡献者所有，采用 [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/) 许可。
