#pragma once
#include <string>
#include <memory>
#include <array>
#include <mutex>
#include <boost/asio.hpp>
#include "Protocol.hpp"

using boost::asio::ip::tcp;

class Room;

class Player : public std::enable_shared_from_this<Player> {
public:
    Player(std::shared_ptr<tcp::socket> socket);
    ~Player();

    void start();
    void send(const std::string& message);
    void set_room(std::shared_ptr<Room> room);
    std::shared_ptr<Room> get_room() const;

    void set_id(const std::string& id) { id_ = id; }
    const std::string& get_id() const { return id_; }

    void set_name(const std::string& name) { name_ = name; }
    const std::string& get_name() const { return name_; }

    void set_position(const Vec3& pos) { position_ = pos; }
    const Vec3& get_position() const { return position_; }

    void set_rotation(float rot) { rotation_ = rot; }
    float get_rotation() const { return rotation_; }

    void set_health(int health) { health_ = health; }
    int get_health() const { return health_; }

    void set_alive(bool alive) { alive_ = alive; }
    bool is_alive() const { return alive_; }

    const GameStats& get_stats() const { return stats_; }
    GameStats& get_stats() { return stats_; }

    void reset_stats();

private:
    void do_read();
    void process_read_buffer(std::size_t bytes_transferred);
    void extract_and_handle_messages();
    void do_write();
    void handle_message(const json& msg);

    std::shared_ptr<tcp::socket> socket_;
    std::weak_ptr<Room> room_;
    std::string id_;
    std::string name_;
    Vec3 position_;
    float rotation_ = 0.0f;
    int health_ = 100;
    bool alive_ = true;
    GameStats stats_;

    std::array<char, 8192> read_array_;
    std::string read_accumulator_;
    std::string write_buffer_;
    std::vector<std::string> pending_messages_;
    bool writing_ = false;
    std::mutex write_mutex_;
};
