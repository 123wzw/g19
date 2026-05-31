#include "../include/Room.hpp"
#include "../include/Player.hpp"
#include "../include/Database.hpp"
#include "../include/RoomManager.hpp"
#include <iostream>
#include <algorithm>
#include <filesystem>

Room::Room(const std::string& id, const std::string& name)
    : id_(id), name_(name), recorder_(nullptr) {
}

int Room::get_player_count() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return static_cast<int>(players_.size());
}

std::vector<std::shared_ptr<Player>> Room::get_players() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return players_;
}

float Room::get_elapsed_time() const {
    if (state_ != RoomState::PLAYING) return 0.0f;
    auto now = std::chrono::steady_clock::now();
    return std::chrono::duration<float>(now - start_time_).count();
}

bool Room::add_player(std::shared_ptr<Player> player) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (players_.size() >= MAX_PLAYERS || state_ != RoomState::WAITING) {
        return false;
    }

    player->reset_stats();
    player->set_room(shared_from_this());
    player->set_health(100);
    player->set_alive(true);

    for (const auto& p : players_) {
        json player_info = {
            {"player_id", player->get_id()},
            {"player_name", player->get_name()}
        };
        p->send(make_message(MessageType::JOIN_ROOM_ACK, player_info));
    }

    json existing_players = json::array();
    for (const auto& p : players_) {
        existing_players.push_back({
            {"player_id", p->get_id()},
            {"player_name", p->get_name()}
        });
    }
    json join_msg = {
        {"room_id", id_},
        {"players", existing_players}
    };
    player->send(make_message(MessageType::JOIN_ROOM_ACK, join_msg));

    players_.push_back(player);
    return true;
}

void Room::remove_player(std::shared_ptr<Player> player) {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = std::find(players_.begin(), players_.end(), player);
    if (it != players_.end()) {
        players_.erase(it);
        player->set_room(nullptr);

        json leave_msg = {{"player_id", player->get_id()}};
        for (const auto& p : players_) {
            p->send(make_message(MessageType::LEAVE_ROOM, leave_msg));
        }
    }

    if (players_.empty()) {
        if (state_ == RoomState::PLAYING) {
            end_game();
        }
        RoomManager::instance().remove_room(id_);
    }
}

void Room::broadcast(const std::string& message, std::shared_ptr<Player> exclude) {
    std::lock_guard<std::mutex> lock(mutex_);
    for (const auto& player : players_) {
        if (player != exclude) {
            player->send(message);
        }
    }
}

void Room::start_game() {
    std::lock_guard<std::mutex> lock(mutex_);
    if (players_.size() < 2) return;

    state_ = RoomState::PLAYING;
    start_time_ = std::chrono::steady_clock::now();
    last_record_time_ = start_time_;

    recorder_ = std::make_unique<ReplayRecorder>(id_);
    pending_shoot_logs_.clear();

    for (const auto& player : players_) {
        player->reset_stats();
        player->set_health(100);
        player->set_alive(true);
        recorder_->register_player(player->get_id());
    }

    json players_json = json::array();
    for (size_t i = 0; i < players_.size(); i++) {
        players_json.push_back({
            {"player_id", players_[i]->get_id()},
            {"player_name", players_[i]->get_name()},
            {"spawn_index", (int)i}
        });
    }

    json start_msg = {
        {"room_id", id_},
        {"players", players_json},
        {"game_duration", GAME_DURATION}
    };
    broadcast(make_message(MessageType::GAME_START, start_msg));
}

void Room::end_game() {
    state_ = RoomState::FINISHED;
    end_time_ = std::chrono::steady_clock::now();

    float total_time = std::chrono::duration<float>(end_time_ - start_time_).count();

    record_frame();

    int max_kills = -1;
    std::shared_ptr<Player> winner = nullptr;
    for (const auto& player : players_) {
        if (player->get_stats().kills > max_kills) {
            max_kills = player->get_stats().kills;
            winner = player;
        }
        if (player->get_stats().survival_time < 0.1f) {
            player->get_stats().survival_time = total_time;
        }
    }

    std::vector<GameStats> all_stats;
    for (const auto& player : players_) {
        auto& stats = player->get_stats();
        stats.winner = (player == winner);
        stats.survival_time = std::min(stats.survival_time, total_time);
        all_stats.push_back(stats);
    }

    save_game_stats();

    if (!pending_shoot_logs_.empty()) {
        Database::instance().save_shoot_logs(id_, pending_shoot_logs_);
        pending_shoot_logs_.clear();
    }

    if (recorder_) {
        recorder_->set_game_duration(total_time);

        std::filesystem::create_directories("../db/replays");
        std::string replay_path = "../db/replays/" + id_ + ".tbrp";
        recorder_->save_to_file(replay_path);

        ReplayRecord rec;
        rec.room_id = id_;
        rec.file_path = replay_path;
        rec.game_duration = total_time;
        rec.player_count = static_cast<int>(players_.size());
        rec.frame_count = recorder_->get_frame_count();
        rec.event_count = recorder_->get_event_count();
        Database::instance().save_replay_record(rec);
    }

    json end_msg = {
        {"winner_id", winner ? winner->get_id() : ""},
        {"winner_name", winner ? winner->get_name() : ""},
        {"total_time", total_time},
        {"has_replay", recorder_ != nullptr}
    };
    broadcast(make_message(MessageType::GAME_OVER, end_msg));
}

