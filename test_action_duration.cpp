/**
 * =============================================================
 * Unitree R1 — 动作执行时长测量工具
 * Test Action Duration: Measure execution time for all actions
 *
 * 功能：
 *   1. 查询所有可用动作
 *   2. 依次执行每个动作
 *   3. 测量每个动作的实际执行时长
 *   4. 输出 CSV 格式结果（方便保存到文件）
 *
 * 使用方法：
 *   g++ -std=c++17 test_action_duration.cpp \
 *       -I./include -I./thirdparty/include/ddscxx \
 *       -L./lib/aarch64 -L./thirdparty/lib/aarch64 \
 *       -lunitree_sdk2 -lddscxx -lddsc -lpthread \
 *       -Wl,-rpath,./lib/aarch64:./thirdparty/lib/aarch64 \
 *       -o test_action_duration
 *   ./test_action_duration eth10
 *
 * 输出格式（CSV）：
 *   id,name,duration_ms
 *   12,blow_kiss_with_left_hand,3500
 *   13,blow_kiss_with_right_hand,3200
 *   ...
 *
 * 日志文件：
 *   /home/unitree/action_duration.log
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
#include <sys/stat.h>

using namespace std::chrono_literals;

#include "unitree/robot/channel/channel_factory.hpp"
#include "unitree/robot/g1/arm/g1_arm_action_client.hpp"

static constexpr const char* LOG_FILE = "/home/unitree/action_duration.log";
static constexpr int32_t ACT_RELEASE = 99;
static constexpr int     ACTION_TIMEOUT_SEC = 30;  // 单个动作最长等待 30 秒

static std::atomic<bool> g_running{true};

/* ============ 日志 ============ */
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
/* ============================== */

/* ============ 获取所有可用动作 ============ */
struct ActionInfo {
    int32_t id;
    std::string name;
};

std::vector<ActionInfo> GetAllActions(
    std::shared_ptr<unitree::robot::g1::G1ArmActionClient> arm)
{
    std::vector<ActionInfo> result;

    // 方法 1：通过 GetActionList() 获取 JSON，手动解析
    std::string data;
    int ret = arm->GetActionList(data);
    if (ret == 0 && !data.empty()) {
        // 简单的 JSON 解析（不依赖 nlohmann/json）
        // 格式：[{"id": 12, "name": "blow_kiss_with_left_hand"}, ...]
        size_t pos = 0;
        while ((pos = data.find("\"id\"", pos)) != std::string::npos) {
            // 提取 id
            size_t id_start = data.find(':', pos) + 1;
            size_t id_end = data.find(',', id_start);
            if (id_end == std::string::npos) break;
            int32_t id = std::stoi(data.substr(id_start, id_end - id_start));

            // 提取 name
            size_t name_start = data.find("\"name\"", id_end) + 7;
            name_start = data.find('"', name_start) + 1;
            size_t name_end = data.find('"', name_start);

            ActionInfo info;
            info.id = id;
            info.name = data.substr(name_start, name_end - name_start);
            result.push_back(info);

            pos = name_end;
        }
    }

    // 方法 2：如果 JSON 解析失败，使用 SDK 内置的 action_map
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
/* ========================================== */

/* ============ 测量单个动作时长 ============ */
int64_t MeasureAction(
    std::shared_ptr<unitree::robot::g1::G1ArmActionClient> arm,
    int32_t action_id)
{
    LOG("  触发动作: id=" + std::to_string(action_id));
    auto start = std::chrono::steady_clock::now();

    int ret = arm->ExecuteAction(action_id);
    if (ret != 0) {
        ERR("  动作执行失败: id=" + std::to_string(action_id) +
             " 返回码=" + std::to_string(ret));
        return -1;
    }

    /*
     * ExecuteAction() 可能是：
     *   A. 阻塞直到动作完成
     *   B. 立即返回，动作在后台执行
     *
     * 策略：
     *   1. 记录 ExecuteAction() 返回的时间
     *   2. 然后循环尝试 ExecuteAction(ACT_RELEASE)
     *   3. 如果返回 0，说明上一个动作已完成
     *   4. 如果返回非 0（如 7401），说明动作还在执行
     *
     * 注意：这个策略可能不准确，因为 ExecuteAction() 可能是阻塞的。
     * 如果 ExecuteAction() 是阻塞的，那么测量方式更简单：
     *   时长 = 返回时间 - 开始时间
     */

    // 方法 A：假设 ExecuteAction() 是阻塞的
    auto end_blocking = std::chrono::steady_clock::now();
    auto blocking_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
        end_blocking - start).count();

    if (blocking_ms > 50) {
        // ExecuteAction() 阻塞了，说明时长是 blocking_ms
        LOG("  动作阻塞完成: id=" + std::to_string(action_id) +
             " 时长=" + std::to_string(blocking_ms) + "ms");
        return blocking_ms;
    }

    // 方法 B：ExecuteAction() 立即返回，需要轮询
    LOG("  动作非阻塞，开始轮询...");
    int poll_count = 0;
    while (g_running.load()) {
        std::this_thread::sleep_for(100ms);
        poll_count++;

        // 尝试释放手臂
        int release_ret = arm->ExecuteAction(ACT_RELEASE);
        if (release_ret == 0) {
            // 释放成功，说明动作已完成
            auto end = std::chrono::steady_clock::now();
            auto duration_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                end - start).count();
            LOG("  动作轮询完成: id=" + std::to_string(action_id) +
                 " 时长=" + std::to_string(duration_ms) + "ms");
            return duration_ms;
        }

        // 超时检查
        if (poll_count > ACTION_TIMEOUT_SEC * 10) {
            ERR("  动作超时: id=" + std::to_string(action_id) + " 超过 "
                 + std::to_string(ACTION_TIMEOUT_SEC) + "s");
            arm->ExecuteAction(ACT_RELEASE);
            return -1;
        }
    }

    return -1;
}
/* ===================================== */

