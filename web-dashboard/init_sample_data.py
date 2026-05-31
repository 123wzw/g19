import sqlite3
import os
import random
from datetime import datetime, timedelta

DB_PATH = os.path.join(os.path.dirname(__file__), '..', 'server', 'db', 'game_stats.db')

def init_sample_data():
    conn = sqlite3.connect(DB_PATH)
    cursor = conn.cursor()

    cursor.execute('''
        CREATE TABLE IF NOT EXISTS game_stats (
            id INTEGER PRIMARY KEY AUTOINCREMENT,
            room_id TEXT NOT NULL,
            player_id TEXT NOT NULL,
            player_name TEXT NOT NULL,
            shots_fired INTEGER DEFAULT 0,
            hits INTEGER DEFAULT 0,
            kills INTEGER DEFAULT 0,
            deaths INTEGER DEFAULT 0,
            survival_time REAL DEFAULT 0,
            winner INTEGER DEFAULT 0,
            game_time DATETIME DEFAULT CURRENT_TIMESTAMP
        )
    ''')

    cursor.execute('''
        CREATE TABLE IF NOT EXISTS shoot_logs (
            id INTEGER PRIMARY KEY AUTOINCREMENT,
            room_id TEXT NOT NULL,
            shooter_id TEXT NOT NULL,
            target_id TEXT,
            event_type TEXT NOT NULL,
            game_time_offset REAL NOT NULL,
            from_x REAL, from_y REAL, from_z REAL,
            to_x REAL, to_y REAL, to_z REAL,
            damage REAL,
            remaining_health REAL
        )
    ''')

    cursor.execute('''
        CREATE INDEX IF NOT EXISTS idx_shoot_logs_room ON shoot_logs(room_id)
    ''')

    cursor.execute('''
        CREATE INDEX IF NOT EXISTS idx_shoot_logs_shooter ON shoot_logs(shooter_id)
    ''')

    cursor.execute('''
        CREATE TABLE IF NOT EXISTS replays (
            id INTEGER PRIMARY KEY AUTOINCREMENT,
            room_id TEXT UNIQUE NOT NULL,
            file_path TEXT,
            game_duration REAL,
            player_count INTEGER,
            frame_count INTEGER,
            event_count INTEGER
        )
    ''')

    cursor.execute('''
        CREATE INDEX IF NOT EXISTS idx_game_stats_room ON game_stats(room_id)
    ''')

    players = [
        ('PLAYER_1', '战神'),
        ('PLAYER_2', '无敌小坦克'),
        ('PLAYER_3', '炮神'),
        ('PLAYER_4', '闪电侠'),
        ('PLAYER_5', '钢铁巨兽'),
        ('PLAYER_6', '幽灵猎手'),
        ('PLAYER_7', '烈焰'),
        ('PLAYER_8', '冰封王座')
    ]

    cursor.execute('SELECT COUNT(*) FROM game_stats')
    if cursor.fetchone()[0] > 0:
        print("Database already has data. Skipping initialization.")
        conn.close()
        return

    base_time = datetime.now() - timedelta(days=7)

    for game_num in range(20):
        room_id = f'ROOM_{1000 + game_num}'
        game_time = base_time + timedelta(hours=game_num * 2)
        num_players = random.randint(2, 4)
        game_duration = random.uniform(90, 240)

        game_players = random.sample(players, num_players)
        max_kills = 0
        winner_idx = 0

        game_data = []
        for idx, (player_id, player_name) in enumerate(game_players):
            shots = random.randint(10, 50)
            hits = random.randint(3, min(shots, 30))
            kills = random.randint(0, num_players - 1)
            deaths = random.randint(0, 1)
            survival = random.uniform(60, game_duration)

            if kills > max_kills:
                max_kills = kills
                winner_idx = idx

            game_data.append({
                'player_id': player_id,
                'player_name': player_name,
                'shots': shots,
                'hits': hits,
                'kills': kills,
                'deaths': deaths,
                'survival': survival
            })

        for idx, data in enumerate(game_data):
            winner = 1 if idx == winner_idx else 0
            cursor.execute('''
                INSERT INTO game_stats
                (room_id, player_id, player_name, shots_fired, hits, kills, deaths, survival_time, winner, game_time)
                VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?)
            ''', (room_id, data['player_id'], data['player_name'],
                  data['shots'], data['hits'], data['kills'], data['deaths'],
                  data['survival'], winner, game_time.strftime('%Y-%m-%d %H:%M:%S')))

            pid = data['player_id']
            num_shoots = data['shots']
            for s in range(num_shoots):
                t = random.uniform(0, data['survival'])
                fx = random.uniform(-50, 50)
                fy = 0
                fz = random.uniform(-50, 50)
                cursor.execute('''
                    INSERT INTO shoot_logs
                    (room_id, shooter_id, target_id, event_type, game_time_offset,
                     from_x, from_y, from_z, to_x, to_y, to_z, damage, remaining_health)
                    VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)
                ''', (room_id, pid, '', 'shoot', t,
                      fx, fy, fz, fx + random.uniform(-5, 5), fy, fz + random.uniform(-5, 5), 0, None))

            num_hits = data['hits']
            for h in range(num_hits):
                t = random.uniform(1, data['survival'])
                fx = random.uniform(-50, 50)
                fy = 0
                fz = random.uniform(-50, 50)
                target = random.choice([p for p in game_players if p[0] != pid])
                cursor.execute('''
                    INSERT INTO shoot_logs
                    (room_id, shooter_id, target_id, event_type, game_time_offset,
                     from_x, from_y, from_z, to_x, to_y, to_z, damage, remaining_health)
                    VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)
                ''', (room_id, pid, target[0], 'hit', t,
                      fx, fy, fz, fx + random.uniform(-2, 2), fy, fz + random.uniform(-2, 2),
                      random.uniform(15, 35), random.uniform(10, 80)))

            for k in range(data['kills']):
                t = random.uniform(10, data['survival'])
                fx = random.uniform(-50, 50)
                fy = 0
                fz = random.uniform(-50, 50)
                target = random.choice([p for p in game_players if p[0] != pid])
                cursor.execute('''
                    INSERT INTO shoot_logs
                    (room_id, shooter_id, target_id, event_type, game_time_offset,
                     from_x, from_y, from_z, to_x, to_y, to_z, damage, remaining_health)
                    VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)
                ''', (room_id, pid, target[0], 'kill', t,
                      fx, fy, fz, fx + random.uniform(-1, 1), fy, fz + random.uniform(-1, 1),
                      random.uniform(30, 50), 0))

        frame_count = int(game_duration * 10)
        event_count = sum(d['shots'] + d['hits'] + d['kills'] for d in game_data)
        cursor.execute('''
            INSERT INTO replays (room_id, file_path, game_duration, player_count, frame_count, event_count)
            VALUES (?, ?, ?, ?, ?, ?)
        ''', (room_id, f'../db/replays/{room_id}.tbrp', game_duration, num_players, frame_count, event_count))

    conn.commit()
    conn.close()
    print(f"Sample data initialized successfully with 20 games + shoot logs + replay records!")
    print(f"Database location: {DB_PATH}")

if __name__ == '__main__':
    os.makedirs(os.path.dirname(DB_PATH), exist_ok=True)
    init_sample_data()
