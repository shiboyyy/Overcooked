# A 模块单元测试

测的是 `PlayerManager` 和 `MapDefinition` 的规则，**不需要游戏窗口、不需要引擎**，
几十毫秒就能跑完。作业的加分项里写了"对有代表性的规则和边界情况提供可运行的单元测试"，
这份就是。

## 为什么能脱离引擎跑

`PlayerTypes.h` 里只用到引擎的 `cocos2d::Vec2`（存坐标）。
`tests/stub/cocos2d.h` 提供了一个只有 `Vec2` 的替身，
所以编译测试时不会去拉整个 Cocos2d-x。

## 怎么跑（用 MinGW / g++）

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

## 覆盖了哪些规则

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
