from flask import Flask, render_template, jsonify, request
from flask_cors import CORS
import sqlite3
import os
import json
from collections import defaultdict

app = Flask(__name__)
CORS(app)

DB_PATH = os.path.join(os.path.dirname(__file__), '..', 'server', 'db', 'game_stats.db')

def get_db_connection():
    conn = sqlite3.connect(DB_PATH)
    conn.row_factory = sqlite3.Row
    return conn

@app.route('/')
def index():
    return render_template('index.html')

@app.route('/api/players')
def get_players():
    conn = get_db_connection()
    cursor = conn.cursor()
    cursor.execute('SELECT DISTINCT player_id, player_name FROM game_stats ORDER BY player_name')
    players = [dict(row) for row in cursor.fetchall()]
    conn.close()
    return jsonify(players)

@app.route('/api/player/<player_id>/stats')
def get_player_stats(player_id):
    conn = get_db_connection()
    cursor = conn.cursor()
    cursor.execute('SELECT * FROM game_stats WHERE player_id = ? ORDER BY game_time DESC', (player_id,))
    records = [dict(row) for row in cursor.fetchall()]
    conn.close()
    if not records:
        return jsonify({'error': 'Player not found'}), 404
    total_games = len(records)
    total_shots = sum(r['shots_fired'] for r in records)
    total_hits = sum(r['hits'] for r in records)
    total_kills = sum(r['kills'] for r in records)
    total_deaths = sum(r['deaths'] for r in records)
    total_survival = sum(r['survival_time'] for r in records)
    wins = sum(1 for r in records if r['winner'] == 1)
    hit_rate = (total_hits / total_shots * 100) if total_shots > 0 else 0
    kd_ratio = (total_kills / total_deaths) if total_deaths > 0 else total_kills
    win_rate = (wins / total_games * 100) if total_games > 0 else 0
    avg_survival = total_survival / total_games if total_games > 0 else 0
    return jsonify({
        'player_id': player_id, 'player_name': records[0]['player_name'],
        'total_games': total_games, 'wins': wins, 'losses': total_games - wins,
        'win_rate': round(win_rate, 2), 'total_shots': total_shots, 'total_hits': total_hits,
        'hit_rate': round(hit_rate, 2), 'total_kills': total_kills, 'total_deaths': total_deaths,
        'kd_ratio': round(kd_ratio, 2), 'avg_survival_time': round(avg_survival, 2),
        'total_survival_time': round(total_survival, 2), 'recent_games': records[:10]
    })

@app.route('/api/player/<player_id>/radar')
def get_player_radar(player_id):
    conn = get_db_connection()
    cursor = conn.cursor()
    cursor.execute('''
        SELECT AVG(shots_fired) as avg_shots, AVG(hits) as avg_hits, AVG(kills) as avg_kills,
               AVG(deaths) as avg_deaths, AVG(survival_time) as avg_survival,
               AVG(CASE WHEN winner = 1 THEN 100 ELSE 0 END) as win_rate
        FROM game_stats WHERE player_id = ?
    ''', (player_id,))
    row = cursor.fetchone()
    conn.close()
    if not row or row['avg_shots'] is None:
        return jsonify({'error': 'Player not found'}), 404
    avg_hits = row['avg_hits'] or 0
    avg_shots = row['avg_shots'] or 0
    hit_rate = (avg_hits / avg_shots * 100) if avg_shots > 0 else 0
    max_kills, max_shots, max_survival, max_hit_rate, max_win_rate, max_deaths = 10.0, 50.0, 300.0, 100.0, 100.0, 5.0
    return jsonify({
        'player_id': player_id,
        'indicators': [
            {'name': '击杀数', 'max': max_kills}, {'name': '命中率', 'max': max_hit_rate},
            {'name': '存活率', 'max': max_win_rate}, {'name': '射击数', 'max': max_shots},
            {'name': '存活时间', 'max': max_survival}, {'name': '死亡数', 'max': max_deaths}
        ],
        'values': [
            round(min(row['avg_kills'] or 0, max_kills), 2), round(min(hit_rate, max_hit_rate), 2),
            round(min(row['win_rate'] or 0, max_win_rate), 2), round(min(row['avg_shots'] or 0, max_shots), 2),
            round(min(row['avg_survival'] or 0, max_survival), 2), round(min(row['avg_deaths'] or 0, max_deaths), 2)
        ]
    })

@app.route('/api/player/<player_id>/trend')
def get_player_trend(player_id):
    conn = get_db_connection()
    cursor = conn.cursor()
    cursor.execute('''
        SELECT room_id, game_time, kills, deaths, shots_fired, hits, survival_time, winner
        FROM game_stats WHERE player_id = ? ORDER BY game_time ASC
    ''', (player_id,))
    records = [dict(row) for row in cursor.fetchall()]
    conn.close()
    if not records:
        return jsonify({'error': 'Player not found'}), 404
    kill_rates, hit_rates, win_rates, labels, room_ids = [], [], [], [], []
    rk = rd = rh = rs = rw = 0
    for i, r in enumerate(records):
        rk += r['kills']; rd += r['deaths']; rh += r['hits']; rs += r['shots_fired']; rw += r['winner']
        labels.append(f'第{i+1}局')
        room_ids.append(r['room_id'])
        kill_rates.append(round((rk / rd) if rd > 0 else rk, 2))
        hit_rates.append(round((rh / rs * 100) if rs > 0 else 0, 2))
        win_rates.append(round(rw / (i+1) * 100, 2))
    return jsonify({
        'player_id': player_id, 'labels': labels, 'kill_rates': kill_rates,
        'hit_rates': hit_rates, 'win_rates': win_rates, 'room_ids': room_ids, 'raw_games': records
    })

