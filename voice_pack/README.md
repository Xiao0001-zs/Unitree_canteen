# 🎀 Unitree R1 可爱软萌语音包使用说明

## 📦 包含文件

```
voice_pack/
├── README.md                    # 本文件
├── generate_voice_pack.py       # 语音包生成脚本
├── convert_to_pcm.py            # MP3转PCM工具（机器人播放用）
├── r1_play_voice_pack.cpp      # 机器人播放代码
└── audio/                      # 生成的音频文件目录
    ├── greeting_01.mp3
    ├── greeting_02.mp3
    └── ...
```

---

## 🚀 快速开始（3步完成）

### 第1步：生成语音包（Windows上操作）

```bash
# 进入 voice_pack 目录
cd D:\unitree\voice_pack

# 运行生成脚本
python generate_voice_pack.py
```

**脚本会问你：**
1. 选择音色（推荐1 - 晓晓温柔甜美）
2. 语速调整（推荐2 - 稍快+10%）
3. 音量调整（默认+10%）
4. 输出目录（默认./audio）

生成后，`audio/` 文件夹里会有：
- `greeting_01.mp3` ~ `greeting_06.mp3`（6段迎宾语音）
- `voice_pack_config.json`（配置文件）

---

### 第2步：转换音频格式（MP3 → PCM）

**重要**：R1机器人只能播放PCM格式，需要转换！

```bash
# 确保已安装 ffmpeg（如果没有，脚本会自动提示）
python convert_to_pcm.py
```

转换后，`audio/` 文件夹里会多出：
- `greeting_01.pcm` ~ `greeting_06.pcm`

---

### 第3步：上传到机器人

```bash
# 在机器人上创建目录
ssh unitree@<机器人IP>
mkdir -p /home/unitree/voice_pack/audio

# 从Windows上传音频文件
scp audio/*.pcm unitree@<机器人IP>:/home/unitree/voice_pack/audio/
scp audio/voice_pack_config.json unitree@<机器人IP>:/home/unitree/voice_pack/
```

---

### 第4步：编译并运行播放程序（机器人上操作）

```bash
# SSH登录机器人
ssh unitree@<机器人IP>
cd /home/unitree/unitree_sdk2-1.0

# 上传 r1_play_voice_pack.cpp 到机器人
# （通过scp或其他方式）

# 编译
g++ -std=c++17 r1_play_voice_pack.cpp \
    -I./include \
    -I./thirdparty/include/ddscxx \
    -L./lib/aarch64 \
    -L./thirdparty/lib/aarch64 \
    -lunitree_sdk2 -lddscxx -lddsc -lpthread \
    -Wl,-rpath,./lib/aarch64:./thirdparty/lib/aarch64 \
    -o r1_play_voice_pack

# 运行
./r1_play_voice_pack eth10
```

---

## 🎤 音色选择建议

| 编号 | 音色 | 特点 | 推荐场景 |
|------|------|------|----------|
| 1 | 晓晓 | 温柔甜美 | **迎宾接待（最推荐）** |
| 2 | 晓伊 | 可爱活泼 | 儿童区、互动展示 |
| 3 | 云希 | 活力阳光 | 运动、游戏场景 |
| 4 | 晓辰 | 软萌童声 | 非常可爱的效果 |
| 5 | 云扬 | 亲切自然 | 通用场景 |

---

## ⚙️ 高级定制

### 修改话术内容

编辑 `generate_voice_pack.py`，找到：

```python
GREETINGS = [
    "早上好呀！新的一天元气满满...",
    # 修改这里的文本
]
```

然后重新运行脚本生成。

### 调整语速/音量

在生成脚本中，可以手动修改：

```python
# 语速: +快/-慢
speed = "+10%"  # 范围: -50% ~ +50%

# 音量: +大/-小
volume = "+10%"  # 范围: -50% ~ +50%
```

### 更换情感风格

编辑 `generate_voice_pack.py`，找到：

```python
EMOTION = "cheerful"  # 可选: gentle, soft, happy
```

可选情感：
- `cheerful` - 开心活泼（推荐）
- `gentle` - 温柔柔和
- `soft` - 软萌可爱
- `happy` - 快乐愉悦

---

## 🔧 故障排除

### 问题1：生成脚本报错 "No module named 'edge_tts'"

**解决**：
```bash
pip install edge-tts
```

### 问题2：转换PCM时报错 "ffmpeg not found"

**解决**：
1. 下载 ffmpeg: https://ffmpeg.org/download.html
2. 解压后，将 `bin/` 目录添加到系统PATH
3. 或直接使用完整路径调用 ffmpeg

### 问题3：机器人播放没声音

**检查**：
1. 确认音频文件已上传到 `/home/unitree/voice_pack/audio/`
2. 确认文件格式是 `.pcm`（不是.mp3）
3. 检查音量设置：`VOLUME` 参数（默认85）
4. 查看日志输出，确认程序能找到音频文件

### 问题4：播放速度不对/声音失真

**原因**：PCM参数不匹配

**解决**：确认转换参数正确：
- 采样率：16000 Hz
- 位深度：16 bit
- 声道：单声道（mono）

---

## 📋 集成到现有项目

如果你想把语音包集成到已有的 `r1_showroom_reception.cpp` 或 `r1_show_control.cpp`：

### 方法1：替换TTS调用

在原代码中，找到：
```cpp
int ret = audio_client.TtsMaker(text, TTS_SPEAKER_ID);
```

替换为播放PCM音频的代码（参考 `r1_play_voice_pack.cpp` 中的实现）。

### 方法2：混合使用

保留TTS作为备用，当音频文件不存在时自动降级到TTS：

```cpp
if (FileExists(pcm_file)) {
    PlayPCMAudio(audio_client, pcm_file);
} else {
    audio_client.TtsMaker(text, TTS_SPEAKER_ID);
}
```

---

## 🎯 最佳实践

1. **先测试再部署**：在Windows上先试听生成的MP3，确认效果满意再上传机器人
2. **备份原文件**：修改前备份原有的 `.cpp` 文件
3. **使用可爱LED颜色**：粉色LED（RGB: 255,105,180）配合可爱语音效果更好
4. **调整时间间隔**：可爱语音可以稍慢一点，建议 `INTERVAL_SEC = 8`

---

## 📞 技术支持

如遇问题，检查：
- 机器人SDK版本（需要unitree_sdk2-1.0或更高）
- 网络连接（确保eth10接口正确）
- 音频文件权限（确保可读）

---

**🎉 享受你的可爱软萌机器人吧！**
