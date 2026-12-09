#include "rcc.h"
#include "common.h"
#include "gpio.h"
#include "usart.h"

static USART_Ring_Buffer_t usart_rx_buffers[USART_ID_COUNT];
static USART_Ring_Buffer_t usart_tx_buffers[USART_ID_COUNT];

static int PR_USART_Select(USART_Id_t id, USART_TypeDef **usart, uint32_t *pclk_hz);
static int PR_USART_CalcBRR(uint32_t pclk_hz, uint32_t baudrate, uint32_t *brr);
static void PR_USART_InitPinsAndEnableClock(USART_Id_t id);
static USART_TypeDef *USART_GetInstance(USART_Id_t id);
static uint32_t USART_IrqMask(USART_Id_t id);
static void USART_Rx_PushByte(USART_Id_t id, uint8_t data);
static void USART_Rx_Handler(USART_Id_t id);
static int USART_Rx_PopByte(USART_Id_t id, uint8_t *data);
static int USART_Tx_PushByte(USART_Id_t id, uint8_t data);
static void USART_Tx_Handler(USART_Id_t id);

static uint32_t USART_IrqMask(USART_Id_t id) {
	return 1U << (5U + (uint32_t)id);
}

int USART_Init(USART_Id_t id, uint32_t baudrate) {
	USART_TypeDef *usart;
	uint32_t pclk_hz;
	uint32_t brr;

	if (PR_USART_Select(id, &usart, &pclk_hz) != HAL_OK || PR_USART_CalcBRR(pclk_hz, baudrate, &brr) != HAL_OK) {
		return HAL_INVALID;
	}

	uint32_t irq_mask = USART_IrqMask(id);
	NVIC_ICER1		  = irq_mask;
	PR_USART_InitPinsAndEnableClock(id);
	usart->CR1 = 0U;
	usart->CR2 = 0U;
	usart->CR3 = 0U;
	usart->BRR = brr;

	USART_Ring_Buffer_t *rx = &usart_rx_buffers[id];
	rx->head				= 0U;
	rx->tail				= 0U;
	rx->overflow_count		= 0U;

	USART_Ring_Buffer_t *tx = &usart_tx_buffers[id];
	tx->head				= 0U;
	tx->tail				= 0U;
	tx->overflow_count		= 0U;

	NVIC_ICPR1 = irq_mask;
	usart->CR1 = USART_CR1_UE | USART_CR1_TE | USART_CR1_RE | USART_CR1_RXNEIE;
	NVIC_ISER1 = irq_mask;

	return HAL_OK;
}

static int PR_USART_Select(USART_Id_t id, USART_TypeDef **usart, uint32_t *pclk_hz) {
	switch (id) {
	case USART_ID_1:
		*usart	 = USART1;
		*pclk_hz = RCC_GetPCLK2Hz();
		return HAL_OK;
	case USART_ID_2:
		*usart	 = USART2;
		*pclk_hz = RCC_GetPCLK1Hz();
		return HAL_OK;
	case USART_ID_3:
		*usart	 = USART3;
		*pclk_hz = RCC_GetPCLK1Hz();
		return HAL_OK;
	default:
		return HAL_INVALID;
	}
}

static int PR_USART_CalcBRR(uint32_t pclk_hz, uint32_t baudrate, uint32_t *brr) {
	if (baudrate == 0U || pclk_hz == 0U) {
		return HAL_INVALID;
	}

	uint32_t value = (pclk_hz + baudrate / 2U) / baudrate;
	if (value < 16U || value > 0xFFFFU) {
		return HAL_INVALID;
	}

	*brr = value;
	return HAL_OK;
}

static void PR_USART_InitPinsAndEnableClock(USART_Id_t id) {
	switch (id) {
	case USART_ID_1:
		GPIO_Init(GPIOA, GPIO_PIN_9, GPIO_MODE_OUTPUT_50MHz, GPIO_CNF_AF_PP);		// TX
		GPIO_Init(GPIOA, GPIO_PIN_10, GPIO_MODE_INPUT, GPIO_CNF_INPUT_FLOATING);	// RX
		USART1_EN_CLOCK();
		break;

	case USART_ID_2:
		GPIO_Init(GPIOA, GPIO_PIN_2, GPIO_MODE_OUTPUT_50MHz, GPIO_CNF_AF_PP);	   // TX
		GPIO_Init(GPIOA, GPIO_PIN_3, GPIO_MODE_INPUT, GPIO_CNF_INPUT_FLOATING);	   // RX
		USART2_EN_CLOCK();
		break;

	case USART_ID_3:
		GPIO_Init(GPIOB, GPIO_PIN_10, GPIO_MODE_OUTPUT_50MHz, GPIO_CNF_AF_PP);		// TX
		GPIO_Init(GPIOB, GPIO_PIN_11, GPIO_MODE_INPUT, GPIO_CNF_INPUT_FLOATING);	// RX
		USART3_EN_CLOCK();
		break;

	default:
		break;
	}
}

static USART_TypeDef *USART_GetInstance(USART_Id_t id) {
	switch (id) {
	case USART_ID_1:
		return USART1;
	case USART_ID_2:
		return USART2;
	case USART_ID_3:
		return USART3;
	default:
		return NULL;
	}
}

