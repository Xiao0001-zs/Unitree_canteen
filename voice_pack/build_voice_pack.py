#!/usr/bin/env python3
"""
一键生成 Unitree R1 可爱语音包（无交互模式）
直接使用默认参数生成，生成后自动转换为PCM格式
使用 ffmpeg 进行音频转换（无需 pydub）
"""

import asyncio
import json
import os
import subprocess
import sys
from pathlib import Path

try:
    import edge_tts
except ImportError:
    print("📦 正在安装 edge_tts...")
    subprocess.check_call([sys.executable, "-m", "pip", "install", "edge-tts", "-q"])
    import edge_tts

# ==================== 配置参数 ====================
VOICE = "zh-CN-XiaoxiaoNeural"  # 音色：晓晓（温柔甜美）
EMOTION = "cheerful"            # 情感：开心活泼
SPEED = "+10%"                   # 语速：稍快（可爱感）
VOLUME = "+10%"                  # 音量：稍大
SAMPLE_RATE = 16000              # PCM采样率（R1标准）
CHANNELS = 1                     # 单声道
SAMPLE_WIDTH = 2                 # 16bit
# ===================================================

# ==================== 迎宾话术 ====================
GREETINGS = [
    "早上好呀！新的一天元气满满，愿你工作顺利、事事顺心～",
    "清晨问好，早安加持！愿你带着好心情开启充实的一天！",
    "早上好！迎着晨光上班，愿你今日工作舒心、万事皆如意！",
    "早安～新日新起点，愿你活力满满，工作轻松又顺遂！",
    "清晨问候到，早上好！愿一整天都好运相伴，工作超开心！",
    "早安！感恩新的一天，愿你工作顺心，收获满满～",
]

# 可选：增加更多场景话术
EXTRA_PHRASES = [
    "嗨～你好呀！我是小R，很高兴见到你～",
    "欢迎光临呢～有什么需要帮忙的尽管说哦！",
    "嘿嘿～工作辛苦啦！要记得休息哦～",
    "咦～你今天真好看！记得保持好心情呀～",
    "拜拜～下次再见啦！记得想我哦～✨",
]
# ===================================================


async def generate_mp3(text, output_file):
    """生成单个MP3文件"""
    communicate = edge_tts.Communicate(text, VOICE, rate=SPEED, volume=VOLUME)
    await communicate.save(output_file)
    return output_file


def check_ffmpeg():
    """检查 ffmpeg 是否可用"""
    try:
        result = subprocess.run(
            ["ffmpeg", "-version"],
            capture_output=True,
            text=True,
            check=False
        )
        return result.returncode == 0
    except FileNotFoundError:
        return False


def convert_to_pcm(mp3_file, pcm_file):
    """使用 ffmpeg 将 MP3 转换为 PCM 格式"""
    try:
        cmd = [
            "ffmpeg",
            "-i", mp3_file,
            "-ac", str(CHANNELS),
            "-ar", str(SAMPLE_RATE),
            "-sample_fmt", "s16le",
            "-f", "s16le",
            "-y",  # 覆盖已存在的文件
            pcm_file
        ]
        
        result = subprocess.run(
            cmd,
            capture_output=True,
            text=True,
            check=False
        )
        
        if result.returncode == 0:
            size_kb = os.path.getsize(pcm_file) / 1024
            
            # 获取音频时长
            duration_cmd = [
                "ffprobe",
                "-i", mp3_file,
                "-show_entries", "format=duration",
                "-v", "quiet",
                "-of", "csv=p=0"
            ]
            duration_result = subprocess.run(
                duration_cmd,
                capture_output=True,
                text=True,
                check=False
            )
            
            duration = 0.0
            if duration_result.returncode == 0 and duration_result.stdout.strip():
                try:
                    duration = float(duration_result.stdout.strip())
                except ValueError:
                    duration = 0.0
            
            return True, size_kb, duration
        else:
            print(f"         ⚠️  ffmpeg 错误: {result.stderr[-200:]}")
            return False, 0, 0
            
    except Exception as e:
        return False, 0, 0


