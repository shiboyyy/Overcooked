// =============================================================================
// InputMapper.cpp  —— 按键翻译官的实现
// 负责人：A
// =============================================================================

#include "InputMapper.h"

namespace overcooked {

// -----------------------------------------------------------------------------
// 键位表
//   为什么 1 号用 WASD、2 号用方向键？
//   因为同一台电脑两个人玩时，两套键位不能重叠，否则互相干扰。
// -----------------------------------------------------------------------------
KeyBindings GetKeyBindings(PlayerId player) {
    KeyBindings bindings;
    if (player == 2) {
        bindings.up = cocos2d::EventKeyboard::KeyCode::KEY_UP_ARROW;
        bindings.down = cocos2d::EventKeyboard::KeyCode::KEY_DOWN_ARROW;
        bindings.left = cocos2d::EventKeyboard::KeyCode::KEY_LEFT_ARROW;
        bindings.right = cocos2d::EventKeyboard::KeyCode::KEY_RIGHT_ARROW;
        bindings.interact = cocos2d::EventKeyboard::KeyCode::KEY_ENTER;
    }
    // 其他情况都用默认的 WASD + 空格
    return bindings;
}

// -----------------------------------------------------------------------------
// 键盘事件
// -----------------------------------------------------------------------------
void InputMapper::OnKeyPressed(cocos2d::EventKeyboard::KeyCode code) {
    // set 插入新键时，返回值的 second 为 true。按住不放时的重复事件直接跳过。
    const bool firstPress = pressed_.insert(code).second;
    if (!firstPress) {
        return;
    }
    if (code == GetKeyBindings(1).interact || code == GetKeyBindings(2).interact) {
        justPressed_.insert(code);
    }
}

void InputMapper::OnKeyReleased(cocos2d::EventKeyboard::KeyCode code) {
    // 松开键只停止持续输入。刚才按下的空格仍留在 justPressed_，等下一帧读取。
    pressed_.erase(code);
}

void InputMapper::Reset() {
    pressed_.clear();
    justPressed_.clear();
}

// -----------------------------------------------------------------------------
// 每帧取命令
// -----------------------------------------------------------------------------
PlayerCommand InputMapper::ConsumeCommand(PlayerId player, std::uint32_t sequence) {
    PlayerCommand command;
    command.player = player;
    command.sequence = sequence;
    command.move = PeekMoveDirection(player);

    // erase 返回删除的个数。删到 1 个表示有一次待处理的交互，下一帧就读不到了。
    const auto interactKey = GetKeyBindings(player).interact;
    command.interactPressed = justPressed_.erase(interactKey) == 1;
    return command;
}

MoveDir InputMapper::PeekMoveDirection(PlayerId player) const {
    const KeyBindings bindings = GetKeyBindings(player);

    // 两个相反方向同时按下时，1 - 1 抵消为 0。
    const int axisX = IsPressed(bindings.right) - IsPressed(bindings.left);
    const int axisY = IsPressed(bindings.up) - IsPressed(bindings.down);
    return MoveDirFromAxis(axisX, axisY);
}

bool InputMapper::IsPressed(cocos2d::EventKeyboard::KeyCode code) const {
    return pressed_.find(code) != pressed_.end();
}

}  // namespace overcooked
