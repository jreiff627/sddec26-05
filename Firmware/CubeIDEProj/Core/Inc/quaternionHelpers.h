#ifndef QUATERNIONHELPERS_H_
#define QUATERNIONHELPERS_H_

#include <stdint.h>
#include <math.h>

float q[4];   // [qw, qx, qy, qz]

void initQuaternion(float q[4]);
void normalizeVector(float v[3]);
void normalizeQuaternion(float q[4]);
void quatMultiply(float a[4], float b[4], float out[4]);

#endif /* QUATERNIONHELPERS_H_ */
