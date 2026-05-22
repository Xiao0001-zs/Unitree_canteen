/**
 * =============================================================
 * Unitree R1 — 展厅问候模式（自定义按键：← + F3）
 * Showroom Greeting: Single-shot with timed multi-actions
 *
 * 按键操作：
 *   F1 + A → 播放展厅问候音频 + 定时触发5个动作
 *
 * LED 指示：
 *   程序开始 → 绿灯亮起
 *   播放完毕 → LED 熄灭
 *
 * 音频时长：约 58 秒
 * 动作触发：0s(挥手打招呼), 8s(左手飞吻), 20s(右手心脏), 35s(右手飞吻), 50s(右手举起)
 *
 * 日志位置：
 *   实时: sudo journalctl -u r1-showroom.service -f
 *   文件: /home/unitree/r1_showroom.log
 *
 * 编译 & 运行:
 *   g++ -std=c++17 r1_showroom.cpp \
 *       -I./include -I./thirdparty/include/ddscxx \
 *       -L./lib/aarch64 -L./thirdparty/lib/aarch64 \
 *       -lunitree_sdk2 -lddscxx -lddsc -lpthread \
 *       -Wl,-rpath,./lib/aarch64:./thirdparty/lib/aarch64 \
 *       -o r1_showroom
 *   ./r1_showroom eth10
 * =============================================================
 */

#include <atomic>
#include <chrono>
#include <csignal>
#include <cstdint>
#include <ctime>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <memory>
#include <mutex>
#include <sstream>
#include <string>
#include <thread>
#include <vector>
#include <sys/stat.h>

#include "unitree/idl/go2/WirelessController_.hpp"
#include "unitree/robot/channel/channel_subscriber.hpp"
#include "unitree/robot/g1/arm/g1_arm_action_client.hpp"
#include "unitree/robot/g1/audio/g1_audio_client.hpp"

#define TOPIC_JOYSTICK "rt/wirelesscontroller"

using namespace std::chrono_literals;

/* ============ 时间戳日志 ============ */
static constexpr const char* LOG_FILE = "/home/unitree/r1_showroom.log";
static std::mutex g_log_mutex;

static std::string NowStr() {
    auto t = std::chrono::system_clock::now();
    auto tt = std::chrono::system_clock::to_time_t(t);
    auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
        t.time_since_epoch()) % 1000;
    std::ostringstream ss;
    ss << std::put_time(std::localtime(&tt), "%H:%M:%S")
       << "." << std::setfill('0') << std::setw(3) << ms.count();
    return ss.str();
}

static void WriteLog(const std::string& line) {
    std::lock_guard<std::mutex> lk(g_log_mutex);
    std::cout << line << std::endl;
    std::ofstream f(LOG_FILE, std::ios::app);
    if (f) f << line << "\n";
}
#define LOG(msg)  WriteLog("[" + NowStr() + "] " + std::string(msg))
#define ERR(msg)  WriteLog("[" + NowStr() + "] [ERROR] " + std::string(msg))
#define WARN(msg) WriteLog("[" + NowStr() + "] [WARN] " + std::string(msg))
/* ===================================== */

/* ============ 音频配置 ============ */
static constexpr const char* PCM_FILE = "/home/unitree/voice_pack/showroom_greet.pcm";
static constexpr int     PCM_RATE      = 16000;
static constexpr int     PCM_CHANNELS  = 1;
static constexpr int     PCM_BYTES_SEC = PCM_RATE * PCM_CHANNELS * 2;  // 16bit = 2 bytes
static constexpr int     CHUNK_SIZE    = 8000;  // 0.5秒的音频数据（原32000=2秒，可能导致缓冲区问题）
/* ===================================== */

/* ============ 定时动作配置 ============ */
struct TimedAction {
    int   time_sec;     // 触发时间（秒）
    int32_t action_id;  // 动作 ID
    const char* name;    // 动作名称
};

static const TimedAction TIMED_ACTIONS[] = {
    {0,  25, "右手挥手打招呼"},
    {8,  12, "左手飞吻"},
    {20, 33, "右手放在心脏位置"},
    {35, 13, "右手飞吻"},
    {50, 23, "右手举起"},
};
static constexpr int ACTION_COUNT = sizeof(TIMED_ACTIONS) / sizeof(TIMED_ACTIONS[0]);
/* ===================================== */

static constexpr int32_t ACT_RELEASE = 99;
static constexpr uint8_t VOLUME     = 100;

static std::atomic<bool> g_running{true};
static std::atomic<bool> g_busy{false};

