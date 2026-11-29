#include "rcc.h"
#include "common.h"

static RCC_Clocks_t rcc_clocks;

int RCC_Init(RCC_ClockLevel_t level) {
	uint32_t latency;
	uint32_t pll_mul = 0;
	uint32_t apb1	 = 0;
	uint32_t adc	 = 0;

	switch (level) {
	case RCC_CLOCK_LOW: {	 // HSE 8 MHz
		latency = 0;
		break;
	}
	case RCC_CLOCK_MEDIUM: {	// HSE × 4 = 32 MHz
		latency = 1;
		pll_mul = 4;
		adc		= CFGR_ADCPRE_DIV4;
		break;
	}
	case RCC_CLOCK_HIGH: {	  // HSE × 9 = 72 MHz
		latency = 2;
		pll_mul = 9;
		apb1	= CFGR_PPRE1_DIV2;
		adc		= CFGR_ADCPRE_DIV6;
		break;
	}
	default:
		return HAL_INVALID;
	}

	FLASH_ACR = (FLASH_ACR & ~FLASH_LATENCY_MASK) | latency | FLASH_PREFETCH;

	RCC->CR |= CR_HSEON;
	if (HAL_WaitBits(&RCC->CR, CR_HSERDY, CR_HSERDY, RCC_TIMEOUT) != HAL_OK) {
		return HAL_NG;
	}

	uint32_t cfgr = RCC->CFGR;
	cfgr &= ~(CFGR_HPRE_MASK | CFGR_PPRE1_MASK | CFGR_PPRE2_MASK | CFGR_ADCPRE_MASK | CFGR_PLLSRC_HSE | CFGR_PLLXTPRE | CFGR_PLLMUL_MASK | CFGR_USBPRE);
	cfgr |= apb1 | adc;

	if (level == RCC_CLOCK_LOW) {
		RCC->CFGR = cfgr | CFGR_SW_HSE;
		return HAL_WaitBits(&RCC->CFGR, CFGR_SWS_MASK, CFGR_SWS_HSE, RCC_TIMEOUT);
	}

	cfgr |= CFGR_PLLSRC_HSE | ((pll_mul - 2U) << 18);
	RCC->CFGR = cfgr;

	RCC->CR |= CR_PLLON;
	if (HAL_WaitBits(&RCC->CR, CR_PLLRDY, CR_PLLRDY, RCC_TIMEOUT) != HAL_OK) {
		return HAL_OK;
	}

	RCC->CFGR = (RCC->CFGR & ~CFGR_SW_MASK) | CFGR_SW_PLL;
	return HAL_WaitBits(&RCC->CFGR, CFGR_SWS_MASK, CFGR_SWS_PLL, RCC_TIMEOUT);
}

int RCC_DeInit(void) {
	RCC->CR |= CR_HSION;
	if (HAL_WaitBits(&RCC->CR, CR_HSIRDY, CR_HSIRDY, RCC_TIMEOUT) != HAL_OK) {
		return HAL_NG;
	}

	RCC->CFGR &= ~CFGR_SW_MASK;
	if (HAL_WaitBits(&RCC->CFGR, CFGR_SWS_MASK, 0, RCC_TIMEOUT) != HAL_OK) {
		return HAL_NG;
	}

	RCC->CR &= ~(CR_CSSON | CR_PLLON);
	if (HAL_WaitBits(&RCC->CR, CR_PLLRDY, 0, RCC_TIMEOUT) != HAL_OK) {
		return HAL_NG;
	}

	RCC->CR &= ~CR_HSEON;
	if (HAL_WaitBits(&RCC->CR, CR_HSERDY, 0, RCC_TIMEOUT) != HAL_OK) {
		return HAL_NG;
	}

	RCC->CR &= ~CR_HSEBYP;
	RCC->CFGR &= ~(CFGR_HPRE_MASK | CFGR_PPRE1_MASK | CFGR_PPRE2_MASK | CFGR_ADCPRE_MASK | CFGR_PLLSRC_HSE | CFGR_PLLXTPRE | CFGR_PLLMUL_MASK | CFGR_USBPRE);
	FLASH_ACR &= ~FLASH_LATENCY_MASK;

	return HAL_OK;
}

void Set_RCC_Clock(RCC_ClockLevel_t level) {
	switch (level) {
	case RCC_CLOCK_LOW:
		rcc_clocks = (RCC_Clocks_t){8000000U, 8000000U, 8000000U, 8000000U};
		break;

	case RCC_CLOCK_MEDIUM:
		rcc_clocks = (RCC_Clocks_t){32000000U, 32000000U, 32000000U, 32000000U};
		break;

	case RCC_CLOCK_HIGH:
		rcc_clocks = (RCC_Clocks_t){72000000U, 72000000U, 36000000U, 72000000U};
		break;

	default:
		break;
	}
}

uint32_t RCC_GetSYSCLKHz(void) {
	return rcc_clocks.sysclk_hz;
}
uint32_t RCC_GetHCLKHz(void) {
	return rcc_clocks.hclk_hz;
}
uint32_t RCC_GetPCLK1Hz(void) {
	return rcc_clocks.pclk1_hz;
}
uint32_t RCC_GetPCLK2Hz(void) {
	return rcc_clocks.pclk2_hz;
}