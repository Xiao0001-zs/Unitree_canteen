#!/usr/bin/env python3
"""MP3 → PCM (16000Hz/单声道/16bit) — 纯 Python, 自动找 ffmpeg"""
import os, sys, subprocess

INPUT_DIR = "audio_canteen"
OUTPUT_DIR = "audio_canteen_pcm"

def get_ffmpeg():
    """找到 ffmpeg 可执行文件"""
    try:
        from imageio_ffmpeg import get_ffmpeg_exe
        exe = get_ffmpeg_exe()
        if os.path.exists(exe):
            return exe
    except:
        pass
    raise RuntimeError("找不到 ffmpeg，请先运行: pip install imageio-ffmpeg")

def main():
    os.makedirs(OUTPUT_DIR, exist_ok=True)
    ffmpeg = get_ffmpeg()
    print(f"ffmpeg: {ffmpeg}\n")

    files = sorted(f for f in os.listdir(INPUT_DIR) if f.endswith(".mp3"))
    print(f"转换 {len(files)} 个文件...\n")

    for f in files:
        mp3 = os.path.join(INPUT_DIR, f)
        pcm = os.path.join(OUTPUT_DIR, f.replace(".mp3", ".pcm"))

        subprocess.run([
            ffmpeg, "-y", "-i", mp3,
            "-f", "s16le", "-acodec", "pcm_s16le",
            "-ar", "16000", "-ac", "1", pcm
        ], check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)

        kb = os.path.getsize(pcm) / 1024
        dur = kb / (16000 * 2)
        print(f"  ✅ {f} → {os.path.basename(pcm)}  ({kb:.0f}KB, {dur:.1f}s)")

    print(f"\n✅ 完成！拖 {OUTPUT_DIR}/ 到机器人 /home/unitree/voice_pack/audio_canteen/")

if __name__ == "__main__":
    main()
