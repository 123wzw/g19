using UnityEngine;
using System;
using System.Collections.Generic;
using System.IO;
using System.Runtime.InteropServices;

public enum ReplayEventType : byte {
    SHOOT = 1,
    HIT = 2,
    DEATH = 3
}

[StructLayout(LayoutKind.Sequential, Pack = 1)]
public struct ReplayFileHeader {
    public byte magic0, magic1, magic2, magic3;
    public ushort version;
    [MarshalAs(UnmanagedType.ByValArray, SizeConst = 16)]
    public byte[] room_id;
    public byte player_count;
    public uint total_frames;
    public uint total_events;
    public float game_duration;
    [MarshalAs(UnmanagedType.ByValArray, SizeConst = 64)]
    public byte[] player_ids_raw;
}

[StructLayout(LayoutKind.Sequential, Pack = 1)]
public struct ReplayFrameHeader {
    public uint frame_index;
    public float timestamp;
    public byte player_count;
}

[StructLayout(LayoutKind.Sequential, Pack = 1)]
public struct ReplayPlayerState {
    [MarshalAs(UnmanagedType.ByValArray, SizeConst = 16)]
    public byte[] player_id;
    public float pos_x, pos_y, pos_z;
    public float rotation;
    public int health;
    public byte alive;
}

[StructLayout(LayoutKind.Sequential, Pack = 1)]
public struct ReplayEventHeader {
    public byte event_type;
    public float timestamp;
}

[StructLayout(LayoutKind.Sequential, Pack = 1)]
public struct ReplayShootEvent {
    [MarshalAs(UnmanagedType.ByValArray, SizeConst = 16)]
    public byte[] shooter_id;
    public float from_x, from_y, from_z;
    public float to_x, to_y, to_z;
}

[StructLayout(LayoutKind.Sequential, Pack = 1)]
public struct ReplayHitEvent {
    [MarshalAs(UnmanagedType.ByValArray, SizeConst = 16)]
    public byte[] shooter_id;
    [MarshalAs(UnmanagedType.ByValArray, SizeConst = 16)]
    public byte[] target_id;
    public int damage;
    public int remaining_health;
}

[StructLayout(LayoutKind.Sequential, Pack = 1)]
public struct ReplayDeathEvent {
    [MarshalAs(UnmanagedType.ByValArray, SizeConst = 16)]
    public byte[] player_id;
    [MarshalAs(UnmanagedType.ByValArray, SizeConst = 16)]
    public byte[] killer_id;
}

public class ReplayFrame {
    public float timestamp;
    public Dictionary<string, ReplayPlayerSnapshot> players = new Dictionary<string, ReplayPlayerSnapshot>();
}

public class ReplayPlayerSnapshot {
    public string playerId;
    public Vector3 position;
    public float rotation;
    public int health;
    public bool alive;
}

public class ReplayEvent {
    public ReplayEventType type;
    public float timestamp;
    public string shooterId;
    public string targetId;
    public Vector3 from;
    public Vector3 to;
    public int damage;
    public int remainingHealth;
}

public class ReplayData {
    public string roomId;
    public string[] playerIds = new string[4];
    public int playerCount;
    public float gameDuration;
    public List<ReplayFrame> frames = new List<ReplayFrame>();
    public List<ReplayEvent> events = new List<ReplayEvent>();

    static string BytesToString(byte[] bytes) {
        int len = 0;
        for (int i = 0; i < bytes.Length; i++) {
            if (bytes[i] == 0) break;
            len++;
        }
        return System.Text.Encoding.ASCII.GetString(bytes, 0, len);
    }

