#ifndef __ESP8266_WIFI__
#define __ESP8266_WIFI__

#include <stdint.h>

#define ESP8266_COMMAND_TIMEOUT_MS 5000U
#define ESP8266_JOIN_TIMEOUT_MS 20000U
#define ESP8266_MAX_COMMAND_LENGTH 254U

extern "C" {
#include "usart.h"
}

enum class CommandStatus {
	Idle,
	Waiting,
	Ok,
	Error,
	Timeout,
};

class Esp8266Wifi {
public:
	int init(USART_Id_t usart, uint32_t baudrate);
	int send_command(const char *command);
	void poll(uint32_t now_ms);

	// Getter
	CommandStatus status() const;
	bool wifi_connected() const;

	// Setter
	int set_station_mode();

	int test();
	int connect_wifi(const char *ssid, const char *password);
	int disconnect_wifi();

private:
	USART_Id_t usart;
	char response_[128];
	uint32_t response_length_;
	uint32_t deadline_ms_;
	uint32_t command_timeout_ms_;
	CommandStatus status_;
	bool wifi_connected_;
	bool timer_started_;

	void handle_byte(uint8_t byte);
	void handle_line();
};

#endif	  // __ESP8266_WIFI__
