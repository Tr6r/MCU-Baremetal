#ifndef __TASK_SYS__
#define __TASK_SYS__

#include "task.h"

#include "esp8266_wifi.h"

#define WIFI_PHYSICAL_CHECK_TIME 1000
#define WIFI_CONNECT_START_TIME	 1000

typedef enum {
	UART_TEST = 0,
	WIFI_CONNECT_START,
	WIFI_PHYSICAL_CHECK,
	SYS_EVENT_COUNT
} sys_event_id;

typedef struct {
	Esp8266Wifi wifi;
} wifi_info_t;

class TaskSys : public Task {
public:
	void init();
	void main_handler() override;
	void on_event(uint32_t id, void *argument) override;

	// Getter
	bool fw_update_requested();

private:
	wifi_info_t wifi_info_;
	uint32_t required_ready_mask_		   = 0;
	volatile uint32_t fw_update_requested_ = 0;
	volatile uint32_t ready_mask_		   = 0;

	// OTA Fw
	void build_required_ready_mask();
	int request_fw_update();
	int set_update_request_in_eeprom();

	// Wifi
	void handle_wifi();
	void wifi_physical_check();
	void wifi_connect_AP_start();
};

extern "C" void task_sys_handler(void *argument);

#endif	  //__TASK_SYS__
