#ifndef LOGGING_H_
#define LOGGING_H_

#include <stdint.h>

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

// System Functions
int clear( void );
#endif /* LOGGING_H_ */
