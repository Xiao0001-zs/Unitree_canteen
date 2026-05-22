/**
 * =============================================================
 * Unitree R1 — 动作执行时长测量工具（简化版）
 * 直接测量 ExecuteAction 的阻塞时长
 *
 * 使用方法：
 *   g++ -std=c++17 test_action_duration2.cpp \
 *       -I./include -I./thirdparty/include/ddscxx \
 *       -L./lib/aarch64 -L./thirdparty/lib/aarch64 \
 *       -lunitree_sdk2 -lddscxx -lddsc -lpthread \
 *       -Wl,-rpath,./lib/aarch64:./thirdparty/lib/aarch64 \
 *       -o test_action_duration2
 *   ./test_action_duration2 eth10
 * =============================================================
 */

#include <chrono>
#include <csignal>
#include <cstdint>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <memory>
#include <string>
#include <thread>
#include <vector>

#include "unitree/robot/channel/channel_factory.hpp"
#include "unitree/robot/g1/arm/g1_arm_action_client.hpp"

static constexpr const char* LOG_FILE = "/home/unitree/action_duration.log";
static constexpr int32_t ACT_RELEASE = 99;

static std::atomic<bool> g_running{true};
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

/* ============ 获取动作列表 ============ */
struct ActionInfo {
    int32_t id;
    std::string name;
};

std::vector<ActionInfo> GetAllActions(
    std::shared_ptr<unitree::robot::g1::G1ArmActionClient> arm)
{
    std::vector<ActionInfo> result;

    // 方法1：通过 GetActionList 获取 JSON 并简单解析
    std::string data;
    int ret = arm->GetActionList(data);
    if (ret == 0 && !data.empty()) {
        // 简单解析 [{"id":12,"name":"xx"},...]
        size_t pos = 0;
        while ((pos = data.find("\"id\"", pos)) != std::string::npos) {
            size_t id_start = data.find(':', pos);
            if (id_start == std::string::npos) break;
            id_start++; // skip ':'
            while (data[id_start] == ' ') id_start++;
            size_t id_end = data.find_first_of(",}", id_start);
            if (id_end == std::string::npos) break;
            int32_t id = std::stoi(data.substr(id_start, id_end - id_start));

            // 找 name
            size_t name_pos = data.find("\"name\"", id_end);
            if (name_pos == std::string::npos) break;
            size_t colon = data.find(':', name_pos);
            if (colon == std::string::npos) break;
            size_t q1 = data.find('"', colon + 1);
            if (q1 == std::string::npos) break;
            size_t q2 = data.find('"', q1 + 1);
            if (q2 == std::string::npos) break;

            ActionInfo info;
            info.id = id;
            info.name = data.substr(q1 + 1, q2 - q1 - 1);
            result.push_back(info);
            pos = q2;
        }
    }

    // 方法2：回退到 SDK 内置 action_map
    if (result.empty()) {
        LOG("JSON 解析失败，使用 SDK 内置 action_map");
        for (const auto& [name, id] : arm->action_map) {
            ActionInfo info;
            info.id = id;
            info.name = name;
            result.push_back(info);
        }
    }

    return result;
}

/* 去掉重复 ID */
std::vector<ActionInfo> Deduplicate(const std::vector<ActionInfo>& in) {
    std::vector<ActionInfo> out;
    for (const auto& a : in) {
        bool found = false;
        for (const auto& b : out) {
            if (b.id == a.id) { found = true; break; }
        }
        if (!found) out.push_back(a);
    }
    return out;
}
/* =============================================== */

