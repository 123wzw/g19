@echo off
echo ========================================
echo 构建 Tank Battle Server
echo ========================================
echo.

if not exist build mkdir build
cd build

echo 配置 CMake...
cmake .. -G "Visual Studio 17 2022" -A x64 ^
    -DBOOST_ROOT="C:/local/boost_1_82_0" ^
    -DBOOST_LIBRARYDIR="C:/local/boost_1_82_0/lib64-msvc-14.3"

if %errorlevel% neq 0 (
    echo CMake 配置失败
    cd ..
    pause
    exit /b 1
)

echo.
echo 构建 Release...
cmake --build . --config Release

if %errorlevel% equ 0 (
    echo.
    echo 构建成功！可执行文件: build\Release\TankBattleServer.exe
) else (
    echo.
    echo 构建失败
)

cd ..
pause
