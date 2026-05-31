#include "../include/Database.hpp"
#include <iostream>
#include <sstream>

Database& Database::instance() {
    static Database inst;
    return inst;
}

Database::Database() {}

Database::~Database() {
    close();
}

bool Database::init(const std::string& db_path) {
    int rc = sqlite3_open(db_path.c_str(), &db_);
    if (rc != SQLITE_OK) {
        std::cerr << "Cannot open database: " << sqlite3_errmsg(db_) << std::endl;
        return false;
    }
    return create_tables();
}

void Database::close() {
    if (db_) {
        sqlite3_close(db_);
        db_ = nullptr;
    }
}

bool Database::create_tables() {
    const char* sql = R"(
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
        );
        CREATE INDEX IF NOT EXISTS idx_player_id ON game_stats(player_id);
        CREATE INDEX IF NOT EXISTS idx_game_time ON game_stats(game_time);
        CREATE INDEX IF NOT EXISTS idx_room_id ON game_stats(room_id);

        CREATE TABLE IF NOT EXISTS shoot_logs (
            id INTEGER PRIMARY KEY AUTOINCREMENT,
            room_id TEXT NOT NULL,
            shooter_id TEXT NOT NULL,
            target_id TEXT DEFAULT '',
            event_type TEXT NOT NULL,
            game_time_offset REAL DEFAULT 0,
            from_x REAL DEFAULT 0,
            from_y REAL DEFAULT 0,
            from_z REAL DEFAULT 0,
            to_x REAL DEFAULT 0,
            to_y REAL DEFAULT 0,
            to_z REAL DEFAULT 0,
            damage INTEGER DEFAULT 0,
            remaining_health INTEGER DEFAULT 0,
            timestamp DATETIME DEFAULT CURRENT_TIMESTAMP
        );
        CREATE INDEX IF NOT EXISTS idx_shoot_room ON shoot_logs(room_id);
        CREATE INDEX IF NOT EXISTS idx_shoot_shooter ON shoot_logs(shooter_id);

        CREATE TABLE IF NOT EXISTS replays (
            id INTEGER PRIMARY KEY AUTOINCREMENT,
            room_id TEXT NOT NULL UNIQUE,
            file_path TEXT NOT NULL,
            game_duration REAL DEFAULT 0,
            player_count INTEGER DEFAULT 0,
            frame_count INTEGER DEFAULT 0,
            event_count INTEGER DEFAULT 0,
            game_time DATETIME DEFAULT CURRENT_TIMESTAMP
        );
        CREATE INDEX IF NOT EXISTS idx_replay_room ON replays(room_id);
    )";

    char* err_msg = nullptr;
    int rc = sqlite3_exec(db_, sql, nullptr, nullptr, &err_msg);
    if (rc != SQLITE_OK) {
        std::cerr << "SQL error: " << err_msg << std::endl;
        sqlite3_free(err_msg);
        return false;
    }
    return true;
}

