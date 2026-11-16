#include "M24512.h"
extern I2C_HandleTypeDef hi2c3;

// I2C3
static void i2c3_lock(void)
{
    if (i2c3_mutexHandle && osKernelGetState() == osKernelRunning)
        osMutexAcquire(i2c3_mutexHandle, osWaitForever);
}
static void i2c3_unlock(void)
{
    if (i2c3_mutexHandle && osKernelGetState() == osKernelRunning)
        osMutexRelease(i2c3_mutexHandle);
}

static int I2C3_ReadBytes(uint8_t devAddr, uint16_t memAddr, uint8_t *pData, uint16_t size)
{
    if (HAL_I2C_Mem_Read(&hi2c3, devAddr << 1, memAddr, I2C_MEMADD_SIZE_16BIT, pData, size, HAL_MAX_DELAY) == HAL_OK)
        return 0;
    else
        return -1;
}

static int I2C3_WriteBytes(uint8_t devAddr, uint16_t memAddr, uint8_t *pData, uint16_t size)
{
    if (HAL_I2C_Mem_Write(&hi2c3, devAddr << 1, memAddr, I2C_MEMADD_SIZE_16BIT, pData, size, HAL_3S_DELAY) == HAL_OK)
        return 0;
    else
        return -1;
}

int M24512_Init(void)
{
    // confirm the device is present
    if (M24512_WaitEepromReady() != 0) return -1;

    return 0;
}

static int wait_ready_unlocked(void)
{
    uint32_t start = HAL_GetTick();
    while ((HAL_GetTick() - start) < M24512_WRITE_CYCLE_MS + 5)
    {
        if (HAL_I2C_IsDeviceReady(&hi2c3, M24512_I2C_ADDR << 1, 1, 5) == HAL_OK)
            return 0;
        if (osKernelGetState() == osKernelRunning)
            osDelay(1);              // let other tasks run during the ~5 ms write cycle
    }
    return -1;
}

int M24512_WaitEepromReady(void)     // public: takes the lock itself
{
    i2c3_lock();
    int ret = wait_ready_unlocked();
    i2c3_unlock();
    return ret;
}

int M24512_WriteByte(uint16_t memAddr, uint8_t data)
{
    return M24512_WriteBytes(memAddr, &data, 1);
}

int M24512_ReadByte(uint16_t memAddr, uint8_t *pData)
{
    i2c3_lock();
    int ret = (I2C3_ReadBytes(M24512_I2C_ADDR, memAddr, pData, 1) != 0) ? -1 : 0;
    i2c3_unlock();
    return ret;
}

int M24512_WriteBytes(uint16_t memAddr, uint8_t *pData, uint16_t len)
{
    int ret = 0;
    uint16_t written = 0;

    i2c3_lock();
    while (written < len && ret == 0)
    {
        uint16_t currentAddr    = memAddr + written;
        uint16_t bytesToPageEnd = M24512_PAGE_SIZE - (currentAddr % M24512_PAGE_SIZE);
        uint16_t remaining      = len - written;
        uint16_t chunk          = (remaining < bytesToPageEnd) ? remaining : bytesToPageEnd;

        if ( I2C3_WriteBytes(M24512_I2C_ADDR, currentAddr, &pData[written], chunk) != 0 || wait_ready_unlocked() != 0 )
        {
            ret = -1;
        }
        else
        {
            written += chunk;
        }
    }
    i2c3_unlock();
    return ret;
}

/* Sequential read - no page limit on reads, single burst is fine. */
int M24512_ReadBytes(uint16_t memAddr, uint8_t *pData, uint16_t len)
{
    i2c3_lock();
    int ret = (I2C3_ReadBytes(M24512_I2C_ADDR, memAddr, pData, len) != 0) ? -1 : 0;
    i2c3_unlock();
    return ret;
}
