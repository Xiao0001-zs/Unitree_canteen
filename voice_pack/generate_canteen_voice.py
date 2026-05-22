#!/usr/bin/env python3
"""
厨余垃圾分类语音包生成器（Edge TTS 免费版）
"""

import asyncio
import os
import sys

try:
    import edge_tts
except ImportError:
    os.system(f"{sys.executable} -m pip install edge-tts -q")
    import edge_tts

# ==================== 4 句厨余分类话术 ====================
PHRASES = [
    "厨余垃圾请分类，请将剩饭剩菜投入垃圾桶哦～",
    "请注意，餐具和食物残渣要分开投放，谢谢配合呀～",
    "厨余垃圾包括剩菜剩饭和果皮菜叶，请自觉投放，谢谢你～",
    "厨余垃圾分类一小步，绿色环保一大步，一起加油哦～",
]

FILENAMES = [
    "phrase_01.mp3",
    "phrase_02.mp3",
    "phrase_03.mp3",
    "phrase_04.mp3",
]

# ==================== 可爱音色 ====================
VOICE = "zh-CN-XiaoxiaoNeural"   # 晓晓 - 温柔甜美
# 备选: zh-CN-XiaoyiNeural (晓伊-可爱活泼)
#       zh-CN-XiaochenNeural (晓辰-软萌童声)

SPEED = "+10%"    # 稍快更活泼
VOLUME = "+15%"   # 音量加大

async def main():
    print("🎀 Edge TTS 语音包生成中...")
    print(f"   音色: {VOICE}  语速: {SPEED}  音量: {VOLUME}\n")

    output_dir = "audio_canteen"
    os.makedirs(output_dir, exist_ok=True)

    for i, (text, fname) in enumerate(zip(PHRASES, FILENAMES), 1):
        out = os.path.join(output_dir, fname)
        print(f"  [{i}/4] {text[:30]}...")
        tts = edge_tts.Communicate(text, VOICE, rate=SPEED, volume=VOLUME)
        await tts.save(out)
        print(f"         ✅ {fname}")

    print(f"\n✅ 完成！音频文件在: {output_dir}/")
    print("📌 下一步: python convert_canteen_pcm.py")

if __name__ == "__main__":
    asyncio.run(main())
