// CRSF_Comm.h
#ifndef CRSF_COMM_H
#define CRSF_COMM_H

#include <stdint.h>
#include <string.h>
#include "stm32h7xx_hal.h"
#include "escTelem.h"
#include "logging.h"

#define CRSF_SYNC_BYTE      0xC8
#define CRSF_MIN_PACKET_LEN 4
#define CRSF_MAX_PACKET_LEN 64
#define PACKED __attribute__((packed))

#define STICK_MIN_VAL       -100
#define STICK_MAX_VAL       100
#define STICK_CENTER_VAL    0 
#define STICK_US_CENTER     1500
#define STICK_US_PER_PCT    5

typedef enum
{
    CRSF_FRAMETYPE_GPS = 0x02,
    CRSF_FRAMETYPE_VARIO = 0x07,
    CRSF_FRAMETYPE_BATTERY_SENSOR = 0x08,
    CRSF_FRAMETYPE_BARO_ALTITUDE = 0x09,
    CRSF_FRAMETYPE_AIRSPEED = 0x0A,
    CRSF_FRAMETYPE_HEARTBEAT = 0x0B,
    CRSF_FRAMETYPE_RPM = 0x0C,
    CRSF_FRAMETYPE_TEMP = 0x0D,
    CRSF_FRAMETYPE_CELLS = 0x0E,
    CRSF_FRAMETYPE_LINK_STATISTICS = 0x14,
    CRSF_FRAMETYPE_RC_CHANNELS_PACKED = 0x16,
    CRSF_FRAMETYPE_ATTITUDE = 0x1E,
    CRSF_FRAMETYPE_FLIGHT_MODE = 0x21,
    CRSF_FRAMETYPE_DEVICE_PING = 0x28,
    CRSF_FRAMETYPE_DEVICE_INFO = 0x29,
    CRSF_FRAMETYPE_PARAMETER_SETTINGS_ENTRY = 0x2B,
    CRSF_FRAMETYPE_PARAMETER_READ = 0x2C,
    CRSF_FRAMETYPE_PARAMETER_WRITE = 0x2D,
    CRSF_FRAMETYPE_ELRS_STATUS = 0x2E,
    CRSF_FRAMETYPE_COMMAND = 0x32,
    CRSF_FRAMETYPE_HANDSET = 0x3A,
} crsf_frame_type_e;

//this struct maps the data into the CRSF Channels
//the  __attribute__((packed)) ensures the channels are packed together with 11 bits each
//and no padding is added to the channel bits
typedef struct
{
    unsigned ch0  : 11;
    unsigned ch1  : 11;
    unsigned ch2  : 11;
    unsigned ch3  : 11;
    unsigned ch4  : 11;
    unsigned ch5  : 11;
    unsigned ch6  : 11;
    unsigned ch7  : 11;
    unsigned ch8  : 11;
    unsigned ch9  : 11;
    unsigned ch10 : 11;
    unsigned ch11 : 11;
    unsigned ch12 : 11;
    unsigned ch13 : 11;
    unsigned ch14 : 11;
    unsigned ch15 : 11;
} __attribute__((packed)) crsf_channels_packed_t;

typedef struct
{
	uint16_t ch[16];
	uint8_t updated;
} crsf_channels_t;

typedef struct
{
    uint8_t  sync;
    uint8_t  len;
    uint8_t  type;
    uint8_t  payload[CRSF_MAX_PACKET_LEN];
} crsf_frame_t;


typedef enum
{
    CRSF_STATE_WAIT_SYNC = 0,
    CRSF_STATE_READ_LEN,
    CRSF_STATE_READ_PAYLOAD
} crsf_parse_state_t;

typedef struct
{
    int16_t voltage;    // x0.1V  - divide by 10 for volts
    int16_t current;    // x0.1A  - divide by 10 for amps
    int32_t capacity;   // mAh used - actually int24??
    int8_t  remaining;  // % remaining
} crsf_battery_t;

typedef struct
{
    uint8_t  uplink_rssi_ant1;
    uint8_t  uplink_rssi_ant2;
    uint8_t  uplink_lq;
    int8_t   uplink_snr;
    uint8_t  active_antenna;
    uint8_t  rf_mode;
    uint8_t  uplink_tx_power;
    uint8_t  downlink_rssi;
    uint8_t  downlink_lq;
    int8_t   downlink_snr;
} crsf_link_stats_t;


//functions
uint8_t crsf_crc8(const uint8_t *data, uint8_t len);
void crsf_parse_byte(uint8_t byte);
void crsf_handle_frame(const crsf_frame_t *frame, uint8_t payload_len);
uint16_t crsf_to_us(uint16_t raw);
void crsf_process_link_stats(const uint8_t *payload, uint8_t payload_len);
void crsf_process_battery(const uint8_t *payload, uint8_t payload_len);
void crsf_uart_init(void);
int crsf_check_chip(void);
void update_attitude( uint16_t new_throttle, uint16_t new_roll, uint16_t new_pitch, uint16_t new_yaw );

//USB functions
int get_link_quality(void);
int get_RSSI(void);
int get_SNR(void);
int get_TX_Power(void);

int get_stick_min(void);
int get_stick_max(void);
int get_stick_center(void);
int stick_pct_to_us(int pct); 
void set_stick_min(int data);
void set_stick_max(int data);
void set_stick_center(int data);

uint16_t get_throttle(void);
uint16_t get_roll(void);
uint16_t get_pitch(void);
uint16_t get_yaw(void);
#endif
