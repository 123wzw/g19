using UnityEngine;

public class Bullet : MonoBehaviour {
    public string shooterId;
    public int damage = 25;
    public float speed = 50f;
    public Vector3 direction;
    public float lifetime = 3f;

    private float timer;
    public GameObject hitEffectPrefab;

    void Start() {
        timer = 0;
    }

    void Update() {
        transform.position += direction * speed * Time.deltaTime;
        timer += Time.deltaTime;

        if (timer >= lifetime) {
            Destroy(gameObject);
        }
    }

    void OnCollisionEnter(Collision collision) {
        if (hitEffectPrefab != null) {
            Instantiate(hitEffectPrefab, transform.position, Quaternion.identity);
        }

        TankController tank = collision.collider.GetComponent<TankController>();
        if (tank != null && tank.playerId != shooterId) {
            GameManager.instance.OnBulletHit(shooterId, tank.playerId);
        }

        Destroy(gameObject);
    }
}
