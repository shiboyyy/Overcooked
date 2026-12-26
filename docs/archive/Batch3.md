> 历史记录，仅反映当时的开发状态。当前接口见[模块接口说明](../模块接口说明.md)。

# 5.10.4 第三批 · 双人交互和对局生命周期

2026-12-20，feature/cooking 14e681f 加本地工位修改。VS 2022 x64，C++17，tests/stub。独立程序 tests/DuoSessionTest.cpp 六组通过，退出码 0。

## 验证结果

|用例|实测断言|
|---|---|
|同帧争抢|交换两位玩家提交顺序分别验证。先取者持有原物品，后取者收到 kStationEmpty，台面已空。|
|双人移动与计时|两人同时移动，8 个 0.125 秒步长后炉灶只累计 1 秒。4.875 秒仍生，5 秒煎熟。|
|连续交付|同刻生成两张基础单。首单得 100 分，原盘装好第二份后重放旧序号，原料不变。新序号完成第二单，累计清盘两次、200 分。|
|暂停恢复|暂停期间输入移动、提交交互并推进 5 秒。时间、分数、菜品、位置均保持。恢复后加工从 2 秒推进至 3 秒，新命令可交付。|
|开局失败和重开|重复工位 ID 导致候选初始化失败，旧局分数、手持、炉灶计时保留。合法重开换局号，玩家和炉灶无旧引用，物品号复用时旧局指令被拒，新局可复用序号。|
|结算|运行中读取结果失败并保留输出值。超大步长截断至 60 秒，结束后拒绝交付，保留盘内食材，能读取结算结果。|

## 适用范围

真实调用 A 的 PlayerManager 和 B 的 StationManager、ItemManager、Recipe。使用内存地图，争抢按游戏线程先后执行。部分用例直接布置食材和工位以隔离待测行为。第一批覆盖完整制作路径。

Round 和 Fixture 是测试内的简化调度和订单逻辑。去重键为本局内玩家与非零序号，测试队列另带局号。暂停期丢弃当帧输入，恢复后没有模拟键盘缓存。重开使用独立候选实例。以上均为待 C 验证的设计约定。未运行真实 GameSession、OrderSystem、场景、键盘、快照或 HUD，不能据此确认正式游戏已具备防重放、暂停或重开功能。

## 复现

在仓库根目录打开 VS x64 开发者命令提示符。

~~~cmd
set "R=%CD%"
set "W=%TEMP%\DuoTest-%RANDOM%-%RANDOM%"
mkdir "%W%" && pushd "%W%"
cl /nologo /EHsc /std:c++17 /utf-8 /I"%R%\Interface" /I"%R%\tests\stub" "%R%\tests\DuoSessionTest.cpp" "%R%\Classes\PlayerManager.cpp" "%R%\Classes\MapDefinition.cpp" "%R%\Classes\StationManager.cpp" "%R%\Classes\ItemManager.cpp" "%R%\Classes\Recipe.cpp" /FeDuo.exe && Duo.exe
echo %ERRORLEVEL%
popd
~~~

本轮回归通过 ItemManager 39、Recipe 31、StationManager 206、玩家 34、第一批两种地图和第二批六组。后续需确认四箱地图版本、唯一帧调度入口和命令局号来源，待 C 提供真实实现后复验。未执行分支同步。
