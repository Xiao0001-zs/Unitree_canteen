# R1 机器人 — MobaXterm 操作与自启动配置 · 新手指南

> 文档编号: 08  
> 创建日期: 2026-05-18  
> 作者: 肖宣  
> 用途: 新人接手时，照着本文档一步步操作即可完成文件上传、服务部署和开机自启动

---

## 阅读前须知

本文档假设以下条件已满足：

- 你的 Windows 电脑已安装 **MobaXterm**（可从 https://mobaxterm.mobatek.net 下载）
- 你的电脑与 R1 机器人通过**网线直连**，电脑端 IP 已设为 `192.168.123.x`（如 `192.168.123.100`）
- 你已经知道 R1 机器人的 IP 地址（通常是 `192.168.123.1`）
- 你已有 PCM 音频文件（`.pcm` 格式）准备好上传

每个操作步骤会给出 **"你要做什么"** 和 **"在哪儿输入什么"** 两部分，照着做即可。

---

## 第一部分：MobaXterm 连接 R1 机器人

### 步骤 1-1：打开 MobaXterm，创建 SSH 会话

| 你要做什么 | 在哪儿输入什么 |
|-----------|--------------|
| 打开 MobaXterm | 双击桌面 MobaXterm 图标 |
| 新建 SSH 会话 | 点击工具栏 **"Session"** 按钮 → 选择 **"SSH"** |

![SSH会话示意](说明：Remote host 填 192.168.123.1，勾选 Specify username 填 unitree)

### 步骤 1-2：填写连接参数

在弹出的 SSH 设置窗口中：

| 参数 | 填写内容 | 说明 |
|------|---------|------|
| **Remote host** | `192.168.123.1` | R1 机器人 IP |
| **Port** | `22` | 默认 SSH 端口 |
| **Specify username** | ✅ 勾选，填 `unitree` | R1 的默认用户名 |

> **💡 提示**：如果机器人 IP 不是 `192.168.123.1`，请向项目负责人确认实际 IP。

### 步骤 1-3：输入密码，完成登录

点击 **"OK"** 后，终端窗口会弹出密码提示：

```
unitree@192.168.123.1's password:
```

输入密码（输入时不显示 `***`，这是正常的），按回车。

> **密码是什么？** 向项目负责人获取 R1 机器人的 `unitree` 用户密码。

登录成功后你会看到类似这样的提示：

```
Welcome to Ubuntu 20.04 LTS ...
unitree@ubuntu:~$
```

这表示你已成功登录到 R1 机器人。

---

## 第二部分：在 R1 上创建文件夹存放 PCM 文件

### 步骤 2-1：确认当前所在目录

| 你要做什么 | 在终端输入什么 | 预期看到什么 |
|-----------|--------------|-------------|
| 查看当前在哪个目录 | `pwd` | `/home/unitree` |

R1 上语音文件统一存放在 `/home/unitree/voice_pack/` 目录下。

### 步骤 2-2：创建语音包主目录

| 你要做什么 | 在终端输入什么 |
|-----------|--------------|
| 创建 `voice_pack` 目录 | `mkdir -p ~/voice_pack` |

> **`mkdir -p`** 的含义：创建目录，如果父目录不存在也一并创建。`~` 代表当前用户的家目录（即 `/home/unitree`）。

### 步骤 2-3：创建子目录（按场景分类）

```
命令逐行输入，每行回车：
```

| 步骤 | 在终端输入什么 | 说明 |
|------|--------------|------|
| ① | `mkdir -p ~/voice_pack/audio_canteen` | 存放**厨余分类**场景的 PCM 文件（普通话） |
| ② | `mkdir -p ~/voice_pack/audio_morning` | 存放**早安问候**场景的 PCM 文件 |
| ③ | `mkdir -p ~/voice_pack/audio_canteen_can` | 存放**粤语版**厨余分类 PCM 文件（新增） |

### 步骤 2-4：验证目录已创建

| 你要做什么 | 在终端输入什么 |
|-----------|--------------|
| 查看目录结构 | `ls -lR ~/voice_pack/` |

