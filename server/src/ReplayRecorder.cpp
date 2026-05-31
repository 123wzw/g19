#include "../include/ReplayRecorder.hpp"
#include <cstring>
#include <iostream>

ReplayRecorder::ReplayRecorder(const std::string& room_id)
    : room_id_(room_id) {
    for (int i = 0; i < 4; i++) {
        player_ids_[i][0] = '\0';
    }
}

void ReplayRecorder::register_player(const std::string& player_id) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (player_count_ < 4) {
        player_ids_[player_count_] = player_id;
        player_count_++;
    }
}

void ReplayRecorder::set_game_duration(float duration) {
    game_duration_ = duration;
}

void ReplayRecorder::record_frame(const std::vector<std::pair<std::string, PlayerSnapshot>>& snapshots, float timestamp) {
    std::lock_guard<std::mutex> lock(mutex_);

    ReplayFrameHeader frame_hdr;
    frame_hdr.frame_index = frame_count_;
    frame_hdr.timestamp = timestamp;
    frame_hdr.player_count = static_cast<uint8_t>(snapshots.size());

    std::vector<uint8_t> buf;
    buf.resize(sizeof(ReplayFrameHeader) + snapshots.size() * sizeof(ReplayPlayerState));
    std::memcpy(buf.data(), &frame_hdr, sizeof(ReplayFrameHeader));

    size_t offset = sizeof(ReplayFrameHeader);
    for (const auto& [id, snap] : snapshots) {
        ReplayPlayerState ps;
        std::memset(&ps, 0, sizeof(ps));
        std::strncpy(ps.player_id, snap.player_id.c_str(), sizeof(ps.player_id) - 1);
        ps.pos_x = snap.pos_x;
        ps.pos_y = snap.pos_y;
        ps.pos_z = snap.pos_z;
        ps.rotation = snap.rotation;
        ps.health = snap.health;
        ps.alive = snap.alive ? 1 : 0;
        std::memcpy(buf.data() + offset, &ps, sizeof(ReplayPlayerState));
        offset += sizeof(ReplayPlayerState);
    }

    frame_data_.push_back(std::move(buf));
    frame_count_++;
}

void ReplayRecorder::record_shoot(const std::string& shooter_id, float timestamp,
                                   float from_x, float from_y, float from_z,
                                   float to_x, float to_y, float to_z) {
    std::lock_guard<std::mutex> lock(mutex_);

    ReplayEventHeader evt_hdr;
    evt_hdr.event_type = 1;
    evt_hdr.timestamp = timestamp;

    ReplayShootEvent shoot;
    std::memset(&shoot, 0, sizeof(shoot));
    std::strncpy(shoot.shooter_id, shooter_id.c_str(), sizeof(shoot.shooter_id) - 1);
    shoot.from_x = from_x; shoot.from_y = from_y; shoot.from_z = from_z;
    shoot.to_x = to_x; shoot.to_y = to_y; shoot.to_z = to_z;

    std::vector<uint8_t> buf;
    buf.resize(sizeof(ReplayEventHeader) + sizeof(ReplayShootEvent));
    std::memcpy(buf.data(), &evt_hdr, sizeof(ReplayEventHeader));
    std::memcpy(buf.data() + sizeof(ReplayEventHeader), &shoot, sizeof(ReplayShootEvent));

    event_data_.push_back(std::move(buf));
    event_count_++;
}

void ReplayRecorder::record_hit(const std::string& shooter_id, const std::string& target_id,
                                 float timestamp, int damage, int remaining_health) {
    std::lock_guard<std::mutex> lock(mutex_);

    ReplayEventHeader evt_hdr;
    evt_hdr.event_type = 2;
    evt_hdr.timestamp = timestamp;

    ReplayHitEvent hit;
    std::memset(&hit, 0, sizeof(hit));
    std::strncpy(hit.shooter_id, shooter_id.c_str(), sizeof(hit.shooter_id) - 1);
    std::strncpy(hit.target_id, target_id.c_str(), sizeof(hit.target_id) - 1);
    hit.damage = damage;
    hit.remaining_health = remaining_health;

    std::vector<uint8_t> buf;
    buf.resize(sizeof(ReplayEventHeader) + sizeof(ReplayHitEvent));
    std::memcpy(buf.data(), &evt_hdr, sizeof(ReplayEventHeader));
    std::memcpy(buf.data() + sizeof(ReplayEventHeader), &hit, sizeof(ReplayHitEvent));

    event_data_.push_back(std::move(buf));
    event_count_++;
}

