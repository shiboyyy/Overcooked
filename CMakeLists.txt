
#/****************************************************************************
# Copyright (c) 2013-2014 cocos2d-x.org
# Copyright (c) 2015-2017 Chukong Technologies Inc.
#
# http://www.cocos2d-x.org
#
# Permission is hereby granted, free of charge, to any person obtaining a copy
# of this software and associated documentation files (the "Software"), to deal
# in the Software without restriction, including without limitation the rights
# to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
# copies of the Software, and to permit persons to whom the Software is
# furnished to do so, subject to the following conditions:
#
# The above copyright notice and this permission notice shall be included in
# all copies or substantial portions of the Software.
#
# THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
# IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
# FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
# AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
# LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
# OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
# THE SOFTWARE.
# ****************************************************************************/

# 设置 CMake 最低版本要求
cmake_minimum_required(VERSION 3.12)

# 设置项目名称
set(APP_NAME Overcooked)

project(${APP_NAME})

# 设置 Xcode 的最低 iOS 系统版本
if(XCODE)
    if(NOT DEFINED CMAKE_XCODE_ATTRIBUTE_IPHONEOS_DEPLOYMENT_TARGET)
        set(CMAKE_XCODE_ATTRIBUTE_IPHONEOS_DEPLOYMENT_TARGET 8.0)
    endif()
endif()

# 配置 Cocos2d-x 游戏引擎
if(NOT DEFINED BUILD_ENGINE_DONE)
    set(COCOS2DX_ROOT_PATH ${CMAKE_CURRENT_SOURCE_DIR}/cocos2d)
    set(CMAKE_MODULE_PATH ${COCOS2DX_ROOT_PATH}/cmake/Modules/)

    include(CocosBuildSet)
    add_subdirectory(
        ${COCOS2DX_ROOT_PATH}/cocos
        ${ENGINE_BINARY_PATH}/cocos/core
    )
endif()

# 初始化源文件和头文件列表
set(GAME_SOURCE)
set(GAME_HEADER)

# 设置游戏资源目录
set(GAME_RES_FOLDER
    "${CMAKE_CURRENT_SOURCE_DIR}/Resources"
)

# 收集 Windows 和 Apple 平台的游戏资源
if(APPLE OR WINDOWS)
    cocos_mark_multi_resources(
        common_res_files
        RES_TO "Resources"
        FOLDERS ${GAME_RES_FOLDER}
    )
endif()

