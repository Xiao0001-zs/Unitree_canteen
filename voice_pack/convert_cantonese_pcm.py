#!/usr/bin/env python3
"""
粤语 MP3 → PCM 转换（R1 机器人音频格式: 16000Hz, 单声道, 16bit）
使用 imageio-ffmpeg（自动下载 ffmpeg 二进制，无需手动安装）
"""

import os
import sys
from pathlib import Path

try:
    import imageio_ffmpeg
except ImportError:
    os.system(f"{sys.executable} -m pip install imageio-ffmpeg -q")
    import imageio_ffmpeg

INPUT_DIR  = "audio_cantonese"
OUTPUT_DIR = "audio_cantonese_pcm"

def mp3_to_pcm(mp3_path, pcm_path):
    """使用 ffmpeg 将 MP3 转换为 RAW PCM"""
    ffmpeg = imageio_ffmpeg.get_ffmpeg_exe()
    cmd = [
        ffmpeg,
        "-i", mp3_path,                  # 输入文件
        "-f", "s16le",                   # 强制 RAW PCM 格式（避免 .pcm 后缀被误识别）
        "-acodec", "pcm_s16le",          # 16-bit signed little-endian
        "-ar", "16000",                  # 采样率 16kHz
        "-ac", "1",                      # 单声道
        "-y",                            # 覆盖输出文件
        pcm_path
    ]
    # 使用 subprocess 避免 os.system 中文路径问题
    import subprocess
    ret = subprocess.run(cmd, capture_output=True).returncode
    return ret == 0

def main():
    os.makedirs(OUTPUT_DIR, exist_ok=True)
    print("🔄 粤语 MP3 → PCM 转换 (16000Hz/单声道/16bit)\n")

    mp3_files = sorted(Path(INPUT_DIR).glob("*.mp3"))
    if not mp3_files:
        print("❌ 未找到 MP3 文件！请先运行 generate_cantonese_voice.py")
        return

    for mp3 in mp3_files:
        pcm = os.path.join(OUTPUT_DIR, mp3.stem + ".pcm")
        print(f"  {mp3.name} → {os.path.basename(pcm)}...")
        if mp3_to_pcm(str(mp3), pcm):
            size_kb = os.path.getsize(pcm) / 1024
            # PCM 码率 = 16000 * 1 * 2 = 32000 字节/秒
            duration = size_kb / 32.0
            print(f"         ✅ {size_kb:.0f}KB ({duration:.1f}s)")
        else:
            print(f"         ❌ 转换失败")

    print(f"\n✅ 完成！PCM 文件在: {OUTPUT_DIR}/")
    print("📌 部署到机器人:")
    print(f"   scp {OUTPUT_DIR}/*.pcm unitree@192.168.123.1:/home/unitree/voice_pack/audio_canteen_can/")

if __name__ == "__main__":
    main()
