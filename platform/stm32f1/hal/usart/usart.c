#include "rcc.h"
#include "common.h"
#include "gpio.h"
#include "usart.h"

#define USART_SR_RX_ERRORS (USART_SR_PE | USART_SR_FE | USART_SR_NE | USART_SR_ORE)

static int PR_USART_Select(USART_Id_t id, USART_TypeDef **usart, uint32_t *pclk_hz);
static int PR_USART_CalcBRR(uint32_t pclk_hz, uint32_t baudrate, uint32_t *brr);
static void PR_USART_InitPinsAndEnableClock(USART_Id_t id);
static USART_TypeDef *PR_USART_GetInstance(USART_Id_t id);

int USART_Init(USART_Id_t id, uint32_t baudrate) {
	USART_TypeDef *usart;
	uint32_t pclk_hz;
	uint32_t brr;

	if (PR_USART_Select(id, &usart, &pclk_hz) != HAL_OK || PR_USART_CalcBRR(pclk_hz, baudrate, &brr) != HAL_OK) {
		return HAL_INVALID;
	}

	PR_USART_InitPinsAndEnableClock(id);
	usart->CR1 = 0U;
	usart->CR2 = 0U;
	usart->CR3 = 0U;
	usart->BRR = brr;
	usart->CR1 = USART_CR1_UE | USART_CR1_TE | USART_CR1_RE;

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
		GPIO_Init(GPIOA, GPIO_PIN_9, GPIO_MODE_OUTPUT_50MHz, GPIO_CNF_AF_PP);
		GPIO_Init(GPIOA, GPIO_PIN_10, GPIO_MODE_INPUT, GPIO_CNF_INPUT_FLOATING);
		USART1_EN_CLOCK();
		break;

	case USART_ID_2:
		GPIO_Init(GPIOA, GPIO_PIN_2, GPIO_MODE_OUTPUT_50MHz, GPIO_CNF_AF_PP);
		GPIO_Init(GPIOA, GPIO_PIN_3, GPIO_MODE_INPUT, GPIO_CNF_INPUT_FLOATING);
		USART2_EN_CLOCK();
		break;

	case USART_ID_3:
		GPIO_Init(GPIOB, GPIO_PIN_10, GPIO_MODE_OUTPUT_50MHz, GPIO_CNF_AF_PP);
		GPIO_Init(GPIOB, GPIO_PIN_11, GPIO_MODE_INPUT, GPIO_CNF_INPUT_FLOATING);
		USART3_EN_CLOCK();
		break;

	default:
		break;
	}
}

static USART_TypeDef *PR_USART_GetInstance(USART_Id_t id) {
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
	USART_TypeDef *usart = PR_USART_GetInstance(id);
	if (usart == NULL) {
		return HAL_INVALID;
	}

	usart->CR1 = 0U;
	usart->CR2 = 0U;
	usart->CR3 = 0U;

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

int USART_TransmitByte(USART_Id_t id, uint8_t data, uint32_t timeout) {
	USART_TypeDef *usart = PR_USART_GetInstance(id);
	if (usart == NULL) {
		return HAL_INVALID;
	}
	if ((usart->CR1 & (USART_CR1_UE | USART_CR1_TE)) != (USART_CR1_UE | USART_CR1_TE)) {
		return HAL_NG;
	}

	int result = HAL_WaitBits(&usart->SR, USART_SR_TXE, USART_SR_TXE, timeout);
	if (result != HAL_OK) {
		return result;
	}

	usart->DR = data;
	return HAL_OK;
}

int USART_ReceiveByte(USART_Id_t id, uint8_t *data, uint32_t timeout) {
	USART_TypeDef *usart = PR_USART_GetInstance(id);
	if (usart == NULL || data == NULL) {
		return HAL_INVALID;
	}
	if ((usart->CR1 & (USART_CR1_UE | USART_CR1_RE)) != (USART_CR1_UE | USART_CR1_RE)) {
		return HAL_NG;
	}

	for (uint32_t i = 0; i < timeout; ++i) {
		uint32_t status = usart->SR;

		if ((status & USART_SR_RX_ERRORS) != 0U) {
			(void)usart->DR;	// Đọc SR rồi DR để xóa cờ lỗi
			return HAL_NG;
		}
		if ((status & USART_SR_RXNE) != 0U) {
			*data = (uint8_t)usart->DR;
			return HAL_OK;
		}
	}

	return HAL_TIMEOUT;
}
