#!/usr/bin/env python3
"""
MP3 转 PCM 转换工具（用于 Unitree R1 机器人播放）
需要安装: pip install pydub ffmpeg-python
或手动安装 ffmpeg 并添加到 PATH
"""

import os
import sys
from pathlib import Path

try:
    from pydub import AudioSegment
    from pydub.utils import which
except ImportError:
    print("❌ 缺少 pydub 库，正在安装...")
    os.system(f"{sys.executable} -m pip install pydub")
    from pydub import AudioSegment

def check_ffmpeg():
    """检查 ffmpeg 是否可用"""
    if which("ffmpeg") is None:
        print("❌ 未找到 ffmpeg！")
        print("\n请安装 ffmpeg：")
        print("  方法1: 下载 https://ffmpeg.org/download.html")
        print("  方法2: conda install -c conda-forge ffmpeg")
        print("  方法3: pip install imageio-ffmpeg")
        return False
    return True

def convert_mp3_to_pcm(input_file, output_file, sample_rate=16000, channels=1, sample_width=2):
    """
    将 MP3 转换为 PCM 格式
    
    参数：
        input_file: 输入 MP3 文件
        output_file: 输出 PCM 文件
        sample_rate: 采样率（R1推荐16000）
        channels: 声道数（1=单声道）
        sample_width: 采样宽度（2=16bit）
    """
    try:
        # 加载音频
        audio = AudioSegment.from_mp3(input_file)
        
        # 转换为单声道
        if audio.channels > 1:
            audio = audio.set_channels(channels)
        
        # 设置采样率
        if audio.frame_rate != sample_rate:
            audio = audio.set_frame_rate(sample_rate)
        
        # 设置采样宽度（16bit）
        if audio.sample_width != sample_width:
            audio = audio.set_sample_width(sample_width)
        
        # 导出为 raw PCM（无文件头）
        audio.export(
            output_file,
            format="raw",
            codec="pcm_s16le",
            parameters=["-ac", str(channels), "-ar", str(sample_rate)]
        )
        
        # 获取文件大小
        file_size = os.path.getsize(output_file)
        duration = len(audio) / 1000.0  # 秒
        
        print(f"    ✅ {Path(output_file).name}")
        print(f"       大小: {file_size/1024:.1f} KB | 时长: {duration:.1f}s")
        print(f"       格式: PCM {sample_rate}Hz, {channels}ch, {sample_width*8}bit")
        
        return True
        
    except Exception as e:
        print(f"    ❌ 转换失败: {e}")
        return False

def batch_convert(input_dir, output_dir):
    """批量转换目录中的所有MP3文件"""
    input_path = Path(input_dir)
    output_path = Path(output_dir)
    
    # 创建输出目录
    output_path.mkdir(parents=True, exist_ok=True)
    
    # 查找所有MP3文件
    mp3_files = sorted(input_path.glob("*.mp3"))
    
    if not mp3_files:
        print(f"❌ 在 {input_dir} 中未找到 MP3 文件")
        return False
    
    print(f"\n🔄 开始转换 {len(mp3_files)} 个音频文件...")
    print(f"📥 输入: {input_dir}")
    print(f"📤 输出: {output_dir}")
    print(f"⚙️  参数: 16000Hz, 单声道, 16bit\n")
    
    success_count = 0
    
    for mp3_file in mp3_files:
        # 生成输出文件名（.mp3 → .pcm）
        output_file = output_path / (mp3_file.stem + ".pcm")
        
        print(f"  [{mp3_files.index(mp3_file)+1}/{len(mp3_files)}] {mp3_file.name}")
        
        if convert_mp3_to_pcm(str(mp3_file), str(output_file)):
            success_count += 1
    
    print(f"\n✅ 转换完成！成功 {success_count}/{len(mp3_files)} 个文件")
    
    if success_count > 0:
        print(f"\n📦 生成的 PCM 文件已保存到: {output_dir}")
        print(f"   现在可以上传到机器人了！")
    
    return success_count == len(mp3_files)

def main():
    print("=" * 60)
    print("  🔄 MP3 → PCM 转换工具（Unitree R1 专用）")
    print("=" * 60)
    
    # 检查 ffmpeg
    if not check_ffmpeg():
        # 尝试使用 imageio-ffmpeg 作为后备
        try:
            import imageio_ffmpeg
            print("✅ 找到 imageio-ffmpeg，继续...\n")
        except ImportError:
            return
    
    # 输入目录
    default_input = "./audio"
    input_dir = input(f"📥 MP3文件目录 (默认: {default_input}): ").strip() or default_input
    
    if not Path(input_dir).exists():
        print(f"❌ 目录不存在: {input_dir}")
        return
    
    # 输出目录
    default_output = "./audio"
    output_dir = input(f"📤 PCM输出目录 (默认: {default_output}): ").strip() or default_output
    
    # 采样率
    print("\n⚙️  采样率选择：")
    print("  1. 16000 Hz（推荐，R1默认）")
    print("  2. 22050 Hz（稍高质量）")
    print("  3. 44100 Hz（CD音质，文件较大）")
    sr_choice = input("请选择 (1-3, 默认1): ").strip() or "1"
    sr_map = {"1": 16000, "2": 22050, "3": 44100}
    sample_rate = sr_map.get(sr_choice, 16000)
    
    # 确认
    print("\n" + "=" * 60)
    print("  确认转换参数：")
    print(f"  输入目录: {input_dir}")
    print(f"  输出目录: {output_dir}")
    print(f"  采样率: {sample_rate} Hz")
    print(f"  声道: 单声道")
    print(f"  位深度: 16 bit")
    print("=" * 60)
    
    confirm = input("\n开始转换? (y/n, 默认y): ").strip().lower() or "y"
    if confirm != "y":
        print("❌ 已取消")
        return
    
    # 执行转换
    batch_convert(input_dir, output_dir)
    
    print("\n📌 下一步：")
    print("  1. 将生成的 .pcm 文件上传到机器人")
    print("  2. 路径: /home/unitree/voice_pack/audio/")
    print("  3. 使用 r1_play_voice_pack.cpp 播放")

if __name__ == "__main__":
    main()
