using UnityEngine;
using System;
using System.Net.Sockets;
using System.Text;
using System.Collections.Generic;
using System.Threading;
using LitJson;

public class NetworkManager : MonoBehaviour {
    public static NetworkManager instance;

    public string serverIP = "127.0.0.1";
    public int serverPort = 8080;

    private TcpClient client;
    private NetworkStream stream;
    private Thread receiveThread;
    private bool isConnected = false;

    private Queue<string> messageQueue = new Queue<string>();
    private object queueLock = new object();

    public string localPlayerId;
    public string localPlayerName;

    public event Action<JsonData> OnLoginAck;
    public event Action<JsonData> OnCreateRoomAck;
    public event Action<JsonData> OnJoinRoomAck;
    public event Action<JsonData> OnRoomListAck;
    public event Action<JsonData> OnGameStart;
    public event Action<JsonData> OnPlayerPosition;
    public event Action<JsonData> OnPlayerRotation;
    public event Action<JsonData> OnShoot;
    public event Action<JsonData> OnHit;
    public event Action<JsonData> OnPlayerDead;
    public event Action<JsonData> OnGameOver;
    public event Action<JsonData> OnReplayData;

    void Awake() {
        if (instance == null) {
            instance = this;
            DontDestroyOnLoad(gameObject);
        } else {
            Destroy(gameObject);
        }
    }

    public bool Connect(string ip, int port) {
        serverIP = ip;
        serverPort = port;
        return Connect();
    }

    public bool Connect() {
        try {
            client = new TcpClient();
            client.NoDelay = true;
            client.Connect(serverIP, serverPort);
            stream = client.GetStream();
            isConnected = true;

            receiveThread = new Thread(ReceiveLoop);
            receiveThread.IsBackground = true;
            receiveThread.Start();

            Debug.Log("Connected to server: " + serverIP + ":" + serverPort);
            return true;
        } catch (Exception e) {
            Debug.LogError("Connection failed: " + e.Message);
            return false;
        }
    }

    public void Disconnect() {
        isConnected = false;
        if (receiveThread != null) {
            receiveThread.Abort();
        }
        if (stream != null) {
            stream.Close();
        }
        if (client != null) {
            client.Close();
        }
        Debug.Log("Disconnected from server");
    }

    private void ReceiveLoop() {
        byte[] buffer = new byte[8192];
        List<byte> rawBuffer = new List<byte>();

        while (isConnected) {
            try {
                int bytesRead = stream.Read(buffer, 0, buffer.Length);
                if (bytesRead > 0) {
                    for (int i = 0; i < bytesRead; i++) {
                        rawBuffer.Add(buffer[i]);
                    }

                    while (rawBuffer.Count > 0) {
                        int newlineIdx = -1;
                        for (int i = 0; i < rawBuffer.Count; i++) {
                            if (rawBuffer[i] == (byte)'\n') {
                                newlineIdx = i;
                                break;
                            }
                        }

                        if (newlineIdx == -1) break;

                        byte[] messageBytes = new byte[newlineIdx];
                        rawBuffer.CopyTo(0, messageBytes, 0, newlineIdx);
                        rawBuffer.RemoveRange(0, newlineIdx + 1);

                        string completeMessage = Encoding.UTF8.GetString(messageBytes);
                        if (!string.IsNullOrEmpty(completeMessage)) {
                            lock (queueLock) {
                                messageQueue.Enqueue(completeMessage);
                            }
                        }
                    }
                }
            } catch (Exception e) {
                if (isConnected) {
                    Debug.LogError("Receive error: " + e.Message);
                }
                break;
            }
        }
    }

    void Update() {
        lock (queueLock) {
            while (messageQueue.Count > 0) {
                string message = messageQueue.Dequeue();
                ProcessMessage(message);
            }
        }
    }

