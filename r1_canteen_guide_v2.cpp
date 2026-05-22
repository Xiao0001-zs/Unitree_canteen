/**
 * =============================================================
 * Unitree R1 — 厨余分类引导 V2（头部控制升级版）
 * 原有功能 + 头部动作联动
 *
 * 按键操作：
 *   → + A   → 话术1 + 左手打招呼（单次）
 *   → + B   → 话术2 + 右手指向分类区 + 头部右转（单次）
 *   → + X   → 话术3 + 左手高举招手（单次）
 *   → + Y   → 话术4 + 摆手指向分类区 + 头部点头（单次）
 *   ↑ + A   → 四场景循环模式 开始/停止（间隔3秒）
 *
 * 新增头部控制：
 *   → + B → 场景期间头部 YAW 转向右侧(30°)，结束后归位
 *   → + Y → 场景期间头部 PITCH 上下点头，结束后归位
 *
 * 日志位置：
 *   实时: sudo journalctl -u r1-canteen-v2.service -f
 *   文件: /home/unitree/r1_ctrl_v2.log
 *
 * 编译 & 运行:
 *   g++ -std=c++17 r1_canteen_guide_v2.cpp \
 *       -I./include -I./thirdparty/include/ddscxx \
 *       -L./lib/aarch64 -L./thirdparty/lib/aarch64 \
 *       -lunitree_sdk2 -lddscxx -lddsc -lpthread \
 *       -Wl,-rpath,./lib/aarch64:./thirdparty/lib/aarch64 \
 *       -o r1_canteen_guide_v2
 *   ./r1_canteen_guide_v2 eth10
 * =============================================================
 */

#include <atomic>
#include <chrono>
#include <cmath>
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

// --- 高层 API ---
#include "unitree/idl/go2/WirelessController_.hpp"
#include "unitree/robot/channel/channel_subscriber.hpp"
#include "unitree/robot/g1/arm/g1_arm_action_client.hpp"
#include "unitree/robot/g1/audio/g1_audio_client.hpp"

// --- 底层 API（头部控制）---
#include <unitree/robot/channel/channel_publisher.hpp>
#include <unitree/idl/hg/LowCmd_.hpp>
#include <unitree/idl/hg/LowState_.hpp>

#define TOPIC_JOYSTICK "rt/wirelesscontroller"

using namespace std::chrono_literals;

/* =================================================================
 *                         日志系统
 * ================================================================= */
static constexpr const char* LOG_FILE = "/home/unitree/r1_ctrl_v2.log";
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

/* =================================================================
 *                         场景配置
 * ================================================================= */
static constexpr const char* PCM_DIR = "/home/unitree/voice_pack/audio_canteen/";

struct Scene {
    const char* pcm_file;
    int32_t     action_id;
    const char* action_name;
    const char* key_name;
    bool        use_head;        // 是否启用头部动作
    float       head_yaw_rad;    // 目标 YAW（弧度），0 表示不转
    float       head_pitch_rad;  // 目标 PITCH（弧度），0 表示不点头
    bool        head_nod;        // 是否循环点头模式
};

static const Scene SCENES[] = {
    // pcm           act  name              key    head? yaw  pitch nod
    {"phrase_01.pcm", 25, "左手打招呼",      "→+A", false, 0,    0,    false},
    {"phrase_02.pcm", 23, "右手指向分类区",  "→+B", true,  0.5f, 0,    false},  // 头部右转30°
    {"phrase_03.pcm", 26, "左手高举招手",    "→+X", false, 0,    0,    false},
    {"phrase_04.pcm", 22, "摆手指向分类区",  "→+Y", true,  0,    0.25f, true },  // 头部点头
};
static constexpr int SCENE_COUNT = sizeof(SCENES) / sizeof(SCENES[0]);

static constexpr uint8_t VOLUME       = 100;
static constexpr int     ACT_RELEASE  = 99;
static constexpr int     COOLDOWN_MS  = 800;
static constexpr int     CHUNK_SIZE   = 32000;
static constexpr int     LOOP_GAP_SEC = 3;

static constexpr int PCM_RATE      = 16000;
static constexpr int PCM_CHANNELS  = 1;
static constexpr int PCM_BYTES_SEC = PCM_RATE * PCM_CHANNELS * 2;

