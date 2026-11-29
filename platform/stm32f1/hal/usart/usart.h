#ifndef __USART__
#define __USART__

#include "stm32f1.h"

#define USART_CR1_RE (1U << 2)
#define USART_CR1_TE (1U << 3)
#define USART_CR1_UE (1U << 13)

#define USART_SR_PE	  (1U << 0)
#define USART_SR_FE	  (1U << 1)
#define USART_SR_NE	  (1U << 2)
#define USART_SR_ORE  (1U << 3)
#define USART_SR_RXNE (1U << 5)
#define USART_SR_TXE  (1U << 7)

#define USART1_ADDRESS (PERIPHERAL_ADDRESS + 0x00013800U)
#define USART2_ADDRESS (PERIPHERAL_ADDRESS + 0x00004400U)
#define USART3_ADDRESS (PERIPHERAL_ADDRESS + 0x00004800U)

typedef struct {
	volatile uint32_t SR;
	volatile uint32_t DR;
	volatile uint32_t BRR;
	volatile uint32_t CR1;
	volatile uint32_t CR2;
	volatile uint32_t CR3;
	volatile uint32_t GTPR;
} USART_TypeDef;

#define USART1 ((USART_TypeDef *)USART1_ADDRESS)
#define USART2 ((USART_TypeDef *)USART2_ADDRESS)
#define USART3 ((USART_TypeDef *)USART3_ADDRESS)

typedef enum {
	USART_ID_1,
	USART_ID_2,
	USART_ID_3
} USART_Id_t;

int USART_Init(USART_Id_t id, uint32_t baudrate);
int USART_DeInit(USART_Id_t id);
int USART_TransmitByte(USART_Id_t id, uint8_t data, uint32_t timeout);
int USART_ReceiveByte(USART_Id_t id, uint8_t *data, uint32_t timeout);

#endif	  //__USART__