/* ============ 信号处理 ============ */
void SignalHandler(int) {
    LOG("收到退出信号");
    g_running.store(false);
}
/* ============================== */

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
    LOG("══════ 动作时长测量工具启动 ═════");
    LOG("网络接口: " + network);

    /* 初始化 DDS */
    unitree::robot::ChannelFactory::Instance()->Init(0, network.c_str());
    LOG("DDS 初始化完成");

    /* 初始化手臂客户端 */
    auto arm = std::make_shared<unitree::robot::g1::G1ArmActionClient>();
    try {
        arm->Init();
        arm->SetTimeout(10.0f);
        std::this_thread::sleep_for(500ms);
        LOG("手臂服务就绪");
    } catch (...) {
        ERR("手臂服务初始化失败");
        return 1;
    }

    /* 查询所有可用动作 */
    LOG("查询动作列表...");
    auto actions = GetAllActions(arm);

    if (actions.empty()) {
        ERR("动作列表为空，请检查 JSON 格式");
        return 1;
    }

    LOG("找到 " + std::to_string(actions.size()) + " 个动作，开始测量...");
    std::this_thread::sleep_for(1s);

    /* 输出 CSV 表头 */
    std::cout << "\n============================================================\n";
    std::cout << "  动作时长测量结果（CSV 格式）\n";
    std::cout << "============================================================\n\n";
    std::cout << "id,name,duration_ms\n";

    /* 依次测量每个动作 */
    std::vector<std::pair<ActionInfo, int64_t>> results;  // (action, duration_ms)

    for (size_t i = 0; i < actions.size() && g_running.load(); ++i) {
        const auto& action = actions[i];
        LOG("[" + std::to_string(i+1) + "/" + std::to_string(actions.size()) +
             "] 测量动作: " + action.name + " (id=" + std::to_string(action.id) + ")");

        int64_t duration = MeasureAction(arm, action.id);

        // 保存结果
        results.emplace_back(action, duration);

        // 输出 CSV 行
        std::cout << action.id << "," << action.name << "," << duration << "\n";

        // 动作间休息 2 秒
        LOG("  休息 2 秒...");
        std::this_thread::sleep_for(2s);
    }

    /* 输出汇总表 */
    std::cout << "\n============================================================\n";
    std::cout << "  动作时长汇总表\n";
    std::cout << "============================================================\n\n";
    std::cout << "  ID  | 名称                          | 时长(ms) | 时长(s)\n";
    std::cout << "  -----|-------------------------------|-----------|---------\n";

    for (const auto& [action, duration] : results) {
        if (duration < 0) {
            std::cout << "  " << std::setw(4) << action.id << " | "
                      << std::setw(30) << std::left << action.name << " | "
                      << std::setw(9) << "ERROR" << " | -\n";
        } else {
            double duration_s = duration / 1000.0;
            std::cout << "  " << std::setw(4) << action.id << " | "
                      << std::setw(30) << std::left << action.name << " | "
                      << std::setw(9) << duration << " | "
                      << std::fixed << std::setprecision(1) << duration_s << "\n";
        }
    }

    std::cout << "\n============================================================\n";

    LOG("══════ 测量完成 ═════");

    /* 清理 */
    arm->ExecuteAction(ACT_RELEASE);
    return 0;
}
