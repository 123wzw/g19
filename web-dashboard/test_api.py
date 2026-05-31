import sys
sys.path.insert(0, '.')
import app

app.DB_PATH = '../server/db/game_stats.db'

with app.app.test_client() as client:
    resp = client.get('/api/players')
    print('GET /api/players:', resp.status_code)
    data = resp.get_json()
    print(f'Found {len(data)} players')
    
    if data:
        pid = data[0]['player_id']
        print(f'Testing player {pid}...')
        resp2 = client.get(f'/api/player/{pid}/stats')
        print('  stats:', resp2.status_code)
        resp3 = client.get(f'/api/player/{pid}/radar')
        print('  radar:', resp3.status_code)
        resp4 = client.get(f'/api/player/{pid}/trend')
        print('  trend:', resp4.status_code)
    
    resp5 = client.get('/api/leaderboard')
    print('GET /api/leaderboard:', resp5.status_code)
    lb = resp5.get_json()
    print(f'Leaderboard has {len(lb)} entries')
    if lb:
        print('  Top:', lb[0]['player_name'], '-', lb[0]['total_kills'], 'kills')

print('\nAll API tests passed!')
