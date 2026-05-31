@echo off
echo ========================================
echo 坦克大战游戏系统启动脚本
echo ========================================
echo.

echo [1/3] 初始化数据库...
cd web-dashboard
if not exist ..\server\db\game_stats.db (
    python init_sample_data.py
)
cd ..

echo.
echo [2/3] 启动 C++ 游戏服务器...
cd server
if exist build\Release\TankBattleServer.exe (
    start "TankBattle Server" build\Release\TankBattleServer.exe 8080 ..\server\db\game_stats.db
) else (
    echo 请先构建 C++ 服务器，运行 server\build.bat
)
cd ..

echo.
echo [3/3] 启动 Python Web 服务器...
cd web-dashboard
start "Web Dashboard" flask run --host=0.0.0.0 --port=5000
cd ..

echo.
echo ========================================
echo 系统启动完成！
echo ========================================
echo.
echo 访问地址:
echo   - Web 统计面板: http://127.0.0.1:5000
echo   - 游戏服务器:   127.0.0.1:8080
echo.
echo 按任意键退出...
pause >nul