void Room::record_frame() {
    if (!recorder_ || state_ != RoomState::PLAYING) return;

    float elapsed = get_elapsed_time();
    std::vector<std::pair<std::string, PlayerSnapshot>> snapshots;

    for (const auto& player : players_) {
        PlayerSnapshot snap;
        snap.player_id = player->get_id();
        snap.pos_x = player->get_position().x;
        snap.pos_y = player->get_position().y;
        snap.pos_z = player->get_position().z;
        snap.rotation = player->get_rotation();
        snap.health = player->get_health();
        snap.alive = player->is_alive();
        snapshots.emplace_back(player->get_id(), snap);
    }

    recorder_->record_frame(snapshots, elapsed);
}

void Room::handle_player_position(std::shared_ptr<Player> player, const Vec3& pos) {
    player->set_position(pos);

    auto now = std::chrono::steady_clock::now();
    float dt = std::chrono::duration<float>(now - last_record_time_).count();
    if (state_ == RoomState::PLAYING && dt >= RECORD_INTERVAL) {
        last_record_time_ = now;
        record_frame();
    }

    json data = {
        {"player_id", player->get_id()},
        {"position", pos.to_json()}
    };
    broadcast(make_message(MessageType::PLAYER_POSITION, data), player);
}

void Room::handle_player_rotation(std::shared_ptr<Player> player, float rotation) {
    player->set_rotation(rotation);
    json data = {
        {"player_id", player->get_id()},
        {"rotation", rotation}
    };
    broadcast(make_message(MessageType::PLAYER_ROTATION, data), player);
}

void Room::handle_shoot(std::shared_ptr<Player> shooter, const Vec3& from, const Vec3& to) {
    float elapsed = get_elapsed_time();

    if (recorder_) {
        recorder_->record_shoot(shooter->get_id(), elapsed, from.x, from.y, from.z, to.x, to.y, to.z);
    }

    save_shoot_log(shooter->get_id(), "", "shoot", elapsed, from, to, 0, 0);

    json data = {
        {"shooter_id", shooter->get_id()},
        {"from", from.to_json()},
        {"to", to.to_json()}
    };
    broadcast(make_message(MessageType::SHOOT, data), shooter);
}

void Room::handle_hit(std::shared_ptr<Player> shooter, std::shared_ptr<Player> target, int damage) {
    if (!target->is_alive()) return;

    float elapsed = get_elapsed_time();
    int new_health = target->get_health() - damage;
    target->set_health(std::max(0, new_health));

    if (target->get_health() <= 0) {
        target->set_alive(false);
        target->get_stats().deaths++;
        shooter->get_stats().kills++;
        target->get_stats().survival_time = elapsed;

        if (recorder_) {
            recorder_->record_death(target->get_id(), shooter->get_id(), elapsed);
        }

        save_shoot_log(shooter->get_id(), target->get_id(), "kill", elapsed,
                       Vec3{}, Vec3{}, damage, 0);

        json dead_msg = {
            {"player_id", target->get_id()},
            {"killer_id", shooter->get_id()}
        };
        broadcast(make_message(MessageType::PLAYER_DEAD, dead_msg));
        check_game_end();
    } else {
        if (recorder_) {
            recorder_->record_hit(shooter->get_id(), target->get_id(), elapsed, damage, target->get_health());
        }

        save_shoot_log(shooter->get_id(), target->get_id(), "hit", elapsed,
                       Vec3{}, Vec3{}, damage, target->get_health());

        json hit_msg = {
            {"shooter_id", shooter->get_id()},
            {"target_id", target->get_id()},
            {"damage", damage},
            {"remaining_health", target->get_health()}
        };
        broadcast(make_message(MessageType::HIT, hit_msg));
    }
}

void Room::save_shoot_log(const std::string& shooter_id, const std::string& target_id,
                           const std::string& event_type, float time_offset,
                           const Vec3& from, const Vec3& to, int damage, int remaining_health) {
    ShootLog log;
    log.room_id = id_;
    log.shooter_id = shooter_id;
    log.target_id = target_id;
    log.event_type = event_type;
    log.game_time_offset = time_offset;
    log.from_x = from.x; log.from_y = from.y; log.from_z = from.z;
    log.to_x = to.x; log.to_y = to.y; log.to_z = to.z;
    log.damage = damage;
    log.remaining_health = remaining_health;
    pending_shoot_logs_.push_back(log);
}

void Room::check_game_end() {
    int alive_count = 0;
    for (const auto& player : players_) {
        if (player->is_alive()) alive_count++;
    }
    if (alive_count <= 1) {
        end_game();
    }
}

void Room::save_game_stats() {
    std::vector<GameStats> all_stats;
    for (const auto& player : players_) {
        all_stats.push_back(player->get_stats());
    }
    Database::instance().save_game_stats(id_, all_stats);
}

std::vector<uint8_t> Room::get_replay_data() {
    if (recorder_) {
        return recorder_->serialize();
    }
    return {};
}

json Room::to_json() const {
    std::lock_guard<std::mutex> lock(mutex_);
    std::string state_str;
    switch (state_) {
        case RoomState::WAITING: state_str = "waiting"; break;
        case RoomState::PLAYING: state_str = "playing"; break;
        case RoomState::FINISHED: state_str = "finished"; break;
    }

    json players_json = json::array();
    for (const auto& p : players_) {
        players_json.push_back({
            {"player_id", p->get_id()},
            {"player_name", p->get_name()}
        });
    }

    return {
        {"room_id", id_},
        {"room_name", name_},
        {"state", state_str},
        {"player_count", (int)players_.size()},
        {"max_players", MAX_PLAYERS},
        {"players", players_json}
    };
}

std::shared_ptr<Player> Room::find_player(const std::string& player_id) {
    std::lock_guard<std::mutex> lock(mutex_);
    for (const auto& p : players_) {
        if (p->get_id() == player_id) return p;
    }
    return nullptr;
}
