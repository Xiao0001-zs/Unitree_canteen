#!/usr/bin/env python3
"""
粤语厨余分类语音包生成器（Edge TTS 免费版）
使用粤语（香港）音色，生成与普通话版4句对应的粤语语音
"""

import asyncio
import os
import sys

try:
    import edge_tts
except ImportError:
    os.system(f"{sys.executable} -m pip install edge-tts -q")
    import edge_tts

# ==================== 4 句粤语厨余分类话术 ====================
# 对应 r1_remote_ctrl.cpp 中 SCENES[] 的 4 个场景
PHRASES = [
    # 场景1: 欢迎引导（对应 phrase_01.pcm）
    "你好，歡迎嚟到廚餘垃圾分類點，我係引導員R1，請按照規定分類投放廚餘垃圾～",

    # 场景2: 分类说明（对应 phrase_02.pcm）
    "廚餘垃圾包括食剩嘅飯菜、果皮、茶渣等等，請注意唔好混入膠袋、餐盒呀～",

    # 场景3: 处理提示（对应 phrase_03.pcm）
    "分類正確嘅廚餘垃圾可以用嚟堆肥，錯誤投放會影響處理效果，多謝配合～",

    # 场景4: 答疑引导（对应 phrase_04.pcm）
    "如果你唔確定點樣分類，可以隨時問我㗎，我會詳細解答～",
]

FILENAMES = [
    "phrase_01_can.mp3",
    "phrase_02_can.mp3",
    "phrase_03_can.mp3",
    "phrase_04_can.mp3",
]

# ==================== 粤语音色 ====================
VOICE = "zh-HK-HiuMaanNeural"   # 曉曼 - 粵語女聲（溫和自然）
# 備選:
#   zh-HK-HiuGaaiNeural   曉佳 - 粵語女聲（活潑）
#   zh-HK-WanLungNeural   雲龍 - 粵語男聲（沉穩）

SPEED = "+10%"    # 语速稍快
VOLUME = "+15%"   # 音量加大

async def main():
    print("🎀 Edge TTS 粤语语音包生成中...")
    print(f"   音色: {VOICE}  语速: {SPEED}  音量: {VOLUME}")
    print(f"   语言: 粤语（香港）\n")

    output_dir = "audio_cantonese"
    os.makedirs(output_dir, exist_ok=True)

    for i, (text, fname) in enumerate(zip(PHRASES, FILENAMES), 1):
        out = os.path.join(output_dir, fname)
        print(f"  [{i}/4] {text[:35]}...")
        tts = edge_tts.Communicate(text, VOICE, rate=SPEED, volume=VOLUME)
        await tts.save(out)
        size_kb = os.path.getsize(out) / 1024
        print(f"         ✅ {fname} ({size_kb:.0f}KB)")

    print(f"\n✅ 完成！MP3 文件在: {output_dir}/")
    print("📌 下一步: python convert_cantonese_pcm.py")

if __name__ == "__main__":
    asyncio.run(main())