bool Database::save_game_stats(const std::string& room_id, const std::vector<GameStats>& stats) {
    const char* sql = "INSERT INTO game_stats "
        "(room_id, player_id, player_name, shots_fired, hits, kills, deaths, survival_time, winner) "
        "VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?);";

    sqlite3_stmt* stmt = nullptr;
    int rc = sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr);
    if (rc != SQLITE_OK) {
        std::cerr << "Prepare failed: " << sqlite3_errmsg(db_) << std::endl;
        return false;
    }

    for (const auto& s : stats) {
        sqlite3_bind_text(stmt, 1, room_id.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(stmt, 2, s.player_id.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(stmt, 3, s.player_name.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_int(stmt, 4, s.shots_fired);
        sqlite3_bind_int(stmt, 5, s.hits);
        sqlite3_bind_int(stmt, 6, s.kills);
        sqlite3_bind_int(stmt, 7, s.deaths);
        sqlite3_bind_double(stmt, 8, s.survival_time);
        sqlite3_bind_int(stmt, 9, s.winner ? 1 : 0);

        rc = sqlite3_step(stmt);
        if (rc != SQLITE_DONE) {
            std::cerr << "Insert failed: " << sqlite3_errmsg(db_) << std::endl;
            sqlite3_finalize(stmt);
            return false;
        }
        sqlite3_reset(stmt);
    }

    sqlite3_finalize(stmt);
    return true;
}

std::vector<GameRecord> Database::get_player_history(const std::string& player_id) {
    std::vector<GameRecord> records;
    const char* sql = "SELECT * FROM game_stats WHERE player_id = ? ORDER BY game_time DESC;";

    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr) != SQLITE_OK) return records;

    sqlite3_bind_text(stmt, 1, player_id.c_str(), -1, SQLITE_TRANSIENT);

    while (sqlite3_step(stmt) == SQLITE_ROW) {
        GameRecord r;
        r.id = sqlite3_column_int(stmt, 0);
        r.room_id = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 1));
        r.player_id = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 2));
        r.player_name = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 3));
        r.shots_fired = sqlite3_column_int(stmt, 4);
        r.hits = sqlite3_column_int(stmt, 5);
        r.kills = sqlite3_column_int(stmt, 6);
        r.deaths = sqlite3_column_int(stmt, 7);
        r.survival_time = static_cast<float>(sqlite3_column_double(stmt, 8));
        r.winner = sqlite3_column_int(stmt, 9);
        r.game_time = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 10));
        records.push_back(r);
    }

    sqlite3_finalize(stmt);
    return records;
}

std::vector<GameRecord> Database::get_all_records() {
    std::vector<GameRecord> records;
    const char* sql = "SELECT * FROM game_stats ORDER BY game_time DESC LIMIT 1000;";

    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr) != SQLITE_OK) return records;

    while (sqlite3_step(stmt) == SQLITE_ROW) {
        GameRecord r;
        r.id = sqlite3_column_int(stmt, 0);
        r.room_id = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 1));
        r.player_id = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 2));
        r.player_name = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 3));
        r.shots_fired = sqlite3_column_int(stmt, 4);
        r.hits = sqlite3_column_int(stmt, 5);
        r.kills = sqlite3_column_int(stmt, 6);
        r.deaths = sqlite3_column_int(stmt, 7);
        r.survival_time = static_cast<float>(sqlite3_column_double(stmt, 8));
        r.winner = sqlite3_column_int(stmt, 9);
        r.game_time = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 10));
        records.push_back(r);
    }

    sqlite3_finalize(stmt);
    return records;
}

std::vector<GameRecord> Database::get_player_recent_games(const std::string& player_id, int limit) {
    std::vector<GameRecord> records;
    std::string sql = "SELECT * FROM game_stats WHERE player_id = ? ORDER BY game_time DESC LIMIT " + std::to_string(limit) + ";";

    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(db_, sql.c_str(), -1, &stmt, nullptr) != SQLITE_OK) return records;

    sqlite3_bind_text(stmt, 1, player_id.c_str(), -1, SQLITE_TRANSIENT);

    while (sqlite3_step(stmt) == SQLITE_ROW) {
        GameRecord r;
        r.id = sqlite3_column_int(stmt, 0);
        r.room_id = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 1));
        r.player_id = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 2));
        r.player_name = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 3));
        r.shots_fired = sqlite3_column_int(stmt, 4);
        r.hits = sqlite3_column_int(stmt, 5);
        r.kills = sqlite3_column_int(stmt, 6);
        r.deaths = sqlite3_column_int(stmt, 7);
        r.survival_time = static_cast<float>(sqlite3_column_double(stmt, 8));
        r.winner = sqlite3_column_int(stmt, 9);
        r.game_time = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 10));
        records.push_back(r);
    }

    sqlite3_finalize(stmt);
    return records;
}

