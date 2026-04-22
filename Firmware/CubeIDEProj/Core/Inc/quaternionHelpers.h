#ifndef QUATERNIONHELPERS_H_
#define QUATERNIONHELPERS_H_

#include <stdint.h>
#include <math.h>

extern float q[4];   // [qw, qx, qy, qz]

void initQuaternion(float q[4]);
void normalizeVector(float v[3]);
void normalizeQuaternion(float q[4]);
void quatMultiply(float a[4], float b[4], float out[4]);
void madgwickUpdateIMU(float q[4], float gx, float gy, float gz, float ax, float ay, float az,float beta, float dt);

void quatToEuler(float q[4], float *roll, float *pitch, float *yaw);
void alignQuaternionToGravity(float q[4]);
void slerpQuaternion(float qa[4], float qb[4], float t, float out[4]);
#endif /* QUATERNIONHELPERS_H_ */