**预期输出**（目录是空的，但结构正确）：

```
/home/unitree/voice_pack/:
drwxr-xr-x 2 unitree unitree 4096 May 18 10:00 audio_canteen
drwxr-xr-x 2 unitree unitree 4096 May 18 10:00 audio_canteen_can
drwxr-xr-x 2 unitree unitree 4096 May 18 10:00 audio_morning

/home/unitree/voice_pack/audio_canteen:

/home/unitree/voice_pack/audio_canteen_can:

/home/unitree/voice_pack/audio_morning:
```

✅ 目录创建完成！接下来传文件。

---

## 第三部分：上传 PCM 文件到 R1

MobaXterm 提供了**两种方式**上传文件，推荐用方式一（拖拽）。

### 方式一：拖拽上传（最简单）

| 步骤 | 你要做什么 |
|------|----------|
| ① | 在 MobaXterm **左侧文件浏览器**中，导航到目标目录（例如双击进入 `voice_pack/audio_canteen/`） |
| ② | 从 Windows 资源管理器中，把 `.pcm` 文件**直接拖拽**到 MobaXterm 左侧文件区域 |
| ③ | 等待进度条完成（小文件瞬间完成） |

> **左侧文件浏览器在哪？** MobaXterm 连接成功后，终端左侧会自动显示远程文件列表。如果没看到，按 `Ctrl+Shift+F` 显示。

### 方式二：SCP 命令行上传（批量上传）

如果你有很多文件要一次上传，用命令更快。

**在你的 Windows 电脑上打开 PowerShell 或 CMD**（不是 MobaXterm 终端），输入：

```bash
# 上传厨余分类语音（普通话版）
scp D:\unitree\voice_pack\audio_canteen_pcm\*.pcm unitree@192.168.123.1:/home/unitree/voice_pack/audio_canteen/

# 上传厨余分类语音（粤语版）—— 新增
scp D:\unitree\voice_pack\audio_cantonese_pcm\*.pcm unitree@192.168.123.1:/home/unitree/voice_pack/audio_canteen_can/

# 上传早安问候语音
scp D:\unitree\voice_pack\audio_morning_pcm\*.pcm unitree@192.168.123.1:/home/unitree/voice_pack/audio_morning/
```

> **`scp` 命令解释**：`scp 源文件 目标地址`，通过 SSH 协议安全复制文件。

输入密码后上传开始，你会看到类似这样：

```
phrase_01.pcm          100%  160KB  1.2MB/s   00:00
phrase_02.pcm          100%  176KB  1.2MB/s   00:00
phrase_03.pcm          100%  144KB  1.2MB/s   00:00
phrase_04.pcm          100%  152KB  1.2MB/s   00:00
```

### 步骤 3-1：验证文件上传成功

回到 MobaXterm 终端（R1 上），验证：

```
ls -lh ~/voice_pack/audio_canteen/
```

**预期输出**：

```
-rw-r--r-- 1 unitree unitree 160K May 18 10:05 phrase_01.pcm
-rw-r--r-- 1 unitree unitree 176K May 18 10:05 phrase_02.pcm
-rw-r--r-- 1 unitree unitree 144K May 18 10:05 phrase_03.pcm
-rw-r--r-- 1 unitree unitree 152K May 18 10:05 phrase_04.pcm
```

✅ 文件上传完成！

---

## 第四部分：设置开机自启动（systemd 服务）

systemd 是 R1（Ubuntu）上的服务管理器，配置后程序会在机器人开机时自动运行，崩溃后也会自动重启。

### 4.1 理解你要做什么

整个流程可以概括为 4 步：

```
① 确保可执行程序放在正确位置
          ↓
② 编写一个 .service 配置文件告诉 systemd "怎么运行这个程序"
          ↓
③ 让 systemd 加载这个配置并设置为开机启动
          ↓
④ 启动服务，验证它正在运行
```

### 4.2 前置条件：程序二进制文件已就位

在继续之前，请确认可执行文件已存在（通常由部署脚本完成）：

```
ls -l /usr/local/bin/r1_canteen_guide_v2
```