static std::atomic<bool> g_running{true};
static std::atomic<bool> g_busy{false};
static std::atomic<bool> g_loop_on{false};

static std::vector<uint8_t> g_pcm_data[SCENE_COUNT];
static double               g_pcm_duration[SCENE_COUNT] = {0};

void SignalHandler(int) {
    LOG("收到退出信号");
    g_running.store(false);
    g_loop_on.store(false);
}

bool LoadPcm(const std::string& path, std::vector<uint8_t>& out, double& dur) {
    struct stat st;
    if (stat(path.c_str(), &st) != 0) {
        ERR("找不到 PCM 文件: " + path);
        return false;
    }
    std::ifstream f(path, std::ios::binary);
    if (!f) { ERR("无法打开: " + path); return false; }
    out.resize(st.st_size);
    f.read(reinterpret_cast<char*>(out.data()), st.st_size);
    dur = static_cast<double>(st.st_size) / PCM_BYTES_SEC;
    return true;
}

/* =================================================================
 *                  头部控制器（底层 DDS 电机指令）
 *
 *  原理：通过发布 rt/lowcmd 控制 HEAD_PITCH(24) 和 HEAD_YAW(25)
 *  仅使能头部两个关节（mode=1），其余关节 mode=0 不干预
 *  后台线程以 ~100Hz 持续下发位置指令
 * ================================================================= */
static const std::string HG_CMD_TOPIC   = "rt/lowcmd";
static const std::string HG_STATE_TOPIC = "rt/lowstate";

constexpr int R1_NUM_MOTOR  = 26;
constexpr int HEAD_PITCH    = 24;
constexpr int HEAD_YAW      = 25;
constexpr int IDL_PITCH     = 29;   // HEAD_PITCH 在 IDL 中的索引
constexpr int IDL_YAW       = 30;   // HEAD_YAW 在 IDL 中的索引
constexpr float HEAD_KP_P   = 50.0f;
constexpr float HEAD_KD_P   = 2.0f;
constexpr float HEAD_KP_Y   = 10.0f;
constexpr float HEAD_KD_Y   = 0.1f;
constexpr int   HEAD_CTRL_HZ = 100;  // 控制频率

// 所有关节在 IDL 中的映射（复制自官方示例）
static const std::array<int, R1_NUM_MOTOR> JOINT_IDL_MAP = {
    0,1,2,3,4,5, 6,7,8,9,10,11, 12,13, 15,16,17,18,19, 22,23,24,25,26, 29,30
};

// CRC32（与官方示例一致）
static uint32_t Crc32Core(const uint32_t* ptr, uint32_t len) {
    uint32_t crc = 0xFFFFFFFF;
    const uint32_t poly = 0x04c11db7;
    for (uint32_t i = 0; i < len; ++i) {
        uint32_t data = ptr[i];
        for (int b = 0; b < 32; ++b) {
            if (crc & 0x80000000) { crc = (crc << 1) ^ poly; }
            else                  { crc <<= 1; }
            if (data & 0x80000000) crc ^= poly;
            data <<= 1;
        }
    }
    return crc;
}

class HeadController {
public:
    HeadController() = default;

    /** 初始化 DDS 通道（必须在 ChannelFactory::Init 之后调用） */
    bool Init() {
        try {
            publisher_.reset(
                new unitree::robot::ChannelPublisher<unitree_hg::msg::dds_::LowCmd_>(HG_CMD_TOPIC));
            publisher_->InitChannel();

            subscriber_.reset(
                new unitree::robot::ChannelSubscriber<unitree_hg::msg::dds_::LowState_>(HG_STATE_TOPIC));
            subscriber_->InitChannel(
                [this](const void* msg) { this->OnState(msg); }, 1);

            initialized_.store(true);
            LOG("[头部] DDS 通道初始化完成");
            return true;
        } catch (const std::exception& e) {
            WARN("[头部] DDS 初始化失败: " + std::string(e.what()));
            return false;
        }
    }

    /** 启动后台控制线程 */
    void Start() {
        if (!initialized_.load()) return;
        running_.store(true);
        ctrl_thread_ = std::make_unique<std::thread>(&HeadController::ControlLoop, this);
        LOG("[头部] 控制线程已启动 (" + std::to_string(HEAD_CTRL_HZ) + "Hz)");
    }

