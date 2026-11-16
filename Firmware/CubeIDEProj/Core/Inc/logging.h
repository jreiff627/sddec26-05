#ifndef LOGGING_H_
#define LOGGING_H_

#include <stdint.h>
#include <string.h>
#include "cmsis_os.h"
#include "main.h"
#include "M24512.h"


// Address to the length of the strings
#define DRONE_NAME_LEN_ADDR         0U
#define PILOT_NAME_LEN_ADDR         17U

// Address to the software configurable objects
#define DRONE_NAME_ADDR             1U
#define PILOT_NAME_ADDR             18U
#define MIN_CELL_VOLTAGE_ADDR       34U
#define WARNING_CELL_VOLTAGE_ADDR   36U
#define BATTERY_CAPACITY_ADDR       38U
#define MOTOR_DIR_ADDR              40U
#define ESC_PROTOCOL_ADDR           41U
#define STICK_MIN_ADDR              42U
#define STICK_CENTER_ADDR           44U
#define STICK_MAX_ADDR              46U

// Allocated sizes in bytes
#define STRING_SIZE                 16U
#define RANGE_SIZE                  2U
#define OPTION_SIZE                 1U

// Address to start of the flight logs
#define FLIGHT_LOG_START_ADDR       48U

//TODO Flight logs size (?)
#define LOG_SCAN_RECORDS  16U

// Flight log field widths in bytes
#define LOG_TYPE_POS        0U
#define LOG_FILTER_POS      1U
#define LOG_FLAG_POS        2U
#define LOG_DATA_POS        3U
#define LOG_TICKS_POS       4U
#define LOG_TICKS_BYTES     4U

// Flight log sizes
#define LOG_RECORD_BYTES            (LOG_TICKS_POS + LOG_TICKS_BYTES)   // 8
#define LOG_EMPTY_BYTE              0xFFU
#define LOG_RECORDS_PER_PACKET      100U
#define LOG_PACKET_RAW_BYTES        (LOG_RECORDS_PER_PACKET * LOG_RECORD_BYTES)   // 800

// Flight log info type
#define LOG_INFO                    0U
#define LOG_WARNING                 1U
#define LOG_ERROR                   2U

// Flight log filter type
#define ESC                         0U
#define DSHOT                       1U
#define QUATERNION                  2U 
#define ELRS                        3U
#define USBC                        4U
#define PERIPHERAL                  5U

// Flight log ESC flags
#define ESC_ERPM                    0U
#define ESC_WARN_CELL_VOLT          1U
#define ESC_MIN_CELL_VOLT           2U
#define ESC_BAD_CRC                 3U
#define ESC_BAD_PACKET              4U

// Flight log DShot flags
#define DSHOT_ARM                   0U
#define DSHOT_ENABLE_TELEM          1U
#define DSHOT_SWITCH_MTR_DIR        2U
#define DSHOT_MTR_IDLE              3U
#define DSHOT_MTR_STP               4U
#define DSHOT_CONTROLER             5U
#define DSHOT_APP                   6U

// Flight log Quaternion flags
#define QUAT_STREAM                 0U

// Flight log ExpressLRS flags
#define ELRS_STREAM                 0U
#define ELRS_LINK                   1U

// Flight log USBC flags
#define COMM_CONN                   0U
#define COMM_INVALID_CRC_COM_1      1U
#define COMM_INVALID_CRC_COM_2      2U
#define COMM_INVALID_PKT_COM_1      3U 
#define COMM_INVALID_PKT_COM_2      4U

// Flight log Peripheral flags
#define PERIPH_IMU_CONN             0U
#define PERIPH_MAG_CONN             1U
#define PERIPH_BAR_CONN             2U


// Enumeration
typedef enum
{
    DRONE_NAME,
    PILOT_NAME,
    MIN_CELL_VOLTS,
    WARNING_CELL_VOLTS,
    BATTERY_CAPACITY,
    MOTOR_DIR,
    ESC_PROTOCOL,
    STICK_MIN,
    STICK_CENTER,
    STICK_MAX
} sw_config_e;

// Software Config Functions
int get_config_string( sw_config_e config_type, char * buf );
int get_config_num( sw_config_e config_type, uint16_t * num);
int set_config_string( sw_config_e config_type, const char * str );
int set_config_num(sw_config_e config_type, int num);

// Flight Log Functions
int log_init( void );
int log_read_packet( uint32_t packet, char * hex_out, uint16_t hex_size, uint16_t * records_out );
int log_write( uint8_t type, uint8_t filter, uint8_t flag, uint8_t data );
int log_find_end( uint32_t * end_addr );
uint32_t log_get_record_count( void );
uint32_t log_get_packet_count( void );

// System Functions
int clear_logs( void );
uint32_t get_log_usage( void );
uint32_t get_total_log_size( void );
#endif /* LOGGING_H_ */