如果看到文件存在且有执行权限（`-rwxr-xr-x`），继续下一步。

如果不存在，说明程序还没编译部署。请参考**文档 05（部署与服务配置）**完成编译和部署，或者找项目负责人获取已编译的二进制文件。

### 步骤 4-3：创建 systemd 服务文件

> ⚠️ **需要 sudo 权限**（即你需要知道 R1 的 `sudo` 密码）

在 MobaXterm 终端中依次执行：

#### 第一步：用文本编辑器创建服务文件

```
sudo nano /etc/systemd/system/r1-canteen-v2.service
```

这会打开 nano 编辑器，显示一个空白文件。

#### 第二步：粘贴以下内容

将下面**全部内容**复制粘贴进去：

```ini
[Unit]
Description=Unitree R1 Canteen Control V2 - Dual Language (CN + Cantonese)
After=network-online.target
Wants=network-online.target

[Service]
Type=simple
ExecStart=/usr/local/bin/r1_canteen_guide_v2 eth10
Restart=always
RestartSec=5
StandardOutput=journal
StandardError=journal

[Install]
WantedBy=multi-user.target
```

> **重要**：`ExecStart=` 后面的路径 `/usr/local/bin/r1_canteen_guide_v2` 必须与实际程序路径一致。如果程序名叫别的（如 `r1_remote_ctrl`），请修改此行。

#### 第三步：保存并退出

| 操作 | 按键 |
|------|------|
| 保存文件 | `Ctrl + O`（字母 O），然后按 `Enter` 确认 |
| 退出 nano | `Ctrl + X` |

---

### 4.3 服务文件关键字段解释（给想了解原理的人）

| 字段 | 值 | 解释 |
|------|-----|------|
| `Description` | 一段描述 | 在 `systemctl status` 中显示的服务名称 |
| `After=network-online.target` | 依赖 | 等网络完全就绪后再启动本服务 |
| `Wants=network-online.target` | 弱依赖 | 即使网络没就绪，也尝试启动服务 |
| `Type=simple` | 启动类型 | systemd 认为 ExecStart 启动后服务即运行 |
| `ExecStart` | 启动命令 | **必须是绝对路径**，`eth10` 是网卡接口名 |
| `Restart=always` | 重启策略 | 不管程序因为什么原因退出，都自动重启 |
| `RestartSec=5` | 重启延迟 | 程序退出后等 5 秒再重启（防止疯狂重启） |
| `StandardOutput=journal` | 标准输出 | 程序的 `cout`/`printf` 输出 → 系统日志 |
| `StandardError=journal` | 错误输出 | 程序的 `cerr`/错误 → 系统日志 |
| `WantedBy=multi-user.target` | 启动级别 | 多用户模式（即正常开机时）启用 |

---

### 步骤 4-4：重新加载 systemd 配置

每次新增或修改 `.service` 文件后都必须执行：

```
sudo systemctl daemon-reload
```

### 步骤 4-5：启用开机自启动

```
sudo systemctl enable r1-canteen-v2.service
```

**预期输出**：

```
Created symlink /etc/systemd/system/multi-user.target.wants/r1-canteen-v2.service
→ /etc/systemd/system/r1-canteen-v2.service.
```

这表示开机自启动已设置成功。下次机器重启后，服务会自动运行。

### 步骤 4-6：立即启动服务（不等到下次重启）

```
sudo systemctl restart r1-canteen-v2.service
```

### 步骤 4-7：验证服务运行状态

```
sudo systemctl status r1-canteen-v2.service
```

**预期输出**（注意 `active (running)`）：

```
● r1-canteen-v2.service - Unitree R1 Canteen Control V2 - Dual Language (CN + Cantonese)
   Loaded: loaded (/etc/systemd/system/r1-canteen-v2.service; enabled; vendor preset: enabled)
   Active: active (running) since Mon 2026-05-18 10:15:00 CST; 5s ago
 Main PID: 1234 (r1_canteen_guid)
    Tasks: 5 (limit: 4915)
   Memory: 8.2M
   CGroup: /system.slice/r1-canteen-v2.service
           └─1234 /usr/local/bin/r1_canteen_guide_v2 eth10
```