    /** 停止后台控制线程 */
    void Stop() {
        running_.store(false);
        if (ctrl_thread_ && ctrl_thread_->joinable()) {
            ctrl_thread_->join();
        }
        LOG("[头部] 控制线程已停止");
    }

    /** 设置头部目标角度（弧度） */
    void SetTarget(float pitch_rad, float yaw_rad) {
        target_pitch_.store(pitch_rad, std::memory_order_release);
        target_yaw_.store(yaw_rad, std::memory_order_release);
        active_.store(true, std::memory_order_release);
        LOG("[头部] 目标 → pitch=" + std::to_string(pitch_rad)
            + " yaw=" + std::to_string(yaw_rad));
    }

    /** 头部归零 */
    void Reset() {
        target_pitch_.store(0.0f, std::memory_order_release);
        target_yaw_.store(0.0f, std::memory_order_release);
        active_.store(false, std::memory_order_release);
        LOG("[头部] 归零");
    }

    /** 更新点头目标（外部振荡控制） */
    void SetNodTarget(float pitch_rad) {
        target_pitch_.store(pitch_rad, std::memory_order_release);
        target_yaw_.store(0.0f, std::memory_order_release);
        active_.store(true, std::memory_order_release);
    }

    bool IsActive()   const { return active_.load(std::memory_order_acquire); }
    bool IsReady()    const { return initialized_.load(); }
    float CurrentPitch() const { return current_pitch_.load(std::memory_order_acquire); }
    float CurrentYaw()   const { return current_yaw_.load(std::memory_order_acquire); }

private:
    /** 接收底层状态 */
    void OnState(const void* msg) {
        auto& ls = *static_cast<const unitree_hg::msg::dds_::LowState_*>(msg);
        // 检查 CRC
        if (ls.crc() != Crc32Core(reinterpret_cast<const uint32_t*>(&ls),
                                  (sizeof(unitree_hg::msg::dds_::LowState_) >> 2) - 1)) {
            return;
        }
        mode_machine_.store(ls.mode_machine(), std::memory_order_release);
        current_pitch_.store(ls.motor_state()[IDL_PITCH].q(), std::memory_order_release);
        current_yaw_.store(ls.motor_state()[IDL_YAW].q(), std::memory_order_release);
    }

    /** 后台控制循环（~100Hz） */
    void ControlLoop() {
        using namespace unitree_hg::msg::dds_;
        const auto interval = std::chrono::microseconds(1000000 / HEAD_CTRL_HZ);

        LOG("[头部] 控制循环启动, 等待首次状态...");

        // 等待首次状态到达
        for (int i = 0; i < 50 && running_.load(); ++i)
            std::this_thread::sleep_for(100ms);
        LOG("[头部] 当前角度 pitch=" + std::to_string(CurrentPitch())
            + " yaw=" + std::to_string(CurrentYaw())
            + " mode_machine=" + std::to_string(mode_machine_.load()));

        while (running_.load()) {
            auto t_start = std::chrono::steady_clock::now();

            LowCmd_ cmd;
            cmd.mode_pr()      = 0;  // PR mode
            cmd.mode_machine() = mode_machine_.load();

            // 填充所有 31 个 IDL 电机槽位
            for (int i = 0; i <= IDL_YAW; ++i) {
                cmd.motor_cmd()[i].mode() = 0;
                cmd.motor_cmd()[i].tau()  = 0;
                cmd.motor_cmd()[i].q()    = 0;
                cmd.motor_cmd()[i].dq()   = 0;
                cmd.motor_cmd()[i].kp()   = 0;
                cmd.motor_cmd()[i].kd()   = 0;
            }

            // 只使能头部两个关节
            float tp = target_pitch_.load(std::memory_order_acquire);
            float ty = target_yaw_.load(std::memory_order_acquire);

            cmd.motor_cmd()[IDL_PITCH].mode() = 1;
            cmd.motor_cmd()[IDL_PITCH].q()    = tp;
            cmd.motor_cmd()[IDL_PITCH].dq()   = 0;
            cmd.motor_cmd()[IDL_PITCH].kp()   = HEAD_KP_P;
            cmd.motor_cmd()[IDL_PITCH].kd()   = HEAD_KD_P;

            cmd.motor_cmd()[IDL_YAW].mode() = 1;
            cmd.motor_cmd()[IDL_YAW].q()    = ty;
            cmd.motor_cmd()[IDL_YAW].dq()   = 0;
            cmd.motor_cmd()[IDL_YAW].kp()   = HEAD_KP_Y;
            cmd.motor_cmd()[IDL_YAW].kd()   = HEAD_KD_Y;

            cmd.crc() = Crc32Core(reinterpret_cast<const uint32_t*>(&cmd),
                                  (sizeof(cmd) >> 2) - 1);

            publisher_->Write(cmd);

            auto elapsed = std::chrono::steady_clock::now() - t_start;
            if (elapsed < interval)
                std::this_thread::sleep_for(interval - elapsed);
        }
    }

