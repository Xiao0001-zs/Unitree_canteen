/**
 * =============================================================
 * R1 手臂动作列表查询工具
 * 用途：打印机器人支持的所有预设动作 ID 和名称
 *
 * 编译（在机器人 ~/unitree_sdk2-1.0 目录下执行）：
 *   g++ -std=c++17 list_actions.cpp \
 *       -I./include -I./thirdparty/include/ddscxx \
 *       -L./lib/aarch64 -L./thirdparty/lib/aarch64 \
 *       -lunitree_sdk2 -lddscxx -lddsc -lpthread \
 *       -Wl,-rpath,./lib/aarch64:./thirdparty/lib/aarch64 \
 *       -o list_actions
 *
 * 运行：
 *   ./list_actions eth10
 * =============================================================
 */

#include <iostream>
#include <string>
#include <thread>
#include <chrono>

#include "unitree/robot/g1/arm/g1_arm_action_client.hpp"

using namespace std::chrono_literals;

int main(int argc, char const* argv[]) {
    if (argc < 2) {
        std::cerr << "用法: " << argv[0] << " <网络接口>\n";
        return 1;
    }

    std::string network = argv[1];

    // 初始化 DDS
    unitree::robot::ChannelFactory::Instance()->Init(0, network.c_str());
    std::cout << "DDS 初始化完成 (" << network << ")" << std::endl;

    // 初始化手臂客户端
    auto arm = std::make_shared<unitree::robot::g1::G1ArmActionClient>();
    try {
        arm->Init();
        arm->SetTimeout(5.0f);
        std::cout << "手臂客户端就绪" << std::endl;
    } catch (const std::exception& e) {
        std::cerr << "手臂客户端初始化失败: " << e.what() << std::endl;
        return 1;
    }

    // 等待连接稳定
    std::this_thread::sleep_for(1s);

    // 获取动作列表
    std::string data;
    std::cout << "\n正在获取动作列表..." << std::endl;
    int ret = arm->GetActionList(data);

    if (ret == 0) {
        std::cout << "\n══════════════════════════════════════" << std::endl;
        std::cout << "  R1 支持的所有预设动作：" << std::endl;
        std::cout << "══════════════════════════════════════" << std::endl;
        std::cout << data << std::endl;
        std::cout << "══════════════════════════════════════" << std::endl;
    } else {
        std::cerr << "获取失败，返回码: " << ret << std::endl;
    }

    // 顺便打印 SDK 中内置的 action_map
    std::cout << "\n--- SDK 内置 action_map（供参考）---" << std::endl;
    for (const auto& [name, id] : arm->action_map) {
        std::cout << "  ID=" << id << "  \"" << name << "\"" << std::endl;
    }

    return 0;
}
