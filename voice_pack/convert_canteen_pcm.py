#!/usr/bin/env python3
"""
MP3 → PCM 转换（R1 机器人音频格式: 16000Hz, 单声道, 16bit）
"""

import os
import sys

try:
    from pydub import AudioSegment
except ImportError:
    os.system(f"{sys.executable} -m pip install pydub -q")
    from pydub import AudioSegment

INPUT_DIR  = "audio_canteen"
OUTPUT_DIR = "audio_canteen_pcm"

def convert_one(mp3_path, pcm_path):
    audio = AudioSegment.from_mp3(mp3_path)
    if audio.channels > 1:
        audio = audio.set_channels(1)
    if audio.frame_rate != 16000:
        audio = audio.set_frame_rate(16000)
    if audio.sample_width != 2:
        audio = audio.set_sample_width(2)
    audio.export(pcm_path, format="s16le", codec="pcm_s16le",
                 parameters=["-ac", "1", "-ar", "16000"])
    size_kb = os.path.getsize(pcm_path) / 1024
    dur = len(audio) / 1000.0
    print(f"    ✅ {os.path.basename(pcm_path)}  ({size_kb:.0f}KB, {dur:.1f}s)")

def main():
    os.makedirs(OUTPUT_DIR, exist_ok=True)
    print("🔄 MP3 → PCM 转换 (16000Hz/单声道/16bit)\n")

    files = sorted(f for f in os.listdir(INPUT_DIR) if f.endswith(".mp3"))
    for f in files:
        convert_one(os.path.join(INPUT_DIR, f), os.path.join(OUTPUT_DIR, f.replace(".mp3", ".pcm")))

    print(f"\n✅ 完成！PCM 文件在: {OUTPUT_DIR}/")
    print("📌 下一步: 将 audio_canteen_pcm/ 整个文件夹拖到机器人 /home/unitree/voice_pack/audio_canteen/")

if __name__ == "__main__":
    main()
