#!/usr/bin/env python3
"""
早安问候语音包生成器（Edge TTS，与之前相同音色）
同学用 — 4 句早安问候语
"""

import asyncio
import os
import sys

try:
    import edge_tts
except ImportError:
    os.system(f"{sys.executable} -m pip install edge-tts -q")
    import edge_tts

# ==================== 4 句早安问候 ====================
PHRASES = [
    "早上好呀！新的一天元气满满，愿你工作顺利、事事顺心",
    "清晨问好，早安加持！愿你带着好心情开启充实的一天",
    "早上好！迎着晨光上班，愿你今日工作舒心、万事皆如意",
    "早安～新日新起点，愿你活力满满，工作轻松又顺遂",
]

FILENAMES = [
    "morning_01.mp3",
    "morning_02.mp3",
    "morning_03.mp3",
    "morning_04.mp3",
]

# ==================== 与之前相同音色 ====================
VOICE = "zh-CN-XiaoxiaoNeural"   # 晓晓 - 温柔甜美
SPEED = "+10%"
VOLUME = "+15%"

async def main():
    print("🎀 Edge TTS 早安语音包生成中...")
    print(f"   音色: {VOICE}  语速: {SPEED}  音量: {VOLUME}\n")

    output_dir = "audio_morning"
    os.makedirs(output_dir, exist_ok=True)

    for i, (text, fname) in enumerate(zip(PHRASES, FILENAMES), 1):
        out = os.path.join(output_dir, fname)
        print(f"  [{i}/4] {text[:35]}...")
        tts = edge_tts.Communicate(text, VOICE, rate=SPEED, volume=VOLUME)
        await tts.save(out)
        size_kb = os.path.getsize(out) / 1024
        print(f"         ✅ {fname} ({size_kb:.0f}KB)")

    print(f"\n✅ 完成！音频文件在: {output_dir}/")
    print("📌 下一步: python convert_morning_pcm.py")

if __name__ == "__main__":
    asyncio.run(main())
