#include "quaternionHelpers.h"
#include "ICM40609.h"

angle_mode_type angle_type;
float           q[4];

///////////////////////////////////////////////////////////////
/// Function: initQuaternion
///
/// Description:
/// Initializes a quaternion to represent no rotation.
///
/// Inputs:
/// q[4] - Quaternion array [qw, qx, qy, qz]
///
/// Outputs:
/// q[4] - Initialized quaternion [1, 0, 0, 0]
///
///////////////////////////////////////////////////////////////
void initQuaternion(float q[4])
{
    q[0] = 1.0f;
    q[1] = 0.0f;
    q[2] = 0.0f;
    q[3] = 0.0f;

    //default angle mode is degree
    angle_type = DEGREE;
}

///////////////////////////////////////////////////////////////
/// Function: normalizeQuaternion
///
/// Description:Normalizes a quaternion so that its magnitude equals 1.
/// This ensures the quaternion represents a valid rotation.
///
/// Inputs:
/// q[4]  - Quaternion array [qw, qx, qy, qz] (unitless)
///
/// Outputs:
/// q[4]  - Normalized quaternion (modified in place)
///
///////////////////////////////////////////////////////////////
void normalizeQuaternion(float q[4])
{
    float norm;

    norm = sqrtf(q[0]*q[0] + q[1]*q[1] + q[2]*q[2] + q[3]*q[3]);

    if(norm == 0.0f) return;

    q[0] /= norm;
    q[1] /= norm;
    q[2] /= norm;
    q[3] /= norm;
}

///////////////////////////////////////////////////////////////
/// Function: normalizeVector
///
/// Description:Normalizes a 3-element vector so that its magnitude equals 1.
/// Use case for the accelerometer and gyro raw values
///
/// Inputs:
/// v[3] - Vector array [x, y, z] (unitless after normalization)
///
/// Outputs:
/// v[3] - Normalized vector (modified in place)
///
///////////////////////////////////////////////////////////////
void normalizeVector(float v[3])
{
    float norm;

    norm = sqrtf(v[0]*v[0] + v[1]*v[1] + v[2]*v[2]);

    if(norm == 0.0f) return;

    v[0] /= norm;
    v[1] /= norm;
    v[2] /= norm;
}

///////////////////////////////////////////////////////////////
/// Function: quatMultiply
///
/// Description:
/// Performs quaternion multiplication between two quaternions.
/// This is used to combine rotations or apply angular velocity updates in quaternion kinematics.
///
/// Inputs:
/// a[4] - First quaternion [qw, qx, qy, qz] (unitless)
/// b[4] - Second quaternion [qw, qx, qy, qz] (unitless)
///
/// Outputs:
/// out[4] - Resulting quaternion product (unitless)
///3
///////////////////////////////////////////////////////////////
void quatMultiply(float a[4], float b[4], float out[4])
{
    out[0] = a[0]*b[0] - a[1]*b[1] - a[2]*b[2] - a[3]*b[3];
    out[1] = a[0]*b[1] + a[1]*b[0] + a[2]*b[3] - a[3]*b[2];
    out[2] = a[0]*b[2] - a[1]*b[3] + a[2]*b[0] + a[3]*b[1];
    out[3] = a[0]*b[3] + a[1]*b[2] - a[2]*b[1] + a[3]*b[0];
}