    // --- DDS ---
    unitree::robot::ChannelPublisherPtr<unitree_hg::msg::dds_::LowCmd_>   publisher_;
    unitree::robot::ChannelSubscriberPtr<unitree_hg::msg::dds_::LowState_> subscriber_;

    // --- 状态 ---
    std::atomic<float>   target_pitch_{0};
    std::atomic<float>   target_yaw_{0};
    std::atomic<float>   current_pitch_{0};
    std::atomic<float>   current_yaw_{0};
    std::atomic<bool>    running_{false};
    std::atomic<bool>    active_{false};
    std::atomic<bool>    initialized_{false};
    std::atomic<uint8_t> mode_machine_{0};

    std::unique_ptr<std::thread> ctrl_thread_;
};

/* =================================================================
 *                     执行单次场景
 * ================================================================= */
void PlayScene(int id,
               std::shared_ptr<unitree::robot::g1::AudioClient> audio,
               std::shared_ptr<unitree::robot::g1::G1ArmActionClient> arm,
               bool arm_ok,
               HeadController* head)
{
    if (id < 0 || id >= SCENE_COUNT) return;
    if (g_pcm_data[id].empty()) {
        WARN("场景 " + std::to_string(id) + " PCM 为空，跳过");
        return;
    }

    const auto& s   = SCENES[id];
    auto&       pcm = g_pcm_data[id];
    double      dur = g_pcm_duration[id];

    LOG("▶ 触发 " + std::string(s.key_name) + " [音频=" + s.pcm_file
        + ", 动作=" + s.action_name + "(id=" + std::to_string(s.action_id) + ")"
        + ", 时长=" + std::to_string(dur) + "s"
        + (s.use_head ? ", 头部=联动" : "") + "]");

    /* 🟢 LED 绿 */
    audio->LedControl(0, 255, 0);

    /* ── 头部动作：场景开始时设定目标 ── */
    if (s.use_head && head && head->IsReady()) {
        if (s.head_nod) {
            // 点头模式：初始位置设为低头
            head->SetNodTarget(-s.head_pitch_rad);
        } else {
            head->SetTarget(s.head_pitch_rad, s.head_yaw_rad);
        }
    }

    /* 发送 PCM 流 */
    std::ostringstream sid;
    sid << "ctrl_" << id << "_"
        << std::chrono::steady_clock::now().time_since_epoch().count();
    std::string stream_id = sid.str();

    size_t total  = pcm.size();
    size_t offset = 0;
    int nod_phase = 0;                // 点头阶段计数
    int nod_period_ms = 600;          // 点头周期 ~600ms
    int nod_accum_ms = 0;
    while (offset < total && g_running.load()) {
        size_t n = std::min(static_cast<size_t>(CHUNK_SIZE), total - offset);
        std::vector<uint8_t> chunk(pcm.begin() + offset, pcm.begin() + offset + n);
        audio->PlayStream("r1_ctrl_v2", stream_id, chunk);
        offset += n;

        /* ── 点头：每 100ms 更新头部目标，实现正弦点头 ── */
        if (s.use_head && s.head_nod && head && head->IsReady()) {
            nod_accum_ms += 100;
            if (nod_accum_ms >= nod_period_ms) {
                nod_accum_ms = 0;
                nod_phase++;
                float angle = s.head_pitch_rad * sin(nod_phase * M_PI / 2.0);
                head->SetNodTarget(angle);
            }
        }

        std::this_thread::sleep_for(100ms);
    }
    LOG("  PCM 发送完毕 (" + std::to_string(total / 1024) + "KB)");

    /* 触发手臂动作 */
    if (arm_ok) {
        int ret = arm->ExecuteAction(s.action_id);
        if (ret != 0) {
            WARN("  动作执行失败: " + std::string(s.action_name)
                 + " (id=" + std::to_string(s.action_id)
                 + ") 返回码=" + std::to_string(ret));
        }
    }

    /* 等待音频播完 */
    int wait_ms = static_cast<int>(dur * 1000) + 500;
    int waited = 0;
    while (waited < wait_ms && g_running.load()) {
        std::this_thread::sleep_for(100ms);
        waited += 100;

        /* 点头：等待期间继续点头 */
        if (s.use_head && s.head_nod && head && head->IsReady()) {
            nod_accum_ms += 100;
            if (nod_accum_ms >= nod_period_ms) {
                nod_accum_ms = 0;
                nod_phase++;
                float angle = s.head_pitch_rad * sin(nod_phase * M_PI / 2.0);
                head->SetNodTarget(angle);
            }
        }
    }

    /* ── 头部归零 ── */
    if (s.use_head && head && head->IsReady()) {
        head->Reset();
        // 等待头部归位（给电机一点时间）
        std::this_thread::sleep_for(300ms);
    }

    /* 结束 */
    audio->PlayStop("r1_ctrl_v2");
    if (arm_ok) arm->ExecuteAction(ACT_RELEASE);
    audio->LedControl(0, 0, 0);

    LOG("  ✓ 场景完成");
}