GameRecord Database::get_game_by_room_and_player(const std::string& room_id, const std::string& player_id) {
    GameRecord r = {};
    const char* sql = "SELECT * FROM game_stats WHERE room_id = ? AND player_id = ? LIMIT 1;";

    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr) != SQLITE_OK) return r;

    sqlite3_bind_text(stmt, 1, room_id.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 2, player_id.c_str(), -1, SQLITE_TRANSIENT);

    if (sqlite3_step(stmt) == SQLITE_ROW) {
        r.id = sqlite3_column_int(stmt, 0);
        r.room_id = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 1));
        r.player_id = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 2));
        r.player_name = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 3));
        r.shots_fired = sqlite3_column_int(stmt, 4);
        r.hits = sqlite3_column_int(stmt, 5);
        r.kills = sqlite3_column_int(stmt, 6);
        r.deaths = sqlite3_column_int(stmt, 7);
        r.survival_time = static_cast<float>(sqlite3_column_double(stmt, 8));
        r.winner = sqlite3_column_int(stmt, 9);
        r.game_time = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 10));
    }

    sqlite3_finalize(stmt);
    return r;
}

bool Database::save_shoot_log(const std::string& room_id, const ShootLog& log) {
    const char* sql = "INSERT INTO shoot_logs "
        "(room_id, shooter_id, target_id, event_type, game_time_offset, "
        "from_x, from_y, from_z, to_x, to_y, to_z, damage, remaining_health) "
        "VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?);";

    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr) != SQLITE_OK) {
        std::cerr << "Prepare shoot_logs failed: " << sqlite3_errmsg(db_) << std::endl;
        return false;
    }

    sqlite3_bind_text(stmt, 1, room_id.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 2, log.shooter_id.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 3, log.target_id.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 4, log.event_type.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_double(stmt, 5, log.game_time_offset);
    sqlite3_bind_double(stmt, 6, log.from_x);
    sqlite3_bind_double(stmt, 7, log.from_y);
    sqlite3_bind_double(stmt, 8, log.from_z);
    sqlite3_bind_double(stmt, 9, log.to_x);
    sqlite3_bind_double(stmt, 10, log.to_y);
    sqlite3_bind_double(stmt, 11, log.to_z);
    sqlite3_bind_int(stmt, 12, log.damage);
    sqlite3_bind_int(stmt, 13, log.remaining_health);

    int rc = sqlite3_step(stmt);
    sqlite3_finalize(stmt);

    if (rc != SQLITE_DONE) {
        std::cerr << "Insert shoot_log failed: " << sqlite3_errmsg(db_) << std::endl;
        return false;
    }
    return true;
}

bool Database::save_shoot_logs(const std::string& room_id, const std::vector<ShootLog>& logs) {
    for (const auto& log : logs) {
        if (!save_shoot_log(room_id, log)) return false;
    }
    return true;
}

std::vector<ShootLog> Database::get_shoot_logs_by_room(const std::string& room_id) {
    std::vector<ShootLog> logs;
    const char* sql = "SELECT * FROM shoot_logs WHERE room_id = ? ORDER BY game_time_offset ASC;";

    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr) != SQLITE_OK) return logs;

    sqlite3_bind_text(stmt, 1, room_id.c_str(), -1, SQLITE_TRANSIENT);

    while (sqlite3_step(stmt) == SQLITE_ROW) {
        ShootLog l;
        l.id = sqlite3_column_int(stmt, 0);
        l.room_id = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 1));
        l.shooter_id = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 2));
        l.target_id = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 3));
        l.event_type = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 4));
        l.game_time_offset = static_cast<float>(sqlite3_column_double(stmt, 5));
        l.from_x = static_cast<float>(sqlite3_column_double(stmt, 6));
        l.from_y = static_cast<float>(sqlite3_column_double(stmt, 7));
        l.from_z = static_cast<float>(sqlite3_column_double(stmt, 8));
        l.to_x = static_cast<float>(sqlite3_column_double(stmt, 9));
        l.to_y = static_cast<float>(sqlite3_column_double(stmt, 10));
        l.to_z = static_cast<float>(sqlite3_column_double(stmt, 11));
        l.damage = sqlite3_column_int(stmt, 12);
        l.remaining_health = sqlite3_column_int(stmt, 13);
        l.timestamp = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 14));
        logs.push_back(l);
    }

    sqlite3_finalize(stmt);
    return logs;
}

