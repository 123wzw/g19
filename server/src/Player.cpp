#include "../include/Player.hpp"
#include "../include/Room.hpp"
#include "../include/RoomManager.hpp"
#include <iostream>
#include <sstream>

Player::Player(std::shared_ptr<tcp::socket> socket)
    : socket_(std::move(socket)) {
    reset_stats();
}

Player::~Player() {
    boost::system::error_code ec;
    socket_->close(ec);
}

void Player::reset_stats() {
    stats_.player_id = id_;
    stats_.player_name = name_;
    stats_.shots_fired = 0;
    stats_.hits = 0;
    stats_.kills = 0;
    stats_.deaths = 0;
    stats_.survival_time = 0;
    stats_.winner = false;
}

void Player::start() {
    boost::system::error_code ec;
    tcp::no_delay no_delay(true);
    socket_->set_option(no_delay, ec);
    if (ec) {
        std::cerr << "Failed to set TCP_NODELAY: " << ec.message() << std::endl;
    }

    do_read();
}

void Player::set_room(std::shared_ptr<Room> room) {
    room_ = room;
}

std::shared_ptr<Room> Player::get_room() const {
    return room_.lock();
}

void Player::send(const std::string& message) {
    std::lock_guard<std::mutex> lock(write_mutex_);
    bool write_in_progress = writing_;
    pending_messages_.push_back(message);
    if (!write_in_progress) {
        writing_ = true;
        do_write();
    }
}

void Player::do_read() {
    auto self(shared_from_this());
    socket_->async_read_some(boost::asio::buffer(read_array_),
        [this, self](boost::system::error_code ec, std::size_t bytes_transferred) {
            if (!ec) {
                process_read_buffer(bytes_transferred);
                do_read();
            } else {
                std::cout << "Client disconnected: " << id_ << std::endl;
                auto room = get_room();
                if (room) {
                    room->remove_player(shared_from_this());
                }
            }
        });
}

void Player::process_read_buffer(std::size_t bytes_transferred) {
    read_accumulator_.append(read_array_.data(), bytes_transferred);
    extract_and_handle_messages();
}

void Player::extract_and_handle_messages() {
    std::size_t pos;
    while ((pos = read_accumulator_.find('\n')) != std::string::npos) {
        std::string line = read_accumulator_.substr(0, pos);
        read_accumulator_.erase(0, pos + 1);

        if (line.empty()) continue;

        try {
            json msg = json::parse(line);
            handle_message(msg);
        } catch (const std::exception& e) {
            std::cerr << "Parse error: " << e.what()
                      << " | Raw: " << line << std::endl;
        }
    }

    const std::size_t max_accumulator_size = 1048576;
    if (read_accumulator_.size() > max_accumulator_size) {
        std::cerr << "Read accumulator overflow for player " << id_
                  << ", clearing buffer (" << read_accumulator_.size() << " bytes)" << std::endl;
        read_accumulator_.clear();
    }
}

void Player::do_write() {
    auto self(shared_from_this());
    write_buffer_ = pending_messages_.front();
    boost::asio::async_write(*socket_, boost::asio::buffer(write_buffer_),
        [this, self](boost::system::error_code ec, std::size_t /*length*/) {
            std::lock_guard<std::mutex> lock(write_mutex_);
            if (!ec) {
                pending_messages_.erase(pending_messages_.begin());
                if (!pending_messages_.empty()) {
                    do_write();
                } else {
                    writing_ = false;
                }
            } else {
                writing_ = false;
                std::cerr << "Write error for player " << id_ << ": " << ec.message() << std::endl;
            }
        });
}