async def main():
    print("=" * 70)
    print("  🎀 Unitree R1 可爱软萌语音包 - 一键生成器 🎀")
    print("=" * 70)
    
    # 检查 ffmpeg
    has_ffmpeg = check_ffmpeg()
    if not has_ffmpeg:
        print("\n⚠️  未找到 ffmpeg，将只生成 MP3 文件")
        print("   要转换为 PCM（机器人用），请安装 ffmpeg：")
        print("   - Windows: https://ffmpeg.org/download.html")
        print("   - 或使用 chocolatey: choco install ffmpeg")
        print("   - 或使用 scoop: scoop install ffmpeg\n")
    
    # 创建输出目录
    output_dir = Path("./audio")
    output_dir.mkdir(parents=True, exist_ok=True)
    
    print(f"\n🎤 音色: 晓晓 (zh-CN-XiaoxiaoNeural)")
    print(f"😊 情感: {EMOTION} (开心活泼)")
    print(f"⚡ 语速: {SPEED}")
    print(f"🔊 音量: {VOLUME}")
    print(f"📁 输出目录: {output_dir.absolute()}\n")
    
    # 合并所有话术
    all_phrases = GREETINGS + EXTRA_PHRASES
    
    print(f"📝 共 {len(all_phrases)} 段话术，开始生成...\n")
    
    generated_files = []
    
    for i, text in enumerate(all_phrases, 1):
        mp3_file = output_dir / f"greeting_{i:02d}.mp3"
        
        print(f"  [{i}/{len(all_phrases)}] {text[:40]}...")
        
        try:
            await generate_mp3(text, str(mp3_file))
            print(f"         ✅ MP3生成成功")
            generated_files.append(mp3_file)
        except Exception as e:
            print(f"         ❌ 错误: {e}")
    
    if not generated_files:
        print("\n❌ 没有成功生成任何文件，请检查网络连接")
        return
    
    print(f"\n✅ MP3生成完成！共 {len(generated_files)} 个文件")
    
    # 转换为PCM
    if has_ffmpeg:
        print("\n🔄 开始转换为PCM格式（机器人播放用）...\n")
        
        pcm_files = []
        for mp3_file in generated_files:
            pcm_file = mp3_file.with_suffix(".pcm")
            
            print(f"  {mp3_file.name} → {pcm_file.name}")
            
            success, size_kb, duration = convert_to_pcm(str(mp3_file), str(pcm_file))
            
            if success:
                print(f"         ✅ {size_kb:.1f} KB | {duration:.1f}s")
                pcm_files.append(pcm_file)
            else:
                print(f"         ❌ 转换失败")
        
        print(f"\n✅ PCM转换完成！共 {len(pcm_files)} 个文件")
    else:
        pcm_files = []
        print("\n⚠️  跳过 PCM 转换（需要 ffmpeg）")
        print("   你可以之后手动转换，或安装 ffmpeg 后重新运行\n")
    
    # 生成配置文件
    config = {
        "voice": VOICE,
        "emotion": EMOTION,
        "speed": SPEED,
        "volume": VOLUME,
        "sample_rate": SAMPLE_RATE,
        "channels": CHANNELS,
        "sample_width": SAMPLE_WIDTH,
        "phrases": all_phrases,
        "files": {
            "mp3": [f.name for f in generated_files],
            "pcm": [f.name for f in pcm_files] if has_ffmpeg else []
        }
    }
    
    config_file = output_dir.parent / "voice_pack_config.json"
    with open(config_file, "w", encoding="utf-8") as f:
        json.dump(config, f, ensure_ascii=False, indent=2)
    
    print("\n" + "=" * 70)
    print("  ✅ 语音包生成完成！")
    print("=" * 70)
    print(f"\n📁 文件位置: {output_dir.absolute()}")
    print(f"📋 配置文件: {config_file}")
    
    print(f"\n📦 生成的文件：")
    print(f"  MP3（试听）: {len(generated_files)} 个")
    if has_ffmpeg:
        print(f"  PCM（机器人）: {len(pcm_files)} 个")
    
    print(f"\n🚀 下一步：")
    if not has_ffmpeg:
        print(f"  1. 安装 ffmpeg（用于MP3转PCM）")
        print(f"  2. 重新运行脚本生成PCM文件")
        print(f"  3. 将 PCM 文件上传到机器人")
    else:
        print(f"  1. 试听 MP3 文件，确认效果满意")
        print(f"  2. 将 PCM 文件上传到机器人：")
        print(f"     scp audio/*.pcm unitree@<IP>:/home/unitree/voice_pack/audio/")
        print(f"  3. 使用 r1_play_voice_pack.cpp 播放")
    
    print(f"\n💡 提示：")
    print(f"  - 如果效果不满意，修改脚本中的 VOICE/EMOTION/SPEED")
    print(f"  - 重新运行脚本即可生成新版本")
    print(f"  - 所有音频均为免费生成（使用Edge TTS）")


if __name__ == "__main__":
    asyncio.run(main())
