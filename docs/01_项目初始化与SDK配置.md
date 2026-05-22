# Unitree R1 厨余分类引导项目 - 项目初始化与SDK配置

> 文档编号: 01  
> 创建日期: 2026-05-14  
> 作者: 肖宣  
> 用途: 记录项目初期环境搭建和SDK配置过程

---

## 1. 项目背景

### 1.1 项目目标
设计一个基于 Unitree R1 机器人的厨余垃圾分类引导系统，通过语音提示和手臂动作引导用户正确分类厨余垃圾。

### 1.2 功能需求
- 通过遥控器触发不同场景（语音 + 手臂动作）
- 播放预录制的厨余分类提示语音
- 执行预设的手臂动作（打招呼、指向等）
- 支持循环模式（自动播放所有场景）

---

## 2. 环境准备

### 2.1 硬件环境
- **机器人**: Unitree R1
- **控制接口**: 网络接口 eth10
- **音频系统**: R1 内置扬声器
- **手臂**: R1 双臂

### 2.2 软件环境
- **操作系统**: Linux (Ubuntu/Debian 系列)
- **编译器**: g++ (支持 C++17)
- **SDK**: Unitree SDK2
- **DDS**: Cyclone DDS (通过 SDK 自带)

### 2.3 SDK 获取与安装

#### 步骤 1: 下载 Unitree SDK2
```bash
# 从官方仓库下载
git clone https://github.com/unitreerobotics/unitree_sdk2.git
cd unitree_sdk2
```

#### 步骤 2: 确认目录结构
```
unitree_sdk2/
├── include/              # 头文件
│   └── unitree/
│       ├── idl/         # IDL 定义
│       └── robot/       # 机器人 API
│           ├── channel/ # DDS 通信
│           ├── g1/      # G1/R1 系列 API
│           │   ├── arm/ # 手臂控制
│           │   └── audio/# 音频控制
│           └── ...
├── lib/
│   └── aarch64/        # ARM64 库文件
└── thirdparty/
    ├── include/
    │   └── ddscxx/     # DDS C++ 绑定
    └── lib/
        └── aarch64/    # DDS 库文件
```

#### 步骤 3: 设置环境变量（可选）
```bash
export SDK_ROOT=/path/to/unitree_sdk2
```

---

## 3. 关键 API 识别

### 3.1 高层 API（音频 + 手臂）

#### AudioClient（音频控制）
```cpp
#include "unitree/robot/g1/audio/g1_audio_client.hpp"

unitree::robot::g1::AudioClient audio;
audio.Init();                        // 初始化
audio.SetVolume(100);                // 设置音量 (0-100)
audio.PlayStream(id, data);          // 播放音频流
audio.PlayStop(id);                  // 停止播放
audio.LedControl(r, g, b);          // LED 控制
```

#### G1ArmActionClient（手臂动作）
```cpp
#include "unitree/robot/g1/arm/g1_arm_action_client.hpp"

unitree::robot::g1::G1ArmActionClient arm;
arm.Init();                          // 初始化
arm.ExecuteAction(action_id);         // 执行动作
// action_id: 22=摆手指向, 23=右手指向, 25=左手打招呼, 26=左手高举招手
// action_id: 99=释放手臂
```

### 3.2 底层 DDS API（头部控制 - 后续使用）

#### LowCmd_（底层电机指令）
```cpp
#include "unitree/idl/hg/LowCmd_.hpp"
#include "unitree/idl/hg/LowState_.hpp"

// 头部关节索引
constexpr int HEAD_PITCH = 24;  // 关节 ID
constexpr int HEAD_YAW   = 25;  // 关节 ID
constexpr int IDL_PITCH  = 29;  // IDL 数组索引
constexpr int IDL_YAW    = 30;  // IDL 数组索引

// DDS 主题
static const std::string HG_CMD_TOPIC   = "rt/lowcmd";
static const std::string HG_STATE_TOPIC = "rt/lowstate";
```

---

## 4. 音频格式要求

### 4.1 PCM 参数
- **采样率**: 16000 Hz
- **声道**: 单声道 (Mono)
- **位深度**: 16-bit (signed, little-endian)
- **格式**: RAW PCM（无文件头）

### 4.2 音频文件位置
```
/home/unitree/voice_pack/audio_canteen/
├── phrase_01.pcm  # 场景1语音
├── phrase_02.pcm  # 场景2语音
├── phrase_03.pcm  # 场景3语音
└── phrase_04.pcm  # 场景4语音
```

---

## 5. 遥控器按键映射

### 5.1 WirelessController 消息结构
```cpp
#include "unitree/idl/go2/WirelessController_.hpp"

// 按键位域定义
union KeyUnion {
    struct {
        uint8_t R1:1, L1:1, start:1, select:1, R2:1, L2:1, F1:1, F2:1;
        uint8_t A:1, B:1, X:1, Y:1, up:1, right:1, down:1, left:1;
    } bits;
    uint16_t raw;
};
```

### 5.2 功能按键定义
| 按键组合 | 功能 | 场景 |
|---------|------|------|
| → + A   | 触发场景1 | 左手打招呼 + 话术1 |
| → + B   | 触发场景2 | 右手指向 + 话术2 |
| → + X   | 触发场景3 | 左手高举 + 话术3 |
| → + Y   | 触发场景4 | 摆手指向 + 话术4 |
| ↑ + A   | 循环模式 | 4场景自动循环 |

---

## 6. 初步程序设计

### 6.1 程序流程
```
初始化 DDS → 初始化 Audio → 初始化 Arm → 加载 PCM → 监听遥控器 → 执行场景
```

### 6.2 场景配置结构
```cpp
struct Scene {
    const char* pcm_file;        // PCM 文件名
    int32_t     action_id;       // 手臂动作 ID
    const char* action_name;      // 动作名称
    const char* key_name;         // 触发按键
};
```

---

## 7. 已知限制与注意事项

### 7.1 R1 高层 API 限制
- **头部控制**: R1 的高层 API 不支持头部控制，只能通过底层 DDS 指令控制
- **解决方案**: 使用混合模式（高层 API + 底层 DDS 发布）

### 7.2 音频播放限制
- PCM 数据需要分块发送（每块 32000 字节 = 1秒音频）
- 需要等待音频播放完成后才能执行下一个场景

### 7.3 手臂动作释放
- 每次执行动作后需要调用 `ExecuteAction(99)` 释放手臂
- 否则手臂会保持姿势不动

---

## 8. 下一步计划

- [ ] 完成基础版程序编写 (`r1_canteen_guide.cpp`)
- [ ] 生成厨余分类提示语音 (PCM 格式)
- [ ] 测试遥控器触发
- [ ] 创建 systemd 服务实现开机自启动
- [ ] (后续) 添加头部控制功能

---

## 附录 A: 参考资料

- Unitree SDK2 官方文档: https://github.com/unitreerobotics/unitree_sdk2
- Cyclone DDS 文档: https://cyclonedds.io/
- R1 机器人用户手册: (内部文档)

---

**文档结束** | 最后更新: 2026-05-14
