// 测试用替身：只提供 PlayerManager 用到的 Vec2，不需要真的引擎
#pragma once
namespace cocos2d {
struct Vec2 {
    float x = 0.0f; float y = 0.0f;
    Vec2() = default;
    Vec2(float a, float b) : x(a), y(b) {}
};
}