@app.route('/api/all_stats')
def get_all_stats():
    conn = get_db_connection()
    cursor = conn.cursor()
    cursor.execute('''
        SELECT player_id, player_name, COUNT(*) as games_played, SUM(shots_fired) as total_shots,
               SUM(hits) as total_hits, SUM(kills) as total_kills, SUM(deaths) as total_deaths,
               AVG(survival_time) as avg_survival, SUM(CASE WHEN winner = 1 THEN 1 ELSE 0 END) as wins
        FROM game_stats GROUP BY player_id, player_name ORDER BY total_kills DESC LIMIT 50
    ''')
    records = [dict(row) for row in cursor.fetchall()]
    conn.close()
    for r in records:
        r['hit_rate'] = round((r['total_hits'] / r['total_shots'] * 100) if r['total_shots'] > 0 else 0, 2)
        r['kd_ratio'] = round((r['total_kills'] / r['total_deaths']) if r['total_deaths'] > 0 else r['total_kills'], 2)
        r['win_rate'] = round((r['wins'] / r['games_played'] * 100) if r['games_played'] > 0 else 0, 2)
        r['avg_survival'] = round(r['avg_survival'] or 0, 2)
    return jsonify(records)

@app.route('/api/leaderboard')
def get_leaderboard():
    sort_by = request.args.get('sort', 'kills')
    limit = int(request.args.get('limit', 10))
    conn = get_db_connection()
    cursor = conn.cursor()
    order_by = {'kd': 'kd_ratio DESC', 'win_rate': 'win_rate DESC', 'hit_rate': 'hit_rate DESC'}.get(sort_by, 'total_kills DESC')
    cursor.execute(f'''
        SELECT player_id, player_name, COUNT(*) as games_played, SUM(shots_fired) as total_shots,
               SUM(hits) as total_hits, SUM(kills) as total_kills, SUM(deaths) as total_deaths,
               SUM(CASE WHEN winner = 1 THEN 1 ELSE 0 END) as wins,
               CASE WHEN SUM(deaths) > 0 THEN SUM(kills)*1.0/SUM(deaths) ELSE SUM(kills) END as kd_ratio,
               CASE WHEN SUM(shots_fired) > 0 THEN SUM(hits)*100.0/SUM(shots_fired) ELSE 0 END as hit_rate,
               CASE WHEN COUNT(*) > 0 THEN SUM(CASE WHEN winner=1 THEN 1 ELSE 0 END)*100.0/COUNT(*) ELSE 0 END as win_rate
        FROM game_stats GROUP BY player_id, player_name HAVING games_played >= 1 ORDER BY {order_by} LIMIT ?
    ''', (limit,))
    records = [dict(row) for row in cursor.fetchall()]
    conn.close()
    for r in records:
        r['kd_ratio'] = round(r['kd_ratio'], 2)
        r['hit_rate'] = round(r['hit_rate'], 2)
        r['win_rate'] = round(r['win_rate'], 2)
    return jsonify(records)

@app.route('/api/shoot_logs/<room_id>')
def get_shoot_logs(room_id):
    conn = get_db_connection()
    cursor = conn.cursor()
    cursor.execute('SELECT * FROM shoot_logs WHERE room_id = ? ORDER BY game_time_offset ASC', (room_id,))
    logs = [dict(row) for row in cursor.fetchall()]
    conn.close()
    return jsonify(logs)

@app.route('/api/player/<player_id>/shoot_logs')
def get_player_shoot_logs(player_id):
    conn = get_db_connection()
    cursor = conn.cursor()
    cursor.execute('SELECT * FROM shoot_logs WHERE shooter_id = ? ORDER BY game_time_offset DESC LIMIT 500', (player_id,))
    logs = [dict(row) for row in cursor.fetchall()]
    conn.close()
    return jsonify(logs)

@app.route('/api/replays')
def get_replays():
    conn = get_db_connection()
    cursor = conn.cursor()
    cursor.execute('SELECT * FROM replays ORDER BY id DESC LIMIT 100')
    replays = [dict(row) for row in cursor.fetchall()]
    conn.close()
    return jsonify(replays)

@app.route('/api/replay/<room_id>')
def get_replay_info(room_id):
    conn = get_db_connection()
    cursor = conn.cursor()
    cursor.execute('SELECT * FROM replays WHERE room_id = ? LIMIT 1', (room_id,))
    row = cursor.fetchone()
    conn.close()
    if row:
        return jsonify(dict(row))
    return jsonify({'error': 'Replay not found'}), 404

@app.route('/api/game_detail/<room_id>')
def get_game_detail(room_id):
    conn = get_db_connection()
    cursor = conn.cursor()
    cursor.execute('SELECT * FROM game_stats WHERE room_id = ?', (room_id,))
    game_stats = [dict(row) for row in cursor.fetchall()]
    cursor.execute('SELECT * FROM shoot_logs WHERE room_id = ? ORDER BY game_time_offset ASC', (room_id,))
    shoot_logs = [dict(row) for row in cursor.fetchall()]
    cursor.execute('SELECT * FROM replays WHERE room_id = ? LIMIT 1', (room_id,))
    replay_row = cursor.fetchone()
    replay = dict(replay_row) if replay_row else None
    conn.close()
    return jsonify({'room_id': room_id, 'game_stats': game_stats, 'shoot_logs': shoot_logs, 'replay': replay})

if __name__ == '__main__':
    app.run(host='0.0.0.0', port=5000, debug=True)
