#!/bin/bash
# ============================================================
# R1 展厅问候模式部署脚本（需 root 权限运行）
# 功能：编译 r1_showroom.cpp 并部署到机器人
# 使用方法：
#   sudo su -
#   cd /home/unitree/unitree_sdk2-1.0
#   chmod +x deploy_r1_showroom.sh
#   ./deploy_r1_showroom.sh
# ============================================================

# 检查是否以 root 运行
if [ "$EUID" -ne 0 ]; then
    echo "错误：请使用 root 权限运行此脚本"
    echo "使用方法："
    echo "  sudo su -"
    echo "  cd /home/unitree/unitree_sdk2-1.0"
    echo "  ./deploy_r1_showroom.sh"
    exit 1
fi

set -e  # 遇到错误立即退出

# 颜色定义
RED='\033[0;31m'
GREEN='\033[0;32m'
YELLOW='\033[1;33m'
NC='\033[0m' # No Color

echo -e "${GREEN}══════ R1 展厅问候模式部署开始 ═════${NC}"
echo "运行用户: $(whoami)"
echo "工作目录: $(pwd)"
echo ""

# [1/7] 检查环境
echo -e "${YELLOW}[1/7] 检查编译环境...${NC}"
if [ ! -d "./include" ] || [ ! -d "./lib/aarch64" ]; then
    echo -e "${RED}错误：请在 unitree_sdk2-1.0 目录下运行此脚本${NC}"
    echo "当前目录: $(pwd)"
    echo "请确保 unitree_sdk2-1.0 文件夹存在并进入该目录"
    exit 1
fi
echo -e "${GREEN}✓ 编译环境检查通过${NC}"

# [2/7] 检查源代码
echo -e "${YELLOW}[2/7] 检查源代码文件...${NC}"
if [ ! -f "r1_showroom.cpp" ]; then
    echo -e "${RED}错误：找不到 r1_showroom.cpp${NC}"
    echo "请将 r1_showroom.cpp 上传到当前目录"
    exit 1
fi
echo -e "${GREEN}✓ 源代码文件存在${NC}"

# [3/7] 停止旧服务
echo -e "${YELLOW}[3/7] 停止旧服务（如果存在）...${NC}"
systemctl stop r1-showroom.service 2>/dev/null || echo "  服务未运行（首次部署）"
pkill -f r1_showroom 2>/dev/null || echo "  无旧进程"
echo -e "${GREEN}✓ 旧服务已停止${NC}"

# [4/7] 编译
echo -e "${YELLOW}[4/7] 编译 r1_showroom.cpp...${NC}"
g++ -std=c++17 r1_showroom.cpp \
    -I./include -I./thirdparty/include/ddscxx \
    -L./lib/aarch64 -L./thirdparty/lib/aarch64 \
    -lunitree_sdk2 -lddscxx -lddsc -lpthread \
    -Wl,-rpath,./lib/aarch64:./thirdparty/lib/aarch64 \
    -o r1_showroom

if [ ! -f "r1_showroom" ]; then
    echo -e "${RED}错误：编译失败${NC}"
    exit 1
fi
echo -e "${GREEN}✓ 编译成功${NC}"

# [5/7] 部署二进制文件
echo -e "${YELLOW}[5/7] 部署二进制文件到 /usr/local/bin/...${NC}"
cp r1_showroom /usr/local/bin/r1_showroom
chmod +x /usr/local/bin/r1_showroom
echo -e "${GREEN}✓ 二进制文件部署完成${NC}"

# [6/7] 部署服务文件
echo -e "${YELLOW}[6/7] 部署 systemd 服务文件...${NC}"
if [ ! -f "r1-showroom.service" ]; then
    echo -e "${RED}警告：找不到 r1-showroom.service，跳过服务部署${NC}"
else
    cp r1-showroom.service /etc/systemd/system/
    systemctl daemon-reload
    systemctl enable r1-showroom.service
    echo -e "${GREEN}✓ 服务文件部署完成${NC}"
fi

# [7/7] 启动服务
echo -e "${YELLOW}[7/7] 启动 r1-showroom 服务...${NC}"
systemctl start r1-showroom.service
sleep 2
if systemctl is-active --quiet r1-showroom.service; then
    echo -e "${GREEN}✓ 服务启动成功${NC}"
else
    echo -e "${RED}警告：服务可能未正常启动，请检查日志${NC}"
    journalctl -u r1-showroom.service -n 20 --no-pager
fi

echo ""
echo -e "${GREEN}══════ 部署完成 ══════${NC}"
echo ""
echo "📋 后续操作："
echo "  查看日志: sudo journalctl -u r1-showroom.service -f"
echo "  停止服务: sudo systemctl stop r1-showroom.service"
echo "  重启服务: sudo systemctl restart r1-showroom.service"
echo "  禁用自启: sudo systemctl disable r1-showroom.service"
echo ""
echo "🎮 使用方法："
echo "  按下 ← + F3 触发展厅问候"
echo "  LED 绿灯亮起表示程序开始执行"
echo ""
