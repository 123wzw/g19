#pragma once
#include <string>
#include <vector>
#include <sqlite3.h>
#include "Protocol.hpp"

struct GameRecord {
    int id;
    std::string room_id;
    std::string player_id;
    std::string player_name;
    int shots_fired;
    int hits;
    int kills;
    int deaths;
    float survival_time;
    int winner;
    std::string game_time;
};

struct ShootLog {
    int id;
    std::string room_id;
    std::string shooter_id;
    std::string target_id;
    std::string event_type;
    float game_time_offset;
    float from_x, from_y, from_z;
    float to_x, to_y, to_z;
    int damage;
    int remaining_health;
    std::string timestamp;
};

struct ReplayRecord {
    int id;
    std::string room_id;
    std::string file_path;
    float game_duration;
    int player_count;
    int frame_count;
    int event_count;
    std::string game_time;
};

class Database {
public:
    static Database& instance();
    bool init(const std::string& db_path);
    void close();

    bool save_game_stats(const std::string& room_id, const std::vector<GameStats>& stats);
    std::vector<GameRecord> get_player_history(const std::string& player_id);
    std::vector<GameRecord> get_all_records();
    std::vector<GameRecord> get_player_recent_games(const std::string& player_id, int limit = 10);

    bool save_shoot_log(const std::string& room_id, const ShootLog& log);
    bool save_shoot_logs(const std::string& room_id, const std::vector<ShootLog>& logs);
    std::vector<ShootLog> get_shoot_logs_by_room(const std::string& room_id);
    std::vector<ShootLog> get_shoot_logs_by_player(const std::string& player_id);

    bool save_replay_record(const ReplayRecord& record);
    ReplayRecord get_replay_by_room(const std::string& room_id);
    std::vector<ReplayRecord> get_all_replays();

    GameRecord get_game_by_room_and_player(const std::string& room_id, const std::string& player_id);

private:
    Database();
    ~Database();
    bool create_tables();

    sqlite3* db_ = nullptr;
};