    private void ProcessMessage(string jsonString) {
        try {
            JsonData msg = JsonMapper.ToObject(jsonString);
            MessageType type = (MessageType)Enum.Parse(typeof(MessageType), (string)msg["type"]);
            JsonData data = msg["data"];

            switch (type) {
                case MessageType.LOGIN_ACK:
                    localPlayerId = (string)data["player_id"];
                    localPlayerName = (string)data["player_name"];
                    OnLoginAck?.Invoke(data);
                    break;
                case MessageType.CREATE_ROOM_ACK:
                    OnCreateRoomAck?.Invoke(data);
                    break;
                case MessageType.JOIN_ROOM_ACK:
                    OnJoinRoomAck?.Invoke(data);
                    break;
                case MessageType.ROOM_LIST_ACK:
                    OnRoomListAck?.Invoke(data);
                    break;
                case MessageType.GAME_START:
                    OnGameStart?.Invoke(data);
                    break;
                case MessageType.PLAYER_POSITION:
                    OnPlayerPosition?.Invoke(data);
                    break;
                case MessageType.PLAYER_ROTATION:
                    OnPlayerRotation?.Invoke(data);
                    break;
                case MessageType.SHOOT:
                    OnShoot?.Invoke(data);
                    break;
                case MessageType.HIT:
                    OnHit?.Invoke(data);
                    break;
                case MessageType.PLAYER_DEAD:
                    OnPlayerDead?.Invoke(data);
                    break;
                case MessageType.GAME_OVER:
                    OnGameOver?.Invoke(data);
                    break;
                case MessageType.REPLAY_DATA:
                    OnReplayData?.Invoke(data);
                    break;
            }
        } catch (Exception e) {
            Debug.LogError("Process message error: " + e.Message);
        }
    }

    private object sendLock = new object();

    public void SendMessage(MessageType type, JsonData data) {
        if (!isConnected) {
            Debug.LogWarning("Not connected to server");
            return;
        }

        try {
            JsonData msg = new JsonData();
            msg["type"] = type.ToString();
            msg["data"] = data;

            string jsonString = msg.ToJson() + "\n";
            byte[] bytes = Encoding.UTF8.GetBytes(jsonString);
            lock (sendLock) {
                stream.Write(bytes, 0, bytes.Length);
                stream.Flush();
            }
        } catch (Exception e) {
            Debug.LogError("Send message error: " + e.Message);
        }
    }

    public void SendLogin(string playerName) {
        JsonData data = new JsonData();
        data["player_name"] = playerName;
        SendMessage(MessageType.LOGIN, data);
    }

    public void SendCreateRoom(string roomName) {
        JsonData data = new JsonData();
        data["room_name"] = roomName;
        SendMessage(MessageType.CREATE_ROOM, data);
    }

    public void SendJoinRoom(string roomId) {
        JsonData data = new JsonData();
        data["room_id"] = roomId;
        SendMessage(MessageType.JOIN_ROOM, data);
    }

    public void SendLeaveRoom() {
        JsonData data = new JsonData();
        SendMessage(MessageType.LEAVE_ROOM, data);
    }

    public void SendRoomList() {
        JsonData data = new JsonData();
        SendMessage(MessageType.ROOM_LIST, data);
    }

    public void SendGameStart() {
        JsonData data = new JsonData();
        SendMessage(MessageType.GAME_START, data);
    }

    public void SendPlayerPosition(Vector3 pos) {
        JsonData data = new JsonData();
        data["position"] = new JsonData();
        data["position"]["x"] = pos.x;
        data["position"]["y"] = pos.y;
        data["position"]["z"] = pos.z;
        SendMessage(MessageType.PLAYER_POSITION, data);
    }

    public void SendPlayerRotation(float rot) {
        JsonData data = new JsonData();
        data["rotation"] = rot;
        SendMessage(MessageType.PLAYER_ROTATION, data);
    }

    public void SendShoot(Vector3 from, Vector3 to) {
        JsonData data = new JsonData();
        data["from"] = new JsonData();
        data["from"]["x"] = from.x;
        data["from"]["y"] = from.y;
        data["from"]["z"] = from.z;
        data["to"] = new JsonData();
        data["to"]["x"] = to.x;
        data["to"]["y"] = to.y;
        data["to"]["z"] = to.z;
        SendMessage(MessageType.SHOOT, data);
    }

    public void SendHit(string targetId, int damage) {
        JsonData data = new JsonData();
        data["target_id"] = targetId;
        data["damage"] = damage;
        SendMessage(MessageType.HIT, data);
    }

    public void SendStatsSync(float survivalTime) {
        JsonData data = new JsonData();
        data["survival_time"] = survivalTime;
        SendMessage(MessageType.STATS_SYNC, data);
    }

    public void SendReplayRequest(string roomId) {
        JsonData data = new JsonData();
        data["room_id"] = roomId;
        SendMessage(MessageType.REPLAY_REQUEST, data);
    }

    void OnApplicationQuit() {
        Disconnect();
    }
}
