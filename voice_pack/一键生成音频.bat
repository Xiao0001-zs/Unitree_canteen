@echo off
chcp 65001 >nul
echo ========================================
echo   🎀 R1 厨余分类语音包一键生成
echo ========================================
echo.
echo [1/2] 使用 Edge TTS 生成 MP3...
python generate_canteen_voice.py
if %errorlevel% neq 0 (
    echo ❌ MP3 生成失败，请检查网络和 Python 环境
    pause
    exit /b 1
)
echo.
echo [2/2] MP3 转 PCM...
python convert_canteen_pcm.py
if %errorlevel% neq 0 (
    echo ❌ PCM 转换失败
    pause
    exit /b 1
)
echo.
echo ========================================
echo   ✅ 完成！
echo.
echo   📌 下一步：
echo   将 audio_canteen_pcm\ 文件夹拖到 MobaXterm
echo   路径: /home/unitree/voice_pack/audio_canteen/
echo.
echo   然后编译运行 r1_remote_ctrl.cpp
echo ========================================
pause
