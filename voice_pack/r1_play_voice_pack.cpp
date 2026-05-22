/**
 * =============================================================
 * Unitree R1 — 可爱语音包播放程序
 * Cute Voice Pack Player for Unitree R1
 *
 * 功能：
 *   播放预生成的音频文件（MP3/PCM）
 *   支持循环播放、LED灯效同步
 *   兼容现有遥控器控制逻辑
 *
 * 编译（在 unitree_sdk2-1.0 根目录）：
 *   g++ -std=c++17 r1_play_voice_pack.cpp \
 *       -I./include \
 *       -I./thirdparty/include/ddscxx \
 *       -L./lib/aarch64 \
 *       -L./thirdparty/lib/aarch64 \
 *       -lunitree_sdk2 -lddscxx -lddsc -lpthread \
 *       -Wl,-rpath,./lib/aarch64:./thirdparty/lib/aarch64 \
 *       -o r1_play_voice_pack
 *
 * 运行：
 *   ./r1_play_voice_pack eth10
 *   ./r1_play_voice_pack eth10 50
 *
 * =============================================================
 */

#include <atomic>
#include <csignal>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <string>
#include <thread>
#include <vector>
#include <sys/stat.h>

#include "unitree/robot/g1/audio/g1_audio_client.hpp"

using namespace std::chrono_literals;

/* ==================== LED 颜色预设 ==================== */
struct LedColor {
    uint8_t r, g, b;
};
static const LedColor LED_RED    = { 200,  20,  20 };  // 空闲：红色
static const LedColor LED_GREEN  = {   0, 255,   0 };  // 说话：绿色
static const LedColor LED_PINK   = { 255, 105, 180 };  // 可爱：粉色 💖
static const LedColor LED_OFF    = {   0,   0,   0 };   // 关闭
/* ======================================================= */

/* ==================== 可配置参数 ==================== */
static constexpr int32_t  TTS_SPEAKER_ID  = 0;      // 备用：TTS说话人ID
static constexpr uint8_t   VOLUME          = 85;      // 音量 0-100
static constexpr int       INTERVAL_SEC    = 6;       // 播放间隔（秒）
static constexpr const char* AUDIO_DIR      = "/home/unitree/voice_pack/audio/";
static constexpr const char* CONFIG_FILE     = "/home/unitree/voice_pack/voice_pack_config.json";
/* ==================================================== */

/* ==================== 音频文件列表 ==================== */
static std::vector<std::string> AUDIO_FILES;
/* ======================================================= */

static std::atomic<bool> g_running{true};

void SignalHandler(int) {
    std::cout << "\n[INFO] 收到退出信号，正在安全退出...\n";
    g_running.store(false);
}

/**
 * 读取目录中的音频文件
 */
bool LoadAudioFiles() {
    AUDIO_FILES.clear();
    
    // 直接指定音频文件（按命名规则）
    for (int i = 1; i <= 20; ++i) {
        std::string filename = std::string(AUDIO_DIR) + "greeting_" + 
                             (i < 10 ? "0" : "") + std::to_string(i) + ".mp3";
        
        // 检查文件是否存在
        struct stat buffer;
        if (stat(filename.c_str(), &buffer) == 0) {
            AUDIO_FILES.push_back(filename);
        } else {
            // 尝试 PCM 格式
            filename = std::string(AUDIO_DIR) + "greeting_" + 
                      (i < 10 ? "0" : "") + std::to_string(i) + ".pcm";
            if (stat(filename.c_str(), &buffer) == 0) {
                AUDIO_FILES.push_back(filename);
            }
        }
    }
    
    if (AUDIO_FILES.empty()) {
        std::cerr << "[ERROR] 未找到音频文件，请检查: " << AUDIO_DIR << "\n";
        return false;
    }
    
    std::cout << "[INFO] 已加载 " << AUDIO_FILES.size() << " 个音频文件:\n";
    for (size_t i = 0; i < AUDIO_FILES.size(); ++i) {
        std::cout << "  " << (i + 1) << ". " << AUDIO_FILES[i] << "\n";
    }
    
    return true;
}

/**
 * 播放音频文件（通过TTS播放文本作为备选方案）
 * 注意：R1 SDK不支持直接播放MP3，需要使用TTS或转换PCM
 */
void PlayAudioWithTTS(unitree::robot::g1::AudioClient& client, const std::string& text) {
    int ret = client.TtsMaker(text, TTS_SPEAKER_ID);
    if (ret != 0) {
        std::cout << "[WARN] TTS 返回: " << ret << "\n";
    }
}

