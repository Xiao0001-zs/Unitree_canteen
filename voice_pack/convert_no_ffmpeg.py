#!/usr/bin/env python3
"""
MP3 转 PCM 转换工具（无需 ffmpeg）
使用 soundfile + lameenc 或直接使用二进制读取
如果都无法使用，提供手动转换说明
"""

import os
import struct
import subprocess
import sys
from pathlib import Path

def try_install_soundfile():
    """尝试安装 soundfile"""
    try:
        import soundfile as sf
        return sf
    except ImportError:
        print("📦 正在安装 soundfile...")
        try:
            subprocess.check_call([sys.executable, "-m", "pip", "install", "soundfile", "-q"])
            import soundfile as sf
            return sf
        except:
            return None

def convert_with_soundfile(mp3_file, pcm_file, sample_rate=16000):
    """使用 soundfile 转换（需要MP3支持）"""
    try:
        sf = try_install_soundfile()
        if sf is None:
            return False, "无法安装 soundfile"
        
        # 读取音频
        data, samplerate = sf.read(mp3_file, dtype='int16')
        
        # 重采样（如果需要）
        if samplerate != sample_rate:
            # 简单重采样（可能需要 pyrubberband 或其他库）
            print(f"    ⚠️  采样率不匹配: {samplerate} vs {sample_rate}")
            print(f"       需要重采样，建议使用 ffmpeg")
            return False, "采样率不匹配"
        
        # 转换为单声道
        if len(data.shape) > 1:
            data = data.mean(axis=1).astype('int16')
        
        # 写入 raw PCM
        with open(pcm_file, 'wb') as f:
            f.write(data.tobytes())
        
        size_kb = os.path.getsize(pcm_file) / 1024
        duration = len(data) / sample_rate
        
        return True, (size_kb, duration)
        
    except Exception as e:
        return False, str(e)

def convert_with_ffmpeg(mp3_file, pcm_file, sample_rate=16000):
    """使用 ffmpeg 转换"""
    try:
        cmd = [
            "ffmpeg", "-i", mp3_file,
            "-ac", "1",           # 单声道
            "-ar", str(sample_rate), # 采样率
            "-sample_fmt", "s16le", # 16bit PCM
            "-f", "s16le",         # raw PCM 格式
            "-y",                  # 覆盖
            pcm_file
        ]
        
        result = subprocess.run(cmd, capture_output=True, text=True, check=False)
        
        if result.returncode == 0:
            size_kb = os.path.getsize(pcm_file) / 1024
            
            # 获取时长
            try:
                duration_cmd = [
                    "ffprobe", "-i", mp3_file,
                    "-show_entries", "format=duration",
                    "-v", "quiet", "-of", "csv=p=0"
                ]
                dur_result = subprocess.run(duration_cmd, capture_output=True, text=True, check=False)
                duration = float(dur_result.stdout.strip()) if dur_result.returncode == 0 else 0.0
            except:
                duration = 0.0
            
            return True, (size_kb, duration)
        else:
            return False, result.stderr[-200:]
            
    except FileNotFoundError:
        return False, "ffmpeg 未安装"
    except Exception as e:
        return False, str(e)

def batch_convert(input_dir):
    """批量转换"""
    input_path = Path(input_dir)
    mp3_files = sorted(input_path.glob("*.mp3"))
    
    if not mp3_files:
        print(f"❌ 在 {input_dir} 中未找到 MP3 文件")
        return
    
    print(f"\n🔄 开始转换 {len(mp3_files)} 个音频文件...")
    print(f"📥 输入: {input_dir}")
    print(f"⚙️  目标格式: PCM 16000Hz, 单声道, 16bit\n")
    
    # 检查 ffmpeg
    has_ffmpeg = False
    try:
        subprocess.run(["ffmpeg", "-version"], capture_output=True, check=False)
        has_ffmpeg = True
        print("✅ 找到 ffmpeg，使用 ffmpeg 转换\n")
    except FileNotFoundError:
        print("⚠️  未找到 ffmpeg，尝试使用 soundfile...\n")
    
    success_count = 0
    
    for mp3_file in mp3_files:
        pcm_file = mp3_file.with_suffix(".pcm")
        
        print(f"  {mp3_file.name} → {pcm_file.name}")
        
        # 优先使用 ffmpeg
        if has_ffmpeg:
            success, result = convert_with_ffmpeg(str(mp3_file), str(pcm_file))
        else:
            success, result = convert_with_soundfile(str(mp3_file), str(pcm_file))
        
        if success:
            size_kb, duration = result
            print(f"    ✅ {size_kb:.1f} KB | {duration:.1f}s")
            success_count += 1
        else:
            print(f"    ❌ 转换失败: {result}")
    
    print(f"\n📊 转换完成：{success_count}/{len(mp3_files)} 个文件")
    
    if success_count == 0:
        print("\n💡 解决方案：")
        print("  1. 安装 ffmpeg（推荐）：")
        print("     choco install ffmpeg")
        print("     或下载：https://ffmpeg.org/download.html")
        print("\n  2. 使用在线转换工具：")
        print("     将 MP3 上传到 https://convertio.co/mp3-pcm/")
        print("     转换后下载 PCM 文件")
        print("\n  3. 手动转换命令（有 ffmpeg 后）：")
        print("     ffmpeg -i input.mp3 -ac 1 -ar 16000 -sample_fmt s16le -f s16le output.pcm")

def main():
    print("=" * 70)
    print("  🔄 MP3 → PCM 转换工具（Unitree R1 专用）")
    print("=" * 70)
    
    input_dir = input("📥 MP3文件目录 (默认: ./audio): ").strip() or "./audio"
    
    if not Path(input_dir).exists():
        print(f"❌ 目录不存在: {input_dir}")
        return
    
    batch_convert(input_dir)
    
    print("\n📌 下一步：")
    print("  1. 将生成的 .pcm 文件上传到机器人：")
    print("     scp audio/*.pcm unitree@<IP>:/home/unitree/voice_pack/audio/")
    print("  2. 使用 r1_play_voice_pack.cpp 播放")

if __name__ == "__main__":
    main()