std::vector<ShootLog> Database::get_shoot_logs_by_player(const std::string& player_id) {
    std::vector<ShootLog> logs;
    const char* sql = "SELECT * FROM shoot_logs WHERE shooter_id = ? ORDER BY timestamp DESC LIMIT 500;";

    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr) != SQLITE_OK) return logs;

    sqlite3_bind_text(stmt, 1, player_id.c_str(), -1, SQLITE_TRANSIENT);

    while (sqlite3_step(stmt) == SQLITE_ROW) {
        ShootLog l;
        l.id = sqlite3_column_int(stmt, 0);
        l.room_id = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 1));
        l.shooter_id = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 2));
        l.target_id = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 3));
        l.event_type = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 4));
        l.game_time_offset = static_cast<float>(sqlite3_column_double(stmt, 5));
        l.from_x = static_cast<float>(sqlite3_column_double(stmt, 6));
        l.from_y = static_cast<float>(sqlite3_column_double(stmt, 7));
        l.from_z = static_cast<float>(sqlite3_column_double(stmt, 8));
        l.to_x = static_cast<float>(sqlite3_column_double(stmt, 9));
        l.to_y = static_cast<float>(sqlite3_column_double(stmt, 10));
        l.to_z = static_cast<float>(sqlite3_column_double(stmt, 11));
        l.damage = sqlite3_column_int(stmt, 12);
        l.remaining_health = sqlite3_column_int(stmt, 13);
        l.timestamp = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 14));
        logs.push_back(l);
    }

    sqlite3_finalize(stmt);
    return logs;
}

bool Database::save_replay_record(const ReplayRecord& record) {
    const char* sql = "INSERT OR REPLACE INTO replays "
        "(room_id, file_path, game_duration, player_count, frame_count, event_count) "
        "VALUES (?, ?, ?, ?, ?, ?);";

    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr) != SQLITE_OK) {
        std::cerr << "Prepare replays failed: " << sqlite3_errmsg(db_) << std::endl;
        return false;
    }

    sqlite3_bind_text(stmt, 1, record.room_id.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 2, record.file_path.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_double(stmt, 3, record.game_duration);
    sqlite3_bind_int(stmt, 4, record.player_count);
    sqlite3_bind_int(stmt, 5, record.frame_count);
    sqlite3_bind_int(stmt, 6, record.event_count);

    int rc = sqlite3_step(stmt);
    sqlite3_finalize(stmt);

    if (rc != SQLITE_DONE) {
        std::cerr << "Insert replay failed: " << sqlite3_errmsg(db_) << std::endl;
        return false;
    }
    return true;
}

ReplayRecord Database::get_replay_by_room(const std::string& room_id) {
    ReplayRecord r = {};
    const char* sql = "SELECT * FROM replays WHERE room_id = ? LIMIT 1;";

    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr) != SQLITE_OK) return r;

    sqlite3_bind_text(stmt, 1, room_id.c_str(), -1, SQLITE_TRANSIENT);

    if (sqlite3_step(stmt) == SQLITE_ROW) {
        r.id = sqlite3_column_int(stmt, 0);
        r.room_id = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 1));
        r.file_path = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 2));
        r.game_duration = static_cast<float>(sqlite3_column_double(stmt, 3));
        r.player_count = sqlite3_column_int(stmt, 4);
        r.frame_count = sqlite3_column_int(stmt, 5);
        r.event_count = sqlite3_column_int(stmt, 6);
        r.game_time = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 7));
    }

    sqlite3_finalize(stmt);
    return r;
}

std::vector<ReplayRecord> Database::get_all_replays() {
    std::vector<ReplayRecord> records;
    const char* sql = "SELECT * FROM replays ORDER BY game_time DESC LIMIT 100;";

    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr) != SQLITE_OK) return records;

    while (sqlite3_step(stmt) == SQLITE_ROW) {
        ReplayRecord r;
        r.id = sqlite3_column_int(stmt, 0);
        r.room_id = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 1));
        r.file_path = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 2));
        r.game_duration = static_cast<float>(sqlite3_column_double(stmt, 3));
        r.player_count = sqlite3_column_int(stmt, 4);
        r.frame_count = sqlite3_column_int(stmt, 5);
        r.event_count = sqlite3_column_int(stmt, 6);
        r.game_time = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 7));
        records.push_back(r);
    }

    sqlite3_finalize(stmt);
    return records;
}
