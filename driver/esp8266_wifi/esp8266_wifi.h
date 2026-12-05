#ifndef __ESP8266_WIFI__
#define __ESP8266_WIFI__

#include <stdint.h>

extern "C" {
#include "usart.h"
}

#define ESP8266_CMD_QUEUE_SIZE 8U

typedef enum {
	COMMAND_STATE_IDLE,
	COMMAND_STATE_WAITING,
	COMMAND_STATE_OK,
	COMMAND_STATE_ERROR,
	COMMAND_STATE_TIMEOUT,
} command_state_e;

typedef enum {
	WIFI_STATE_IDLE,
	WIFI_STATE_CONNECTING,
	WIFI_STATE_CONNECTED,
	WIFI_STATE_FAILED,
} wifi_state_e;

typedef enum {
	WIFI_CHECK_AT,
	WIFI_CONNECT_AP,
	WIFI_DISCONNECT_AP,
	WIFI_ACT_COUNT,
} wifi_action_id_e;

typedef struct {
	wifi_action_id_e id;
	uint16_t step;
} wifi_action_t;

class Esp8266Wifi;
typedef command_state_e (*wifi_action_fn)(Esp8266Wifi *, wifi_action_t *);

typedef struct {
	char response[128];
	uint32_t response_length;
	uint32_t deadline_ms;
	command_state_e state;
} esp8266_cmd_ctx_t;

class WifiCmdQueue {
public:
	void reset() {
		head_ = 0U;
		tail_ = 0U;
	}
	bool empty() const {
		return head_ == tail_;
	}
	void clear() {
		head_ = tail_;
	}

	bool push(wifi_action_id_e id);
	wifi_action_t *current();
	void pop();

private:
	wifi_action_t slots_[ESP8266_CMD_QUEUE_SIZE];
	uint16_t head_;
	uint16_t tail_;
};

class Esp8266Wifi {
public:
	int init(USART_Id_t usart, uint32_t baudrate);
	void poll(wifi_action_id_e &id, command_state_e &state, uint32_t now_ms);
	bool request(wifi_action_id_e id);
	void set_credentials(const char *ssid, const char *password);

	// Getter
	wifi_state_e wifi_state() {
		return wifi_state_;
	}
	bool wifi_connected() {
		return wifi_connected_;
	};

	static command_state_e check_at(Esp8266Wifi *self, wifi_action_t *act);
	static command_state_e connect(Esp8266Wifi *self, wifi_action_t *act);
	static command_state_e disconnect(Esp8266Wifi *self, wifi_action_t *act);

private:
	USART_Id_t usart_;
	esp8266_cmd_ctx_t cmd_;
	WifiCmdQueue queue_;
	uint32_t now_ms_;

	const char *ssid_;
	const char *password_;
	char line_[64];

	wifi_state_e wifi_state_;
	bool wifi_connected_;

	void pump_rx();
	void send_cmd(const char *text, uint32_t timeout_ms);
};

#endif	  // __ESP8266_WIFI__