int USART_DeInit(USART_Id_t id) {
	USART_TypeDef *usart = USART_GetInstance(id);
	if (usart == NULL) {
		return HAL_INVALID;
	}

	uint32_t irq_mask = USART_IrqMask(id);
	NVIC_ICER1		  = irq_mask;
	usart->CR1		  = 0U;
	usart->CR2		  = 0U;
	usart->CR3		  = 0U;
	NVIC_ICPR1		  = irq_mask;

	switch (id) {
	case USART_ID_1:
		USART1_DIS_CLOCK();
		break;
	case USART_ID_2:
		USART2_DIS_CLOCK();
		break;
	case USART_ID_3:
		USART3_DIS_CLOCK();
		break;
	default:
		break;
	}

	return HAL_OK;
}

uint16_t USART_Transmit(USART_Id_t id, const uint8_t *data, uint16_t len) {
	USART_TypeDef *usart = USART_GetInstance(id);
	if (usart == NULL || data == NULL) {
		return 0U;
	}
	if ((usart->CR1 & (USART_CR1_UE | USART_CR1_TE)) != (USART_CR1_UE | USART_CR1_TE)) {
		return 0U;
	}

	uint16_t n = 0U;
	while (n < len && USART_Tx_PushByte(id, data[n]) == HAL_OK) {
		n++;
	}

	if (n > 0U) {
		usart->CR1 |= USART_CR1_TXEIE;
	}

	return n;
}

int USART_Transmit_Byte(USART_Id_t id, uint8_t data) {
	return (USART_Transmit(id, &data, 1U) == 1U) ? HAL_OK : HAL_NG;
}

int USART_Transmit_String(USART_Id_t id, const char *str) {
	if (str == NULL) {
		return HAL_INVALID;
	}

	uint16_t len = 0U;
	while (str[len] != '\0') {
		len++;
	}

	return (USART_Transmit(id, (const uint8_t *)str, len) == len) ? HAL_OK : HAL_NG;
}

static void USART_Rx_PushByte(USART_Id_t id, uint8_t data) {
	USART_Ring_Buffer_t *rx = &usart_rx_buffers[id];
	uint16_t next			= (uint16_t)((rx->head + 1U) % USART_RX_BUFFER_SIZE);

	if (next == rx->tail) {
		rx->overflow_count++;
		return;
	}

	rx->buffer[rx->head] = data;
	__asm volatile("" ::: "memory");
	rx->head			 = next;
}

static void USART_Rx_Handler(USART_Id_t id) {
	USART_TypeDef *usart = USART_GetInstance(id);
	uint32_t status		 = usart->SR;

	if ((status & (USART_SR_RXNE | USART_SR_RX_ERRORS)) == 0U) {
		return;
	}

	uint8_t data = (uint8_t)usart->DR;
	if ((status & USART_SR_RX_ERRORS) == 0U) {
		USART_Rx_PushByte(id, data);
	}
}

static int USART_Rx_PopByte(USART_Id_t id, uint8_t *data) {
	USART_Ring_Buffer_t *rx = &usart_rx_buffers[id];

	if (rx->tail == rx->head) {
		return HAL_TIMEOUT;
	}

	*data	 = rx->buffer[rx->tail];
	__asm volatile("" ::: "memory");
	rx->tail = (uint16_t)((rx->tail + 1U) % USART_RX_BUFFER_SIZE);
	return HAL_OK;
}

static int USART_Tx_PushByte(USART_Id_t id, uint8_t data) {
	USART_Ring_Buffer_t *tx = &usart_tx_buffers[id];
	uint16_t next			= (uint16_t)((tx->head + 1U) % USART_RX_BUFFER_SIZE);

	if (next == tx->tail) {
		tx->overflow_count++;
		return HAL_NG;
	}

	tx->buffer[tx->head] = data;
	__asm volatile("" ::: "memory");
	tx->head			 = next;
	return HAL_OK;
}

static void USART_Tx_Handler(USART_Id_t id) {
	USART_TypeDef *usart = USART_GetInstance(id);

	if ((usart->CR1 & USART_CR1_TXEIE) == 0U || (usart->SR & USART_SR_TXE) == 0U) {
		return;
	}

	USART_Ring_Buffer_t *tx = &usart_tx_buffers[id];
	if (tx->tail == tx->head) {
		usart->CR1 &= ~USART_CR1_TXEIE;
		return;
	}

	uint8_t data = tx->buffer[tx->tail];
	__asm volatile("" ::: "memory");
	tx->tail  = (uint16_t)((tx->tail + 1U) % USART_RX_BUFFER_SIZE);
	usart->DR = data;
}

int USART_Receive_Byte(USART_Id_t id, uint8_t *data) {
	USART_TypeDef *usart = USART_GetInstance(id);
	if (usart == NULL || data == NULL) {
		return HAL_INVALID;
	}
	if ((usart->CR1 & (USART_CR1_UE | USART_CR1_RE)) != (USART_CR1_UE | USART_CR1_RE)) {
		return HAL_NG;
	}

	return USART_Rx_PopByte(id, data);
}

void USART1_IRQHandler(void) {
	USART_Rx_Handler(USART_ID_1);
	USART_Tx_Handler(USART_ID_1);
}

void USART2_IRQHandler(void) {
	USART_Rx_Handler(USART_ID_2);
	USART_Tx_Handler(USART_ID_2);
}

void USART3_IRQHandler(void) {
	USART_Rx_Handler(USART_ID_3);
	USART_Tx_Handler(USART_ID_3);
}
