
#include "debug_log.h"

extern "C" {
#include "baros.h"
}

#if DBG_LOG_ENABLE

static uint32_t utoa_u32(uint32_t value, char *out);

void debug_log_write(const char *tag, uint32_t level, const char *msg) {
	char num[12];

	USART_Transmit_String(USART_ID_1, "[");
	utoa_u32(baros_millis(), num);
	USART_Transmit_String(USART_ID_1, num);
	USART_Transmit_String(USART_ID_1, "][");
	USART_Transmit_String(USART_ID_1, tag);
	USART_Transmit_String(USART_ID_1, "][L");
	utoa_u32(level, num);
	USART_Transmit_String(USART_ID_1, num);
	USART_Transmit_String(USART_ID_1, "] ");
	USART_Transmit_String(USART_ID_1, msg);
	USART_Transmit_String(USART_ID_1, "\r\n");
}

static uint32_t utoa_u32(uint32_t value, char *out) {
	char tmp[10];
	uint32_t n = 0U;
	do {
		tmp[n++] = (char)('0' + (value % 10U));
		value /= 10U;
	} while (value != 0U);
	for (uint32_t i = 0U; i < n; i++) {
		out[i] = tmp[n - 1U - i];
	}
	out[n] = '\0';
	return n;
}

#endif
