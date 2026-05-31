using UnityEngine;
using UnityEngine.UI;
using System.Collections;
using System.Collections.Generic;
using LitJson;

public class UIManager : MonoBehaviour {
    public static UIManager instance;

    [Header("Login Panel")]
    public GameObject loginPanel;
    public InputField playerNameInput;
    public Button loginButton;
    public InputField serverIPInput;
    public InputField serverPortInput;

    [Header("Lobby Panel")]
    public GameObject lobbyPanel;
    public Text playerNameText;
    public InputField roomNameInput;
    public Button createRoomButton;
    public Button refreshRoomListButton;
    public Transform roomListContent;
    public GameObject roomItemPrefab;

    [Header("Join Room Status")]
    public GameObject joinLoadingPanel;
    public Text joinStatusText;
    public float joinTimeoutSeconds = 5f;

    [Header("Room Panel")]
    public GameObject roomPanel;
    public Text roomNameText;
    public Transform playerListContent;
    public GameObject playerItemPrefab;
    public Button startGameButton;
    public Button leaveRoomButton;

    [Header("Game UI")]
    public GameObject gameHUD;
    public Text timerText;
    public Text killsText;
    public Text deathsText;
    public Slider healthSlider;
    public Text healthText;

    [Header("Game Over Panel")]
    public GameObject gameOverPanel;
    public Text winnerText;
    public Text statsText;
    public Button backToLobbyButton;

    private List<GameObject> roomItems = new List<GameObject>();
    private List<GameObject> playerItems = new List<GameObject>();
    private bool isJoining = false;
    private Coroutine joinTimeoutCoroutine = null;

    void Awake() {
        if (instance == null) instance = this;
    }

    void Start() {
        loginButton.onClick.AddListener(OnLogin);
        createRoomButton.onClick.AddListener(OnCreateRoom);
        refreshRoomListButton.onClick.AddListener(OnRefreshRoomList);
        startGameButton.onClick.AddListener(OnStartGame);
        leaveRoomButton.onClick.AddListener(OnLeaveRoom);
        backToLobbyButton.onClick.AddListener(OnBackToLobby);

        if (joinLoadingPanel != null) {
            joinLoadingPanel.SetActive(false);
        }

        ShowLoginPanel();

        serverIPInput.text = "127.0.0.1";
        serverPortInput.text = "8080";
    }

    void ShowLoginPanel() {
        loginPanel.SetActive(true);
        lobbyPanel.SetActive(false);
        roomPanel.SetActive(false);
        gameHUD.SetActive(false);
        gameOverPanel.SetActive(false);
        if (joinLoadingPanel != null) joinLoadingPanel.SetActive(false);
    }

    void ShowLobbyPanel() {
        loginPanel.SetActive(false);
        lobbyPanel.SetActive(true);
        roomPanel.SetActive(false);
        gameHUD.SetActive(false);
        gameOverPanel.SetActive(false);
        if (joinLoadingPanel != null) joinLoadingPanel.SetActive(false);
        playerNameText.text = "Player: " + NetworkManager.instance.localPlayerName;
        isJoining = false;
        OnRefreshRoomList();
    }

    void ShowRoomPanel() {
        loginPanel.SetActive(false);
        lobbyPanel.SetActive(false);
        roomPanel.SetActive(true);
        gameHUD.SetActive(false);
        gameOverPanel.SetActive(false);
        if (joinLoadingPanel != null) joinLoadingPanel.SetActive(false);
        isJoining = false;
    }

    public void ShowGameHUD() {
        loginPanel.SetActive(false);
        lobbyPanel.SetActive(false);
        roomPanel.SetActive(false);
        gameHUD.SetActive(true);
        gameOverPanel.SetActive(false);
        if (joinLoadingPanel != null) joinLoadingPanel.SetActive(false);
        isJoining = false;
    }

    public void ShowGameOverPanel(string winnerName, string stats) {
        gameHUD.SetActive(false);
        gameOverPanel.SetActive(true);
        winnerText.text = "Winner: " + winnerName;
        statsText.text = stats;
        isJoining = false;
    }

    void OnLogin() {
        string playerName = playerNameInput.text.Trim();
        if (string.IsNullOrEmpty(playerName)) {
            Debug.LogWarning("Please enter player name");
            return;
        }

        int port = int.Parse(serverPortInput.text);
        if (NetworkManager.instance.Connect(serverIPInput.text, port)) {
            NetworkManager.instance.SendLogin(playerName);
            NetworkManager.instance.OnLoginAck += OnLoginAck;
        }
    }

    void OnLoginAck(JsonData data) {
        NetworkManager.instance.OnLoginAck -= OnLoginAck;
        ShowLobbyPanel();
    }

    void OnCreateRoom() {
        string roomName = roomNameInput.text.Trim();
        if (string.IsNullOrEmpty(roomName)) roomName = "My Room";

        NetworkManager.instance.SendCreateRoom(roomName);
        NetworkManager.instance.OnCreateRoomAck += OnCreateRoomAck;
    }

    void OnCreateRoomAck(JsonData data) {
        NetworkManager.instance.OnCreateRoomAck -= OnCreateRoomAck;
        if (data.ContainsKey("success") && (bool)data["success"]) {
            ShowRoomPanel();
            roomNameText.text = (string)data["room_name"];
        }
    }