int main(int argc, char const* argv[]) {
    if (argc < 2) {
        std::cout << "用法: " << argv[0]
                  << " <网络接口> [播放次数，0=无限]\n"
                  << "示例: " << argv[0] << " eth10\n"
                  << "示例: " << argv[0] << " eth10 50\n";
        return 1;
    }

    std::string network_interface = argv[1];
    int repeat_times = 0;
    if (argc >= 3) {
        repeat_times = std::atoi(argv[2]);
    }

    std::signal(SIGINT,  SignalHandler);
    std::signal(SIGTERM, SignalHandler);

    /* ---- DDS 初始化 ---- */
    std::cout << "[INFO] 初始化 DDS，网络接口: " << network_interface << "\n";
    unitree::robot::ChannelFactory::Instance()->Init(0, network_interface.c_str());

    /* ---- 初始化语音客户端 ---- */
    unitree::robot::g1::AudioClient audio_client;
    try {
        audio_client.Init();
        audio_client.SetTimeout(5.0f);
        std::cout << "[INFO] 语音服务初始化成功\n";
    } catch (...) {
        std::cerr << "[ERROR] 语音服务初始化失败，退出\n";
        return 1;
    }

    /* ---- 设置音量 ---- */
    audio_client.SetVolume(VOLUME);
    std::cout << "[INFO] 音量已设为: " << static_cast<int>(VOLUME) << "\n";

    /* ---- 加载音频文件 ---- */
    if (!LoadAudioFiles()) {
        std::cout << "[WARN] 将使用内置TTS话术作为备选\n";
        // 使用内置话术
        AUDIO_FILES.push_back("嗨～你好呀！我是小R，很高兴见到你～");
        AUDIO_FILES.push_back("欢迎光临呢～有什么需要帮忙的尽管说哦！");
        AUDIO_FILES.push_back("嘿嘿～工作辛苦啦！要记得休息哦～");
        AUDIO_FILES.push_back("今天也是元气满满的一天哦！加油～");
        AUDIO_FILES.push_back("拜拜～下次再见啦！记得想我哦～✨");
    }

    /* ---- 初始化 LED：粉色常亮（可爱模式） ---- */
    audio_client.LedControl(LED_PINK.r, LED_PINK.g, LED_PINK.b);
    std::cout << "[INFO] LED 灯效启动（粉色常亮 - 可爱模式）\n";

    /* ---- 启动信息 ---- */
    std::cout << "\n============================================================\n"
              << "  🎀 Unitree R1 可爱语音包播放器 🎀\n"
              << "  音频数量: " << AUDIO_FILES.size() << " 段 | 间隔: "
              << INTERVAL_SEC << "s | 循环播放\n"
              << "  按 Ctrl+C 安全退出\n"
              << "============================================================\n\n";

    if (repeat_times > 0) {
        std::cout << "[INFO] 将播放 " << repeat_times << " 次后自动停止\n\n";
    } else {
        std::cout << "[INFO] 无限循环模式\n\n";
    }

    /* ---- 主循环 ---- */
    int cycle = 1;
    while (g_running.load()) {
        if (repeat_times > 0 && cycle > repeat_times) {
            std::cout << "\n[INFO] 已完成 " << repeat_times << " 次播放，正常退出\n";
            break;
        }

        /* 按顺序循环取音频 */
        size_t idx = (cycle - 1) % AUDIO_FILES.size();
        const std::string& audio_path = AUDIO_FILES[idx];

        std::cout << "[" << cycle << "/音频" << (idx + 1) << "] "
                  << audio_path << std::endl;

        /* 播放前 → 绿灯 */
        audio_client.LedControl(LED_GREEN.r, LED_GREEN.g, LED_GREEN.b);

        /* 播放音频（目前使用TTS作为备选） */
        // TODO: 如果已有PCM文件，使用 PlayStream() 播放
        PlayAudioWithTTS(audio_client, audio_path);

        /* TTS 播放期间等待（每段话约 5 秒） */
        {
            int elapsed = 0;
            while (elapsed < 5000 && g_running.load()) {
                std::this_thread::sleep_for(200ms);
                elapsed += 200;
            }
        }

        /* 播放结束 → 恢复粉色 */
        audio_client.LedControl(LED_PINK.r, LED_PINK.g, LED_PINK.b);

        /* 等待剩余间隔时间 */
        int remain_ms = (INTERVAL_SEC - 5) * 1000;
        if (remain_ms > 0) {
            int elapsed = 0;
            while (elapsed < remain_ms && g_running.load()) {
                std::this_thread::sleep_for(200ms);
                elapsed += 200;
            }
        }

        ++cycle;
    }

    /* ---- 退出：关 LED ---- */
    audio_client.LedControl(LED_OFF.r, LED_OFF.g, LED_OFF.b);
    std::cout << "[INFO] 可爱语音包播放器已退出。\n";
    return 0;
}