/* ============ 加载 PCM 文件 ============ */
bool LoadPcmFile(const std::string& path, std::vector<uint8_t>& out, double& duration) {
    struct stat st;
    if (stat(path.c_str(), &st) != 0) {
        ERR("找不到 PCM 文件: " + path);
        return false;
    }
    std::ifstream f(path, std::ios::binary);
    if (!f) {
        ERR("无法打开 PCM 文件: " + path);
        return false;
    }
    out.resize(st.st_size);
    f.read(reinterpret_cast<char*>(out.data()), st.st_size);
    duration = static_cast<double>(st.st_size) / PCM_BYTES_SEC;
    LOG("加载 PCM 文件: " + path + " (" 
        + std::to_string(out.size() / 1024) + "KB, "
        + std::to_string(duration) + "s)");
    return true;
}
/* ===================================== */

/* ============ 播放展厅问候 ============ */
void PlayShowroom(std::shared_ptr<unitree::robot::g1::AudioClient> audio,
                  std::shared_ptr<unitree::robot::g1::G1ArmActionClient> arm,
                  bool arm_ok,
                  const std::vector<uint8_t>& pcm_data,
                  double pcm_duration)
{
    if (pcm_data.empty()) {
        ERR("PCM 数据为空，无法播放");
        return;
    }

    LOG("▶ 开始播放展厅问候（时长: " + std::to_string(pcm_duration) + "s）");
    LOG("  定时动作数量: " + std::to_string(ACTION_COUNT));

    /* 亮绿灯表示程序开始执行 */
    audio->LedControl(0, 255, 0);
    std::this_thread::sleep_for(200ms);

    /* 生成流式播放 ID */
    std::ostringstream sid;
    sid << "showroom_" << std::chrono::steady_clock::now().time_since_epoch().count();
    std::string stream_id = sid.str();

    /* 启动音频播放线程 - 按音频时间轴精确发送 */
    std::atomic<bool> playback_done{false};
    std::thread play_thread([&]() {
        size_t total  = pcm_data.size();
        size_t offset = 0;
        int chunk_count = 0;
        auto start_time = std::chrono::steady_clock::now();
        
        LOG("  播放线程启动，开始按时间轴发送音频数据");
        
        while (offset < total && g_running.load()) {
            /* 计算这个chunk对应的音频时间戳（毫秒） */
            double audio_time_ms = (offset * 1000.0) / PCM_BYTES_SEC;
            auto target_time = start_time + std::chrono::milliseconds(static_cast<int64_t>(audio_time_ms));
            auto now = std::chrono::steady_clock::now();
            
            /* 等待到目标时间再发送（避免发送过快） */
            if (now < target_time) {
                std::this_thread::sleep_until(target_time);
            }
            
            /* 发送这个chunk */
            size_t n = std::min(static_cast<size_t>(CHUNK_SIZE), total - offset);
            std::vector<uint8_t> chunk(pcm_data.begin() + offset,
                                        pcm_data.begin() + offset + n);
            
            if (g_running.load()) {
                audio->PlayStream("r1_showroom", stream_id, chunk);
                chunk_count++;
                
                /* 每10个chunk输出一次进度 */
                if (chunk_count % 10 == 0) {
                    double progress = (offset * 100.0) / total;
                    LOG("  播放进度: " + std::to_string((int)progress) + "%");
                }
            }
            offset += n;
        }
        playback_done.store(true);
        LOG("  PCM 按时间轴发送完毕（共" + std::to_string(chunk_count) + "个chunk）");
    });

    /* 定时触发动作 */
    auto start_time = std::chrono::steady_clock::now();
    int action_idx = 0;

    while (action_idx < ACTION_COUNT && g_running.load()) {
        auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now() - start_time).count() / 1000.0;

        if (elapsed >= TIMED_ACTIONS[action_idx].time_sec) {
            int id = TIMED_ACTIONS[action_idx].action_id;
            const char* name = TIMED_ACTIONS[action_idx].name;

            LOG("  [" + std::to_string((int)elapsed) + "s] 触发动作: " 
                + name + " (id=" + std::to_string(id) + ")");

            if (arm_ok) {
                /* 先释放上一个动作，确保手臂空闲 */
                if (action_idx > 0) {
                    arm->ExecuteAction(ACT_RELEASE);
                    std::this_thread::sleep_for(300ms);
                }
                int ret = arm->ExecuteAction(id);
                if (ret != 0) {
                    WARN("  动作执行失败: " + std::string(name) 
                         + " 返回码=" + std::to_string(ret));
                }
            }

            action_idx++;
        }

        std::this_thread::sleep_for(50ms);
    }

    /* 等待音频播放完毕 */
    auto total_wait = static_cast<int>(pcm_duration * 1000) + 1000;
    int waited = 0;
    while (waited < total_wait && g_running.load() && !playback_done.load()) {
        std::this_thread::sleep_for(100ms);
        waited += 100;
    }

    /* 停止播放 */
    audio->PlayStop("r1_showroom");
    if (arm_ok) arm->ExecuteAction(ACT_RELEASE);
    audio->LedControl(0, 0, 0);

    if (play_thread.joinable()) play_thread.join();

    LOG("✓ 展厅问候播放完毕");
}
/* ===================================== */

