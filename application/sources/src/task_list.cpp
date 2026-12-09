#include "task_list.h"
#include "task_led.h"
#include "task_sys.h"

const thread_cfg_t g_task_list[] = {
	{TASK_ID_LED ,task_led_handler, nullptr, THREAD_PRIO_4, TASK_LED_PERIOD_MS},
	{TASK_ID_SYS, task_sys_handler, nullptr, THREAD_PRIO_1, TASK_SYS_PERIOD_MS},
};

const uint32_t g_task_count = sizeof(g_task_list) / sizeof(g_task_list[0]);
