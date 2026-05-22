/**
 * =============================================================
 * Unitree R1 — 食堂厨余垃圾分类引导（最终版 v2）
 * Canteen Waste Sorting Guide — Sync Voice + Gesture
 *
 * 每轮时序（4句话对应4个动作，间隔5秒）：
 *   话术1 + 左手挥手开始 → 话音结束 → 左手放下 → 等5秒
 *   话术2 + 右手指向开始 → 话音结束 → 右手放下 → 等5秒
 *   话术3 + 高举挥手开始 → 话音结束 → 手臂放下 → 等5秒
 *   话术4 + 摆手示意开始 → 话音结束 → 手臂放下 → 等5秒
 *   循环
 *
 * 编译（在 unitree_sdk2-1.0 根目录）：
 *   g++ -std=c++17 r1_canteen_sorting_final.cpp \
 *       -I./include \
 *       -I./thirdparty/include/ddscxx \
 *       -L./lib/aarch64 \
 *       -L./thirdparty/lib/aarch64 \
 *       -lunitree_sdk2 -lddscxx -lddsc -lpthread \
 *       -Wl,-rpath,./lib/aarch64:./thirdparty/lib/aarch64 \
 *       -o r1_canteen_sorting_final
 *
 * 运行：
 *   ./r1_canteen_sorting_final eth10
 *
 * =============================================================
 */

#include <atomic>
#include <csignal>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <string>
#include <thread>

#include "unitree/robot/g1/audio/g1_audio_client.hpp"
#include "unitree/robot/g1/arm/g1_arm_action_client.hpp"

using namespace std::chrono_literals;

/* ==================== 手臂动作 ID ==================== */
static const int32_t ACT_FACE_WAVE   = 25;  // 脸部挥手（左手招呼）
static const int32_t ACT_HIGH_WAVE   = 26;  // 高举挥手（左手招呼变体）
static const int32_t ACT_RIGHT_HAND  = 23;  // 右手举起指向
static const int32_t ACT_REJECT      = 22;  // 摆手示意（拒绝手势，指向变体）
static const int32_t ACT_CLAP        = 17;  // 拍手
static const int32_t ACT_RELEASE     = 99;  // 双手放下归位
/* ================================================== */

/* ==================== 4 句话 × 4 个动作（一一配对） ==================== */
struct SceneStep {
    const char* text;
    int32_t     action_id;
    const char* action_name;
};

static const SceneStep SCENE[] = {
    /* 话术1 ↔ 左手脸部挥手 */
    {"厨余垃圾请分类，请将剩饭剩菜投入垃圾桶",
     ACT_FACE_WAVE,  "左手举手招呼"},

    /* 话术2 ↔ 右手举起指向 */
    {"请注意，餐具和食物残渣请分开投放，谢谢配合",
     ACT_RIGHT_HAND, "右手指向分类区"},

    /* 话术3 ↔ 左手高举挥手 */
    {"厨余垃圾包括剩菜剩饭和果皮菜叶，请自觉投放到垃圾桶，谢谢",
     ACT_HIGH_WAVE,  "左手高举招呼"},

    /* 话术4 ↔ 摆手示意方向 */
    {"厨余垃圾分类一小步，绿色环保一大步",
     ACT_REJECT,     "摆手指向分类区"},
};

static constexpr int SCENE_LEN = sizeof(SCENE) / sizeof(SCENE[0]);
/* =============================================================== */

static constexpr int32_t TTS_SPEAKER_ID = 0;     // 中文女声
static constexpr uint8_t VOLUME         = 85;    // 音量
static constexpr int     TTS_WAIT_MS    = 4500; // 等待语音播完的时长（毫秒）
static constexpr int     GAP_SEC        = 5;     // 两句话之间的间隔（秒）

static std::atomic<bool> g_running{true};

void SignalHandler(int) {
    std::cout << "\n[INFO] 收到退出信号...\n";
    g_running.store(false);
}

void WaitMs(int ms) {
    int e = 0;
    while (e < ms && g_running.load()) {
        std::this_thread::sleep_for(200ms);
        e += 200;
    }
}

