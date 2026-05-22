#!/bin/bash
# =============================================================
# R1 厨余分类引导 V2（头部控制升级版）— 一键部署/更新脚本
# 首次运行：生成 systemd 服务 → 开机自启动
# 以后运行：编译 → 部署 → 重启服务
# 用法：
#   1. 把 r1_canteen_guide_v2.cpp 和音频文件准备好
#   2. chmod +x deploy_r1_v2.sh
#   3. ./deploy_r1_v2.sh
#
# 注意：部署前建议先停止旧版服务，避免端口冲突
#   sudo systemctl stop r1-canteen.service
# =============================================================

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
set -e

# ==================== 配置区 ====================
SOURCE_FILE="r1_canteen_guide_v2.cpp"
OUTPUT_FILE="r1_canteen_guide_v2"
SDK_DIR="${SCRIPT_DIR}"
DEPLOY_BIN="/usr/local/bin/r1_canteen_guide_v2"
NETWORK_IF="eth10"
SERVICE_NAME="r1-canteen-v2.service"
AUDIO_SRC="${SCRIPT_DIR}/audio_canteen_pcm"
AUDIO_DST="/home/unitree/voice_pack/audio_canteen"
# =============================================================

echo "============================================================"
echo "  R1 厨余分类引导 V2（头部控制升级版）— 部署脚本"
echo "============================================================"
echo ""

# ---- 1. 检查源文件 ----
echo "[1/6] 检查源文件..."
if [ ! -f "${SDK_DIR}/${SOURCE_FILE}" ]; then
    echo "  [ERROR] 找不到: ${SDK_DIR}/${SOURCE_FILE}"
    exit 1
fi
echo "  [OK] ${SOURCE_FILE}"

# ---- 2. 部署音频文件 ----
echo "[2/6] 部署 PCM 音频..."
if [ -d "${AUDIO_SRC}" ] && [ "$(ls -A ${AUDIO_SRC}/*.pcm 2>/dev/null)" ]; then
    mkdir -p "${AUDIO_DST}"
    cp -v "${AUDIO_SRC}"/*.pcm "${AUDIO_DST}/"
    echo "  [OK] 音频已部署到 ${AUDIO_DST}"
else
    echo "  [WARN] ${AUDIO_SRC}/ 无 PCM 文件，跳过音频部署"
fi
echo ""

# ---- 3. 编译 ----
echo "[3/6] 编译..."
cd "${SDK_DIR}"
g++ -std=c++17 "${SOURCE_FILE}" \
    -I./include -I./thirdparty/include/ddscxx \
    -L./lib/aarch64 -L./thirdparty/lib/aarch64 \
    -lunitree_sdk2 -lddscxx -lddsc -lpthread \
    -Wl,-rpath,./lib/aarch64:./thirdparty/lib/aarch64 \
    -o "${OUTPUT_FILE}"

if [ $? -ne 0 ]; then
    echo "  [ERROR] 编译失败"
    exit 1
fi
echo "  [OK] 编译成功 → ${OUTPUT_FILE}"
echo ""

# ---- 4. 部署二进制 ----
echo "[4/6] 部署程序..."
sudo cp "${OUTPUT_FILE}" "${DEPLOY_BIN}"
sudo chmod +x "${DEPLOY_BIN}"
echo "  [OK] → ${DEPLOY_BIN}"
echo ""

# ---- 5. 创建/更新 systemd 服务 ----
echo "[5/6] systemd 服务..."
SERVICE_FILE="/etc/systemd/system/${SERVICE_NAME}"

sudo tee "${SERVICE_FILE}" > /dev/null <<EOF
[Unit]
Description=Unitree R1 Canteen Control V2 (Head + Voice + Arm)
After=network-online.target
Wants=network-online.target

[Service]
Type=simple
ExecStart=${DEPLOY_BIN} ${NETWORK_IF}
Restart=always
RestartSec=5
StandardOutput=journal
StandardError=journal

[Install]
WantedBy=multi-user.target
EOF

sudo systemctl daemon-reload
sudo systemctl enable "${SERVICE_NAME}"
echo "  [OK] 开机自启动已启用 (${SERVICE_NAME})"
echo ""

# ---- 6. 停止旧版 + 启动新版 ----
echo "[6/6] 启动服务..."
# 如果旧版服务在运行，先停止
if systemctl is-active --quiet r1-canteen.service 2>/dev/null; then
    echo "  检测到旧版 r1-canteen.service 在运行，正在停止..."
    sudo systemctl stop r1-canteen.service
fi
sudo systemctl restart "${SERVICE_NAME}"
sleep 2
echo ""

# ---- 显示状态 ----
echo "============================================================"
sudo systemctl status "${SERVICE_NAME}" --no-pager -l
echo "============================================================"
echo ""
echo "部署完成！操作命令："
echo "  查看状态:  sudo systemctl status ${SERVICE_NAME}"
echo "  查看实时:  sudo journalctl -u ${SERVICE_NAME} -f"
echo "  查看日志:  cat /home/unitree/r1_ctrl_v2.log"
echo "  重启服务:  sudo systemctl restart ${SERVICE_NAME}"
echo "  停止服务:  sudo systemctl stop ${SERVICE_NAME}"
echo "  停止旧版:  sudo systemctl stop r1-canteen.service"
echo "============================================================"
