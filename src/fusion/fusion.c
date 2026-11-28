#include "edev/fusion/fusion.h"
#include <math.h>

#define RAD2DEG 57.29577951f

void edev_fusion_init(edev_fusion_t *f, float alpha) {

    if (!f) return;
    
    f->pitch = f->roll = 0.0f;
    f->alpha = alpha;
    f->initialized = 0;
}

void edev_fusion_update(edev_fusion_t *f,
                        float ax, float ay, float az,
                        float gx, float gy, float dt) {

    if (!f || dt <= 0.0f) return;

    /* Tilt from gravity direction */
    float acc_roll  = atan2f(ay, az) * RAD2DEG;
    float acc_pitch = atan2f(-ax, sqrtf(ay * ay + az * az)) * RAD2DEG;

    if (!f->initialized) {          /* start from the accelerometer angle */
        
        f->roll = acc_roll;
        f->pitch = acc_pitch;
        f->initialized = 1;
        return;
    }

    /* Integrate gyro, then pull toward the accelerometer angle */
    f->roll  = f->alpha * (f->roll  + gx * dt) + (1.0f - f->alpha) * acc_roll;
    f->pitch = f->alpha * (f->pitch + gy * dt) + (1.0f - f->alpha) * acc_pitch;
}