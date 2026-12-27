> 历史记录，仅反映当时的开发状态。当前接口见[模块接口说明](../模块接口说明.md)。

# 5.10.4 第一批 · 单人基础汉堡验证

2026-12-20，feature/cooking 14e681f 加本地工位修改。VS 2022 x64，C++17，tests/stub。配套 [联调方案](../archive/Integration-5.10.4.md)。

|地图 1 输入|模拟局内秒数|结果|
|---|---:|---|
|当前地图的内存副本，在空地补三个箱子|21.291|通过|
|临时目录采用 d42ce77 的 MapDefinition.h 和 MapDefinition.cpp，保留当前 A 玩家与 B 烹饪实现|17.509|通过|

两次均验证每种食材恰有一个箱子，角色按格移动，校验交互目标、距离、玩家手持写回。取盘放台、装面包、放肉上炉，40 步各 0.125 秒后取回熟肉装盘。B 验菜通过后测试替身接受零秒生成、30 秒截止的基础单，返回 100 分，清盘一次，手中保留 1 号空盘，原食材 ID 均已删除。

C 仅使用实现 OrderSystem 接口的单笔订单替身。测试程序推进时间、选择操作并累计得分。未运行真实 GameSession、订单实现、快照、键盘或 HUD。当前原始单箱地图仍缺供应配置。四箱分支仅取本地缓存的两个文件，未合并。两条路线固定使用地图 1 布局，改图后需检查路线。

测试通过 StationPlacement 是否声明 providesIngredient 选择地图 1 的路线。仅旧版地图会在内存补箱。四箱版直接读取配置，缺料或重复仍会触发断言。两种版本均无需额外编译宏。

## 复现

在 VS x64 开发者命令提示符中，从仓库根目录运行。每次在独立临时目录生成对象文件，命令返回 0 并输出 PASS 即通过。

~~~cmd
set "R=%CD%"
set "W=%TEMP%\CookingBatch1-%RANDOM%-%RANDOM%"
mkdir "%W%" && pushd "%W%"
cl /nologo /EHsc /std:c++17 /utf-8 /I"%R%\Interface" /I"%R%\tests\stub" "%R%\tests\SinglePlayerCookingTest.cpp" "%R%\Classes\PlayerManager.cpp" "%R%\Classes\MapDefinition.cpp" "%R%\Classes\StationManager.cpp" "%R%\Classes\ItemManager.cpp" "%R%\Classes\Recipe.cpp" /FeCurrent.exe && Current.exe
echo %ERRORLEVEL%
xcopy "%R%\Interface" Interface\ /E /I /Q
xcopy "%R%\Classes" Classes\ /E /I /Q
git -C "%R%" archive -o "%W%\map.zip" d42ce77 Interface/MapDefinition.h Classes/MapDefinition.cpp && tar -xf map.zip
cl /nologo /EHsc /std:c++17 /utf-8 /IInterface /I"%R%\tests\stub" "%R%\tests\SinglePlayerCookingTest.cpp" Classes\PlayerManager.cpp Classes\MapDefinition.cpp Classes\StationManager.cpp Classes\ItemManager.cpp Classes\Recipe.cpp /FeConfigured.exe && Configured.exe
echo %ERRORLEVEL%
popd
~~~

独立回归通过 ItemManager 39、Recipe 31、StationManager 206、PlayerManager 34。尚待 A 确认地图配置来源、C 接入真实订单与会话后按相同断言复验。
