/**
 * =============================================================
 * Unitree R1 — 遥控器控制中心（双语言版：普通话 / 粤语）
 * Remote Control: Single-shot + Loop mode + F1 language toggle
 *
 * 按键操作：
 *   F1      → 切换语言（普通话 ⇄ 粤语），LED 颜色变化提示
 *   → + A   → 话术1 + 左手打招呼（单次）
 *   → + B   → 话术2 + 右手指向分类区（单次）
 *   → + X   → 话术3 + 左手高举招手（单次）
 *   → + Y   → 话术4 + 摆手指向分类区（单次）
 *   ↑ + A   → 四场景循环模式 开始/停止（间隔3秒）
 *
 * LED 指示：
 *   普通话模式 → 绿灯  |  粤语模式 → 蓝灯
 *
 * 日志位置：
 *   实时: sudo journalctl -u r1-canteen.service -f
 *   文件: /home/unitree/r1_ctrl.log
 *
 * 编译 & 运行:
 *   g++ -std=c++17 r1_remote_ctrl.cpp \
 *       -I./include -I./thirdparty/include/ddscxx \
 *       -L./lib/aarch64 -L./thirdparty/lib/aarch64 \
 *       -lunitree_sdk2 -lddscxx -lddsc -lpthread \
 *       -Wl,-rpath,./lib/aarch64:./thirdparty/lib/aarch64 \
 *       -o r1_remote_ctrl
 *   ./r1_remote_ctrl eth10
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

/* ============ 时间戳日志（同时输出到 stdout 和本地文件）============ */
static constexpr const char* LOG_FILE = "/home/unitree/r1_ctrl.log";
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

/* ==================== 4 个场景（双语言）==================== */
static constexpr const char* PCM_DIR     = "/home/unitree/voice_pack/audio_canteen/";
static constexpr const char* PCM_DIR_CAN = "/home/unitree/voice_pack/audio_canteen_can/";

struct Scene {
    const char* pcm_file;       // 普通话 PCM 文件名
    const char* pcm_file_can;   // 粤语 PCM 文件名
    int32_t     action_id;
    const char* action_name;
    const char* key_name;
    // 供日志显示用的场景名称
    const char* scene_desc;
};

static const Scene SCENES[] = {
    {"phrase_01.pcm",     "phrase_01_can.pcm",     25, "左手打招呼",     "→+A", "场景1:欢迎引导"},
    {"phrase_02.pcm",     "phrase_02_can.pcm",     23, "右手指向分类区", "→+B", "场景2:分类说明"},
    {"phrase_03.pcm",     "phrase_03_can.pcm",     26, "左手高举招手",   "→+X", "场景3:处理提示"},
    {"phrase_04.pcm",     "phrase_04_can.pcm",     22, "摆手指向分类区", "→+Y", "场景4:答疑引导"},
};
static constexpr int SCENE_COUNT = sizeof(SCENES) / sizeof(SCENES[0]);
/* =============================================================== */

static constexpr uint8_t VOLUME       = 100;
static constexpr int     ACT_RELEASE  = 99;
static constexpr int     COOLDOWN_MS  = 800;
static constexpr int     CHUNK_SIZE   = 32000;
static constexpr int     LOOP_GAP_SEC = 3;   // 循环模式间隔

static constexpr int PCM_RATE      = 16000;
static constexpr int PCM_CHANNELS  = 1;
static constexpr int PCM_BYTES_SEC = PCM_RATE * PCM_CHANNELS * 2;

static std::atomic<bool> g_running{true};
static std::atomic<bool> g_busy{false};
static std::atomic<bool> g_loop_on{false};       // ↑+A 循环模式
static std::atomic<bool> g_lang_cantonese{false}; // false=普通话 true=粤语

// 双语言 PCM 数据
static std::vector<uint8_t> g_pcm_cn[SCENE_COUNT];      // 普通话
static std::vector<uint8_t> g_pcm_can[SCENE_COUNT];     // 粤语
static double               g_pcm_cn_dur[SCENE_COUNT] = {0};
static double               g_pcm_can_dur[SCENE_COUNT] = {0};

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

/** 获取当前语言模式下指定场景的 PCM 数据引用 */
inline std::vector<uint8_t>& GetPcm(int scene_id) {
    return g_lang_cantonese.load() ? g_pcm_can[scene_id] : g_pcm_cn[scene_id];
}
inline double GetPcmDuration(int scene_id) {
    return g_lang_cantonese.load() ? g_pcm_can_dur[scene_id] : g_pcm_cn_dur[scene_id];
}
inline const char* GetPcmFile(int scene_id) {
    return g_lang_cantonese.load() ? SCENES[scene_id].pcm_file_can
                                   : SCENES[scene_id].pcm_file;
}
inline const char* GetLangLabel() {
    return g_lang_cantonese.load() ? "粤语" : "普通话";
}

