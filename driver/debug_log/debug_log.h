#ifndef __DEBUG_LOG__
#define __DEBUG_LOG__

extern "C" {
#include "usart.h"
}

#include <stdint.h>

#define DBG_LOG_ENABLE 1

#define DBG_LOG_LEVEL_1 1
#define DBG_LOG_LEVEL_2 2
#define DBG_LOG_LEVEL_3 3
#define DBG_LOG_LEVEL_4 4

#define DBG_LOG_LEVEL DBG_LOG_LEVEL_1	 // 1 -> 4

#define DBG_LOG_SYS  1
#define DBG_LOG_LED  1

#if DBG_LOG_ENABLE
void debug_log_write(const char *tag, uint32_t level, const char *msg);

#define LOG_DBG_IF(en, tag, level, msg)     \
	if ((en) && (level) <= DBG_LOG_LEVEL) \
	debug_log_write((tag), (level), (msg))

#define LOG_SYS(level, msg)	 LOG_DBG_IF(DBG_LOG_SYS, "TASK_SYS", level, msg)
#define LOG_LED(level, msg)	 LOG_DBG_IF(DBG_LOG_LED, "TASK_LED", level, msg)
#else
#define LOG_SYS(level, msg)
#define LOG_LED(level, msg)
#endif

#endif	  // __DEBUG_LOG__