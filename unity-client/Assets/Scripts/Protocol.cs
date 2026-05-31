using UnityEngine;

public enum MessageType {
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
}

[System.Serializable]
public class GameStats {
    public string player_id;
    public string player_name;
    public int shots_fired;
    public int hits;
    public int kills;
    public int deaths;
    public float survival_time;
    public bool winner;
}

[System.Serializable]
public class Vec3 {
    public float x;
    public float y;
    public float z;

    public Vec3() { x = 0; y = 0; z = 0; }
    public Vec3(float x, float y, float z) { this.x = x; this.y = y; this.z = z; }
    public Vec3(Vector3 v) { x = v.x; y = v.y; z = v.z; }

    public Vector3 ToVector3() {
        return new Vector3(x, y, z);
    }

    public static Vec3 FromVector3(Vector3 v) {
        return new Vec3(v.x, v.y, v.z);
    }
}

[System.Serializable]
public class RoomInfo {
    public string room_id;
    public string room_name;
    public string state;
    public int player_count;
    public int max_players;
    public PlayerInfo[] players;
}

[System.Serializable]
public class PlayerInfo {
    public string player_id;
    public string player_name;
    public int spawn_index;
}

[System.Serializable]
public class NetworkMessage {
    public MessageType type;
    public string data;
}