/* ============ 测量单个动作 ============ */
int64_t MeasureAction(
    std::shared_ptr<unitree::robot::g1::G1ArmActionClient> arm,
    int32_t action_id)
{
    // 先释放手臂，确保干净状态
    arm->ExecuteAction(ACT_RELEASE);
    std::this_thread::sleep_for(std::chrono::milliseconds(500));

    LOG("  触发动作 id=" + std::to_string(action_id));
    auto t0 = std::chrono::steady_clock::now();

    int ret = arm->ExecuteAction(action_id);
    auto t1 = std::chrono::steady_clock::now();

    // ExecuteAction 的返回值：
    //   0 = 成功触发（可能是阻塞等到完成，也可能是立即返回）
    //   非0 = 失败
    if (ret != 0) {
        ERR("  ExecuteAction 返回 " + std::to_string(ret) + "，跳过");
        return -1;
    }

    auto blocking_ms = std::chrono::duration_cast<std::chrono::milliseconds>(t1 - t0).count();

    if (blocking_ms > 200) {
        // 阻塞型：ExecuteAction 等到动作完成后才返回
        LOG("  阻塞型动作，ExecuteAction 耗时 " + std::to_string(blocking_ms) + "ms");
        // 确保手臂回到释放状态
        std::this_thread::sleep_for(std::chrono::milliseconds(500));
        arm->ExecuteAction(ACT_RELEASE);
        return blocking_ms;
    }

    // 非阻塞型：ExecuteAction 立即返回，动作在后台执行
    // 通过轮询 ExecuteAction(ACT_RELEASE) 判断是否完成
    //  返回 0 = 释放成功 = 上一个动作已完成
    LOG("  非阻塞型动作，开始轮询...");
    int poll_count = 0;
    while (g_running.load()) {
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        poll_count++;

        int rel_ret = arm->ExecuteAction(ACT_RELEASE);
        if (rel_ret == 0) {
            // 释放成功，说明动作已完成
            auto t2 = std::chrono::steady_clock::now();
            auto duration_ms = std::chrono::duration_cast<std::chrono::milliseconds>(t2 - t0).count();
            LOG("  轮询完成，总耗时 " + std::to_string(duration_ms) + "ms");
            return duration_ms;
        }

        // 超时保护：30 秒
        if (poll_count > 300) {
            ERR("  动作超时（>30s），强制释放");
            arm->ExecuteAction(ACT_RELEASE);
            return -1;
        }
    }
    return -1;
}
/* ============================================= */

void SignalHandler(int) {
    g_running.store(false);
}

int main(int argc, char const* argv[]) {
    if (argc < 2) {
        std::cerr << "用法: " << argv[0] << " <网络接口>\n";
        return 1;
    }

    std::string network = argv[1];
    std::signal(SIGINT, SignalHandler);
    std::signal(SIGTERM, SignalHandler);

    { std::ofstream f(LOG_FILE, std::ios::trunc); }
    LOG("===========================================");
    LOG("  动作时长测量工具（简化版）");
    LOG("===========================================");
    LOG("网络接口: " + network);

    unitree::robot::ChannelFactory::Instance()->Init(0, network.c_str());
    LOG("DDS 初始化完成");

    auto arm = std::make_shared<unitree::robot::g1::G1ArmActionClient>();
    try {
        arm->Init();
        arm->SetTimeout(10.0f);
        std::this_thread::sleep_for(std::chrono::milliseconds(500));
        LOG("手臂服务就绪");
    } catch (...) {
        ERR("手臂服务初始化失败");
        return 1;
    }

    auto actions = Deduplicate(GetAllActions(arm));
    if (actions.empty()) {
        ERR("未获取到任何动作");
        return 1;
    }
    LOG("共 " + std::to_string(actions.size()) + " 个动作，开始测量...");

    // 输出 CSV 头
    std::cout << "\nid,name,duration_ms,is_blocking\n";

    std::this_thread::sleep_for(std::chrono::seconds(1));

    for (size_t i = 0; i < actions.size() && g_running.load(); ++i) {
        const auto& a = actions[i];
        LOG("[" + std::to_string(i+1) + "/" + std::to_string(actions.size()) +
             "] 测量 id=" + std::to_string(a.id) + " (" + a.name + ")");

        int64_t ms = MeasureAction(arm, a.id);
        if (ms > 0) {
            std::cout << a.id << "," << a.name << "," << ms << "\n";
        } else {
            std::cout << a.id << "," << a.name << ",ERROR\n";
        }

        // 动作间休息 2 秒，避免 7401
        std::this_thread::sleep_for(std::chrono::seconds(2));
    }

    LOG("===========================================");
    LOG("  测量完成");
    LOG("===========================================");
    return 0;
}
