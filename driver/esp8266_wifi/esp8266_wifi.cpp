#include "esp8266_wifi.h"

extern "C" {
#include "baros.h"
}

static bool text_equals(const char *left, const char *right);
static void handle_line(esp8266_cmd_ctx_t *cmd, bool *connected);
static void build_join(char *out, uint32_t cap, const char *ssid, const char *password);

static const wifi_action_fn ACTION_TABLE[WIFI_ACT_COUNT] = {
	[WIFI_CHECK_AT]		 = Esp8266Wifi::check_at,
	[WIFI_CONNECT_AP]	 = Esp8266Wifi::connect,
	[WIFI_DISCONNECT_AP] = Esp8266Wifi::disconnect,
};

bool WifiCmdQueue::push(wifi_action_id_e id) {
	uint16_t next = (uint16_t)((tail_ + 1U) % ESP8266_CMD_QUEUE_SIZE);
	if (next == head_) {
		return false;
	}
	slots_[tail_].id   = id;
	slots_[tail_].step = 0U;
	tail_			   = next;
	return true;
}

wifi_action_t *WifiCmdQueue::current() {
	if (head_ == tail_) {
		return nullptr;
	}
	return &slots_[head_];
}

void WifiCmdQueue::pop() {
	if (head_ == tail_) {
		return;
	}
	head_ = (uint16_t)((head_ + 1U) % ESP8266_CMD_QUEUE_SIZE);
}

int Esp8266Wifi::init(USART_Id_t usart, uint32_t baudrate) {
	int result = USART_Init(usart, baudrate);
	if (result != HAL_OK) {
		return result;
	}

	usart_				 = usart;
	cmd_.response[0]	 = '\0';
	cmd_.response_length = 0U;
	cmd_.deadline_ms	 = 0U;
	cmd_.state			 = COMMAND_STATE_IDLE;
	now_ms_				 = 0U;
	ssid_				 = nullptr;
	password_			 = nullptr;
	line_[0]			 = '\0';
	wifi_state_			 = WIFI_STATE_IDLE;
	wifi_connected_		 = false;
	queue_.reset();
	return HAL_OK;
}

void Esp8266Wifi::set_credentials(const char *ssid, const char *password) {
	ssid_	  = ssid;
	password_ = password;
}

bool Esp8266Wifi::request(wifi_action_id_e id) {
	return queue_.push(id);
}

void Esp8266Wifi::poll(wifi_action_id_e &id, command_state_e &state, uint32_t now_ms) {
	now_ms_ = now_ms;
	pump_rx();

	if (cmd_.state == COMMAND_STATE_WAITING && (int32_t)(now_ms_ - cmd_.deadline_ms) >= 0) {
		cmd_.state = COMMAND_STATE_TIMEOUT;
	}

	wifi_action_t *act = queue_.current();
	if (act == nullptr) {
		state = COMMAND_STATE_IDLE;
		return;
	}

	command_state_e result = ACTION_TABLE[act->id](this, act);
	if (result == COMMAND_STATE_WAITING) {
		state = COMMAND_STATE_WAITING;
		return;
	}

	id	  = act->id;
	state = result;
	queue_.pop();
}

void Esp8266Wifi::pump_rx() {
	uint8_t byte;
	while (USART_Receive_Byte(usart_, &byte) == HAL_OK) {
		if (byte == '\r') {
			continue;
		}
		if (byte == '\n') {
			handle_line(&cmd_, &wifi_connected_);
			cmd_.response_length = 0U;
			cmd_.response[0]	 = '\0';
			continue;
		}
		if (cmd_.response_length >= sizeof(cmd_.response) - 1U) {
			cmd_.response_length = 0U;
			if (cmd_.state == COMMAND_STATE_WAITING) {
				cmd_.state = COMMAND_STATE_ERROR;
			}
			continue;
		}
		cmd_.response[cmd_.response_length++] = (char)byte;
	}
}

void Esp8266Wifi::send_cmd(const char *text, uint32_t timeout_ms) {
	uint8_t byte;
	while (USART_Receive_Byte(usart_, &byte) == HAL_OK) {}

	for (uint32_t i = 0U; text[i] != '\0'; i++) {
		if (USART_Transmit_Byte(usart_, (uint8_t)text[i]) != HAL_OK) {
			cmd_.state = COMMAND_STATE_ERROR;
			return;
		}
	}
	if (USART_Transmit_Byte(usart_, '\r') != HAL_OK || USART_Transmit_Byte(usart_, '\n') != HAL_OK) {
		cmd_.state = COMMAND_STATE_ERROR;
		return;
	}

	cmd_.response_length = 0U;
	cmd_.response[0]	 = '\0';
	cmd_.deadline_ms	 = now_ms_ + timeout_ms;
	cmd_.state			 = COMMAND_STATE_WAITING;
}

static bool text_equals(const char *left, const char *right) {
	while (*left != '\0' && *right != '\0') {
		if (*left++ != *right++) {
			return false;
		}
	}
	return *left == *right;
}