///////////////////////////////////////////////////////////////
/// Function: madgwickUpdateIMU
///
/// Description: Updates the orientation quaternion using gyroscope and
/// accelerometer measurements with the Madgwick filter.
///
/// Inputs:
/// q[4] - Current orientation quaternion [qw qx qy qz] (unitless)
/// gx - Angular velocity about X axis (rad/s)
/// gy - Angular velocity about Y axis (rad/s)
/// gz - Angular velocity about Z axis (rad/s)
/// ax - Acceleration along X axis (m/s^2)
/// ay - Acceleration along Y axis (m/s^2)
/// az - Acceleration along Z axis (m/s^2)
/// beta - Madgwick filter gain (unitless)
/// dt   - Time step (seconds)
///
/// Outputs:
/// q[4] - Updated orientation quaternion
///
///////////////////////////////////////////////////////////////
void madgwickUpdateIMU(float q[4], float gx, float gy, float gz, float ax, float ay, float az,float beta, float dt)
{
    float recipNorm; //reciprocal of the norm
    float s0, s1, s2, s3; //gradients correction
    float qDot1, qDot2, qDot3, qDot4; //quat derivatives

    float _2q0 = 2.0f*q[0];
    float _2q1 = 2.0f*q[1];
    float _2q2 = 2.0f*q[2];
    float _2q3 = 2.0f*q[3];
    float _4q0 = 4.0f*q[0];
    float _4q1 = 4.0f*q[1];
    float _4q2 = 4.0f*q[2];
    float _8q1 = 8.0f*q[1];
    float _8q2 = 8.0f*q[2];

    float q0q0 = q[0]*q[0];
    float q1q1 = q[1]*q[1];
    float q2q2 = q[2]*q[2];
    float q3q3 = q[3]*q[3];

    //normalize accelerometer & avoid zero devision
    float accelNorm = sqrtf(ax*ax + ay*ay + az*az);
    if (accelNorm == 0.0f) return;
    recipNorm = 1.0f / accelNorm;
    ax *= recipNorm;
    ay *= recipNorm;
    az *= recipNorm;

    //estimate error between quat (computed)  gravity and accel (measured) gravity
    s0 = _4q0*q2q2 + _2q2*ax + _4q0*q1q1 - _2q1*ay;
    s1 = _4q1*q3q3 - _2q3*ax + 4.0f*q0q0*q[1] - _2q0*ay - _4q1 + _8q1*q1q1 + _8q1*q2q2 + _4q1*az;
    s2 = 4.0f*q0q0*q[2] + _2q0*ax + _4q2*q3q3 - _2q3*ay - _4q2 + _8q2*q1q1 + _8q2*q2q2 + _4q2*az;
    s3 = 4.0f*q1q1*q[3] - _2q1*ax + 4.0f*q2q2*q[3] - _2q2*ay;

    //normalize again
    float gradNorm = sqrtf(s0*s0 + s1*s1 + s2*s2 + s3*s3);
    if (gradNorm < 1e-6f) return;
    recipNorm = 1.0f / gradNorm;
    s0 *= recipNorm;
    s1 *= recipNorm;
    s2 *= recipNorm;
    s3 *= recipNorm;

    //derivative to correct gyro error with accel
    qDot1 = 0.5f*(-q[1]*gx - q[2]*gy - q[3]*gz) - beta*s0;
    qDot2 = 0.5f*( q[0]*gx + q[2]*gz - q[3]*gy) - beta*s1;
    qDot3 = 0.5f*( q[0]*gy - q[1]*gz + q[3]*gx) - beta*s2;
    qDot4 = 0.5f*( q[0]*gz + q[1]*gy - q[2]*gx) - beta*s3;

    //integrate to update quat derivative
    q[0] += qDot1 * dt;
    q[1] += qDot2 * dt;
    q[2] += qDot3 * dt;
    q[3] += qDot4 * dt;

    //normalize again because can't get enough of that
    normalizeQuaternion(q);
}


///////////////////////////////////////////////////////////////
/// Function: getAngleMode
///
/// Description: Return whether the roll, pitch, and yaw
/// are in degrees or radians
///
/// Inputs:
/// None
///
/// Outputs:
/// angle  - The character string being sent, either degree
///          or radians.
///
///////////////////////////////////////////////////////////////
void getAngleMode(char* angle)
{
    switch( angle_type )
    {
        case DEGREE:
        {
            strcpy(angle, "Degree");
            break;
        }
        case RADIAN:
        {
            strcpy(angle, "Radian");
            break;
        }
        default:
        {
            strcpy(angle, "Degree");   
            break;
        }
    }
}


///////////////////////////////////////////////////////////////
/// Function: getSmoothedQuaternion
///
/// Description: Read raw IMU data and convert it to a
/// smoothed quaternion.
///
/// Inputs:
/// qa[4]    - Smoothed Unit quaternion [qw, qx, qy, qz]
/// q[4]     - Unit quaternion [qw, qx, qy, qz]
/// dt       - Time since sending the previous quat
///
/// Outputs:
/// None
///
///////////////////////////////////////////////////////////////
void getSmoothedQuaternion(float *qa, float *q, float dt)
{
    int16_t raw[7] = {0};
    float imuData[7] = {0};

    IMU_ReadDataDirect(raw);
    IMU_ScaleData(raw, imuData);

    float gx_rad = imuData[3] * (M_PI / 180.0f);
    float gy_rad = imuData[4] * (M_PI / 180.0f);
    float gz_rad = imuData[5] * (M_PI / 180.0f);

    madgwickUpdateIMU(q, gx_rad , gy_rad, gz_rad, imuData[0], imuData[1], imuData[2], 0.25f, dt);
    slerpQuaternion(qa, q, 0.3f, qa);
}


