# 单元测试说明

`tests/` 里的测试**不需要游戏窗口、不需要引擎**，用 g++ 几十毫秒就能跑完。
`tests/stub/cocos2d.h` 提供了一个只有 `Vec2` 的假引擎头文件，所以编译测试时不会去拉整个 Cocos2d-x。

现在一共 **12 套**（A、B、C 三部分都有）：

| 套件 | 文件 | 测什么 |
|---|---|---|
| player_manager | `test_player_manager.cpp` | 移动、碰撞、交互判定、手持槽、多地图与双人开局、异常输入（80 项） |
| item_manager | `ItemManagerTest.cpp` | 物品创建/删除、切/煎/烤、装盘、餐盘（39 项） |
| recipe | `RecipeTest.cpp` | 7 道菜的成菜判定（31 项） |
| station | `StationManagerTest.cpp` | 工位占用、供应、切/煎/烤、烧焦、丢弃、装盘（206 项） |
| gameplay | `test_gameplay.cpp` | 对局层规则 |
| kitchen_flow | `test_kitchen_flow.cpp` | 4 关全流程模拟（连击计分、烤箱、动态工位绕路） |
| single_cook | `SinglePlayerCookingTest.cpp` | 单人做基础汉堡并交付 |
| food_delivery | `FoodDeliveryTest.cpp` | 7 道菜 + 食物图资源检查 |
| recovery | `CookingRecoveryTest.cpp` | 异常交付、超时、中断、烧焦恢复（6 项） |
| duo | `DuoSessionTest.cpp` | 双人争抢、双人计时、连续交付、暂停恢复、重开、结算（6 项） |
| enhancement | `EnhancementTest.cpp` | 新地图、动态工位、烤箱、新菜谱、连击、双人、关卡校验（58 项） |
| net | `NetTest.cpp` | 联机序列化往返、坏数据、本机回环联机全流程（29 项） |

## 怎么跑（一键）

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

`tools/lan_smoke_test.ps1` 会真的开两个游戏窗口，自动点菜单、输入 IP、选关、按方向键和回车，每一步截图到 `%TEMP%\overcooked_lan_smoke\`。这不是单元测试，需要先编译出 `win32-build\bin\Overcooked\Debug\Overcooked.exe`。
