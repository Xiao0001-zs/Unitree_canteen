#!/bin/bash
# =============================================================
# R1 厨余分类引导（双语言版：普通话 + 粤语）— 一键部署/更新脚本
# 首次运行：生成 systemd 服务 → 开机自启动
# 以后运行：编译 → 部署 → 重启服务
# 用法：
#   1. 把 r1_remote_ctrl.cpp 和 PCM 文件准备好
#   2. chmod +x deploy_r1_ctrl.sh
#   3. ./deploy_r1_ctrl.sh
#
# 语音文件结构（部署前确认存在）:
#   audio_canteen_pcm/       ← 普通话 PCM（phrase_01.pcm ~ phrase_04.pcm）
#   audio_cantonese_pcm/     ← 粤语 PCM（phrase_01_can.pcm ~ phrase_04_can.pcm）
# =============================================================

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
set -e

# ==================== 配置区 ====================
SOURCE_FILE="r1_remote_ctrl.cpp"
OUTPUT_FILE="r1_remote_ctrl"
SDK_DIR="${SCRIPT_DIR}"
DEPLOY_BIN="/usr/local/bin/r1_remote_ctrl"
NETWORK_IF="eth10"
SERVICE_NAME="r1-canteen.service"
AUDIO_SRC="${SCRIPT_DIR}/audio_canteen_pcm"
AUDIO_DST="/home/unitree/voice_pack/audio_canteen"
AUDIO_CAN_SRC="${SCRIPT_DIR}/audio_cantonese_pcm"
AUDIO_CAN_DST="/home/unitree/voice_pack/audio_canteen_can"
# =============================================================

echo "============================================================"
echo "  R1 厨余分类引导 - 部署脚本"
echo "============================================================"
echo ""

# ---- 1. 检查源文件 ----
echo "[1/7] 检查源文件..."
if [ ! -f "${SDK_DIR}/${SOURCE_FILE}" ]; then
    echo "  [ERROR] 找不到: ${SDK_DIR}/${SOURCE_FILE}"
    exit 1
fi
echo "  [OK] ${SOURCE_FILE}"

# ---- 2. 部署音频文件 ----
echo "[2/7] 部署 PCM 音频（普通话）..."
if [ -d "${AUDIO_SRC}" ] && [ "$(ls -A ${AUDIO_SRC}/*.pcm 2>/dev/null)" ]; then
    mkdir -p "${AUDIO_DST}"
    cp -v "${AUDIO_SRC}"/*.pcm "${AUDIO_DST}/"
    echo "  [OK] 普通话音频已部署到 ${AUDIO_DST}"
else
    echo "  [WARN] ${AUDIO_SRC}/ 无 PCM 文件，跳过"
fi

echo "[3/7] 部署 PCM 音频（粤语）..."
if [ -d "${AUDIO_CAN_SRC}" ] && [ "$(ls -A ${AUDIO_CAN_SRC}/*.pcm 2>/dev/null)" ]; then
    mkdir -p "${AUDIO_CAN_DST}"
    cp -v "${AUDIO_CAN_SRC}"/*.pcm "${AUDIO_CAN_DST}/"
    echo "  [OK] 粤语音频已部署到 ${AUDIO_CAN_DST}"
else
    echo "  [WARN] ${AUDIO_CAN_SRC}/ 无 PCM 文件，跳过（粤语功能不可用）"
fi
echo ""

# ---- 4. 编译 ----
echo "[4/7] 编译..."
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

# ---- 5. 部署二进制 ----
echo "[5/7] 部署程序..."
sudo cp "${OUTPUT_FILE}" "${DEPLOY_BIN}"
sudo chmod +x "${DEPLOY_BIN}"
echo "  [OK] → ${DEPLOY_BIN}"
echo ""

# ---- 6. 创建/更新 systemd 服务 ----
echo "[6/7] systemd 服务..."
SERVICE_FILE="/etc/systemd/system/${SERVICE_NAME}"

sudo tee "${SERVICE_FILE}" > /dev/null <<EOF
[Unit]
Description=Unitree R1 Canteen Control (Dual Language: CN+Cantonese)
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
echo "  [OK] 开机自启动已启用"
echo ""

# ---- 7. 重启服务 ----
echo "[7/7] 启动服务..."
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
echo "  查看日志:  sudo journalctl -u ${SERVICE_NAME} -f"
echo "  重启服务:  sudo systemctl restart ${SERVICE_NAME}"
echo "  停止服务:  sudo systemctl stop ${SERVICE_NAME}"
echo "============================================================"
