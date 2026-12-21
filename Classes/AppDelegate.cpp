/****************************************************************************
 Copyright (c) 2017-2018 Xiamen Yaji Software Co., Ltd.
 
 http://www.cocos2d-x.org
 
 Permission is hereby granted, free of charge, to any person obtaining a copy
 of this software and associated documentation files (the "Software"), to deal
 in the Software without restriction, including without limitation the rights
 to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 copies of the Software, and to permit persons to whom the Software is
 furnished to do so, subject to the following conditions:
 
 The above copyright notice and this permission notice shall be included in
 all copies or substantial portions of the Software.
 
 THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
 THE SOFTWARE.
 ****************************************************************************/

#include "AppDelegate.h"
#include "GameUi.h"

// #define USE_AUDIO_ENGINE 1

#if USE_AUDIO_ENGINE
#include "audio/include/AudioEngine.h"
using namespace cocos2d::experimental;
#endif

USING_NS_CC;

static const cocos2d::Size designResolutionSize(960, 640);
static const cocos2d::Size mediumResolutionSize(1024, 768);
static const cocos2d::Size largeResolutionSize(2048, 1536);

AppDelegate::AppDelegate() = default;

AppDelegate::~AppDelegate() 
{
#if USE_AUDIO_ENGINE
    AudioEngine::end();
#endif
}

// if you want a different context, modify the value of glContextAttrs
// it will affect all platforms
void AppDelegate::initGLContextAttrs()
{
    // set OpenGL context attributes: red,green,blue,alpha,depth,stencil,multisamplesCount
    GLContextAttrs glContextAttrs = {8, 8, 8, 8, 24, 8, 0};

    GLView::setGLContextAttrs(glContextAttrs);
}

// if you want to use the package manager to install more packages,  
// don't modify or remove this function
static int register_all_packages()
{
    return 0; //flag for packages manager
}

bool AppDelegate::applicationDidFinishLaunching() {
    // initialize director
    auto director = Director::getInstance();
    auto glview = director->getOpenGLView();
    if(!glview) {
#if (CC_TARGET_PLATFORM == CC_PLATFORM_WIN32) || (CC_TARGET_PLATFORM == CC_PLATFORM_MAC) || (CC_TARGET_PLATFORM == CC_PLATFORM_LINUX)
        // 窗口允许拉伸和最大化，画面仍按设计分辨率等比缩放。
        glview = GLViewImpl::createWithRect("Overcooked",
            cocos2d::Rect(0, 0, designResolutionSize.width, designResolutionSize.height),
            1.0f, true);
#else
        glview = GLViewImpl::create("Overcooked");
#endif
        if (!glview) {
            return false;
        }
        director->setOpenGLView(glview);
    }

    director->setDisplayStats(false);

    // set FPS. the default value is 1.0/60 if you don't call this
    director->setAnimationInterval(1.0f / 60);

    // Set the design resolution
    glview->setDesignResolutionSize(designResolutionSize.width, designResolutionSize.height, ResolutionPolicy::SHOW_ALL);
    // 按窗口高度选资源档位，宽高用同一个缩放比例。
    const float height = glview->getFrameSize().height;
    auto resources = designResolutionSize;
    if (height > mediumResolutionSize.height) {
        resources = largeResolutionSize;
    } else if (height > designResolutionSize.height) {
        resources = mediumResolutionSize;
    }
    director->setContentScaleFactor(MIN(resources.height / designResolutionSize.height,
                                       resources.width / designResolutionSize.width));

    register_all_packages();

    auto* scene = overcooked::CreateMainMenuScene();
    if (!scene) {
        return false;
    }
    director->runWithScene(scene);
#if CC_TARGET_PLATFORM == CC_PLATFORM_WIN32
    // Windows 启动时直接用最大的窗口，仍可通过平台标题栏还原到可拖拽大小。
    glfwMaximizeWindow(static_cast<GLViewImpl*>(glview)->getWindow());
#endif

    return true;
}

// This function will be called when the app is inactive. Note, when receiving a phone call it is invoked.
void AppDelegate::applicationDidEnterBackground() {
    // 先让场景暂停对局和清空按键，再停画面。回到前台后由玩家决定何时继续。
    Director::getInstance()->getEventDispatcher()->dispatchCustomEvent("overcooked.background");
    Director::getInstance()->stopAnimation();

#if USE_AUDIO_ENGINE
    AudioEngine::pauseAll();
#endif
}

// this function will be called when the app is active again
void AppDelegate::applicationWillEnterForeground() {
    Director::getInstance()->startAnimation();

#if USE_AUDIO_ENGINE
    AudioEngine::resumeAll();
#endif
}
