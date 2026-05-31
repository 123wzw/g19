using UnityEngine;
using System.Collections.Generic;
using LitJson;

public class GameManager : MonoBehaviour {
    public static GameManager instance;

    public GameObject tankPrefab;
    public GameObject bulletPrefab;
    public Transform[] spawnPoints;

    public float gameDuration = 300f;
    public float sendPositionInterval = 0.1f;

    private Dictionary<string, TankController> tanks = new Dictionary<string, TankController>();
    private string localTankId;

    private int kills = 0;
    private int deaths = 0;
    private int health = 100;
    private float gameTimer = 0f;
    private bool gameRunning = false;
    private float positionSendTimer = 0f;
    private float statsSyncTimer = 0f;

    public int bulletDamage = 25;
    public float bulletSpeed = 50f;

    void Awake() {
        if (instance == null) {
            instance = this;
            DontDestroyOnLoad(gameObject);
        } else {
            Destroy(gameObject);
        }
    }

    void Start() {
        NetworkManager.instance.OnGameStart += OnGameStart;
        NetworkManager.instance.OnGameOver += OnGameOver;
        NetworkManager.instance.OnPlayerPosition += OnPlayerPosition;
        NetworkManager.instance.OnPlayerRotation += OnPlayerRotation;
        NetworkManager.instance.OnShoot += OnPlayerShoot;
        NetworkManager.instance.OnHit += OnPlayerHit;
        NetworkManager.instance.OnPlayerDead += OnPlayerDead;
    }

    void Update() {
        if (gameRunning) {
            gameTimer += Time.deltaTime;
            positionSendTimer += Time.deltaTime;
            statsSyncTimer += Time.deltaTime;

            if (positionSendTimer >= sendPositionInterval) {
                positionSendTimer = 0f;
                SendLocalPosition();
            }

            if (statsSyncTimer >= 1f) {
                statsSyncTimer = 0f;
                NetworkManager.instance.SendStatsSync(gameTimer);
            }

            if (UIManager.instance != null) {
                UIManager.instance.UpdateHUD(health, kills, deaths, gameTimer);
            }

            if (gameTimer >= gameDuration) {
                gameRunning = false;
            }
        }
    }

    void OnGameStart(JsonData data) {
        Debug.Log("Game started!");
        gameRunning = true;
        gameTimer = 0f;
        kills = 0;
        deaths = 0;
        health = 100;

        tanks.Clear();

        JsonData players = data["players"];
        for (int i = 0; i < players.Count; i++) {
            JsonData p = players[i];
            string playerId = (string)p["player_id"];
            string playerName = (string)p["player_name"];
            int spawnIndex = (int)p["spawn_index"];

            SpawnTank(playerId, playerName, spawnIndex);

            if (playerId == NetworkManager.instance.localPlayerId) {
                localTankId = playerId;
                tanks[playerId].isLocalPlayer = true;
            }
        }

        if (UIManager.instance != null) {
            UIManager.instance.ShowGameHUD();
        }
    }

    void OnGameOver(JsonData data) {
        gameRunning = false;
        string winnerId = (string)data["winner_id"];
        string winnerName = (string)data["winner_name"];
        float totalTime = (float)(double)data["total_time"];

        string stats = string.Format(
            "Your Stats:\nKills: {0}\nDeaths: {1}\nTime: {2:F1}s",
            kills, deaths, totalTime
        );

        foreach (var tank in tanks.Values) {
            Destroy(tank.gameObject);
        }
        tanks.Clear();

        if (UIManager.instance != null) {
            UIManager.instance.ShowGameOverPanel(winnerName, stats);
        }
    }

    void SpawnTank(string playerId, string playerName, int spawnIndex) {
        if (spawnIndex >= spawnPoints.Length) spawnIndex = 0;
        Transform spawn = spawnPoints[spawnIndex];

        GameObject tankObj = Instantiate(tankPrefab, spawn.position, spawn.rotation);
        TankController tank = tankObj.GetComponent<TankController>();
        tank.playerId = playerId;
        tank.playerName = playerName;
        tank.health = 100;
        tank.SetColor(GetPlayerColor(spawnIndex));

        tanks[playerId] = tank;
    }

