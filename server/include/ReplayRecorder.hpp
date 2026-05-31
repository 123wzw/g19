#pragma once
#include <string>
#include <vector>
#include <cstdint>
#include <fstream>
#include <mutex>
#include <chrono>
#include <memory>

#pragma pack(push, 1)

struct ReplayFrameHeader {
    uint32_t frame_index;
    float timestamp;
    uint8_t player_count;
};

struct ReplayPlayerState {
    char player_id[16];
    float pos_x, pos_y, pos_z;
    float rotation;
    int32_t health;
    uint8_t alive;
};

struct ReplayEventHeader {
    uint8_t event_type;
    float timestamp;
};

struct ReplayShootEvent {
    char shooter_id[16];
    float from_x, from_y, from_z;
    float to_x, to_y, to_z;
};

struct ReplayHitEvent {
    char shooter_id[16];
    char target_id[16];
    int32_t damage;
    int32_t remaining_health;
};

struct ReplayDeathEvent {
    char player_id[16];
    char killer_id[16];
};

#pragma pack(pop)

struct ReplayFileHeader {
    char magic[4] = {'T', 'B', 'R', 'P'};
    uint16_t version = 1;
    char room_id[16];
    uint8_t player_count;
    uint32_t total_frames;
    uint32_t total_events;
    float game_duration;
    char player_ids[4][16];
};

class ReplayRecorder {
public:
    ReplayRecorder(const std::string& room_id);

    void record_frame(const std::vector<std::pair<std::string, struct PlayerSnapshot>>& snapshots, float timestamp);
    void record_shoot(const std::string& shooter_id, float timestamp, float from_x, float from_y, float from_z, float to_x, float to_y, float to_z);
    void record_hit(const std::string& shooter_id, const std::string& target_id, float timestamp, int damage, int remaining_health);
    void record_death(const std::string& player_id, const std::string& killer_id, float timestamp);

    void register_player(const std::string& player_id);
    void set_game_duration(float duration);

    bool save_to_file(const std::string& filepath);
    std::vector<uint8_t> serialize();
    void clear();

    uint32_t get_frame_count() const { return frame_count_; }
    uint32_t get_event_count() const { return event_count_; }

private:
    void write_header(std::ostream& os);
    void write_frames(std::ostream& os);
    void write_events(std::ostream& os);

    std::string room_id_;
    std::string player_ids_[4];
    int player_count_ = 0;
    float game_duration_ = 0;
    uint32_t frame_count_ = 0;
    uint32_t event_count_ = 0;

    std::vector<std::vector<uint8_t>> frame_data_;
    std::vector<std::vector<uint8_t>> event_data_;
    std::mutex mutex_;
};

struct PlayerSnapshot {
    std::string player_id;
    float pos_x = 0, pos_y = 0, pos_z = 0;
    float rotation = 0;
    int health = 100;
    bool alive = true;
};
