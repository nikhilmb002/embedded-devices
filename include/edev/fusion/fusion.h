#ifndef EDEV_FUSION_H
#define EDEV_FUSION_H

/* Complementary filter for pitch and roll (degrees).
 * Yaw is not provided: without a magnetometer it would drift. */
typedef struct {
    float pitch;      /* rotation about Y, degrees */
    float roll;       /* rotation about X, degrees */
    float alpha;      /* gyro weight, typically 0.96..0.99 */
    int   initialized;
} edev_fusion_t;

void edev_fusion_init(edev_fusion_t *f, float alpha);

/* ax, ay, az in g (any consistent unit); gx, gy in degrees/second; dt in seconds. */
void edev_fusion_update(edev_fusion_t *f,
                        float ax, float ay, float az,
                        float gx, float gy, float dt);

#endif