# 自动递归收集 Classes 目录中的所有 cpp 源文件
# 新增源文件时，无需手动修改 CMakeLists.txt
file(GLOB_RECURSE GAME_CPP_FILES CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/Classes/*.cpp"
)

# 自动递归收集游戏头文件
# Classes：各功能模块的实现及内部头文件
# Interface：三个组员共同使用的公共接口
file(GLOB_RECURSE GAME_H_FILES CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/Classes/*.h"
    "${CMAKE_CURRENT_SOURCE_DIR}/Interface/*.h"
)

# 将收集到的文件加入游戏工程
list(APPEND GAME_SOURCE ${GAME_CPP_FILES})
list(APPEND GAME_HEADER ${GAME_H_FILES})

# 根据不同操作系统添加对应的平台文件
if(ANDROID)
    # Android 平台配置
    set(APP_NAME MyGame)

    list(APPEND GAME_SOURCE
        proj.android/app/jni/hellocpp/main.cpp
    )

elseif(LINUX)
    # Linux 平台配置
    list(APPEND GAME_SOURCE
        proj.linux/main.cpp
    )

elseif(WINDOWS)
    # Windows 平台配置
    list(APPEND GAME_HEADER
        proj.win32/main.h
        proj.win32/resource.h
    )

    list(APPEND GAME_SOURCE
        proj.win32/main.cpp
        proj.win32/game.rc
        ${common_res_files}
    )

elseif(APPLE)
    if(IOS)
        # iOS 平台配置
        list(APPEND GAME_HEADER
            proj.ios_mac/ios/AppController.h
            proj.ios_mac/ios/RootViewController.h
        )

        set(APP_UI_RES
            proj.ios_mac/ios/LaunchScreen.storyboard
            proj.ios_mac/ios/LaunchScreenBackground.png
            proj.ios_mac/ios/Images.xcassets
        )

        list(APPEND GAME_SOURCE
            proj.ios_mac/ios/main.m
            proj.ios_mac/ios/AppController.mm
            proj.ios_mac/ios/RootViewController.mm
            proj.ios_mac/ios/Prefix.pch
            ${APP_UI_RES}
        )

    elseif(MACOSX)
        # macOS 平台配置
        set(APP_UI_RES
            proj.ios_mac/mac/Icon.icns
            proj.ios_mac/mac/Info.plist
        )

        list(APPEND GAME_SOURCE
            proj.ios_mac/mac/main.cpp
            proj.ios_mac/mac/Prefix.pch
            ${APP_UI_RES}
        )
    endif()

    list(APPEND GAME_SOURCE ${common_res_files})
endif()

# 汇总游戏工程所需的源文件和头文件
set(all_code_files
    ${GAME_HEADER}
    ${GAME_SOURCE}
)

# 创建游戏程序
# 非 Android 平台生成可执行文件
# Android 平台生成动态链接库
if(NOT ANDROID)
    add_executable(${APP_NAME} ${all_code_files})
else()
    add_library(${APP_NAME} SHARED ${all_code_files})

    add_subdirectory(
        ${COCOS2DX_ROOT_PATH}/cocos/platform/android
        ${ENGINE_BINARY_PATH}/cocos/platform
    )

    target_link_libraries(
        ${APP_NAME}
        -Wl,--whole-archive
        cpp_android_spec
        -Wl,--no-whole-archive
    )
endif()

# 游戏源码和回归测试统一使用 C++17，引擎沿用自己的编译配置。
target_compile_features(${APP_NAME} PRIVATE cxx_std_17)

# 链接 Cocos2d-x 游戏引擎
target_link_libraries(${APP_NAME} cocos2d)

# 局域网联机用到 Winsock（ws2_32），只在 Windows 上需要
if(WIN32)
    target_link_libraries(${APP_NAME} ws2_32)
endif()

# 设置 MSVC 编译器使用 UTF-8 编码
# 避免中文注释和中文字符串出现编码问题
if(MSVC)
    target_compile_options(${APP_NAME} PRIVATE /utf-8)
endif()

# 设置游戏工程的头文件搜索路径
# Classes：功能模块实现
# Interface：公共接口
# audio/include：游戏音频相关接口
target_include_directories(${APP_NAME}
    PRIVATE Classes
    PRIVATE Interface
    PRIVATE ${COCOS2DX_ROOT_PATH}/cocos/audio/include/
)

# 配置游戏程序的基本属性和资源
setup_cocos_app_config(${APP_NAME})

if(APPLE)
    # 设置 Apple 平台的资源属性
    set_target_properties(
        ${APP_NAME}
        PROPERTIES RESOURCE "${APP_UI_RES}"
    )

    if(MACOSX)
        set_xcode_property(
            ${APP_NAME}
            INFOPLIST_FILE
            "${CMAKE_CURRENT_SOURCE_DIR}/proj.ios_mac/mac/Info.plist"
        )

    elseif(IOS)
        set_xcode_property(
            ${APP_NAME}
            INFOPLIST_FILE
            "${CMAKE_CURRENT_SOURCE_DIR}/proj.ios_mac/ios/Info.plist"
        )

        set_xcode_property(
            ${APP_NAME}
            ASSETCATALOG_COMPILER_APPICON_NAME
            "AppIcon"
        )
    endif()

    # 如需进行 Apple 平台代码签名，可设置开发团队编号
    # set_xcode_property(${APP_NAME} DEVELOPMENT_TEAM "GRLXXXX2K9")

elseif(WINDOWS)
    # 将游戏运行所需的 DLL 复制到目标目录
    cocos_copy_target_dll(${APP_NAME})
endif()

# 将游戏资源复制或链接到程序运行目录
if(LINUX OR WINDOWS)
    cocos_get_resource_path(APP_RES_DIR ${APP_NAME})

    cocos_copy_target_res(
        ${APP_NAME}
        LINK_TO ${APP_RES_DIR}
        FOLDERS ${GAME_RES_FOLDER}
    )
endif()
