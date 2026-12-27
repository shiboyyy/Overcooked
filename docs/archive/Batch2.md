> 历史记录，仅反映当时的开发状态。当前接口见[模块接口说明](../模块接口说明.md)。

# 5.10.4 第二批 · 异常交付与加工恢复

2026-12-20，feature/cooking 14e681f 加本地工位修改。独立程序 CookingRecoveryTest.cpp，VS 2022 x64，C++17，6 组通过，退出码 0。

|用例|已验证结果|
|---|---|
|只有面包的盘|B 返回 kDishIncomplete。订单查询与清盘均为 0 次。|
|基础汉堡交生菜单|替身拒绝，未调用清盘，盘内 ID 与手持不变。|
|恰好超时|订单替身累计时间 29.999 秒仍有效，30 秒已过期，未调用清盘。|
|清盘失败重试|首次回调注入 false，订单保持有效，原料仍在，分数为 0。同盘重试实际调用 ClearPlate，累计两次回调、一次成功，得 100 分，原盘留手。|
|切菜中断|第 2 秒取回仍为生料。重放后进度为 0，重新启动后 2.875 秒未完成，3 秒切好。|
|肉饼烧焦|单步 10 秒烧焦，装盘被拒且原盘不变。丢弃后原 ID 消失，重新煎 5 秒可装盘交付。|

使用内存测试地图、真实 PlayerManager、StationManager、ItemManager 与 Recipe。测试程序负责移动与交互调度。订单实现为单笔测试替身，未运行真实 C 会话、订单、UI 或引擎。截止测试直接推进替身的累计时钟。失败回调在清盘前返回 false，未模拟真实物品容器损坏。

## 复现

在 VS x64 开发者命令提示符中进入仓库根目录。若测试文件尚未入库，将下面的 T 改为下载文件的完整路径。

~~~cmd
set "R=%CD%"
set "T=%R%\tests\CookingRecoveryTest.cpp"
set "W=%TEMP%\CookingRecovery-%RANDOM%-%RANDOM%"
mkdir "%W%" && pushd "%W%"
cl /nologo /EHsc /std:c++17 /utf-8 /I"%R%\Interface" /I"%R%\tests\stub" "%T%" "%R%\Classes\PlayerManager.cpp" "%R%\Classes\MapDefinition.cpp" "%R%\Classes\StationManager.cpp" "%R%\Classes\ItemManager.cpp" "%R%\Classes\Recipe.cpp" /FeRecovery.exe && Recovery.exe
echo %ERRORLEVEL%
popd
~~~

本轮复跑 ItemManager 39、Recipe 31、StationManager 206、玩家 34，全部通过。第一批两种地图均通过，模拟耗时分别为 21.291 秒和 17.509 秒。
