> 历史记录，仅反映当时的开发状态。当前接口见[模块接口说明](../模块接口说明.md)。

# 5.10.4 三模块联调方案与验收用例

2026-12-20 · 待 A/B/C 审核 · feature/cooking 14e681f 加工作树工位修改。配套文档 [B 模块接口](../modules/B-食材与烹饪.md)。本阶段只做设计和源码核对。下列测试是验收目标。

## 先解决三个接入问题

|负责人|现状|建议|
|---|---|---|
|A 地图、B 工位|Classes/MapDefinition.cpp 两图各只有一个 C。一个箱子固定一种食材，基础汉堡至少需要两种。|A 确认四箱地图，可参考缓存 d42ce77 的 providesIngredient。地图提供种类，调度层逐箱 SetCrateIngredient。禁止运行时轮换同一箱来绕过缺料。|
|A 输入、C 会话|KitchenScene.cpp 目前自己推进玩家，SubmitInteract 只打日志。GameSession::advance(double) 要推进移动但只接收时间，submit 只在交互时调用。|提议 A 每帧写入命令缓冲，由 C 会话实现通过构造注入读取移动。交互仍走 submit。A/C 约定缓冲寿命、清空点和唯一 PlayerManager 实例，避免改动现有虚接口。|
|A 按键、B 加工、C 调度|PlayerCommand 只有 interactPressed。|提议空手对未切且空闲的蔬菜按键启动，加工中再按取回并取消，完成后按键取回。代价是无法直接取回尚未启动的生菜或番茄，请 A 确认。|

## 最小闭环

1. C 在独立候选对局内校验 LevelConfig。时长、有效期有限且为正。出单时刻有限、在 [0, durationSeconds) 内且有序，同刻保留表序。每个 recipeId 均能 GetRecipe。玩家数不在 LevelConfig 中，先用单人，双人配置来源由 A/C 确认。
2. A 通过 GetMapDefinition 获取本局持续有效的地图并 ResetPlayers。B 使用新 ItemManager 和 StationManager，Initialize 后逐箱配置，核对排期菜品的原料、加工台、装盘台及出餐口。C 调用订单 reset 生成零秒订单。全部成功才切换实例、分配新局号并清零分数。失败保留原局，勿先清空旧实例。
3. A 每位玩家每帧 ConsumeCommand 一次。C 在 Running 下先 advance。非有限或非正 dt 不推进，有效步长取 dt 和剩余时间的较小值。PlayerManager::Update 和 StationManager::Update 各一次，后者取增量秒。OrderSystem::advanceTo 接收累计秒。到终点先转 Finished，拒绝当帧交互。A 不再重复推进移动。
4. A 按固定玩家顺序提交本帧交互，C 在同一线程按提交顺序处理。建议以当前局号、玩家和非零 sequence 去重，切局丢弃旧命令。暂停清除待执行动作与持续输入。GetState、GetTarget 和 CanInteractWith 依次核对玩家、移动后的目标和距离。仅检查相邻无法证明玩家面向工位。
5. 用 GetHeldItem 取临时值，调用下表 B 操作。失败保留手持，A 和 B 的原因分别放进 CommandOutcome.action.playerReason 和 actionReason。仅成功且手持改变时 SetHeldItem，限空手与非空之间转换。期间禁止重入或重置。写回异常立即停交互，记录局号、玩家、工位和前后 ID，勿重试有副作用的操作。

|目标|空手|持物|
|---|---|---|
|箱子|SupplyIngredient|拒绝|
|台面、炉灶|TakeItem|PlaceItem，肉饼自动加热|
|切菜台|按上文规则 StartChopping 或 TakeItem|PlaceItem|
|装盘台|空台 SupplyPlate，有盘 TakeItem|持盘 PlaceItem，持食材 AssembleDish|
|垃圾桶|拒绝|DiscardItem|
|出餐口|拒绝|检查下述交付条件|

## 交付与画面

- C 固定原盘号 plateId，先调用 B 的 CheckServingDish。失败立即返回，不使用旧 dish。成功后调用 tryDeliver(dish, [&items, plateId]() { return items.ClearPlate(plateId); })。
- C 匹配最早生成的同菜有效单，截止时刻即过期。错单或超时不清盘。匹配后同步回调一次，不重入。回调缺失或失败时不完成订单、不计分。清盘成功才标记 Delivered，返回 completedOrder、completedOrderId 和 scoreDelta，会话加分一次，空盘留手。
- 本帧交互结束后取同一份 snapshot 给 A 绘制、C refreshHud。由玩家和工位引用收集物品，沿 PlateView.contents.ingredients 补齐盘内食材，按 ID 去重。界面同时区分 Finished 与 Burnt。GameSnapshot 没有独立进度字段，需确认如何把 GetProgress 的结果提供给画面，避免重复维护计时常量。

## 分批验收

|批次|输入与操作|断言|
|---|---|---|
|1 基础单|四箱测试图，60 秒局，零秒基础单，有效 30 秒，100 分。取盘放台、装面包、上炉 5 秒、取熟肉装盘、取盘交付。|订单完成，分数 100，手持同号空盘，盘内原料从快照消失。|
|2 失败路径|分别测试未成菜、错单、恰到截止、清盘回调返回 false。|清盘调用次数依次 0、0、0、1。均不加分不丢菜，超时单按时过期。|
|2 加工恢复|切菜 2 秒取回，重新放置启动。另测肉饼单步加热 10 秒。|切菜重新计满 3 秒才完成，焦肉无法装盘，丢弃换料后可交付。|
|3 双人|同帧争取同一台面物品，另测两人同时移动并加热 1 秒。|首位取得，第二位见空台，同 ID 只在一人手中，炉灶仅累计 1 秒。|
|3 连续出餐|同刻两张基础单，首次提交后重复同一命令，再装盘交第二单。|按生成次序完成，重复命令不加分，最终只计两单。|
|3 生命周期|暂停 5 秒后恢复，错误地图开局，再合法重开，最后推进到结束并提交。|暂停无进度变化，恢复无滞留动作。错误开局保留原局，重开换局号且无旧引用。结束拒绝操作，tryGetResult 仅 Finished 成功。|

各批记录输入、前后快照、回调次数和实际结果。先做第 1 批，待真实 C 实现可用后再验证订单和场景。替身验证不能替代真实联调。共享协议或组员实现的调整需先协调。
