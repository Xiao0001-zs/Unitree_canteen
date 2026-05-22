/**
 * =============================================================
 * Unitree R1 — 食堂厨余分类动作引导（手臂版）
 * Canteen Waste Sorting Guide with Arm Motions
 *
 * 动作序列：
 *   ① 站立确认  StandUp
 *   ② 招手示意  high_wave / face_wave   ← 招呼客人
 *   ③ 语音播报  TTS "厨余垃圾请分类"
 *   ④ 手臂指向  right_hand_up          ← 指向垃圾桶方向
 *   ⑤ 释放手臂  release_arm (id=99)
 *
 * 编译（在 unitree_sdk2-1.0 根目录）：
 *   g++ -std=c++17 r1_canteen_guide.cpp \
 *       -I./include \
 *       -I./thirdparty/include/ddscxx \
 *       -L./lib/aarch64 \
 *       -L./thirdparty/lib/aarch64 \
 *       -lunitree_sdk2 -lddscxx -lddsc -lpthread \
 *       -Wl,-rpath,./lib/aarch64:./thirdparty/lib/aarch64 \
 *       -o r1_canteen_guide
 *
 * 运行：
 *   ./r1_canteen_guide eth10
 *   ./r1_canteen_guide eth10 100
 *
 * =============================================================
 */

#include <atomic>
#include <csignal>
#include <cstdlib>
#include <iostream>
#include <string>
#include <thread>

#include "unitree/robot/r1/loco/r1_loco_client.hpp"
#include "unitree/robot/g1/arm/g1_arm_action_client.hpp"
#include "unitree/robot/g1/audio/g1_audio_client.hpp"

using namespace std::chrono_literals;

/* ==================== 可配置参数 ==================== */
static constexpr const char* TTS_TEXT       = "厨余垃圾请分类";
static constexpr int32_t     TTS_SPEAKER_ID = 0;   // 0=中文女声
static constexpr uint8_t     VOLUME          = 85;  // 音量 0-100
static constexpr double      ARM_WAIT_SEC    = 3.0; // 每个手臂动作等待时间
/* ==================================================== */

static std::atomic<bool> g_running{true};

void SignalHandler(int) {
    std::cout << "\n[INFO] 收到退出信号，正在安全退出...\n";
    g_running.store(false);
}

void InterruptibleSleep(double seconds) {
    int total_ms = static_cast<int>(seconds * 1000);
    int elapsed  = 0;
    while (elapsed < total_ms && g_running.load()) {
        std::this_thread::sleep_for(200ms);
        elapsed += 200;
    }
}

int main(int argc, char const* argv[]) {
    if (argc < 2) {
        std::cout << "用法: " << argv[0]
                  << " <网络接口> [次数 0=无限]\n"
                  << "示例: " << argv[0] << " eth10\n"
                  << "示例: " << argv[0] << " eth10 100\n";
        return 1;
    }

    std::string network = argv[1];
    int repeat = 0;
    if (argc >= 3) repeat = std::atoi(argv[2]);

    std::signal(SIGINT,  SignalHandler);
    std::signal(SIGTERM, SignalHandler);

    /* ==================== DDS 初始化 ==================== */
    std::cout << "[INFO] 初始化 DDS，网卡: " << network << "\n";
    unitree::robot::ChannelFactory::Instance()->Init(0, network.c_str());

    /* ==================== 运动客户端（身体） ==================== */
    unitree::robot::r1::LocoClient loco;
    loco.Init();
    loco.SetTimeout(10.0f);
    std::cout << "[INFO] 运动服务初始化成功\n";

    /* ==================== 手臂客户端 ==================== */
    unitree::robot::g1::G1ArmActionClient arm;
    arm.Init();
    arm.SetTimeout(10.0f);
    std::cout << "[INFO] 手臂服务初始化成功\n";

    /* ==================== 语音客户端 ==================== */
    unitree::robot::g1::AudioClient audio;
    bool tts_ok = true;
    try {
        audio.Init();
        audio.SetTimeout(5.0f);
        std::cout << "[INFO] 语音服务初始化成功\n";
    } catch (...) {
        std::cout << "[WARN] 语音服务不可用\n";
        tts_ok = false;
    }

    /* ==================== 机器人启动 ==================== */
    std::cout << "[INFO] 确认运控模式...\n";
    loco.Start();  // 进运控模式，不调 StandUp，避免锁定
    std::this_thread::sleep_for(2s);

    if (tts_ok) {
        audio.SetVolume(VOLUME);
        std::cout << "[INFO] 音量设为: " << static_cast<int>(VOLUME) << "\n";
    }

    /* ==================== 打印可用动作列表 ==================== */
    std::string action_list;
    int ret = arm.GetActionList(action_list);
    if (ret == 0) {
        std::cout << "[INFO] 可用动作: " << action_list << "\n";
    }

    /* ==================== 欢迎信息 ==================== */
    std::cout << "\n============================================================\n"
              << "  Unitree R1 — 食堂厨余分类引导\n"
              << "  播报: " << TTS_TEXT << "\n"
              << "  动作: 举手招手 → 播报 → 伸手指向垃圾桶\n"
              << "  按 Ctrl+C 安全退出\n"
              << "============================================================\n\n";

    if (repeat > 0)
        std::cout << "[INFO] 执行 " << repeat << " 次后自动停止\n";
    else
        std::cout << "[INFO] 无限循环模式\n";

        /* ==================== 主循环 ==================== */
    int cycle = 1;
    while (g_running.load()) {
        if (repeat > 0 && cycle > repeat) {
            std::cout << "\n[INFO] 已完成 " << repeat << " 次，退出\n";
            break;
        }

        std::cout << "\n=== [第 " << cycle << " 轮] ===\n";

        /* 第1步：举手招手，招呼客人 */
        std::cout << "  ① 举手招手（招呼客人）...\n";
        ret = arm.ExecuteAction(26);  // 26 = high_wave
        if (ret != 0)
            std::cout << "    [WARN] high_wave 返回: " << ret << "\n";
        InterruptibleSleep(ARM_WAIT_SEC);

        /* 第2步：语音播报 */
        std::cout << "  ② 语音播报: " << TTS_TEXT << "\n";
        if (tts_ok) {
            int ret_tts = audio.TtsMaker(TTS_TEXT, TTS_SPEAKER_ID);
            if (ret_tts != 0)
                std::cout << "    [WARN] TTS 返回: " << ret_tts << "\n";
        }
        InterruptibleSleep(2.0);

        /* 第3步：伸手指向垃圾桶 */
        std::cout << "  ③ 伸手示意（指向垃圾桶）...\n";
        ret = arm.ExecuteAction(23);  // 23 = right_hand_up
        if (ret != 0)
            std::cout << "    [WARN] right_hand_up 返回: " << ret << "\n";
        InterruptibleSleep(ARM_WAIT_SEC);

        /* 第4步：释放手臂归位 */
        std::cout << "  ④ 手臂归位...\n";
        arm.ExecuteAction(99);  // 99 = release_arm
        InterruptibleSleep(1.0);

        ++cycle;
    }

    /* ==================== 安全退出 ==================== */
    std::cout << "\n[INFO] 安全退出中...\n";
    arm.ExecuteAction(99);  // 释放手臂
    if (tts_ok) audio.LedControl(0, 0, 0);
    loco.Damp();
    std::this_thread::sleep_for(1s);
    std::cout << "[INFO] 程序已退出。\n";

    return 0;
}
