@echo off
REM ffmpeg 安装 + 音频转换 一键脚本
REM 适用于 Windows 系统

echo ========================================
echo   Unitree R1 语音包 - ffmpeg安装 + 转换
echo ========================================

REM 检查 ffmpeg 是否已安装
where ffmpeg >nul 2>&1
if %ERRORLEVEL% EQU 0 (
    echo ✅ ffmpeg 已安装
    goto:convert
)

echo.
echo ⚠️  未找到 ffmpeg
echo.
echo 正在检查包管理器...

REM 检查 Chocolatey
where choco >nul 2>&1
if %ERRORLEVEL% EQU 0 (
    echo ✅ 找到 Chocolatey，正在安装 ffmpeg...
    choco install ffmpeg -y
    goto:convert
)

REM 检查 Scoop
where scoop >nul 2>&1
if %ERRORLEVEL% EQU 0 (
    echo ✅ 找到 Scoop，正在安装 ffmpeg...
    scoop install ffmpeg
    goto:convert
)

REM 没有包管理器，提供手动安装说明
echo.
echo ❌ 未找到包管理器（Chocolatey/Scoop）
echo.
echo 请选择安装方式：
echo   1. 手动下载 ffmpeg（推荐）
echo   2. 安装 Chocolatey 后自动安装
echo   3. 跳过，我已经有 ffmpeg 了
echo.

set /p choice="请选择 (1-3): "
if "%choice%"=="1" goto:manual_install
if "%choice%"=="2" goto:install_choco
if "%choice%"=="3" goto:convert

:manual_install
echo.
echo 请按以下步骤手动安装 ffmpeg：
echo.
echo 1. 访问: https://ffmpeg.org/download.html
echo 2. 下载 Windows 版本（推荐 gygwin 或 Btbuilder）
echo 3. 解压到 C:\ffmpeg
echo 4. 将 C:\ffmpeg\bin 添加到系统 PATH
echo 5. 重新运行此脚本
echo.
pause
goto:eof

:install_choco
echo.
echo 正在安装 Chocolatey...
powershell -NoProfile -ExecutionPolicy Bypass -Command "iex ((New-Object System.Net.WebClient).DownloadString('https://chocolatey.org/install.ps1'))"
echo.
echo 安装完成后，请重新运行此脚本
pause
goto:eof

:convert
echo.
echo ========================================
echo  开始转换音频文件
echo ========================================
echo.

REM 检查 MP3 文件是否存在
if not exist "audio\*.mp3" (
    echo ❌ 未找到 MP3 文件
    echo    请确保 audio\ 目录中有 .mp3 文件
    pause
    goto:eof
)

REM 创建输出目录
if not exist "pcm_output" mkdir pcm_output

REM 转换每个 MP3 文件
echo 🔄 正在转换 MP3 → PCM...
echo.

for %%f in (audio\*.mp3) do (
    echo 处理: %%~nxf
    ffmpeg -i "%%f" -ac 1 -ar 16000 -sample_fmt s16le -f s16le -y "pcm_output\%%~nf.pcm"
    echo.
)

echo.
echo ✅ 转换完成！
echo.
echo 📦 生成的 PCM 文件在: pcm_output\
echo.
echo 下一步：
echo   1. 将 pcm_output\*.pcm 上传到机器人
echo   2. 路径: /home/unitree/voice_pack/audio/
echo   3. 运行 r1_play_voice_pack
echo.
pause
