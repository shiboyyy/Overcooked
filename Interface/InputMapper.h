#pragma once
// =============================================================================
// InputMapper.h  —— 按键翻译官
// 负责人：A
//
// 【它存在的理由】
//   "键盘按下 W" 和 "玩家 1 想往上走" 是两件事。
//   如果直接在场景里读键盘，那么以后要做触屏（作业选做项）时，
//   就得把整个场景改一遍。
//   有了这个类，键盘、触屏、手柄都只是"往同一个入口喂输入"，
//   下游代码一行都不用改 —— 这就是把变化的点和不变的点分开。
//
// 【单次动作 vs 持续输入】
//   移动：按住方向键就一直走。所以只要键没松开，每帧都要产生方向。
//   交互：按一下只算一次。所以只有"刚按下"的那一帧 interactPressed 才是 true。
//         不这么处理的话，玩家按住交互键不放，一秒钟能捡十件东西。
// =============================================================================

#include <cstdint>
#include <set>

#include "cocos2d.h"

#include "Ids.h"
#include "PlayerTypes.h"

namespace overcooked {

// 一名玩家用哪几个键
struct KeyBindings {
    cocos2d::EventKeyboard::KeyCode up = cocos2d::EventKeyboard::KeyCode::KEY_W;
    cocos2d::EventKeyboard::KeyCode down = cocos2d::EventKeyboard::KeyCode::KEY_S;
    cocos2d::EventKeyboard::KeyCode left = cocos2d::EventKeyboard::KeyCode::KEY_A;
    cocos2d::EventKeyboard::KeyCode right = cocos2d::EventKeyboard::KeyCode::KEY_D;
    cocos2d::EventKeyboard::KeyCode interact = cocos2d::EventKeyboard::KeyCode::KEY_SPACE;
};

// 取某个玩家的键位：
//   1 号玩家：W A S D 移动，空格交互
//   2 号玩家：方向键移动，回车交互（选做同屏双人时用）
KeyBindings GetKeyBindings(PlayerId player);

class InputMapper {
public:
    InputMapper() = default;

    // 场景收到键盘事件时，把事件转给这里
    void OnKeyPressed(cocos2d::EventKeyboard::KeyCode code);
    void OnKeyReleased(cocos2d::EventKeyboard::KeyCode code);

    // 清空所有按键状态。
    // 什么时候用：暂停、重开、切到后台、窗口失焦。
    // 不清的话会出现"松手了角色还在走"，因为松开的事件没收到。
    void Reset();

    // 取这一帧的命令。
    // 每帧对每个玩家调用一次；交互键的"刚按下"标记在读取后会被清掉，
    // 保证一次按键只产生一次动作。
    PlayerCommand ConsumeCommand(PlayerId player, std::uint32_t sequence = 0);

    // 只看当前方向，不消耗任何标记（界面显示用，比如画摇杆）
    MoveDir PeekMoveDirection(PlayerId player) const;

private:
    bool IsPressed(cocos2d::EventKeyboard::KeyCode code) const;

    std::set<cocos2d::EventKeyboard::KeyCode> pressed_;      // 正按着的键
    std::set<cocos2d::EventKeyboard::KeyCode> justPressed_;  // 刚按下的键（一次性）
};

}  // namespace overcooked