///////////////////////////////////////////////////////////////
/// Function: getRollPitchYaw
///
/// Description: Get the current roll, pitch, and yaw in
/// the specified angle type.
///
/// Inputs:
/// q[4]     - Unit quaternion [qw, qx, qy, qz]
///
/// Outputs:
/// roll    - Rotation about X axis
/// pitch   - Rotation about Y axis
/// yaw     - Rotation about Z axis
///
///////////////////////////////////////////////////////////////
void getRollPitchYaw(float q[4], float *roll, float *pitch, float *yaw)
{    
    switch( angle_type )
    {
        case DEGREE:
        {
            quatToDeg(q, roll, pitch, yaw);        
            break;
        }
        case RADIAN:
        {
            quatToEuler(q, roll, pitch, yaw);
            break;
        }
        default:
        {
            quatToDeg(q, roll, pitch, yaw);        
            break;
        }
    }
}


///////////////////////////////////////////////////////////////
/// Function: quatToEuler
///
/// Description: Converts a unit quaternion to Euler angles
/// using the ZYX (yaw-pitch-roll) convention.
///
/// Inputs:
/// q[4]    - Unit quaternion [qw, qx, qy, qz]
///
/// Outputs:
/// roll    - Rotation about X axis (radians)
/// pitch   - Rotation about Y axis (radians)
/// yaw     - Rotation about Z axis (radians)
///
///////////////////////////////////////////////////////////////
void quatToEuler(float q[4], float *roll, float *pitch, float *yaw)
{
    // Roll (X-axis)
    float sinr_cosp = 2.0f * (q[0]*q[1] + q[2]*q[3]);
    float cosr_cosp = 1.0f - 2.0f * (q[1]*q[1] + q[2]*q[2]);
    *roll = atan2f(sinr_cosp, cosr_cosp);

    // Pitch (Y-axis)
    float sinp = 2.0f * (q[0]*q[2] - q[3]*q[1]);
    sinp = fmaxf(-1.0f, fminf(1.0f, sinp));
    *pitch = asinf(sinp);

    // Yaw (Z-axis)
    float siny_cosp = 2.0f * (q[0]*q[3] + q[1]*q[2]);
    float cosy_cosp = 1.0f - 2.0f * (q[2]*q[2] + q[3]*q[3]);
    *yaw = atan2f(siny_cosp, cosy_cosp);
}


///////////////////////////////////////////////////////////////
/// Function: quatToDeg
///
/// Description: Converts a unit quaternion to Degrees
/// using the ZYX (yaw-pitch-roll) convention.
///
/// Inputs:
/// q[4]    - Unit quaternion [qw, qx, qy, qz]
///
/// Outputs:
/// roll    - Rotation about X axis (degrees)
/// pitch   - Rotation about Y axis (degrees)
/// yaw     - Rotation about Z axis (degrees)
///
///////////////////////////////////////////////////////////////
void quatToDeg(float q[4], float *roll, float *pitch, float *yaw)
{
    quatToEuler(q, roll,  pitch,  yaw);
    *roll  = *roll  * (180.0f / M_PI);
    *pitch = *pitch * (180.0f / M_PI);
    *yaw   = *yaw   * (180.0f / M_PI);
}


