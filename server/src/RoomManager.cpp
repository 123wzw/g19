#include "../include/RoomManager.hpp"
#include <sstream>

RoomManager& RoomManager::instance() {
    static RoomManager inst;
    return inst;
}

std::string RoomManager::generate_room_id() {
    return "ROOM_" + std::to_string(next_room_id_++);
}

std::shared_ptr<Room> RoomManager::create_room(const std::string& name, std::shared_ptr<Player> host) {
    std::lock_guard<std::mutex> lock(mutex_);
    std::string room_id = generate_room_id();
    auto room = std::make_shared<Room>(room_id, name);
    if (room->add_player(host)) {
        rooms_[room_id] = room;
        return room;
    }
    return nullptr;
}

std::shared_ptr<Room> RoomManager::find_room(const std::string& room_id) {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = rooms_.find(room_id);
    if (it != rooms_.end()) {
        return it->second;
    }
    return nullptr;
}

bool RoomManager::remove_room(const std::string& room_id) {
    std::lock_guard<std::mutex> lock(mutex_);
    return rooms_.erase(room_id) > 0;
}

std::vector<std::shared_ptr<Room>> RoomManager::get_all_rooms() const {
    std::lock_guard<std::mutex> lock(mutex_);
    std::vector<std::shared_ptr<Room>> result;
    for (const auto& pair : rooms_) {
        result.push_back(pair.second);
    }
    return result;
}

json RoomManager::get_room_list_json() const {
    std::lock_guard<std::mutex> lock(mutex_);
    json rooms = json::array();
    for (const auto& pair : rooms_) {
        rooms.push_back(pair.second->to_json());
    }
    return {{"rooms", rooms}};
}