    void OnRefreshRoomList() {
        NetworkManager.instance.SendRoomList();
        NetworkManager.instance.OnRoomListAck -= OnRoomListAck;
        NetworkManager.instance.OnRoomListAck += OnRoomListAck;
    }

    void OnRoomListAck(JsonData data) {
        NetworkManager.instance.OnRoomListAck -= OnRoomListAck;

        foreach (var item in roomItems) Destroy(item);
        roomItems.Clear();

        JsonData rooms = data["rooms"];
        for (int i = 0; i < rooms.Count; i++) {
            JsonData room = rooms[i];
            GameObject item = Instantiate(roomItemPrefab, roomListContent);
            item.SetActive(true);

            string roomId = (string)room["room_id"];
            string roomName = (string)room["room_name"];
            int playerCount = (int)room["player_count"];
            int maxPlayers = (int)room["max_players"];
            string state = (string)room["state"];

            Text[] texts = item.GetComponentsInChildren<Text>();
            texts[0].text = roomName;
            texts[1].text = playerCount + "/" + maxPlayers + " - " + state;

            Button btn = item.GetComponent<Button>();
            string capturedRoomId = roomId;
            btn.onClick.AddListener(() => OnJoinRoom(capturedRoomId));

            if (playerCount >= maxPlayers || state == "playing") {
                btn.interactable = false;
            }

            roomItems.Add(item);
        }
    }

    void OnJoinRoom(string roomId) {
        if (isJoining) return;
        isJoining = true;

        NetworkManager.instance.OnJoinRoomAck -= OnJoinRoomAck;
        NetworkManager.instance.OnJoinRoomAck += OnJoinRoomAck;

        if (joinLoadingPanel != null) {
            joinLoadingPanel.SetActive(true);
            if (joinStatusText != null) {
                joinStatusText.text = "正在加入房间...";
            }
        }

        NetworkManager.instance.SendJoinRoom(roomId);

        if (joinTimeoutCoroutine != null) {
            StopCoroutine(joinTimeoutCoroutine);
        }
        joinTimeoutCoroutine = StartCoroutine(JoinTimeout());
    }

    IEnumerator JoinTimeout() {
        yield return new WaitForSeconds(joinTimeoutSeconds);

        if (isJoining) {
            isJoining = false;
            NetworkManager.instance.OnJoinRoomAck -= OnJoinRoomAck;

            if (joinLoadingPanel != null) {
                joinLoadingPanel.SetActive(true);
                if (joinStatusText != null) {
                    joinStatusText.text = "加入房间超时，请重试";
                }
            }

            yield return new WaitForSeconds(1.5f);

            if (joinLoadingPanel != null) {
                joinLoadingPanel.SetActive(false);
            }
        }
        joinTimeoutCoroutine = null;
    }

    void OnJoinRoomAck(JsonData data) {
        if (joinTimeoutCoroutine != null) {
            StopCoroutine(joinTimeoutCoroutine);
            joinTimeoutCoroutine = null;
        }

        NetworkManager.instance.OnJoinRoomAck -= OnJoinRoomAck;

        if (data.ContainsKey("success") && (bool)data["success"]) {
            ShowRoomPanel();
            roomNameText.text = (string)data["room_name"];
            if (data.ContainsKey("players")) {
                OnRefreshPlayerList(data["players"]);
            }
        } else {
            isJoining = false;
            string errorMsg = "加入房间失败";
            if (data.ContainsKey("message")) {
                errorMsg = (string)data["message"];
            }

            if (joinLoadingPanel != null) {
                joinLoadingPanel.SetActive(true);
                if (joinStatusText != null) {
                    joinStatusText.text = errorMsg;
                }
            }

            StartCoroutine(DismissJoinStatusAfterDelay(2f));
        }
    }

    IEnumerator DismissJoinStatusAfterDelay(float delay) {
        yield return new WaitForSeconds(delay);
        if (joinLoadingPanel != null) {
            joinLoadingPanel.SetActive(false);
        }
    }

    public void OnRefreshPlayerList(JsonData players) {
        foreach (var item in playerItems) Destroy(item);
        playerItems.Clear();

        if (players == null) return;

        for (int i = 0; i < players.Count; i++) {
            JsonData p = players[i];
            GameObject item = Instantiate(playerItemPrefab, playerListContent);
            item.SetActive(true);

            Text txt = item.GetComponent<Text>();
            txt.text = (string)p["player_name"];

            playerItems.Add(item);
        }
    }

    void OnStartGame() {
        NetworkManager.instance.SendGameStart();
    }

    void OnLeaveRoom() {
        NetworkManager.instance.SendLeaveRoom();
        ShowLobbyPanel();
    }

    void OnBackToLobby() {
        ShowLobbyPanel();
    }

    public void UpdateHUD(int health, int kills, int deaths, float time) {
        healthSlider.value = health;
        healthText.text = health + "/100";
        killsText.text = "Kills: " + kills;
        deathsText.text = "Deaths: " + deaths;

        int minutes = (int)time / 60;
        int seconds = (int)time % 60;
        timerText.text = string.Format("{0:00}:{1:00}", minutes, seconds);
    }
}
