#pragma once
#include <string>
#include <nlohmann/json.hpp>

using json = nlohmann::json;

enum class MessageType {
    LOGIN = 1,
    LOGIN_ACK,
    CREATE_ROOM,
    CREATE_ROOM_ACK,
    JOIN_ROOM,
    JOIN_ROOM_ACK,
    LEAVE_ROOM,
    ROOM_LIST,
    ROOM_LIST_ACK,
    GAME_START,
    PLAYER_POSITION,
    PLAYER_ROTATION,
    SHOOT,
    HIT,
    PLAYER_DEAD,
    GAME_OVER,
    STATS_SYNC,
    PING,
    REPLAY_REQUEST,
    REPLAY_DATA,
    FRAME_RECORD
};

NLOHMANN_JSON_SERIALIZE_ENUM(MessageType, {
    {MessageType::LOGIN, "LOGIN"},
    {MessageType::LOGIN_ACK, "LOGIN_ACK"},
    {MessageType::CREATE_ROOM, "CREATE_ROOM"},
    {MessageType::CREATE_ROOM_ACK, "CREATE_ROOM_ACK"},
    {MessageType::JOIN_ROOM, "JOIN_ROOM"},
    {MessageType::JOIN_ROOM_ACK, "JOIN_ROOM_ACK"},
    {MessageType::LEAVE_ROOM, "LEAVE_ROOM"},
    {MessageType::ROOM_LIST, "ROOM_LIST"},
    {MessageType::ROOM_LIST_ACK, "ROOM_LIST_ACK"},
    {MessageType::GAME_START, "GAME_START"},
    {MessageType::PLAYER_POSITION, "PLAYER_POSITION"},
    {MessageType::PLAYER_ROTATION, "PLAYER_ROTATION"},
    {MessageType::SHOOT, "SHOOT"},
    {MessageType::HIT, "HIT"},
    {MessageType::PLAYER_DEAD, "PLAYER_DEAD"},
    {MessageType::GAME_OVER, "GAME_OVER"},
    {MessageType::STATS_SYNC, "STATS_SYNC"},
    {MessageType::PING, "PING"},
    {MessageType::REPLAY_REQUEST, "REPLAY_REQUEST"},
    {MessageType::REPLAY_DATA, "REPLAY_DATA"},
    {MessageType::FRAME_RECORD, "FRAME_RECORD"}
});

struct GameStats {
    std::string player_id;
    std::string player_name;
    int shots_fired = 0;
    int hits = 0;
    int kills = 0;
    int deaths = 0;
    float survival_time = 0.0f;
    bool winner = false;

    json to_json() const {
        return json{
            {"player_id", player_id},
            {"player_name", player_name},
            {"shots_fired", shots_fired},
            {"hits", hits},
            {"kills", kills},
            {"deaths", deaths},
            {"survival_time", survival_time},
            {"winner", winner}
        };
    }

    static GameStats from_json(const json& j) {
        GameStats s;
        s.player_id = j.value("player_id", "");
        s.player_name = j.value("player_name", "");
        s.shots_fired = j.value("shots_fired", 0);
        s.hits = j.value("hits", 0);
        s.kills = j.value("kills", 0);
        s.deaths = j.value("deaths", 0);
        s.survival_time = j.value("survival_time", 0.0f);
        s.winner = j.value("winner", false);
        return s;
    }
};

struct Vec3 {
    float x = 0, y = 0, z = 0;

    json to_json() const {
        return json{{"x", x}, {"y", y}, {"z", z}};
    }

    static Vec3 from_json(const json& j) {
        Vec3 v;
        v.x = j.value("x", 0.0f);
        v.y = j.value("y", 0.0f);
        v.z = j.value("z", 0.0f);
        return v;
    }
};

inline std::string make_message(MessageType type, const json& data) {
    json msg = {{"type", type}, {"data", data}};
    return msg.dump() + "\n";
}
