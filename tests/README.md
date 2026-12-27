# 测试说明

## 测试清单

[运行脚本](../tools/run_tests.sh) 包含 13 套测试。[引擎替身](stub/cocos2d.h) 提供逻辑测试使用的基础类型，不会启动游戏窗口。

| 套件 | 文件 | 测什么 |
|---|---|---|
| player_manager | `test_player_manager.cpp` | 移动、碰撞、交互判定、手持槽、多地图与双人开局、异常输入 |
| item_manager | `ItemManagerTest.cpp` | 物品创建/删除、切/煎/烤、装盘、餐盘 |
| recipe | `RecipeTest.cpp` | 7 道菜的成菜判定 |
| station | `StationManagerTest.cpp` | 工位占用、供应、切/煎/烤、烧焦、丢弃、装盘 |
| gameplay | `test_gameplay.cpp` | 对局层规则 |
| kitchen_flow | `test_kitchen_flow.cpp` | 4 关全流程模拟（连击计分、烤箱、动态工位绕路） |
| single_cook | `SinglePlayerCookingTest.cpp` | 单人做基础汉堡并交付 |
| food_delivery | `FoodDeliveryTest.cpp` | 7 道菜 + 食物图资源检查 |
| recovery | `CookingRecoveryTest.cpp` | 异常交付、超时、中断、烧焦恢复 |
| duo | `DuoSessionTest.cpp` | 双人争抢、双人计时、连续交付、暂停恢复、重开、结算 |
| enhancement | `EnhancementTest.cpp` | 新地图、动态工位、烤箱、新菜谱、连击、双人、关卡校验 |
| level_editor | `LevelEditorTest.cpp` | 关卡编辑与配置校验 |
| net | `NetTest.cpp` | 联机序列化往返、坏数据、本机回环联机全流程（29 项） |

SinglePlayerCookingTest 和 CookingRecoveryTest 分别使用 SingleOrder 和 OrderDouble 模拟订单。正式对局还需结合 test_gameplay 和 test_kitchen_flow 核对。FoodDeliveryTest 默认未定义 WITH_ORDER_SYSTEM，不能覆盖该宏下的正式订单分支。

## 运行全部测试

在 Windows Git Bash 中准备 MinGW-w64，确保 g++ 支持 C++17。脚本遇到失败会停止，后续套件需要重新运行。

在仓库根目录执行：

```bash
bash tools/run_tests.sh
```

脚本用 g++（默认找 `D:/MinGW/mingw64/bin/g++.exe`，找不到就用 PATH 里的 `g++`），编译选项
`-std=c++17 -I tests/stub -I Interface -I Classes -I Classes/Required`，联机那套额外链接 `-lws2_32`。
每套测试单独编译成一个 `/tmp/oc_test_<名字>.exe` 再运行，全部通过时每行开头都是 `✅`。

## 怎么单跑一套

照 `tools/run_tests.sh` 里对应那一行抄。比如只跑 A 的玩家测试：

```bash
g++ -std=c++17 -Wall -Wextra \
    -I tests/stub -I Interface -I Classes -I Classes/Required \
    tests/test_player_manager.cpp \
    Classes/PlayerManager.cpp Classes/MapDefinition.cpp \
    -o /tmp/test_player_manager.exe
/tmp/test_player_manager.exe
```

全部通过时最后一行是 `===== 失败数: 0 =====`，程序返回码为 0。

联机测试：

```bash
g++ -std=c++17 \
    -I tests/stub -I Interface -I Classes -I Classes/Required \
    tests/NetTest.cpp \
    Classes/PlayerManager.cpp Classes/MapDefinition.cpp Classes/ItemManager.cpp Classes/Recipe.cpp \
    Classes/StationManager.cpp Classes/FoodPresentation.cpp \
    Classes/Required/LevelConfig.cpp Classes/Required/OrderSystem.cpp \
    Classes/Required/Kitchen.cpp Classes/Required/GameSession.cpp \
    Classes/NetProtocol.cpp Classes/NetSocket.cpp Classes/NetSession.cpp \
    -lws2_32 -o /tmp/test_net.exe
/tmp/test_net.exe
```

`NetTest` 会在 `127.0.0.1:27123` 上真的开一个主机和一个客户端连一次（同一个进程里），所以需要 Windows 的 Winsock。

## 界面联机冒烟（不算单元测试）

`tools/lan_smoke_test.ps1` 会先强制关闭已运行的同名游戏进程，再启动两个窗口。执行前请保存进度并退出其他游戏实例。脚本会自动点菜单、输入 IP、选关、按方向键和回车，每一步截图到 `%TEMP%\overcooked_lan_smoke\`。这不是单元测试，需要先编译出 `win32-build\bin\Overcooked\Debug\Overcooked.exe`。


该脚本使用旧目录 win32-build。按本次指南构建时，需先将本地脚本的可执行文件路径指向 out/vs2022-win32 下的新产物，避免误测旧版本。

## 本轮验收结果

基线为 develop 的 089f474 加本地排版与文档调整。Windows 下使用 VS 2022 和 CMake 3.31.8。

| 项目 | 结果 |
|---|---|
| 游戏 Win32 Debug | 全新目录配置、编译和链接成功。出现 LNK4099 调试符号缺失及 LNK4098 默认库冲突警告 |
| 游戏 x64 Debug | 配置成功，编译引擎时报 C2065，见[环境配置指南](../docs/环境配置指南.md) |
| 独立测试 | MSVC x64、C++17、UTF-8，按脚本清单逐套编译运行，13 套退出码均为 0 |
| B 模块 | ItemManager 39/39、Recipe 31/31、StationManager 212/212，另三套通过 |
| 联机 | NetTest 本机回环通过。未验收真实双机和双窗口交互 |
| 资源 | 82 个跟踪文件与构建输出逐一哈希匹配。FoodDelivery 报告检查 13 项视觉资源 |
| 启动 | 新程序窗口创建并响应。窗口截图只显示黑白区域，尚未确认菜单、厨房及图标实际渲染 |

本机未找到 g++，未直接运行 Bash 脚本。测试使用脚本中的 CORE 源文件、各测试入口和 tests/stub，网络套件额外编译 NetProtocol、NetSocket、NetSession 并链接 ws2_32.lib。测试通过不代表已完成图形界面验收。
