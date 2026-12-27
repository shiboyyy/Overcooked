# 模块测试

## A 模块 · 玩家与地图

测的是 `PlayerManager` 和 `MapDefinition` 的规则，**不需要游戏窗口、不需要引擎**，
几十毫秒就能跑完。作业的加分项里写了"对有代表性的规则和边界情况提供可运行的单元测试"，
这份就是。

### 为什么能脱离引擎跑

`PlayerTypes.h` 里只用到引擎的 `cocos2d::Vec2`（存坐标）。
`tests/stub/cocos2d.h` 提供了一个只有 `Vec2` 的替身，
所以编译测试时不会去拉整个 Cocos2d-x。

### 运行方式（MinGW / g++）

在本仓库根目录执行：

```bash
g++ -std=c++11 -Wall -Wextra \
    -I tests/stub -I Interface \
    tests/test_player_manager.cpp \
    Classes/PlayerManager.cpp \
    Classes/MapDefinition.cpp \
    -o tests/test_player_manager.exe

./tests/test_player_manager.exe
```

全部通过时最后一行是 `===== 失败数: 0 =====`，程序返回码为 0。

### 覆盖范围

| 规则 | 对应作业要求 |
|---|---|
| 出生点初始化、切换两张地图 | 两张原创地图 |
| 四方向移动、朝向跟着变 | 角色移动 |
| 撞墙、撞地图边界走不过去 | 墙体碰撞 |
| 走到相邻格才能操作工位 | 面向工位的交互判定 |
| 旁边没有工位时目标为空 | 交互判定 |
| 手里有东西时不能再拿第二件 | 一次只拿一件物品 |
| 不存在的玩家 / 空地图等异常输入 | 边界情况 |
| 双人开局两个出生点 | 选做同屏双人 |

## B 模块 · 食材与烹饪

[模块说明](../docs/modules/B-食材与烹饪.md)介绍物品和工位的职责。以下测试使用真实的 B 模块与引擎替身，不需要启动游戏。

| 测试 | 覆盖范围 |
|---|---|
| ItemManagerTest | 编号、加工、装盘限制、清盘与删除 |
| RecipeTest | 配方查询、加工状态、数量和成菜判定 |
| StationManagerTest | 供应与转移、加工计时、异常恢复、装盘和出餐检查 |
| CookingRecoveryTest | 错单、超时、消费失败重试、底层切配中断及烧焦恢复 |
| SinglePlayerCookingTest | 从取料到交付基础汉堡，成功后手持为空 |
| FoodDeliveryTest | 七种配方、整盘消费、中文名称、分值和图标路径 |

在 VS 2022 的 x86 开发人员命令提示符中进入仓库根目录，运行以下命令。每个测试独立编译，输出写入临时目录。以下为交互式 CMD 语法，写入批处理文件时将 `%T` 改为 `%%T`。

~~~bat
set "W=%TEMP%\Overcooked-B-%RANDOM%-%RANDOM%"
mkdir "%W%"
set "CORE=Classes\PlayerManager.cpp Classes\MapDefinition.cpp Classes\ItemManager.cpp Classes\Recipe.cpp Classes\StationManager.cpp Classes\FoodPresentation.cpp"
for %T in (ItemManager Recipe StationManager CookingRecovery SinglePlayerCooking FoodDelivery) do (
    cl /nologo /std:c++17 /EHsc /utf-8 /Itests\stub /IInterface /Fo"%W%\\" /Fe"%W%\%T.exe" tests\%TTest.cpp %CORE% && "%W%\%T.exe"
)
~~~

逐项确认编译成功且没有失败项。请从仓库根目录运行，保留断言，避免定义 `NDEBUG`。出餐测试按实际访问路径检查图片，不代表所有资源均已覆盖。

单人流程和异常恢复使用订单替身。当前分支没有正式订单实现，默认不启用 `WITH_ORDER_SYSTEM`。另有 `DuoSessionTest.cpp` 使用简化对局验证双人争抢、共享计时、暂停和重开，不能替代完整游戏联调。
