#pragma once
#include <string>
#include <vector>
#include <memory>
#include <mutex>
#include <map>
#include "Room.hpp"

class RoomManager {
public:
    static RoomManager& instance();

    std::shared_ptr<Room> create_room(const std::string& name, std::shared_ptr<Player> host);
    std::shared_ptr<Room> find_room(const std::string& room_id);
    bool remove_room(const std::string& room_id);
    std::vector<std::shared_ptr<Room>> get_all_rooms() const;
    json get_room_list_json() const;

private:
    RoomManager() = default;
    std::string generate_room_id();

    std::map<std::string, std::shared_ptr<Room>> rooms_;
    mutable std::mutex mutex_;
    int next_room_id_ = 1000;
};