    Color GetPlayerColor(int index) {
        Color[] colors = { Color.red, Color.blue, Color.green, Color.yellow };
        return colors[index % colors.Length];
    }

    void SendLocalPosition() {
        if (tanks.TryGetValue(localTankId, out TankController tank)) {
            NetworkManager.instance.SendPlayerPosition(tank.transform.position);
            NetworkManager.instance.SendPlayerRotation(tank.transform.eulerAngles.y);
        }
    }

    void OnPlayerPosition(JsonData data) {
        string playerId = (string)data["player_id"];
        if (playerId == localTankId) return;

        Vector3 pos = new Vector3(
            (float)(double)data["position"]["x"],
            (float)(double)data["position"]["y"],
            (float)(double)data["position"]["z"]
        );

        if (tanks.TryGetValue(playerId, out TankController tank)) {
            tank.SetTargetPosition(pos);
        }
    }

    void OnPlayerRotation(JsonData data) {
        string playerId = (string)data["player_id"];
        if (playerId == localTankId) return;

        float rot = (float)(double)data["rotation"];

        if (tanks.TryGetValue(playerId, out TankController tank)) {
            tank.SetTargetRotation(rot);
        }
    }

    public void OnLocalShoot(Vector3 from, Vector3 direction) {
        Vector3 to = from + direction * 100f;
        NetworkManager.instance.SendShoot(from, to);

        SpawnBullet(localTankId, from, direction);
    }

    void OnPlayerShoot(JsonData data) {
        string shooterId = (string)data["shooter_id"];
        if (shooterId == localTankId) return;

        Vector3 from = new Vector3(
            (float)(double)data["from"]["x"],
            (float)(double)data["from"]["y"],
            (float)(double)data["from"]["z"]
        );
        Vector3 to = new Vector3(
            (float)(double)data["to"]["x"],
            (float)(double)data["to"]["y"],
            (float)(double)data["to"]["z"]
        );

        Vector3 dir = (to - from).normalized;
        SpawnBullet(shooterId, from, dir);
    }

    void SpawnBullet(string shooterId, Vector3 from, Vector3 direction) {
        GameObject bulletObj = Instantiate(bulletPrefab, from, Quaternion.LookRotation(direction));
        Bullet bullet = bulletObj.GetComponent<Bullet>();
        bullet.shooterId = shooterId;
        bullet.damage = bulletDamage;
        bullet.speed = bulletSpeed;
        bullet.direction = direction;
    }

    public void OnBulletHit(string shooterId, string targetId) {
        if (shooterId == localTankId && targetId != localTankId) {
            NetworkManager.instance.SendHit(targetId, bulletDamage);
        }
    }

    void OnPlayerHit(JsonData data) {
        string targetId = (string)data["target_id"];
        int remainingHealth = (int)data["remaining_health"];

        if (targetId == localTankId) {
            health = remainingHealth;
            if (tanks.TryGetValue(localTankId, out TankController tank)) {
                tank.health = health;
            }
        } else {
            if (tanks.TryGetValue(targetId, out TankController tank)) {
                tank.health = remainingHealth;
            }
        }
    }

    void OnPlayerDead(JsonData data) {
        string playerId = (string)data["player_id"];
        string killerId = (string)data["killer_id"];

        if (playerId == localTankId) {
            deaths++;
            health = 0;
            if (tanks.TryGetValue(localTankId, out TankController tank)) {
                tank.Die();
            }
        } else if (killerId == localTankId) {
            kills++;
        }

        if (tanks.TryGetValue(playerId, out TankController deadTank)) {
            deadTank.Die();
        }
    }

    public TankController GetLocalTank() {
        if (tanks.TryGetValue(localTankId, out TankController tank)) {
            return tank;
        }
        return null;
    }

    public bool IsGameRunning() {
        return gameRunning;
    }
}
