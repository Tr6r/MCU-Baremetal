#include "esp8266_wifi.h"

static bool text_equals(const char *left, const char *right) {
	while (*left != '\0' && *right != '\0') {
		if (*left++ != *right++) {
			return false;
		}
	}
	return *left == *right;
}

static bool append_char(char *buffer, uint32_t *length, char value) {
	if (*length >= ESP8266_MAX_COMMAND_LENGTH) {
		return false;
	}
	buffer[(*length)++] = value;
	return true;
}

static bool append_text(char *buffer, uint32_t *length, const char *text) {
	while (*text != '\0') {
		if (!append_char(buffer, length, *text++)) {
			return false;
		}
	}
	return true;
}

static bool append_quoted(char *buffer, uint32_t *length, const char *text) {
	if (!append_char(buffer, length, '"')) {
		return false;
	}
	while (*text != '\0') {
		if ((*text == '"' || *text == '\\' || *text == ',') && !append_char(buffer, length, '\\')) {
			return false;
		}
		if (!append_char(buffer, length, *text++)) {
			return false;
		}
	}
	return append_char(buffer, length, '"');
}

int Esp8266Wifi::init(USART_Id_t usart, uint32_t baudrate) {
	int result = USART_Init(usart, baudrate);
	if (result != HAL_OK) {
		return result;
	}

	this->usart			= usart;
	response_[0]		= '\0';
	response_length_	= 0U;
	deadline_ms_		= 0U;
	command_timeout_ms_ = ESP8266_COMMAND_TIMEOUT_MS;
	status_				= CommandStatus::Idle;
	wifi_connected_		= false;
	timer_started_		= false;
	return HAL_OK;
}

int Esp8266Wifi::send_command(const char *command) {
	if (command == nullptr) {
		return HAL_INVALID;
	}
	if (status_ == CommandStatus::Waiting) {
		return HAL_NG;
	}

	uint32_t length = 0U;
	while (command[length] != '\0') {
		if (length >= ESP8266_MAX_COMMAND_LENGTH || command[length] == '\r' || command[length] == '\n') {
			return HAL_INVALID;
		}
		length++;
	}
	if (length == 0U) {
		return HAL_INVALID;
	}

	for (uint32_t i = 0U; i < length; i++) {
		int result = USART_Transmit_Byte(usart, (uint8_t)command[i]);
		if (result != HAL_OK) {
			status_ = CommandStatus::Error;
			return result;
		}
	}
	if (USART_Transmit_Byte(usart, '\r') != HAL_OK || USART_Transmit_Byte(usart, '\n') != HAL_OK) {
		status_ = CommandStatus::Error;
		return HAL_NG;
	}

	response_length_	= 0U;
	response_[0]		= '\0';
	command_timeout_ms_ = ESP8266_COMMAND_TIMEOUT_MS;
	timer_started_		= false;
	status_				= CommandStatus::Waiting;
	return HAL_OK;
}

void Esp8266Wifi::poll(uint32_t now_ms) {
	if (status_ == CommandStatus::Waiting && !timer_started_) {
		deadline_ms_   = now_ms + command_timeout_ms_;
		timer_started_ = true;
	}

	uint8_t byte;
	int result;
	while ((result = USART_Receive_Byte(usart, &byte)) == HAL_OK) {
		handle_byte(byte);
	}
	if (result != HAL_TIMEOUT && status_ == CommandStatus::Waiting) {
		status_ = CommandStatus::Error;
	}
	if (status_ == CommandStatus::Waiting && (int32_t)(now_ms - deadline_ms_) >= 0) {
		status_ = CommandStatus::Timeout;
	}
}

void Esp8266Wifi::handle_byte(uint8_t byte) {
	if (byte == '\r') {
		return;
	}
	if (byte == '\n') {
		handle_line();
		response_length_ = 0U;
		response_[0]	 = '\0';
		return;
	}
	if (response_length_ >= sizeof(response_) - 1U) {
		response_length_ = 0U;
		if (status_ == CommandStatus::Waiting) {
			status_ = CommandStatus::Error;
		}
		return;
	}
	response_[response_length_++] = (char)byte;
}

void Esp8266Wifi::handle_line() {
	response_[response_length_] = '\0';
	if (text_equals(response_, "WIFI CONNECTED") || text_equals(response_, "WIFI GOT IP")) {
		wifi_connected_ = true;
	}
	else if (text_equals(response_, "WIFI DISCONNECT")) {
		wifi_connected_ = false;
	}

	if (status_ != CommandStatus::Waiting) {
		return;
	}
	if (text_equals(response_, "OK")) {
		status_ = CommandStatus::Ok;
	}
	else if (text_equals(response_, "ERROR") || text_equals(response_, "FAIL")) {
		status_ = CommandStatus::Error;
	}
}

CommandStatus Esp8266Wifi::status() const {
	return status_;
}

bool Esp8266Wifi::wifi_connected() const {
	return wifi_connected_;
}

int Esp8266Wifi::test() {
	return send_command("AT");
}

int Esp8266Wifi::set_station_mode() {
	return send_command("AT+CWMODE=1");
}

int Esp8266Wifi::connect_wifi(const char *ssid, const char *password) {
	if (ssid == nullptr || password == nullptr || *ssid == '\0') {
		return HAL_INVALID;
	}

	char command[ESP8266_MAX_COMMAND_LENGTH + 1U];
	uint32_t length = 0U;
	if (!append_text(command, &length, "AT+CWJAP=") || !append_quoted(command, &length, ssid) || !append_char(command, &length, ',') ||
		!append_quoted(command, &length, password)) {
		return HAL_INVALID;
	}
	command[length] = '\0';

	int result = send_command(command);
	if (result == HAL_OK) {
		command_timeout_ms_ = ESP8266_JOIN_TIMEOUT_MS;
	}
	return result;
}

int Esp8266Wifi::disconnect_wifi() {
	return send_command("AT+CWQAP");
}