int main(int argc, char const* argv[]) {
    if (argc < 2) {
        std::cout << "用法: " << argv[0] << " <网络接口> [次数 0=无限]\n"
                  << "示例: " << argv[0] << " eth10\n";
        return 1;
    }

    std::string network = argv[1];
    int repeat = 0;
    if (argc >= 3) repeat = std::atoi(argv[2]);

    std::signal(SIGINT,  SignalHandler);
    std::signal(SIGTERM, SignalHandler);

    /* ---- DDS 初始化 ---- */
    std::cout << "[INFO] DDS 网卡: " << network << "\n";
    unitree::robot::ChannelFactory::Instance()->Init(0, network.c_str());

    /* ---- 语音客户端 ---- */
    unitree::robot::g1::AudioClient audio;
    try {
        audio.Init();
        audio.SetTimeout(5.0f);
        audio.SetVolume(VOLUME);
        std::cout << "[INFO] 语音就绪\n";
    } catch (...) {
        std::cerr << "[ERROR] 语音失败\n";
        return 1;
    }

    /* ---- 手臂动作客户端 ---- */
    auto arm = std::make_shared<unitree::robot::g1::G1ArmActionClient>();
    bool arm_ok = false;
    try {
        arm->Init();
        arm->SetTimeout(10.0f);
        std::this_thread::sleep_for(500ms);
        std::cout << "[INFO] 手臂就绪\n";
        arm_ok = true;
    } catch (...) {
        std::cout << "[WARN] 手臂不可用，仅语音\n";
    }

    /* ---- 欢迎信息 ---- */
    std::cout << "\n============================================================\n"
              << "  Unitree R1 — 厨余垃圾分类引导\n"
              << "  4 句话 × 4 个动作 | 间隔 " << GAP_SEC << "s\n"
              << "  模式: 语音+动作同步触发，话音结束即放手\n"
              << "============================================================\n\n";
    for (int i = 0; i < SCENE_LEN; ++i) {
        std::cout << "  " << (i + 1) << ". [" << SCENE[i].action_name
                  << "] " << SCENE[i].text << "\n";
    }
    std::cout << "\n";

    if (repeat > 0)
        std::cout << "[INFO] 循环 " << repeat << " 轮后停止\n\n";
    else
        std::cout << "[INFO] 无限循环\n\n";

    /* ==================== 主循环 ==================== */
    int round = 1;
    while (g_running.load()) {
        if (repeat > 0 && round > repeat) {
            std::cout << "\n[INFO] 已完成 " << repeat << " 轮\n";
            break;
        }

        std::cout << "\n========== [第 " << round << " 轮] ==========\n";

        for (int i = 0; i < SCENE_LEN; ++i) {
            if (!g_running.load()) break;

            const auto& step = SCENE[i];

            /* ── 语音 + 动作同步触发 ── */
            std::cout << "\n  [话术" << (i + 1) << "] " << step.text << "\n";
            std::cout << "  [动作]  " << step.action_name
                      << " (id=" << step.action_id << ")\n";

            // 1️⃣ 语音播报（异步，调用后立即返回）
            int ret_tts = audio.TtsMaker(step.text, TTS_SPEAKER_ID);
            if (ret_tts != 0)
                std::cout << "    [WARN] TTS 返回: " << ret_tts << "\n";

            // 2️⃣ 紧接着立刻触发动作（不等待语音）
            if (arm_ok) {
                int ret_arm = arm->ExecuteAction(step.action_id);
                if (ret_arm != 0)
                    std::cout << "    [WARN] 动作返回: " << ret_arm << "\n";
            }

            // 3️⃣ 等待语音播完（动作保持期间）
            std::cout << "    ⏳ 语音播放中（" << TTS_WAIT_MS << "ms）...\n";
            WaitMs(TTS_WAIT_MS);

            // 4️⃣ 话音结束 → 放下手臂
            std::cout << "    ↓ 手臂放下\n";
            if (arm_ok) arm->ExecuteAction(ACT_RELEASE);

            // 5️⃣ 间隔（最后一句话后也等间隔）
            if (i < SCENE_LEN - 1 || true) { // 始终等间隔
                std::cout << "    ⏸ 等待 " << GAP_SEC << "s...\n";
                WaitMs(GAP_SEC * 1000);
            }
        }

        ++round;
    }

    /* ==================== 安全退出 ==================== */
    std::cout << "\n[INFO] 退出...\n";
    if (arm_ok) arm->ExecuteAction(ACT_RELEASE);
    audio.LedControl(0, 0, 0);
    std::cout << "[INFO] 程序已退出。\n";
    return 0;
}
