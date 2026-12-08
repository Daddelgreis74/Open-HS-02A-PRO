#ifndef IMU_H
#define IMU_H

#include <stdint.h>

typedef enum {
    IMU_NONE   = 0,
    IMU_MSA311 = 1,
    IMU_KXTJ3  = 2
} imu_type_t;

imu_type_t imu_init(void);
int imu_read_xyz(imu_type_t type, int16_t *x, int16_t *y, int16_t *z);

#endif /* IMU_H */