void alignQuaternionToGravity(float q[4])
{
    int16_t raw[7] = {0};
    float imuData[7] = {0};

    // Average a few readings to get stable gravity vector
    float ax_avg = 0, ay_avg = 0, az_avg = 0;
    const int NUM_SAMPLES = 20;

    for (int i = 0; i < NUM_SAMPLES; i++)
    {
        IMU_ReadDataDirect(raw);
        IMU_ScaleData(raw, imuData);
        ax_avg += imuData[0];
        ay_avg += imuData[1];
        az_avg += imuData[2];
        HAL_Delay(5); // wait for fresh samples
    }

    ax_avg /= NUM_SAMPLES;
    ay_avg /= NUM_SAMPLES;
    az_avg /= NUM_SAMPLES;

    // Normalize gravity vector
    float norm = sqrtf(ax_avg*ax_avg + ay_avg*ay_avg + az_avg*az_avg);
    if (norm < 0.1f) {
        // Accel unusable, fall back to identity
        q[0]=1.0f; q[1]=0.0f; q[2]=0.0f; q[3]=0.0f;
        return;
    }
    ax_avg /= norm;
    ay_avg /= norm;
    az_avg /= norm;

    // Compute the rotation from world-Z [0,0,1] to measured gravity
    // Using the half-angle formula for this specific case
    // cross product of [0,0,1] and [ax,ay,az] gives rotation axis
    float cx = -ay_avg; // cross(world_z, gravity)
    float cy =  ax_avg;
    float cz =  0.0f;
    float dot = az_avg; // dot([0,0,1], [ax,ay,az])

    // dot = cos(angle), build quaternion
    q[0] = sqrtf(fmaxf(0.0f, (1.0f + dot) * 0.5f)); // cos(angle/2)
    float s = sqrtf(fmaxf(0.0f, (1.0f - dot) * 0.5f));
    float axis_norm = sqrtf(cx*cx + cy*cy + cz*cz);

    if (axis_norm < 1e-6f) {
        // Already aligned or flipped 180 degrees
        if (dot > 0.0f) {
            q[0]=1.0f; q[1]=0.0f; q[2]=0.0f; q[3]=0.0f; // identity
        } else {
            q[0]=0.0f; q[1]=1.0f; q[2]=0.0f; q[3]=0.0f; // 180 flip
        }
        return;
    }

    q[1] = s * cx / axis_norm;
    q[2] = s * cy / axis_norm;
    q[3] = s * cz / axis_norm;
}


///////////////////////////////////////////////////////////////
/// Function: slerpQuaternion
///
/// Description: Spherical linear interpolation between two quaternions.
/// Used as a low-pass filter on orientation output before streaming.
///
/// Inputs:
/// qa[4]  - Current (smoothed) quaternion
/// qb[4]  - New raw quaternion from Madgwick
/// t      - Blend factor [0.0 = no update, 1.0 = full snap]
///           Typical range: 0.05 – 0.2 for smoothing
///
/// Outputs:
/// out[4] - Interpolated quaternion
///
///////////////////////////////////////////////////////////////
void slerpQuaternion(float qa[4], float qb[4], float t, float out[4])
{
    float dot = qa[0]*qb[0] + qa[1]*qb[1] + qa[2]*qb[2] + qa[3]*qb[3];

    // If dot is negative, negate qb to take the shorter arc
    float qb_[4];
    if (dot < 0.0f)
    {
        dot = -dot;
        qb_[0] = -qb[0];
        qb_[1] = -qb[1];
        qb_[2] = -qb[2];
        qb_[3] = -qb[3];
    }
    else
    {
        qb_[0] = qb[0];
        qb_[1] = qb[1];
        qb_[2] = qb[2];
        qb_[3] = qb[3];
    }

    // Clamp dot to valid acos range
    if (dot > 0.9995f)
    {
        // use linear interpolation to avoid div/0
        out[0] = qa[0] + t * (qb_[0] - qa[0]);
        out[1] = qa[1] + t * (qb_[1] - qa[1]);
        out[2] = qa[2] + t * (qb_[2] - qa[2]);
        out[3] = qa[3] + t * (qb_[3] - qa[3]);
        normalizeQuaternion(out);
        return;
    }

    float theta_0 = acosf(dot);          // angle between quaternions
    float theta   = theta_0 * t;         // scaled angle
    float sin_t   = sinf(theta);
    float sin_t0  = sinf(theta_0);

    float s0 = cosf(theta) - dot * sin_t / sin_t0;
    float s1 = sin_t / sin_t0;

    out[0] = s0*qa[0] + s1*qb_[0];
    out[1] = s0*qa[1] + s1*qb_[1];
    out[2] = s0*qa[2] + s1*qb_[2];
    out[3] = s0*qa[3] + s1*qb_[3];

    normalizeQuaternion(out);
}


///////////////////////////////////////////////////////////////
/// Function: setAngleMode
///
/// Description: Set roll, pitch, and yaw as either degrees
/// or radians.
///
/// Inputs:
/// type   - Angle mode type (degrees or radians)
///
/// Outputs:
/// None
///
///////////////////////////////////////////////////////////////
void setAngleMode( int type )
{
    switch( type )
    {
        case 0:
        {
            angle_type = DEGREE;
            break;
        }
        case 1:
        {
            angle_type = RADIAN;
            break;
        }
        default:
        {
            angle_type = DEGREE;
            break;
        }
    }
}
