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
    // 记录"正按着"
    pressed_.insert(code);

    // 记录"刚按下"。只有第一次按下时才是新的。
    // 系统会自动把"按住不放"重复发事件，用 set 天然去重。
    justPressed_.insert(code);
}

void InputMapper::OnKeyReleased(cocos2d::EventKeyboard::KeyCode code) {
    pressed_.erase(code);
    justPressed_.erase(code);  // 松手就不再算"刚按下"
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

    // 交互：只有"刚按下"的那一帧算一次，读完立刻清掉标记
    const KeyBindings bindings = GetKeyBindings(player);
    if (justPressed_.find(bindings.interact) != justPressed_.end()) {
        command.interactPressed = true;
        justPressed_.erase(bindings.interact);  // 一次按键 = 一次动作
    }
    return command;
}

MoveDir InputMapper::PeekMoveDirection(PlayerId player) const {
    const KeyBindings bindings = GetKeyBindings(player);

    int axisX = 0;
    int axisY = 0;
    if (IsPressed(bindings.left)) {
        --axisX;
    }
    if (IsPressed(bindings.right)) {
        ++axisX;
    }
    if (IsPressed(bindings.down)) {
        --axisY;
    }
    if (IsPressed(bindings.up)) {
        ++axisY;
    }

    // 同时按下左右（或上下）时互相抵消，结果为 0，角色停住不动
    return MoveDirFromAxis(axisX, axisY);
}

bool InputMapper::IsPressed(cocos2d::EventKeyboard::KeyCode code) const {
    return pressed_.find(code) != pressed_.end();
}

}  // namespace overcooked