**关键检查项**：

| 检查项 | 应该看到 | 有问题的话 |
|--------|---------|-----------|
| `Loaded:` 中 | `enabled` | 没执行 `systemctl enable`，跳回到步骤 4-5 |
| `Active:` 中 | `active (running)` | 跳到本文档的"常见问题排查"部分 |

---

## 第五部分：日常管理命令速查

### 5.1 服务控制

| 你要做什么 | 输入的命令 |
|-----------|-----------|
| 查看服务状态 | `sudo systemctl status r1-canteen-v2.service` |
| 启动服务 | `sudo systemctl start r1-canteen-v2.service` |
| 停止服务 | `sudo systemctl stop r1-canteen-v2.service` |
| 重启服务 | `sudo systemctl restart r1-canteen-v2.service` |
| 禁用开机自启动 | `sudo systemctl disable r1-canteen-v2.service` |
| 重新启用开机自启动 | `sudo systemctl enable r1-canteen-v2.service` |

### 5.2 查看日志

| 你要看什么 | 输入的命令 |
|-----------|-----------|
| **实时日志**（不断滚动） | `sudo journalctl -u r1-canteen-v2.service -f` |
| 最近 50 行日志 | `sudo journalctl -u r1-canteen-v2.service -n 50` |
| 今天的所有日志 | `sudo journalctl -u r1-canteen-v2.service --since today` |
| 程序自己的日志文件 | `cat /home/unitree/r1_ctrl_v2.log` |
| 实时查看程序日志 | `tail -f /home/unitree/r1_ctrl_v2.log` |

> **退出实时日志**：按 `Ctrl + C`

### 5.3 更新已部署的程序

当程序代码修改后需要更新时：

```
# 1. 复制新编译的程序到系统目录
sudo cp r1_canteen_guide_v2 /usr/local/bin/r1_canteen_guide_v2
sudo chmod +x /usr/local/bin/r1_canteen_guide_v2

# 2. 重启服务
sudo systemctl restart r1-canteen-v2.service

# 3. 确认运行正常
sudo systemctl status r1-canteen-v2.service
```

---

## 第六部分：完整部署检查清单

新人接手后，请逐项打勾确认：

### 连接与文件

- [ ] MobaXterm 能成功 SSH 到 `192.168.123.1`（用户 `unitree`）
- [ ] `~/voice_pack/audio_canteen/` 目录存在（普通话）
- [ ] `~/voice_pack/audio_canteen_can/` 目录存在（粤语）—— 新增
- [ ] `~/voice_pack/audio_morning/` 目录存在
- [ ] 普通话 + 粤语 PCM 文件已上传且文件大小正常（使用 `ls -lh` 确认）

### 服务部署

- [ ] 程序二进制文件在 `/usr/local/bin/` 下存在
- [ ] `/etc/systemd/system/r1-canteen-v2.service` 服务文件已创建
- [ ] 执行了 `sudo systemctl daemon-reload`
- [ ] 执行了 `sudo systemctl enable r1-canteen-v2.service`

### 运行验证

- [ ] `sudo systemctl status r1-canteen-v2.service` 显示 `active (running)`
- [ ] `sudo journalctl -u r1-canteen-v2.service -n 20` 有正常日志输出
- [ ] 按下遥控器对应按键，机器人有响应（语音 / 头部动作 / 手臂动作）

---

## 第七部分：常见问题排查

### 问题 1：服务状态显示 `active (running)` 但马上变 `inactive (dead)`

**可能原因**：程序启动后立即崩溃了。

**排查步骤**：

```bash
# 1. 查看服务退出日志
sudo journalctl -u r1-canteen-v2.service -n 30

# 2. 手动运行程序看报什么错
/usr/local/bin/r1_canteen_guide_v2 eth10

# 3. 检查程序文件是否有执行权限
ls -l /usr/local/bin/r1_canteen_guide_v2
# 应该显示 -rwxr-xr-x（有 x）
```

