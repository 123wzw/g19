using UnityEngine;
using UnityEngine.UI;

public class TankController : MonoBehaviour {
    public string playerId;
    public string playerName;
    public bool isLocalPlayer = false;
    public int health = 100;
    public float moveSpeed = 8f;
    public float rotationSpeed = 120f;
    public float turretRotationSpeed = 2f;

    public Transform turret;
    public Transform firePoint;
    public GameObject explosionPrefab;
    public Slider healthBar;
    public Text playerNameText;

    private Vector3 targetPosition;
    private float targetRotation;
    private float currentTurretAngle;
    private bool isDead = false;
    private float lastShootTime;
    public float shootCooldown = 0.5f;

    public Color tankColor;
    public MeshRenderer[] bodyRenderers;

    void Start() {
        targetPosition = transform.position;
        targetRotation = transform.eulerAngles.y;

        if (playerNameText != null) {
            playerNameText.text = playerName;
        }

        SetColor(tankColor);
    }

    void Update() {
        if (isDead) return;

        if (playerNameText != null) {
            playerNameText.transform.rotation = Camera.main.transform.rotation;
        }

        if (healthBar != null) {
            healthBar.value = health;
        }

        if (isLocalPlayer) {
            HandleLocalInput();
        } else {
            HandleRemoteUpdate();
        }
    }

    void HandleLocalInput() {
        if (!GameManager.instance.IsGameRunning()) return;

        float moveInput = Input.GetAxis("Vertical");
        float rotInput = Input.GetAxis("Horizontal");

        transform.Translate(Vector3.forward * moveInput * moveSpeed * Time.deltaTime);
        transform.Rotate(Vector3.up, rotInput * rotationSpeed * Time.deltaTime);

        HandleTurretRotation();

        if (Input.GetMouseButtonDown(0) && Time.time - lastShootTime > shootCooldown) {
            Shoot();
            lastShootTime = Time.time;
        }
    }

    void HandleTurretRotation() {
        Ray ray = Camera.main.ScreenPointToRay(Input.mousePosition);
        Plane plane = new Plane(Vector3.up, turret.position);
        if (plane.Raycast(ray, out float distance)) {
            Vector3 hitPoint = ray.GetPoint(distance);
            Vector3 lookDir = hitPoint - turret.position;
            lookDir.y = 0;
            if (lookDir.sqrMagnitude > 0.01f) {
                Quaternion targetRot = Quaternion.LookRotation(lookDir);
                turret.rotation = Quaternion.Lerp(turret.rotation, targetRot, turretRotationSpeed * Time.deltaTime);
            }
        }
    }

    void Shoot() {
        Vector3 from = firePoint.position;
        Vector3 dir = firePoint.forward;
        GameManager.instance.OnLocalShoot(from, dir);
    }

    void HandleRemoteUpdate() {
        transform.position = Vector3.Lerp(transform.position, targetPosition, 10f * Time.deltaTime);

        Quaternion targetRot = Quaternion.Euler(0, targetRotation, 0);
        transform.rotation = Quaternion.Lerp(transform.rotation, targetRot, 10f * Time.deltaTime);
    }

    public void SetTargetPosition(Vector3 pos) {
        targetPosition = pos;
    }

    public void SetTargetRotation(float rot) {
        targetRotation = rot;
    }

    public void SetColor(Color color) {
        tankColor = color;
        foreach (var renderer in bodyRenderers) {
            if (renderer != null) {
                renderer.material.color = color;
            }
        }
    }

    public void Die() {
        if (isDead) return;
        isDead = true;

        if (explosionPrefab != null) {
            Instantiate(explosionPrefab, transform.position, Quaternion.identity);
        }

        Collider[] cols = GetComponentsInChildren<Collider>();
        foreach (var col in cols) {
            col.enabled = false;
        }

        Renderer[] renderers = GetComponentsInChildren<Renderer>();
        foreach (var r in renderers) {
            r.enabled = false;
        }
    }

    void OnCollisionEnter(Collision collision) {
        if (!isLocalPlayer || isDead) return;

        Bullet bullet = collision.collider.GetComponent<Bullet>();
        if (bullet != null && bullet.shooterId != playerId) {
            GameManager.instance.OnBulletHit(bullet.shooterId, playerId);
            Destroy(bullet.gameObject);
        }
    }
}
