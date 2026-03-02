#include "ICM40609.h"

int SPI_WriteBytes(uint8_t regAddr, uint8_t *pData, uint16_t size)
{
    if (size > SPI_MAX_BUFFER)
        return -1;

    uint8_t txBuf[SPI_MAX_BUFFER + 1];

    txBuf[0] = regAddr & 0x7F;

    for (uint16_t i = 0; i < size; i++)
        txBuf[i + 1] = pData[i];

    SPI4_CS_LOW();

    if (HAL_SPI_Transmit(&hspi4, txBuf, size + 1, HAL_MAX_DELAY) != HAL_OK)
    {
        SPI4_CS_HIGH();
        return -1;
    }

    SPI4_CS_HIGH();
    return 0;
}
