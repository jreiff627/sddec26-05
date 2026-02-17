#include <node_api.h>
#include <libserialport.h>
#include <fcntl.h>   // File control definitions
#include <errno.h>   // Error number definitions
#include <termios.h> // POSIX terminal control definitions
#include <unistd.h>  // UNIX standard function definitions
#include <stdio.h>
#include <string.h>

napi_value GetLibStatus(napi_env env, napi_callback_info info) {
    napi_value status;
    // This string comes from your C backend
    const char* message = "Backend Connected (libserialport active)";
    napi_create_string_utf8(env, message, NAPI_AUTO_LENGTH, &status);
    return status;
}

napi_value Init(napi_env env, napi_value exports) {
    napi_property_descriptor desc = { "getLibStatus", 0, GetLibStatus, 0, 0, 0, napi_default, 0 };
    napi_define_properties(env, exports, 1, &desc);
    return exports;
}

NAPI_MODULE(NODE_GYP_MODULE_NAME, Init)

/*
int main() {
    int serial_port = open("/dev/ttyUSB0", O_RDWR);
    struct termios tty;

    if (tcgetattr(serial_port, &tty) != 0) return 1;

    // Set Baud Rate to 115200
    cfsetispeed(&tty, B115200);
    cfsetospeed(&tty, B115200);

    // 8N1 Configuration
    tty.c_cflag &= ~PARENB; // No parity
    tty.c_cflag &= ~CSTOPB; // 1 stop bit
    tty.c_cflag &= ~CSIZE;
    tty.c_cflag |= CS8;     // 8 data bits
    tty.c_cflag |= (CLOCAL | CREAD); // Enable receiver

    tcsetattr(serial_port, TCSANOW, &tty);

    char buf[256];
    int n = read(serial_port, buf, sizeof(buf));
    if (n > 0) {
        printf("Read %d bytes: %.*s\n", n, n, buf);
    }

    close(serial_port);
    return 0;
}
*/

/*
HANDLE hSerial = CreateFile(
    TEXT("COMX"), // Replace X with your port number (e.g., COM4)
    GENERIC_READ | GENERIC_WRITE,
    0,
    NULL,
    OPEN_EXISTING,
    FILE_ATTRIBUTE_NORMAL,
    NULL
);

if (hSerial == INVALID_HANDLE_VALUE) {
    // Handle error (e.g., port doesn't exist or is in use)
    printf("Error opening COM port\n");
}

*/