/* ============ 遥控器处理 ============ */
union KeyUnion {
    struct {
        uint8_t R1:1, L1:1, start:1, select:1, R2:1, L2:1, F1:1, F2:1;
        uint8_t A:1, B:1, X:1, Y:1, up:1, right:1, down:1, left:1;
    } bits;
    uint16_t raw;
};

class Gamepad {
public:
    void Update(const unitree_go::msg::dds_::WirelessController_& msg) {
        key.raw = msg.keys();
        f1.Update(key.bits.F1);
        a.Update(key.bits.A);
    }
    bool F1A() const { return f1.on_press && a.pressed; }

    struct Btn { bool pressed = false, on_press = false;
        void Update(bool s) { on_press = s && !pressed; pressed = s; }
    };
    Btn f1, a;
private:
    KeyUnion key;
};
/* ===================================== */

/* ============ 信号处理 ============ */
void SignalHandler(int) {
    LOG("收到退出信号");
    g_running.store(false);
}
/* ===================================== */

int main(int argc, char const* argv[]) {
    if (argc < 2) {
        std::cerr << "用法: " << argv[0] << " <网络接口>\n";
        return 1;
    }

    std::string network = argv[1];
    std::signal(SIGINT, SignalHandler);
    std::signal(SIGTERM, SignalHandler);

    /* 清空旧日志 */
    { std::ofstream f(LOG_FILE, std::ios::trunc); }
    LOG("══════ R1 展厅问候模式启动 ══════");
    LOG("网络接口: " + network);
    LOG("触发按键: ← + F3");
    LOG("音频文件: " + std::string(PCM_FILE));

    /* 初始化 DDS */
    unitree::robot::ChannelFactory::Instance()->Init(0, network.c_str());
    LOG("DDS 初始化完成");

    /* 初始化音频 */
    auto audio = std::make_shared<unitree::robot::g1::AudioClient>();
    try {
        audio->Init();
        audio->SetTimeout(5.0f);
        audio->SetVolume(VOLUME);
        LOG("音频服务就绪 (音量=" + std::to_string(VOLUME) + ")");
    } catch (...) {
        ERR("音频服务初始化失败");
        return 1;
    }

    /* 初始化手臂 */
    auto arm = std::make_shared<unitree::robot::g1::G1ArmActionClient>();
    bool arm_ok = false;
    try {
        arm->Init();
        arm->SetTimeout(10.0f);
        std::this_thread::sleep_for(500ms);
        LOG("手臂服务就绪");
        arm_ok = true;
    } catch (...) {
        WARN("手臂服务不可用，仅播放音频");
    }

    /* 加载 PCM 文件 */
    std::vector<uint8_t> pcm_data;
    double pcm_duration = 0.0;
    if (!LoadPcmFile(PCM_FILE, pcm_data, pcm_duration)) {
        ERR("无法加载音频文件，程序退出");
        return 1;
    }

    /* 遥控器监听 */
    Gamepad gp;
    unitree_go::msg::dds_::WirelessController_ msg;
    std::mutex mx;
    auto sub = unitree::robot::ChannelSubscriber<
        unitree_go::msg::dds_::WirelessController_>(TOPIC_JOYSTICK);
    sub.InitChannel([&](const void* m) {
        std::lock_guard<std::mutex> lk(mx);
        msg = *(unitree_go::msg::dds_::WirelessController_*)m;
    });
    LOG("遥控器监听就绪");
    LOG("按 F1 + A 触发展厅问候");

    std::cout << "\n============================================================\n"
              << "  R1 展厅问候模式\n"
              << "  F1 + A → 播放展厅问候（时长: " << pcm_duration << "s）\n"
              << "  LED: 绿灯 = 程序执行中\n"
              << "  定时动作: 0s(挥手), 8s(左手飞吻), 20s(右手心脏), 35s(右手飞吻), 50s(右手举起)\n"
              << "============================================================\n\n";

    /* 主循环 */
    while (g_running.load()) {
        { std::lock_guard<std::mutex> lk(mx); gp.Update(msg); }

        /* F1 + A 触发 */
        if (gp.F1A() && !g_busy.load()) {
            g_busy.store(true);
            PlayShowroom(audio, arm, arm_ok, pcm_data, pcm_duration);
            g_busy.store(false);
            std::this_thread::sleep_for(500ms);
        }

        std::this_thread::sleep_for(50ms);
    }

    /* 清理 */
    LOG("安全退出中...");
    if (arm_ok) arm->ExecuteAction(ACT_RELEASE);
    audio->LedControl(0, 0, 0);
    LOG("程序已退出");
    return 0;
}