/** 执行单次场景：播放 PCM + 触发动作 */
void PlayScene(int id,
               std::shared_ptr<unitree::robot::g1::AudioClient> audio,
               std::shared_ptr<unitree::robot::g1::G1ArmActionClient> arm,
               bool arm_ok)
{
    if (id < 0 || id >= SCENE_COUNT) return;

    auto& pcm = GetPcm(id);
    if (pcm.empty()) {
        WARN("场景 " + std::to_string(id) + " PCM 为空，跳过");
        return;
    }

    const auto& s   = SCENES[id];
    double      dur = GetPcmDuration(id);
    const char* pcm_name = GetPcmFile(id);

    LOG("▶ 触发 " + std::string(s.key_name) + " [" + GetLangLabel()
        + " | 音频=" + pcm_name
        + " | 动作=" + s.action_name + "(id=" + std::to_string(s.action_id) + ")"
        + " | 时长=" + std::to_string(dur) + "s]");

    /* LED 颜色：普通话=绿, 粤语=蓝 */
    if (g_lang_cantonese.load())
        audio->LedControl(0, 100, 255);   // 蓝色
    else
        audio->LedControl(0, 255, 0);     // 绿色

    /* 发送 PCM 流 */
    std::ostringstream sid;
    sid << "ctrl_" << id << "_"
        << std::chrono::steady_clock::now().time_since_epoch().count();
    std::string stream_id = sid.str();

    size_t total  = pcm.size();
    size_t offset = 0;
    while (offset < total) {
        size_t n = std::min(static_cast<size_t>(CHUNK_SIZE), total - offset);
        std::vector<uint8_t> chunk(pcm.begin() + offset, pcm.begin() + offset + n);
        audio->PlayStream("r1_ctrl", stream_id, chunk);
        offset += n;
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
    }

    /* 结束 */
    audio->PlayStop("r1_ctrl");
    if (arm_ok) arm->ExecuteAction(ACT_RELEASE);
    audio->LedControl(0, 0, 0);

    LOG("  ✓ 场景完成");
}

/** LED 闪烁提示语言切换 */
void FlashLangLed(std::shared_ptr<unitree::robot::g1::AudioClient> audio,
                  bool is_cantonese)
{
    // 粤语 → 蓝灯闪烁两次；普通话 → 绿灯闪烁两次
    uint8_t r = is_cantonese ? 0   : 0;
    uint8_t g = is_cantonese ? 100 : 255;
    uint8_t b = is_cantonese ? 255 : 0;

    for (int i = 0; i < 2; ++i) {
        audio->LedControl(r, g, b);
        std::this_thread::sleep_for(200ms);
        audio->LedControl(0, 0, 0);
        std::this_thread::sleep_for(150ms);
    }
}

/* ========== 遥控器 ========== */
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
        f1.Update(key.bits.F1);
    }
    bool RightA() const { return right.on_press && a.pressed; }
    bool RightB() const { return right.on_press && b.pressed; }
    bool RightX() const { return right.on_press && x.pressed; }
    bool RightY() const { return right.on_press && y.pressed; }
    bool UpA()    const { return up.on_press && a.pressed; }
    bool F1Down() const { return f1.on_press; }

    struct Btn { bool pressed=false, on_press=false;
        void Update(bool s) { on_press=s&&!pressed; pressed=s; }
    };
    Btn right, up, a, b, x, y, f1;
private:
    KeyUnion key;
};
/* =================================================== */

