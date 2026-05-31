#pragma once
#include <string>
#include <vector>
#include <memory>
#include <mutex>
#include <chrono>
#include "Protocol.hpp"
#include "ReplayRecorder.hpp"

class Player;

enum class RoomState {
    WAITING,
    PLAYING,
    FINISHED
};

class Room : public std::enable_shared_from_this<Room> {
public:
    static constexpr int MAX_PLAYERS = 4;
    static constexpr int GAME_DURATION = 300;
    static constexpr float RECORD_FPS = 10.0f;
    static constexpr float RECORD_INTERVAL = 1.0f / RECORD_FPS;

    Room(const std::string& id, const std::string& name);

    bool add_player(std::shared_ptr<Player> player);
    void remove_player(std::shared_ptr<Player> player);
    void broadcast(const std::string& message, std::shared_ptr<Player> exclude = nullptr);
    void start_game();
    void end_game();

    void handle_shoot(std::shared_ptr<Player> shooter, const Vec3& from, const Vec3& to);
    void handle_hit(std::shared_ptr<Player> shooter, std::shared_ptr<Player> target, int damage);
    void handle_player_position(std::shared_ptr<Player> player, const Vec3& pos);
    void handle_player_rotation(std::shared_ptr<Player> player, float rotation);

    void record_frame();
    std::vector<uint8_t> get_replay_data();

    const std::string& get_id() const { return id_; }
    const std::string& get_name() const { return name_; }
    RoomState get_state() const { return state_; }
    int get_player_count() const;
    bool is_full() const { return players_.size() >= MAX_PLAYERS; }

    std::vector<std::shared_ptr<Player>> get_players() const;
    std::shared_ptr<Player> find_player(const std::string& player_id);

    float get_elapsed_time() const;
    json to_json() const;

private:
    void save_game_stats();
    void save_shoot_log(const std::string& shooter_id, const std::string& target_id,
                        const std::string& event_type, float time_offset,
                        const Vec3& from, const Vec3& to, int damage, int remaining_health);
    void check_game_end();

    std::string id_;
    std::string name_;
    RoomState state_ = RoomState::WAITING;
    std::vector<std::shared_ptr<Player>> players_;
    mutable std::mutex mutex_;
    std::chrono::steady_clock::time_point start_time_;
    std::chrono::steady_clock::time_point end_time_;

    std::unique_ptr<ReplayRecorder> recorder_;
    std::chrono::steady_clock::time_point last_record_time_;
    std::vector<ShootLog> pending_shoot_logs_;
};
