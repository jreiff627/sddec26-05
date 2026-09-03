#include "M24512.h"
extern I2C_HandleTypeDef hi2c3;

// I2C3

static int I2C3_ReadBytes(uint8_t devAddr, uint16_t memAddr, uint8_t *pData, uint16_t size)
{
    if (HAL_I2C_Mem_Read(&hi2c3, devAddr << 1, memAddr, I2C_MEMADD_SIZE_16BIT, pData, size, HAL_MAX_DELAY) == HAL_OK)
        return 0;
    else
        return -1;
}

static int I2C3_WriteBytes(uint8_t devAddr, uint16_t memAddr, uint8_t *pData, uint16_t size)
{
    if (HAL_I2C_Mem_Write(&hi2c3, devAddr << 1, memAddr, I2C_MEMADD_SIZE_16BIT, pData, size, HAL_MAX_DELAY) == HAL_OK)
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

int M24512_WaitEepromReady(void)
{
    uint32_t start = HAL_GetTick();

    while ((HAL_GetTick() - start) < M24512_WRITE_CYCLE_MS + 5) // small margin over tWC
    {
        if (HAL_I2C_IsDeviceReady(&hi2c3, M24512_I2C_ADDR << 1, 1, 5) == HAL_OK)
        {
            return 0;
        }
    }

    return -1;
}

int M24512_WriteByte(uint16_t memAddr, uint8_t data)
{
    uint8_t buf = data;

    if (I2C3_WriteBytes(M24512_I2C_ADDR, memAddr, &buf, 1) != 0)
        return -1;

    // must wait out the internal write cycle before the next bus access
    if (M24512_WaitEepromReady() != 0)
        return -1;

    return 0;
}

int M24512_ReadByte(uint16_t memAddr, uint8_t *pData)
{
    if (I2C3_ReadBytes(M24512_I2C_ADDR, memAddr, pData, 1) != 0)
        return -1;

    return 0;
}


int M24512_WriteBytes(uint16_t memAddr, uint8_t *pData, uint16_t len)
{
    uint16_t written = 0;

    while (written < len)
    {
        uint16_t currentAddr   = memAddr + written;
        uint16_t bytesToPageEnd = M24512_PAGE_SIZE - (currentAddr % M24512_PAGE_SIZE);
        uint16_t remaining      = len - written;
        uint16_t chunk          = (remaining < bytesToPageEnd) ? remaining : bytesToPageEnd;

        if (I2C3_WriteBytes(M24512_I2C_ADDR, currentAddr, &pData[written], chunk) != 0)
            return -1;

        if (M24512_WaitEepromReady() != 0)
            return -1;

        written += chunk;
    }

    return 0;
}

/* Sequential read - no page limit on reads, single burst is fine. */
int M24512_ReadBytes(uint16_t memAddr, uint8_t *pData, uint16_t len)
{
    if (I2C3_ReadBytes(M24512_I2C_ADDR, memAddr, pData, len) != 0)
        return -1;

    return 0;
}