void Player::handle_message(const json& msg) {
    MessageType type = msg["type"].get<MessageType>();
    const json& data = msg["data"];

    switch (type) {
        case MessageType::LOGIN: {
            name_ = data.value("player_name", "Unknown");
            stats_.player_name = name_;
            json ack = {{"player_id", id_}, {"player_name", name_}};
            send(make_message(MessageType::LOGIN_ACK, ack));
            break;
        }
        case MessageType::CREATE_ROOM: {
            std::string room_name = data.value("room_name", "Room");
            auto room = RoomManager::instance().create_room(room_name, shared_from_this());
            if (room) {
                json ack = {{"success", true}, {"room_id", room->get_id()}, {"room_name", room->get_name()}};
                send(make_message(MessageType::CREATE_ROOM_ACK, ack));
            } else {
                json ack = {{"success", false}, {"message", "Failed to create room"}};
                send(make_message(MessageType::CREATE_ROOM_ACK, ack));
            }
            break;
        }
        case MessageType::JOIN_ROOM: {
            std::string room_id = data.value("room_id", "");
            auto room = RoomManager::instance().find_room(room_id);
            json ack;
            if (room && room->add_player(shared_from_this())) {
                ack = {{"success", true}, {"room_id", room->get_id()}, {"room_name", room->get_name()}};
            } else {
                ack = {{"success", false}, {"message", "Room not found or full"}};
            }
            send(make_message(MessageType::JOIN_ROOM_ACK, ack));
            break;
        }
        case MessageType::LEAVE_ROOM: {
            auto room = get_room();
            if (room) {
                room->remove_player(shared_from_this());
            }
            break;
        }
        case MessageType::ROOM_LIST: {
            json room_list = RoomManager::instance().get_room_list_json();
            send(make_message(MessageType::ROOM_LIST_ACK, room_list));
            break;
        }
        case MessageType::GAME_START: {
            auto room = get_room();
            if (room && room->get_state() == RoomState::WAITING) {
                room->start_game();
            }
            break;
        }
        case MessageType::PLAYER_POSITION: {
            auto room = get_room();
            if (room && room->get_state() == RoomState::PLAYING) {
                Vec3 pos = Vec3::from_json(data["position"]);
                room->handle_player_position(shared_from_this(), pos);
            }
            break;
        }
        case MessageType::PLAYER_ROTATION: {
            auto room = get_room();
            if (room && room->get_state() == RoomState::PLAYING) {
                float rot = data.value("rotation", 0.0f);
                room->handle_player_rotation(shared_from_this(), rot);
            }
            break;
        }
        case MessageType::SHOOT: {
            auto room = get_room();
            if (room && room->get_state() == RoomState::PLAYING) {
                stats_.shots_fired++;
                Vec3 from = Vec3::from_json(data["from"]);
                Vec3 to = Vec3::from_json(data["to"]);
                room->handle_shoot(shared_from_this(), from, to);
            }
            break;
        }
        case MessageType::HIT: {
            auto room = get_room();
            if (room && room->get_state() == RoomState::PLAYING) {
                std::string target_id = data.value("target_id", "");
                int damage = data.value("damage", 25);
                auto target = room->find_player(target_id);
                if (target) {
                    stats_.hits++;
                    room->handle_hit(shared_from_this(), target, damage);
                }
            }
            break;
        }
        case MessageType::STATS_SYNC: {
            auto room = get_room();
            if (room && room->get_state() == RoomState::PLAYING) {
                stats_.survival_time = data.value("survival_time", 0.0f);
            }
            break;
        }
        case MessageType::PING: {
            send(make_message(MessageType::PING, {{"pong", true}}));
            break;
        }
        case MessageType::REPLAY_REQUEST: {
            std::string room_id = data.value("room_id", "");
            auto room = RoomManager::instance().find_room(room_id);
            if (room) {
                auto replay_data = room->get_replay_data();
                json ack = {
                    {"room_id", room_id},
                    {"success", true},
                    {"data_size", replay_data.size()},
                    {"frame_count", 0}
                };
                send(make_message(MessageType::REPLAY_DATA, ack));
            } else {
                auto rec = Database::instance().get_replay_by_room(room_id);
                if (!rec.room_id.empty()) {
                    json ack = {
                        {"room_id", room_id},
                        {"success", true},
                        {"file_path", rec.file_path},
                        {"data_size", 0},
                        {"frame_count", rec.frame_count},
                        {"event_count", rec.event_count},
                        {"game_duration", rec.game_duration}
                    };
                    send(make_message(MessageType::REPLAY_DATA, ack));
                } else {
                    json ack = {
                        {"room_id", room_id},
                        {"success", false},
                        {"message", "Replay not found"}
                    };
                    send(make_message(MessageType::REPLAY_DATA, ack));
                }
            }
            break;
        }
        default:
            break;
    }
}