**修复**：
```bash
# 如果没有执行权限，加上
sudo chmod +x /usr/local/bin/r1_canteen_guide_v2
```

### 问题 2：开机后服务没有自动启动

**可能原因**：`systemctl enable` 没执行或者网络没就绪。

**排查步骤**：

```bash
# 1. 检查是否已启用
systemctl is-enabled r1-canteen-v2.service
# 应该输出 "enabled"

# 2. 检查网络状态
systemctl is-active network-online.target
# 应该输出 "active"
```

**修复**：
```bash
# 重新启用
sudo systemctl enable r1-canteen-v2.service
```

### 问题 3：`sudo` 时提示密码错误

R1 的 `unitree` 用户的 sudo 密码可能与登录密码不同，请向项目负责人确认。

### 问题 4：文件上传后程序播放没声音

**排查步骤**：

```bash
# 1. 确认 PCM 文件确实在目标目录
ls -lh ~/voice_pack/audio_canteen/

# 2. 确认程序代码中引用的路径一致
#    程序里应该是：/home/unitree/voice_pack/audio_canteen/phrase_01.pcm

# 3. 查看程序日志有没有 "文件不存在" 之类的错误
sudo journalctl -u r1-canteen-v2.service | grep -i "error\|fail\|not found"
```

### 问题 5：MobaXterm 连不上机器人

| 检查项 | 操作 |
|--------|------|
| 网线是否插好 | 检查机器人端和电脑端网口灯是否亮 |
| 电脑 IP 是否设对 | Windows 网络设置中，有线网卡 IP 设为 `192.168.123.100`，子网掩码 `255.255.255.0` |
| 能否 ping 通 | 在 Windows CMD 中执行 `ping 192.168.123.1`，看是否有回复 |

---

## 附录 A：项目目录结构速查（R1 机器人上）

```
/home/unitree/
├── voice_pack/                        # 语音文件根目录
│   ├── audio_canteen/                 # 厨余分类场景 PCM 文件（普通话）
│   │   ├── phrase_01.pcm              # "您好，欢迎来到厨余垃圾分类点..."
│   │   ├── phrase_02.pcm              # "厨余垃圾包括剩菜剩饭..."
│   │   ├── phrase_03.pcm              # "分类正确的厨余垃圾..."
│   │   └── phrase_04.pcm              # "如果您不确定如何分类..."
│   ├── audio_canteen_can/             # 厨余分类场景 PCM 文件（粤语）
│   │   ├── phrase_01_can.pcm          # "你好，歡迎嚟到廚餘垃圾分類點..."
│   │   ├── phrase_02_can.pcm          # "廚餘垃圾包括食剩嘅飯菜..."
│   │   ├── phrase_03_can.pcm          # "分類正確嘅廚餘垃圾..."
│   │   └── phrase_04_can.pcm          # "如果你唔確定點樣分類..."
│   └── audio_morning/                 # 早安问候场景 PCM 文件
│       ├── morning_01.pcm
│       ├── morning_02.pcm
│       ├── morning_03.pcm
│       └── morning_04.pcm
├── r1_ctrl_v2.log                     # 程序运行日志
└── unitree_sdk2/                      # Unitree SDK2 目录（编译时用）
    ├── include/
    ├── lib/
    └── ...
```

---

## 附录 B：nano 编辑器常用操作

因为本文档中创建服务文件时用了 nano 编辑器，这里给不熟悉的新人列一下：

| 操作 | 按键 |
|------|------|
| 保存（写出） | `Ctrl + O`，然后 `Enter` |
| 退出 | `Ctrl + X` |
| 剪切整行 | `Ctrl + K` |
| 粘贴 | `Ctrl + U` |
| 搜索 | `Ctrl + W` |
| 跳到行首 | `Ctrl + A` |
| 跳到行尾 | `Ctrl + E` |
| 撤销 | `Alt + U` |

---

**文档结束** | 最后更新: 2026-03-18

> 📌 本文档是 **`05_部署与服务配置.md`** 的实操简化版，专为新人设计。如需深入了解 systemd 原理、部署脚本细节或编译流程，请参考文档 05。
