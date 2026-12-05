extern "C" {
#include "scb.h"
#include "eeproom.h"
#include "gpio.h"
#include "usart.h"
}

#include "esp8266_wifi.h"

#include "task_sys.h"
#include "task_list.h"

static volatile uint32_t fw_update_requested = 0;
static volatile uint32_t ready_mask			 = 0;

const char WIFI_SSID[]	   = "Tr6r";
const char WIFI_PASSWORD[] = "11111111";

static bool wifi_init(Esp8266Wifi &wifi);
static void send_uart(const char *message);

int TaskSys::set_update_request_in_eeprom() {
	eeprom_data_t data;
	int rc = EEPROM_Read(&data);
	if (rc != HAL_OK) {
		return rc;
	}

	data.ota.update_request = true;
	return EEPROM_Write(&data);
}

int TaskSys::request_fw_update() {
	if (fw_update_requested_ != 0) {
		return HAL_OK;
	}

	int rc = set_update_request_in_eeprom();
	if (rc != HAL_OK) {
		return rc;
	}

	baros_enter_critical();
	ready_mask_			 = 0;
	fw_update_requested_ = 1;
	baros_exit_critical();

	return HAL_OK;
}

bool TaskSys::fw_update_requested() {
	return fw_update_requested_ != 0;
}

static bool wifi_init(Esp8266Wifi &wifi) {
	GPIO_Init(GPIOA, GPIO_PIN_1, GPIO_MODE_OUTPUT_2MHz, GPIO_CNF_OUTPUT_PP);
	GPIO_WritePin(GPIOA, GPIO_PIN_1, GPIO_HIGH);

	if (wifi.init(USART_ID_2, 115200U) != HAL_OK) {
		USART_Transmit_String(USART_ID_1, "Wifi init NG!\n");
		return false;
	}
	USART_Transmit_String(USART_ID_1, "Wifi init OK!\n");
	wifi.set_credentials(WIFI_SSID, WIFI_PASSWORD);
	return true;
}

void TaskSys::init() {
	build_required_ready_mask();
	USART_Init(USART_ID_1, 115200U);
	if (wifi_init(wifi_info_.wifi)) {
		add_task_event(WIFI_PHYSICAL_CHECK, WIFI_PHYSICAL_CHECK_TIME, EVENT_MODE_ONCE_TIME);
		add_task_event(WIFI_CONNECT_START, WIFI_CONNECT_START_TIME, EVENT_MODE_ONCE_TIME);
	}
}

void TaskSys::build_required_ready_mask() {
	required_ready_mask_ = 0;
	for (uint32_t i = 0; i < g_task_count; i++) {
		uint32_t id = g_task_list[i].thread_id;
		if (id < 32 && id != TASK_ID_SYS) {
			required_ready_mask_ |= 1U << id;
		}
	}
}

static void send_uart(const char *message) {
	for (uint32_t i = 0; message[i] != '\0'; ++i) {
		if (USART_Transmit_Byte(USART_ID_1, (uint8_t)message[i]) != HAL_OK) {
			return;
		}
	}
}

void TaskSys::handle_wifi() {
	wifi_action_id_e id;
	command_state_e state;
	wifi_info_.wifi.poll(id, state, baros_millis());

	if (state == COMMAND_STATE_IDLE || state == COMMAND_STATE_WAITING) {
		return;
	}
	switch (id) {
	case WIFI_CHECK_AT:
		USART_Transmit_String(USART_ID_1, state == COMMAND_STATE_OK ? "AT OK!\n" : "AT FAIL!\n");
		break;
	case WIFI_CONNECT_AP:
		USART_Transmit_String(USART_ID_1, state == COMMAND_STATE_OK ? "Wifi connected!\n" : "Wifi connect fail!\n");
		if (state != COMMAND_STATE_OK)
			add_task_event(WIFI_CONNECT_START, WIFI_CONNECT_START_TIME, EVENT_MODE_ONCE_TIME);
		break;
	default:
		break;
	}
}

void TaskSys::main_handler() {
	if (fw_update_requested_ != 0 && (ready_mask & required_ready_mask_) == required_ready_mask_) {
		SCB_SystemReset();
	}
	uint8_t received;
	if (USART_Receive_Byte(USART_ID_1, &received) == HAL_OK) {
		USART_Transmit_Byte(USART_ID_1, received);
	}
	handle_wifi();
}

void TaskSys::wifi_connect_AP_start() {
	wifi_info_.wifi.request(WIFI_CONNECT_AP);
}

void TaskSys::wifi_physical_check() {
	wifi_info_.wifi.request(WIFI_CHECK_AT);
}

void TaskSys::on_event(uint32_t id, void *argument) {
	switch (id) {
	case WIFI_PHYSICAL_CHECK: {
		wifi_physical_check();
		break;
	}
	case WIFI_CONNECT_START: {
		wifi_connect_AP_start();
		break;
	}
	default:
		break;
	}
}

extern "C" void task_sys_handler(void *argument) {
	(void)argument;
	TaskSys task;
	task.init();
	task.loop();
}
