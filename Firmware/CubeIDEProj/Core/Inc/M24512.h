#ifndef INC_M24512_H_
#define INC_M24512_H_

#include "stm32h7xx_hal.h"   // adjust if your project's HAL header differs
#include <stdint.h>
#include "cmsis_os.h"
#include "main.h"

extern I2C_HandleTypeDef hi2c4;

// ---- Device parameters (M24512-RMN6TP, 512Kbit = 64KB, 128-byte pages) ----
#define M24512_I2C_ADDR         0x50    // 7-bit base address
#define M24512_PAGE_SIZE        128     // bytes per page
#define M24512_MEM_SIZE         65536U  // total bytes (0x0000 - 0xFFFF)
#define M24512_WRITE_CYCLE_MS   5

// ---- Public API ----
int M24512_Init(void);

int M24512_WriteByte(uint16_t memAddr, uint8_t data);
int M24512_ReadByte(uint16_t memAddr, uint8_t *pData);

int M24512_WriteBytes(uint16_t memAddr, uint8_t *pData, uint16_t len);
int M24512_ReadBytes(uint16_t memAddr, uint8_t *pData, uint16_t len);

int M24512_WaitEepromReady(void);

#endif /* INC_M24512_H_ */