void ReplayRecorder::record_death(const std::string& player_id, const std::string& killer_id, float timestamp) {
    std::lock_guard<std::mutex> lock(mutex_);

    ReplayEventHeader evt_hdr;
    evt_hdr.event_type = 3;
    evt_hdr.timestamp = timestamp;

    ReplayDeathEvent death;
    std::memset(&death, 0, sizeof(death));
    std::strncpy(death.player_id, player_id.c_str(), sizeof(death.player_id) - 1);
    std::strncpy(death.killer_id, killer_id.c_str(), sizeof(death.killer_id) - 1);

    std::vector<uint8_t> buf;
    buf.resize(sizeof(ReplayEventHeader) + sizeof(ReplayDeathEvent));
    std::memcpy(buf.data(), &evt_hdr, sizeof(ReplayEventHeader));
    std::memcpy(buf.data() + sizeof(ReplayEventHeader), &death, sizeof(ReplayDeathEvent));

    event_data_.push_back(std::move(buf));
    event_count_++;
}

void ReplayRecorder::write_header(std::ostream& os) {
    ReplayFileHeader hdr;
    std::memset(&hdr, 0, sizeof(hdr));
    hdr.magic[0] = 'T'; hdr.magic[1] = 'B'; hdr.magic[2] = 'R'; hdr.magic[3] = 'P';
    hdr.version = 1;
    std::strncpy(hdr.room_id, room_id_.c_str(), sizeof(hdr.room_id) - 1);
    hdr.player_count = static_cast<uint8_t>(player_count_);
    hdr.total_frames = frame_count_;
    hdr.total_events = event_count_;
    hdr.game_duration = game_duration_;
    for (int i = 0; i < 4; i++) {
        std::strncpy(hdr.player_ids[i], player_ids_[i].c_str(), sizeof(hdr.player_ids[i]) - 1);
    }
    os.write(reinterpret_cast<const char*>(&hdr), sizeof(ReplayFileHeader));
}

void ReplayRecorder::write_frames(std::ostream& os) {
    for (const auto& frame : frame_data_) {
        os.write(reinterpret_cast<const char*>(frame.data()), frame.size());
    }
}

void ReplayRecorder::write_events(std::ostream& os) {
    for (const auto& evt : event_data_) {
        os.write(reinterpret_cast<const char*>(evt.data()), evt.size());
    }
}

bool ReplayRecorder::save_to_file(const std::string& filepath) {
    std::lock_guard<std::mutex> lock(mutex_);
    std::ofstream ofs(filepath, std::ios::binary);
    if (!ofs.is_open()) {
        std::cerr << "Failed to open replay file: " << filepath << std::endl;
        return false;
    }

    write_header(ofs);
    write_frames(ofs);
    write_events(ofs);

    ofs.close();
    std::cout << "Replay saved: " << filepath << " (" << frame_count_ << " frames, " << event_count_ << " events)" << std::endl;
    return true;
}

std::vector<uint8_t> ReplayRecorder::serialize() {
    std::lock_guard<std::mutex> lock(mutex_);

    std::ostringstream oss;
    write_header(oss);
    write_frames(oss);
    write_events(oss);

    std::string str = oss.str();
    return std::vector<uint8_t>(str.begin(), str.end());
}

void ReplayRecorder::clear() {
    std::lock_guard<std::mutex> lock(mutex_);
    frame_data_.clear();
    event_data_.clear();
    frame_count_ = 0;
    event_count_ = 0;
}
