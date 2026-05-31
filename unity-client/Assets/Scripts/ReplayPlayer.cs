using UnityEngine;
using System.Collections.Generic;

public class ReplayPlayer : MonoBehaviour {
    public GameObject tankPrefab;
    public GameObject bulletPrefab;
    public Transform[] spawnPoints;

    private ReplayData replayData;
    private Dictionary<string, GameObject> tankObjects = new Dictionary<string, GameObject>();
    private bool isPlaying = false;
    private bool isPaused = false;
    private float playbackSpeed = 1.0f;
    private float playbackTime = 0f;
    private int currentFrameIndex = 0;
    private int currentEventIndex = 0;

    public float PlaybackTime { get { return playbackTime; } }
    public float TotalDuration { get { return replayData != null ? replayData.gameDuration : 0; } }
    public bool IsPlaying { get { return isPlaying; } }
    public int CurrentFrame { get { return currentFrameIndex; } }
    public int TotalFrames { get { return replayData != null ? replayData.frames.Count : 0; } }

    public event System.Action<ReplayEvent> OnReplayEvent;
    public event System.Action OnReplayEnd;

    void Update() {
        if (!isPlaying || isPaused || replayData == null) return;

        playbackTime += Time.deltaTime * playbackSpeed;

        AdvanceToTime(playbackTime);

        if (playbackTime >= replayData.gameDuration) {
            isPlaying = false;
            OnReplayEnd?.Invoke();
        }
    }

    public void LoadReplay(ReplayData data) {
        StopReplay();
        replayData = data;
        currentFrameIndex = 0;
        currentEventIndex = 0;
        playbackTime = 0f;
        SpawnReplayTanks();
    }

    void SpawnReplayTanks() {
        ClearTanks();

        Color[] colors = { Color.red, Color.blue, Color.green, Color.yellow };

        for (int i = 0; i < replayData.playerCount; i++) {
            string pid = replayData.playerIds[i];
            if (string.IsNullOrEmpty(pid)) continue;

            Transform spawn = (i < spawnPoints.Length) ? spawnPoints[i] : spawnPoints[0];
            GameObject tankObj = Instantiate(tankPrefab, spawn.position, spawn.rotation);

            TankController tank = tankObj.GetComponent<TankController>();
            if (tank != null) {
                tank.playerId = pid;
                tank.playerName = pid;
                tank.isLocalPlayer = false;
                tank.SetColor(colors[i % colors.Length]);
            }

            tankObjects[pid] = tankObj;
        }
    }

    void ClearTanks() {
        foreach (var kv in tankObjects) {
            if (kv.Value != null) Destroy(kv.Value);
        }
        tankObjects.Clear();
    }

    public void Play() {
        if (replayData == null) return;
        isPlaying = true;
        isPaused = false;
    }

    public void Pause() {
        isPaused = true;
    }

    public void Resume() {
        isPaused = false;
    }

    public void StopReplay() {
        isPlaying = false;
        isPaused = false;
        playbackTime = 0f;
        currentFrameIndex = 0;
        currentEventIndex = 0;
        ClearTanks();
    }

    public void SetSpeed(float speed) {
        playbackSpeed = Mathf.Clamp(speed, 0.25f, 4.0f);
    }

    public void SeekToTime(float time) {
        playbackTime = Mathf.Clamp(time, 0f, replayData != null ? replayData.gameDuration : 0f);
        currentFrameIndex = 0;
        currentEventIndex = 0;
        ApplyFrame(GetClosestFrame(playbackTime));
        AdvanceToTime(playbackTime);
    }

    void AdvanceToTime(float time) {
        while (currentFrameIndex < replayData.frames.Count &&
               replayData.frames[currentFrameIndex].timestamp <= time) {
            ApplyFrame(replayData.frames[currentFrameIndex]);
            currentFrameIndex++;
        }

        while (currentEventIndex < replayData.events.Count &&
               replayData.events[currentEventIndex].timestamp <= time) {
            HandleEvent(replayData.events[currentEventIndex]);
            currentEventIndex++;
        }
    }

    void ApplyFrame(ReplayFrame frame) {
        if (frame == null) return;

        foreach (var kv in frame.players) {
            string pid = kv.Key;
            var snap = kv.Value;

            if (tankObjects.TryGetValue(pid, out GameObject tankObj)) {
                tankObj.transform.position = Vector3.Lerp(tankObj.transform.position, snap.position, 0.5f);
                tankObj.transform.rotation = Quaternion.Euler(0, snap.rotation, 0);

                TankController tank = tankObj.GetComponent<TankController>();
                if (tank != null) {
                    tank.health = snap.health;
                    if (!snap.alive && tank.is_alive) {
                        tank.Die();
                    }
                }
            }
        }
    }

    ReplayFrame GetClosestFrame(float time) {
        if (replayData.frames.Count == 0) return null;

        int closest = 0;
        float minDiff = Mathf.Abs(replayData.frames[0].timestamp - time);
        for (int i = 1; i < replayData.frames.Count; i++) {
            float diff = Mathf.Abs(replayData.frames[i].timestamp - time);
            if (diff < minDiff) {
                minDiff = diff;
                closest = i;
            }
        }
        return replayData.frames[closest];
    }

    void HandleEvent(ReplayEvent evt) {
        switch (evt.type) {
            case ReplayEventType.SHOOT:
                SpawnReplayBullet(evt.from, evt.to - evt.from);
                break;
            case ReplayEventType.HIT:
                break;
            case ReplayEventType.DEATH:
                if (tankObjects.TryGetValue(evt.shooterId, out GameObject deadTank)) {
                    TankController tank = deadTank.GetComponent<TankController>();
                    if (tank != null) tank.Die();
                }
                break;
        }
        OnReplayEvent?.Invoke(evt);
    }

    void SpawnReplayBullet(Vector3 from, Vector3 direction) {
        if (bulletPrefab != null) {
            GameObject bulletObj = Instantiate(bulletPrefab, from, Quaternion.LookRotation(direction));
            Bullet bullet = bulletObj.GetComponent<Bullet>();
            if (bullet != null) {
                bullet.shooterId = "replay";
                bullet.damage = 0;
                bullet.speed = 50f;
                bullet.direction = direction;
            }
        }
    }
}