static void handle_line(esp8266_cmd_ctx_t *cmd, bool *connected) {
	cmd->response[cmd->response_length] = '\0';
	if (text_equals(cmd->response, "WIFI CONNECTED") || text_equals(cmd->response, "WIFI GOT IP")) {
		*connected = true;
	}
	else if (text_equals(cmd->response, "WIFI DISCONNECT")) {
		*connected = false;
	}

	if (cmd->state != COMMAND_STATE_WAITING) {
		return;
	}
	if (text_equals(cmd->response, "OK")) {
		cmd->state = COMMAND_STATE_OK;
	}
	else if (text_equals(cmd->response, "ERROR") || text_equals(cmd->response, "FAIL")) {
		cmd->state = COMMAND_STATE_ERROR;
	}
}

static void build_join(char *out, uint32_t cap, const char *ssid, const char *password) {
	const char *prefix = "AT+CWJAP=";
	uint32_t n		   = 0U;

	for (uint32_t i = 0U; prefix[i] != '\0' && n < cap - 1U; i++) {
		out[n++] = prefix[i];
	}
	if (n < cap - 1U) {
		out[n++] = '"';
	}
	for (uint32_t i = 0U; ssid != nullptr && ssid[i] != '\0' && n < cap - 1U; i++) {
		out[n++] = ssid[i];
	}
	if (n < cap - 1U) {
		out[n++] = '"';
	}
	if (n < cap - 1U) {
		out[n++] = ',';
	}
	if (n < cap - 1U) {
		out[n++] = '"';
	}
	for (uint32_t i = 0U; password != nullptr && password[i] != '\0' && n < cap - 1U; i++) {
		out[n++] = password[i];
	}
	if (n < cap - 1U) {
		out[n++] = '"';
	}
	out[n] = '\0';
}

command_state_e Esp8266Wifi::check_at(Esp8266Wifi *self, wifi_action_t *act) {
#define ESP_CMD_AT	   "AT"
#define ESP_AT_TIMEOUT 5000U
	if (act->step == 0U) {
		self->send_cmd(ESP_CMD_AT, ESP_AT_TIMEOUT);
		act->step = 1U;
		return COMMAND_STATE_WAITING;
	}
	return self->cmd_.state;
#undef ESP_CMD_AT
#undef ESP_AT_TIMEOUT
}

command_state_e Esp8266Wifi::connect(Esp8266Wifi *self, wifi_action_t *act) {
#define ESP_CMD_AT		 "AT"
#define ESP_CMD_ATE0	 "ATE0"
#define ESP_CMD_CWMODE	 "AT+CWMODE=1"
#define ESP_AT_TIMEOUT	 5000U
#define ESP_JOIN_TIMEOUT 20000U
	command_state_e cs = self->cmd_.state;

	if (act->step == 0U) {
		self->wifi_state_	  = WIFI_STATE_CONNECTING;
		self->wifi_connected_ = false;
		self->send_cmd(ESP_CMD_AT, ESP_AT_TIMEOUT);
		act->step = 1U;
		return COMMAND_STATE_WAITING;
	}
	if (cs == COMMAND_STATE_WAITING) {
		return COMMAND_STATE_WAITING;
	}
	if (cs != COMMAND_STATE_OK) {
		self->wifi_state_ = WIFI_STATE_FAILED;
		return cs;
	}

	switch (act->step) {
	case 1U:
		self->send_cmd(ESP_CMD_ATE0, ESP_AT_TIMEOUT);
		act->step = 2U;
		return COMMAND_STATE_WAITING;
	case 2U:
		self->send_cmd(ESP_CMD_CWMODE, ESP_AT_TIMEOUT);
		act->step = 3U;
		return COMMAND_STATE_WAITING;
	case 3U:
		build_join(self->line_, sizeof(self->line_), self->ssid_, self->password_);
		self->send_cmd(self->line_, ESP_JOIN_TIMEOUT);
		act->step = 4U;
		return COMMAND_STATE_WAITING;
	default:
		self->wifi_state_ = WIFI_STATE_CONNECTED;
		return COMMAND_STATE_OK;
	}
#undef ESP_CMD_AT
#undef ESP_CMD_ATE0
#undef ESP_CMD_CWMODE
#undef ESP_AT_TIMEOUT
#undef ESP_JOIN_TIMEOUT
}

command_state_e Esp8266Wifi::disconnect(Esp8266Wifi *self, wifi_action_t *act) {
#define ESP_CMD_CWQAP  "AT+CWQAP"
#define ESP_AT_TIMEOUT 5000U
	if (act->step == 0U) {
		self->send_cmd(ESP_CMD_CWQAP, ESP_AT_TIMEOUT);
		act->step = 1U;
		return COMMAND_STATE_WAITING;
	}
	if (self->cmd_.state == COMMAND_STATE_OK) {
		self->wifi_connected_ = false;
		self->wifi_state_	  = WIFI_STATE_IDLE;
	}
	return self->cmd_.state;
#undef ESP_CMD_CWQAP
#undef ESP_AT_TIMEOUT
}