    public static ReplayData FromBytes(byte[] data) {
        var replay = new ReplayData();
        int offset = 0;

        if (data.Length < 104) return null;

        byte[] magic = new byte[4];
        Array.Copy(data, offset, magic, 0, 4);
        offset += 4;
        if (magic[0] != 'T' || magic[1] != 'B' || magic[2] != 'R' || magic[3] != 'P') {
            Debug.LogError("Invalid replay file magic");
            return null;
        }

        offset += 2;

        byte[] roomIdBytes = new byte[16];
        Array.Copy(data, offset, roomIdBytes, 0, 16);
        replay.roomId = BytesToString(roomIdBytes);
        offset += 16;

        replay.playerCount = data[offset];
        offset += 1;

        uint totalFrames = BitConverter.ToUInt32(data, offset);
        offset += 4;
        uint totalEvents = BitConverter.ToUInt32(data, offset);
        offset += 4;

        replay.gameDuration = BitConverter.ToSingle(data, offset);
        offset += 4;

        for (int i = 0; i < 4; i++) {
            byte[] pidBytes = new byte[16];
            Array.Copy(data, offset, pidBytes, 0, 16);
            replay.playerIds[i] = BytesToString(pidBytes);
            offset += 16;
        }

        int frameHeaderSize = 4 + 4 + 1;
        int playerStateSize = 16 + 4 * 4 + 4 + 4 + 1;

        for (uint f = 0; f < totalFrames && offset < data.Length; f++) {
            var frame = new ReplayFrame();

            frame.frame_index = BitConverter.ToUInt32(data, offset);
            offset += 4;
            frame.timestamp = BitConverter.ToSingle(data, offset);
            offset += 4;
            byte pcount = data[offset];
            offset += 1;

            for (int p = 0; p < pcount && offset + playerStateSize <= data.Length; p++) {
                byte[] pidBytes = new byte[16];
                Array.Copy(data, offset, pidBytes, 0, 16);
                string pid = BytesToString(pidBytes);
                offset += 16;

                var snap = new ReplayPlayerSnapshot();
                snap.playerId = pid;
                snap.position = new Vector3(
                    BitConverter.ToSingle(data, offset),
                    BitConverter.ToSingle(data, offset + 4),
                    BitConverter.ToSingle(data, offset + 8)
                );
                offset += 12;
                snap.rotation = BitConverter.ToSingle(data, offset);
                offset += 4;
                snap.health = BitConverter.ToInt32(data, offset);
                offset += 4;
                snap.alive = data[offset] != 0;
                offset += 1;

                frame.players[pid] = snap;
            }

            replay.frames.Add(frame);
        }

        int eventHeaderSize = 1 + 4;
        int shootEventSize = 16 + 4 * 6;
        int hitEventSize = 16 + 16 + 4 + 4;
        int deathEventSize = 16 + 16;

        for (uint e = 0; e < totalEvents && offset + eventHeaderSize <= data.Length; e++) {
            byte evtType = data[offset];
            offset += 1;
            float evtTime = BitConverter.ToSingle(data, offset);
            offset += 4;

            var evt = new ReplayEvent();
            evt.type = (ReplayEventType)evtType;
            evt.timestamp = evtTime;

            switch (evt.type) {
                case ReplayEventType.SHOOT:
                    if (offset + shootEventSize > data.Length) break;
                    evt.shooterId = BytesToString(data.SubArray(offset, 16));
                    offset += 16;
                    evt.from = new Vector3(
                        BitConverter.ToSingle(data, offset),
                        BitConverter.ToSingle(data, offset + 4),
                        BitConverter.ToSingle(data, offset + 8)
                    );
                    offset += 12;
                    evt.to = new Vector3(
                        BitConverter.ToSingle(data, offset),
                        BitConverter.ToSingle(data, offset + 4),
                        BitConverter.ToSingle(data, offset + 8)
                    );
                    offset += 12;
                    break;

                case ReplayEventType.HIT:
                    if (offset + hitEventSize > data.Length) break;
                    evt.shooterId = BytesToString(data.SubArray(offset, 16));
                    offset += 16;
                    evt.targetId = BytesToString(data.SubArray(offset, 16));
                    offset += 16;
                    evt.damage = BitConverter.ToInt32(data, offset);
                    offset += 4;
                    evt.remainingHealth = BitConverter.ToInt32(data, offset);
                    offset += 4;
                    break;

                case ReplayEventType.DEATH:
                    if (offset + deathEventSize > data.Length) break;
                    evt.shooterId = BytesToString(data.SubArray(offset, 16));
                    offset += 16;
                    evt.targetId = BytesToString(data.SubArray(offset, 16));
                    offset += 16;
                    break;
            }

            replay.events.Add(evt);
        }

        return replay;
    }
}

public static class ByteArrayExtensions {
    public static byte[] SubArray(this byte[] data, int offset, int length) {
        byte[] result = new byte[length];
        Array.Copy(data, offset, result, 0, length);
        return result;
    }
}
