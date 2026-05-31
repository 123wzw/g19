@echo off
echo ========================================
echo 启动 Web 统计面板
echo ========================================
echo.

cd web-dashboard

echo 初始化数据库...
if not exist ..\server\db\game_stats.db (
    python init_sample_data.py
)

echo.
echo 启动 Flask 服务器...
flask run --host=0.0.0.0 --port=5000

cd ..
