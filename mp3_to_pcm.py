#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
MP3 转 PCM 转换工具
用于将 MP3 音频文件转换为 R1 机器人可用的 PCM 格式
使用方法：
    python mp3_to_pcm.py <输入.mp3> <输出.pcm>
"""

import sys
import os

def mp3_to_pcm(mp3_path, pcm_path):
    """
    将 MP3 转换为 PCM (16bit, 16000Hz, 单声道)
    """
    # 检查文件是否存在
    if not os.path.exists(mp3_path):
        print(f"错误：找不到文件 {mp3_path}")
        return False
    
    # 尝试导入 pydub
    try:
        from pydub import AudioSegment
        from pydub.utils import which
    except ImportError:
        print("错误：需要安装 pydub 库")
        print("请运行: pip install pydub")
        return False
    
    # 检查 ffmpeg
    if not which("ffmpeg"):
        print("错误：需要安装 ffmpeg")
        print("Ubuntu/Debian: sudo apt-get install ffmpeg")
        print("MacOS: brew install ffmpeg")
        print("Windows: 下载 https://ffmpeg.org/download.html")
        return False
    
    try:
        print(f"正在读取 MP3 文件: {mp3_path}")
        audio = AudioSegment.from_mp3(mp3_path)
        
        # 转换为单声道
        if audio.channels > 1:
            print("  转换: 多声道 → 单声道")
            audio = audio.set_channels(1)
        
        # 转换为 16bit
        if audio.sample_width != 2:
            print(f"  转换: {audio.sample_width*8}bit → 16bit")
            audio = audio.set_sample_width(2)
        
        # 转换为 16000Hz (R1 要求)
        if audio.frame_rate != 16000:
            print(f"  转换: {audio.frame_rate}Hz → 16000Hz")
            audio = audio.set_frame_rate(16000)
        
        # 导出为 PCM 原始数据
        print(f"正在写入 PCM 文件: {pcm_path}")
        raw_data = audio.raw_data
        
        with open(pcm_path, 'wb') as f:
            f.write(raw_data)
        
        # 计算时长
        duration = len(raw_data) / (16000 * 2)  # 16bit = 2 bytes
        print(f"✓ 转换完成!")
        print(f"  文件大小: {len(raw_data) / 1024:.1f} KB")
        print(f"  音频时长: {duration:.1f} 秒")
        print(f"  参数: 16000Hz, 16bit, 单声道")
        
        return True
        
    except Exception as e:
        print(f"错误：转换失败 - {e}")
        return False

def main():
    if len(sys.argv) != 3:
        print("使用方法:")
        print(f"  {sys.argv[0]} <输入.mp3> <输出.pcm>")
        print("")
        print("示例:")
        print(f"  {sys.argv[0]} showroom_greet.mp3 showroom_greet.pcm")
        sys.exit(1)
    
    mp3_path = sys.argv[1]
    pcm_path = sys.argv[2]
    
    if mp3_to_pcm(mp3_path, pcm_path):
        sys.exit(0)
    else:
        sys.exit(1)

if __name__ == "__main__":
    main()
