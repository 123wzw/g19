using UnityEngine;
using UnityEngine.UI;
using System.Collections;
using System.IO;
using System.Net.Sockets;
using System.Text;
using LitJson;

public class ReplayUI : MonoBehaviour {
    public static ReplayUI instance;

    public GameObject replayPanel;
    public Slider progressSlider;
    public Text timeText;
    public Text speedText;
    public Button playButton;
    public Button pauseButton;
    public Button stopButton;
    public Button speedUpButton;
    public Button speedDownButton;
    public Button downloadButton;
    public InputField roomIdInput;
    public Text statusText;

    private ReplayPlayer replayPlayer;
    private string pendingReplayRoomId;

    void Awake() {
        if (instance == null) instance = this;
    }

    void Start() {
        playButton.onClick.AddListener(OnPlay);
        pauseButton.onClick.AddListener(OnPause);
        stopButton.onClick.AddListener(OnStop);
        speedUpButton.onClick.AddListener(OnSpeedUp);
        speedDownButton.onClick.AddListener(OnSpeedDown);
        downloadButton.onClick.AddListener(OnDownloadReplay);

        if (replayPanel != null) {
            replayPanel.SetActive(false);
        }
    }

    void Update() {
        if (replayPlayer != null && replayPlayer.IsPlaying) {
            if (progressSlider != null) {
                progressSlider.value = replayPlayer.PlaybackTime / replayPlayer.TotalDuration;
            }
            if (timeText != null) {
                float t = replayPlayer.PlaybackTime;
                timeText.text = string.Format("{0:00}:{1:00} / {2:00}:{3:00}",
                    (int)t / 60, (int)t % 60,
                    (int)replayPlayer.TotalDuration / 60, (int)replayPlayer.TotalDuration % 60);
            }
        }
    }

    public void ShowReplayPanel() {
        if (replayPanel != null) {
            replayPanel.SetActive(true);
        }
    }

    public void HideReplayPanel() {
        if (replayPanel != null) {
            replayPanel.SetActive(false);
        }
    }

    public void SetReplayPlayer(ReplayPlayer player) {
        replayPlayer = player;
    }

    public void RequestReplay(string roomId) {
        pendingReplayRoomId = roomId;
        NetworkManager.instance.SendReplayRequest(roomId);
        NetworkManager.instance.OnReplayData += OnReplayDataAck;

        if (statusText != null) {
            statusText.text = "请求回放数据...";
        }
    }

    void OnReplayDataAck(JsonData data) {
        NetworkManager.instance.OnReplayData -= OnReplayDataAck;

        if (data.ContainsKey("success") && (bool)data["success"]) {
            string roomId = (string)data["room_id"];
            int frameCount = data.ContainsKey("frame_count") ? (int)data["frame_count"] : 0;
            float duration = data.ContainsKey("game_duration") ? (float)(double)data["game_duration"] : 0;

            if (statusText != null) {
                statusText.text = string.Format("回放已加载: {0}帧, {1:F1}秒", frameCount, duration);
            }
            ShowReplayPanel();
        } else {
            if (statusText != null) {
                statusText.text = "回放数据不可用";
            }
        }
    }

    public void LoadReplayFromBytes(byte[] data) {
        var replayData = ReplayData.FromBytes(data);
        if (replayData != null && replayPlayer != null) {
            replayPlayer.LoadReplay(replayData);
            ShowReplayPanel();
            if (statusText != null) {
                statusText.text = string.Format("回放已加载: {0}帧, {1:F1}秒", replayData.frames.Count, replayData.gameDuration);
            }
        } else {
            if (statusText != null) {
                statusText.text = "回放数据解析失败";
            }
        }
    }

    void OnPlay() {
        if (replayPlayer != null) replayPlayer.Play();
    }

    void OnPause() {
        if (replayPlayer != null) replayPlayer.Pause();
    }

    void OnStop() {
        if (replayPlayer != null) replayPlayer.StopReplay();
        HideReplayPanel();
    }

    void OnSpeedUp() {
        if (replayPlayer != null) {
            replayPlayer.SetSpeed(replayPlayer.playbackSpeed * 1.5f);
            UpdateSpeedText();
        }
    }

    void OnSpeedDown() {
        if (replayPlayer != null) {
            replayPlayer.SetSpeed(replayPlayer.playbackSpeed / 1.5f);
            UpdateSpeedText();
        }
    }

    void UpdateSpeedText() {
        if (speedText != null && replayPlayer != null) {
            speedText.text = replayPlayer.playbackSpeed.ToString("0.0") + "x";
        }
    }

    void OnDownloadReplay() {
        string roomId = roomIdInput != null ? roomIdInput.text.Trim() : "";
        if (!string.IsNullOrEmpty(roomId)) {
            RequestReplay(roomId);
        }
    }
}