/* =================================================================
 *                         遥控器解析
 * ================================================================= */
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
        right.Update(key.bits.right);
        up.Update(key.bits.up);
        a.Update(key.bits.A); b.Update(key.bits.B);
        x.Update(key.bits.X); y.Update(key.bits.Y);
    }
    bool RightA() const { return right.on_press && a.pressed; }
    bool RightB() const { return right.on_press && b.pressed; }
    bool RightX() const { return right.on_press && x.pressed; }
    bool RightY() const { return right.on_press && y.pressed; }
    bool UpA()    const { return up.on_press && a.pressed; }

    struct Btn { bool pressed=false, on_press=false;
        void Update(bool s) { on_press=s&&!pressed; pressed=s; }
    };
    Btn right, up, a, b, x, y;
private:
    KeyUnion key;
};

/* =================================================================
 *                           主程序入口
 * ================================================================= */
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
    LOG("══════ R1 厨余分类引导 V2（带头部控制）启动 ══════");
    LOG("网络接口: " + network);

    /* ── DDS ── */
    unitree::robot::ChannelFactory::Instance()->Init(0, network.c_str());
    LOG("DDS 初始化完成");

    /* ── 语音 ── */
    auto audio = std::make_shared<unitree::robot::g1::AudioClient>();
    try {
        audio->Init();
        audio->SetTimeout(5.0f);
        audio->SetVolume(VOLUME);
        LOG("语音服务就绪 (音量=" + std::to_string(VOLUME) + ")");
    } catch (...) { ERR("语音服务初始化失败"); return 1; }

    /* ── 手臂 ── */
    auto arm = std::make_shared<unitree::robot::g1::G1ArmActionClient>();
    bool arm_ok = false;
    try {
        arm->Init();
        arm->SetTimeout(10.0f);
        std::this_thread::sleep_for(500ms);
        LOG("手臂服务就绪");
        arm_ok = true;
    } catch (...) { WARN("手臂服务不可用，仅语音"); }

    /* ── 头部控制 ── */
    HeadController head;
    bool head_ok = head.Init();
    if (head_ok) {
        head.Start();
        LOG("头部控制就绪");
    } else {
        WARN("头部控制不可用（底层 DDS 通道初始化失败），仅语音+手臂");
    }

    /* ── PCM ── */
    LOG("加载 PCM 音频...");
    for (int i = 0; i < SCENE_COUNT; ++i) {
        std::string path = std::string(PCM_DIR) + SCENES[i].pcm_file;
        if (LoadPcm(path, g_pcm_data[i], g_pcm_duration[i])) {
            LOG("  ✅ " + std::string(SCENES[i].pcm_file)
                + " (" + std::to_string(g_pcm_data[i].size()/1024) + "KB, "
                + std::to_string(g_pcm_duration[i]) + "s)");
        } else {
            ERR("  ❌ " + std::string(SCENES[i].pcm_file) + " 未找到");
        }
    }

    /* ── 遥控器 ── */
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

    /* 欢迎信息 */
    std::cout << "\n============================================================\n"
              << "  R1 厨余分类引导 V2（头部控制升级版）\n"
              << "============================================================\n"
              << "  按键控制:\n";
    for (int i = 0; i < SCENE_COUNT; ++i) {
        std::cout << "    " << SCENES[i].key_name << " → "
                  << SCENES[i].action_name
                  << (SCENES[i].use_head ? " 🗣️+头部联动" : "")
                  << "\n";
    }
    std::cout << "    ↑+A → 四场景循环 (间隔 " << LOOP_GAP_SEC
              << "s, 按一次开再按关)\n"
              << "  头部状态: " << (head_ok ? "✅ 就绪" : "❌ 不可用") << "\n"
              << "============================================================\n\n";

    /* ==================== 主循环 ==================== */
    while (g_running.load()) {
        { std::lock_guard<std::mutex> lk(mx); gp.Update(msg); }

        /* ── ↑+A: 循环模式切换 ── */
        if (gp.UpA()) {
            if (g_loop_on.load()) {
                g_loop_on.store(false);
                LOG("[↑+A] ⏸ 循环模式 停止");
            } else {
                g_loop_on.store(true);
                LOG("[↑+A] ▶ 循环模式 开始 (4场景,间隔"
                    + std::to_string(LOOP_GAP_SEC) + "s)");
            }
            std::this_thread::sleep_for(400ms);
        }

        /* ── 单键模式 ── */
        if (!g_loop_on.load()) {
            int scene_id = -1;
            if (gp.RightA())      scene_id = 0;
            else if (gp.RightB()) scene_id = 1;
            else if (gp.RightX()) scene_id = 2;
            else if (gp.RightY()) scene_id = 3;

            if (scene_id >= 0 && !g_busy.load() && !g_pcm_data[scene_id].empty()) {
                g_busy.store(true);
                PlayScene(scene_id, audio, arm, arm_ok,
                          head_ok ? &head : nullptr);
                g_busy.store(false);
                std::this_thread::sleep_for(COOLDOWN_MS * 1ms);
            }
        }

        /* ── 循环模式 ── */
        if (g_loop_on.load() && !g_busy.load()) {
            g_busy.store(true);
            for (int i = 0; i < SCENE_COUNT && g_loop_on.load() && g_running.load(); ++i) {
                if (g_pcm_data[i].empty()) continue;
                PlayScene(i, audio, arm, arm_ok,
                          head_ok ? &head : nullptr);

                if (i < SCENE_COUNT - 1 && g_loop_on.load()) {
                    LOG("  ⏸ 等待 " + std::to_string(LOOP_GAP_SEC) + "s...");
                    int waited = 0;
                    while (waited < LOOP_GAP_SEC * 1000 && g_running.load() && g_loop_on.load()) {
                        std::this_thread::sleep_for(100ms);
                        waited += 100;
                        { std::lock_guard<std::mutex> lk(mx); gp.Update(msg); }
                        if (gp.UpA()) {
                            g_loop_on.store(false);
                            LOG("[↑+A] ⏸ 循环模式 停止");
                            std::this_thread::sleep_for(400ms);
                            break;
                        }
                    }
                }
            }
            g_busy.store(false);
            std::this_thread::sleep_for(COOLDOWN_MS * 1ms);
        }

        std::this_thread::sleep_for(50ms);
    }

    /* ── 安全退出 ── */
    LOG("安全退出中...");
    g_loop_on.store(false);
    head.Reset();
    head.Stop();
    if (arm_ok) arm->ExecuteAction(ACT_RELEASE);
    audio->LedControl(0, 0, 0);
    LOG("程序已退出");
    return 0;
}