int main(int argc, char const* argv[]) {
    if (argc < 2) {
        std::cerr << "用法: " << argv[0] << " <网络接口>\n";
        return 1;
    }

    std::string network = argv[1];
    std::signal(SIGINT, SignalHandler);
    std::signal(SIGTERM, SignalHandler);

    /* 清空旧日志，开始新会话 */
    { std::ofstream f(LOG_FILE, std::ios::trunc); }
    LOG("══════ R1 厨余分类引导启动（双语言版）══════");
    LOG("网络接口: " + network);

    /* DDS */
    unitree::robot::ChannelFactory::Instance()->Init(0, network.c_str());
    LOG("DDS 初始化完成");

    /* 语音 */
    auto audio = std::make_shared<unitree::robot::g1::AudioClient>();
    try {
        audio->Init();
        audio->SetTimeout(5.0f);
        audio->SetVolume(VOLUME);
        LOG("语音服务就绪 (音量=" + std::to_string(VOLUME) + ")");
    } catch (...) { ERR("语音服务初始化失败"); return 1; }

    /* 手臂 */
    auto arm = std::make_shared<unitree::robot::g1::G1ArmActionClient>();
    bool arm_ok = false;
    try {
        arm->Init();
        arm->SetTimeout(10.0f);
        std::this_thread::sleep_for(500ms);
        LOG("手臂服务就绪");
        arm_ok = true;
    } catch (...) { WARN("手臂服务不可用，仅语音"); }

    /* ======== 加载双语言 PCM ======== */
    LOG("加载普通话 PCM 音频...");
    for (int i = 0; i < SCENE_COUNT; ++i) {
        std::string path = std::string(PCM_DIR) + SCENES[i].pcm_file;
        if (LoadPcm(path, g_pcm_cn[i], g_pcm_cn_dur[i])) {
            LOG("  ✅ [CN] " + std::string(SCENES[i].pcm_file)
                + " (" + std::to_string(g_pcm_cn[i].size()/1024) + "KB, "
                + std::to_string(g_pcm_cn_dur[i]) + "s)");
        } else {
            ERR("  ❌ [CN] " + std::string(SCENES[i].pcm_file) + " 未找到");
        }
    }

    LOG("加载粤语 PCM 音频...");
    for (int i = 0; i < SCENE_COUNT; ++i) {
        std::string path = std::string(PCM_DIR_CAN) + SCENES[i].pcm_file_can;
        if (LoadPcm(path, g_pcm_can[i], g_pcm_can_dur[i])) {
            LOG("  ✅ [CAN] " + std::string(SCENES[i].pcm_file_can)
                + " (" + std::to_string(g_pcm_can[i].size()/1024) + "KB, "
                + std::to_string(g_pcm_can_dur[i]) + "s)");
        } else {
            ERR("  ❌ [CAN] " + std::string(SCENES[i].pcm_file_can) + " 未找到");
        }
    }
    /* ================================== */

    /* 遥控器 */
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
              << "  按键控制 (双语言版):\n";
    for (int i = 0; i < SCENE_COUNT; ++i)
        std::cout << "    " << SCENES[i].key_name << " → "
                  << SCENES[i].action_name << " (单次)\n";
    std::cout << "    ↑+A → 四场景循环 (间隔 " << LOOP_GAP_SEC << "s, 按一次开再按关)\n"
              << "    F1  → 切换语言 (普通话 ⇄ 粤语)\n"
              << "  LED: 绿灯=普通话  蓝灯=粤语\n"
              << "============================================================\n\n";

    // 初始亮绿灯（普通话模式）
    audio->LedControl(0, 255, 0);
    std::this_thread::sleep_for(300ms);
    audio->LedControl(0, 0, 0);

    /* ==================== 主循环 ==================== */
    while (g_running.load()) {
        { std::lock_guard<std::mutex> lk(mx); gp.Update(msg); }

        /* ── F1: 语言切换 ── */
        if (gp.F1Down()) {
            bool new_lang = !g_lang_cantonese.load();
            g_lang_cantonese.store(new_lang);
            LOG("[F1] 🔄 切换语言 → " + std::string(new_lang ? "粤语" : "普通话"));
            FlashLangLed(audio, new_lang);
        }

        /* ── ↑+A: 循环模式切换 ── */
        if (gp.UpA()) {
            if (g_loop_on.load()) {
                g_loop_on.store(false);
                LOG("[↑+A] ⏸ 循环模式 停止");
            } else {
                g_loop_on.store(true);
                LOG("[↑+A] ▶ 循环模式 开始 (4场景,间隔"
                    + std::to_string(LOOP_GAP_SEC) + "s, "
                    + GetLangLabel() + ")");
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

            if (scene_id >= 0 && !g_busy.load() && !GetPcm(scene_id).empty()) {
                g_busy.store(true);
                PlayScene(scene_id, audio, arm, arm_ok);
                g_busy.store(false);
                std::this_thread::sleep_for(COOLDOWN_MS * 1ms);
            }
        }

        /* ── 循环模式 ── */
        if (g_loop_on.load() && !g_busy.load()) {
            g_busy.store(true);
            for (int i = 0; i < SCENE_COUNT && g_loop_on.load() && g_running.load(); ++i) {
                if (GetPcm(i).empty()) continue;
                PlayScene(i, audio, arm, arm_ok);

                /* 间隔（期间检查停止按键） */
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

    /* 退出 */
    LOG("安全退出中...");
    if (arm_ok) arm->ExecuteAction(ACT_RELEASE);
    audio->LedControl(0, 0, 0);
    LOG("程序已退出");
    return 0;
}
