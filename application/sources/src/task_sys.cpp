extern "C" {
#include "scb.h"
#include "eeproom.h"
#include "usart.h"
}

#include "task_sys.h"
#include "task_list.h"

static volatile uint32_t fw_update_requested = 0;
static volatile uint32_t ready_mask			 = 0;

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

void TaskSys::init() {
	build_required_ready_mask();
	USART_Init(USART_ID_1, 9600U);
	add_task_event(UART_TEST, 1000, EVENT_MODE_PERIOD);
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

static void send_uart() {
	static const char message[] = "STM32F103 USART1 OK\r\n";

	for (uint32_t i = 0; message[i] != '\0'; ++i) {
		if (USART_Transmit_Byte(USART_ID_1, (uint8_t)message[i]) != HAL_OK) {
			return;
		}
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
	// baros_delay(999);
}

void TaskSys::on_event(uint32_t id, void *argument) {
	switch (id) {
	case UART_TEST: {
		send_uart();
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
