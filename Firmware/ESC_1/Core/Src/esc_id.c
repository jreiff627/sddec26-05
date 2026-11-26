#include "esc_id.h"
#include "stm32g0xx_hal.h"

extern UART_HandleTypeDef huart1;

volatile uint32_t g_uid[3];
static uint8_t s_motor_num = ESC_MOTOR_UNKNOWN;

typedef struct
{
    uint32_t w0;
    uint32_t w1;
    uint32_t w2;
    uint8_t  motor;
} esc_map_t;

/* One row per ESC. Copy w0/w1/w2 from g_uid on each board. */
static const esc_map_t k_esc_map[] =
{
    /*   UID word 0     UID word 1     UID word 2   motor */
    { 0x00440080u,   0x52325008u,   0x2034394Eu,   1u },
    { 0x00440091u,   0x52325008u,   0x2034394Eu,   2u },
    { 0x0044008Cu,   0x52325008u,   0x2034394Eu,   3u },
    { 0x00440076u,   0x52325008u,   0x2034394Eu,   4u },
};

#define ESC_MAP_COUNT  (sizeof(k_esc_map) / sizeof(k_esc_map[0]))

void EscId_Init(void)
{
    g_uid[0] = HAL_GetUIDw0();
    g_uid[1] = HAL_GetUIDw1();
    g_uid[2] = HAL_GetUIDw2();

    s_motor_num = ESC_MOTOR_UNKNOWN;

    for (uint32_t i = 0u; i < ESC_MAP_COUNT; i++)
    {
        if ((k_esc_map[i].w0 == g_uid[0]) &&
            (k_esc_map[i].w1 == g_uid[1]) &&
            (k_esc_map[i].w2 == g_uid[2]))
        {
            s_motor_num = k_esc_map[i].motor;
            break;
        }
    }
}

uint8_t EscId_MotorNum(void)
{
    return s_motor_num;
}

void EscId_SendUid(void)
{
    const uint32_t uid[3] = { HAL_GetUIDw0(), HAL_GetUIDw1(), HAL_GetUIDw2() };
    uint8_t buf[12];

    for (uint32_t w = 0u; w < 3u; w++)
    {
        buf[(w * 4u) + 0u] = (uint8_t)(uid[w] >> 24);
        buf[(w * 4u) + 1u] = (uint8_t)(uid[w] >> 16);
        buf[(w * 4u) + 2u] = (uint8_t)(uid[w] >> 8);
        buf[(w * 4u) + 3u] = (uint8_t)(uid[w]);
    }

    (void)HAL_UART_Transmit(&huart1, buf, sizeof(buf), 10u);
}
