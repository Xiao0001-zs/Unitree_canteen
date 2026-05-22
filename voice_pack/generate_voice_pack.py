#!/usr/bin/env python3
"""
Unitree R1 可爱软萌语音包生成脚本
使用 Edge TTS（免费，无需API key）
支持多种可爱音色选择
"""

import asyncio
import json
import os
import sys
from pathlib import Path

try:
    import edge_tts
except ImportError:
    print("❌ 缺少 edge_tts 库，正在安装...")
    os.system(f"{sys.executable} -m pip install edge-tts")
    import edge_tts

# ==================== 可爱音色选择 ====================
VOICE_OPTIONS = {
    "1": {"name": "zh-CN-XiaoxiaoNeural", "desc": "晓晓 - 温柔甜美（推荐）"},
    "2": {"name": "zh-CN-XiaoyiNeural", "desc": "晓伊 - 可爱活泼"},
    "3": {"name": "zh-CN-YunxiNeural", "desc": "云希 - 活力阳光（男声可选）"},
    "4": {"name": "zh-CN-XiaochenNeural", "desc": "晓辰 - 软萌童声"},
    "5": {"name": "zh-CN-YunyangNeural", "desc": "云扬 - 亲切自然"},
}

# ==================== 迎宾话术（可修改）====================
GREETINGS = [
    "早上好呀！新的一天元气满满，愿你工作顺利、事事顺心～",
    "清晨问好，早安加持！愿你带着好心情开启充实的一天！",
    "早上好！迎着晨光上班，愿你今日工作舒心、万事皆如意！",
    "早安～新日新起点，愿你活力满满，工作轻松又顺遂！",
    "清晨问候到，早上好！愿一整天都好运相伴，工作超开心！",
    "早安！感恩新的一天，愿你工作顺心，收获满满～",
]

# ==================== 可选：情感标签（让声音更可爱）====================
# SSML 情感标签（Edge TTS 支持）
# 可选情感：cheerful（开心）、gentle（温柔）、soft（柔和）、happy（快乐）
EMOTION = "cheerful"  # 可改为: gentle, soft, happy

def list_voices():
    """列出所有可用音色"""
    print("\n🎤 可选可爱音色：")
    print("=" * 50)
    for key, value in VOICE_OPTIONS.items():
        print(f"  {key}. {value['desc']}")
    print("=" * 50)

async def generate_audio(text, voice, output_file, rate="+0%", volume="+0%"):
    """
    生成单个音频文件
    rate: 语速（+快/-慢，如 +10%、-20%）
    volume: 音量（+大/-小，如 +10%、-10%）
    """
    # 使用 SSML 格式添加情感
    ssml = f"""<speak version="1.0" xmlns="http://www.w3.org/2001/10/synthesis"
               xmlns:mstts="https://www.w3.org/2001/mstts"
               xml:lang="zh-CN">
               <voice name="{voice}">
                   <mstts:express-as style="{EMOTION}">
                       <prosody rate="{rate}" volume="{volume}">
                           {text}
                       </prosody>
                   </mstts:express-as>
               </voice>
           </speak>"""
    
    communicate = edge_tts.Communicate(text, voice, rate=rate, volume=volume)
    await communicate.save(output_file)

async def generate_voice_pack(output_dir, voice_name, speed="+5%", volume="+10%"):
    """
    生成完整语音包
    """
    output_path = Path(output_dir)
    output_path.mkdir(parents=True, exist_ok=True)
    
    print(f"\n🎤 使用音色: {voice_name}")
    print(f"⚡ 语速: {speed} | 🔊 音量: {volume}")
    print(f"😊 情感: {EMOTION}")
    print(f"📁 输出目录: {output_dir}\n")
    
    for i, text in enumerate(GREETINGS, 1):
        output_file = output_path / f"greeting_{i:02d}.mp3"
        print(f"  [{i}/{len(GREETINGS)}] 生成: {text[:30]}...")
        
        try:
            await generate_audio(text, voice_name, str(output_file), speed, volume)
            print(f"         ✅ {output_file.name}")
        except Exception as e:
            print(f"         ❌ 错误: {e}")
    
    # 生成配置信息
    config = {
        "voice": voice_name,
        "emotion": EMOTION,
        "speed": speed,
        "volume": volume,
        "greetings": GREETINGS,
        "files": [f"greeting_{i:02d}.mp3" for i in range(1, len(GREETINGS) + 1)]
    }
    
    config_file = output_path / "voice_pack_config.json"
    with open(config_file, "w", encoding="utf-8") as f:
        json.dump(config, f, ensure_ascii=False, indent=2)
    
    print(f"\n✅ 语音包生成完成！")
    print(f"📋 配置文件: {config_file}")
    print(f"📦 共生成 {len(GREETINGS)} 个音频文件")
    
    return config

async def main():
    print("=" * 60)
    print("  🎀 Unitree R1 可爱软萌语音包生成器 🎀")
    print("=" * 60)
    
    # 列出可用音色
    list_voices()
    
    # 用户选择音色
    choice = input("\n请选择音色编号 (1-5, 默认1): ").strip() or "1"
    if choice not in VOICE_OPTIONS:
        print("❌ 无效选择，使用默认音色")
        choice = "1"
    
    voice_name = VOICE_OPTIONS[choice]["name"]
    
    # 语速调整
    print("\n⚡ 语速调整：")
    print("  1. 正常 (+0%)")
    print("  2. 稍快 (+10%，推荐可爱风格)")
    print("  3. 较慢 (-10%，软萌效果)")
    speed_choice = input("请选择 (1-3, 默认2): ").strip() or "2"
    speed_map = {"1": "+0%", "2": "+10%", "3": "-10%"}
    speed = speed_map.get(speed_choice, "+10%")
    
    # 音量调整
    volume = input("\n🔊 音量调整 (+0% ~ +20%，默认+10%): ").strip() or "+10%"
    if not volume.startswith("+"):
        volume = "+" + volume
    
    # 输出目录
    output_dir = input("\n📁 输出目录 (默认: ./audio): ").strip() or "./audio"
    
    # 确认生成
    print("\n" + "=" * 60)
    print("  确认生成参数：")
    print(f"  音色: {VOICE_OPTIONS[choice]['desc']}")
    print(f"  语速: {speed}")
    print(f"  音量: {volume}")
    print(f"  输出: {output_dir}")
    print("=" * 60)
    
    confirm = input("\n开始生成? (y/n, 默认y): ").strip().lower() or "y"
    if confirm != "y":
        print("❌ 已取消")
        return
    
    # 生成语音包
    await generate_voice_pack(output_dir, voice_name, speed, volume)
    
    print("\n📌 下一步：")
    print("  1. 将 audio/ 文件夹上传到机器人 /home/unitree/voice_pack/")
    print("  2. 使用提供的 r1_play_voice_pack.cpp 播放语音包")
    print("  3. 或参考 README.md 集成到现有代码")

if __name__ == "__main__":
    asyncio.run(main())
