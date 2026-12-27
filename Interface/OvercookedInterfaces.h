// 本文件由 C 整理，汇总《overcooked》的必做接口，供联调代码（.cpp）引用。
// 下方按提供者分为 A、B、C 三组。项目公共类型位于 namespace overcooked。
// 各模块的基础头文件只引用直接依赖，避免循环包含。

#pragma once

// A 提供 · 公共编号、玩家输入与角色状态
#include "Ids.h"  // 定义玩家、工位、物品、菜谱、订单、地图、关卡和对局的编号类型。
#include "PlayerTypes.h"  // 定义玩家指令、角色状态和交互目标，供对局处理输入和刷新画面。

// B 负责食材、餐盘、工位与菜谱。
#include "ActionResult.h"  // 定义操作成功或失败的统一结果，以及失败原因。
#include "ItemTypes.h"  // 定义物品状态、盘中食材和成菜判定结果，供画面显示和出餐核对。
#include "Recipe.h"  // 定义菜谱及其查询入口，供判菜和订单栏读取食材与加工要求。
#include "FoodPresentation.h"  // 食材状态名称、图标路径和订单标题。
#include "Station.h"  // 定义工位种类、占用与加工状态。

// C 提供 · 关卡、订单、计分与对局界面
#include "LevelConfig.h"  // 定义地图编号、关卡时长、目标分和出单安排。
#include "OrderTypes.h"  // 定义订单数据、订单状态及操作回执，回执包含交付结果和分数变化。
#include "OrderSystem.h"  // 声明出单、订单计时和交付匹配接口。
#include "GameSnapshot.h"  // 定义供画面读取的对局状态副本和关卡结算结果。
#include "GameSession.h"  // 声明开局、每帧更新、提交玩家操作、暂停、重开和退出等对局入口。
#include "GameUi.h"  // 声明主菜单、选关、订单栏、操作提示、暂停和结算界面的接口。
