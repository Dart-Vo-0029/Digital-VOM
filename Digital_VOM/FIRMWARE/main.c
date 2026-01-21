#include "stm32f4xx.h"
#include "stm32f4xx_adc.h"
#include "stm32f4xx_i2c.h"

#define LCD_ADDR   0x4E      // PCF8574 address (0x27 << 1)
#define VREF_MV    33000     

void init_hw(void);
uint16_t ADC_Read(void);

void LCD_Init(void);
void LCD_SendCmd(uint8_t cmd);
void LCD_SendData(uint8_t data);
void LCD_SendString(char *s);
void LCD_SetCursor(uint8_t row, uint8_t col);

void delay_ms(uint32_t ms);

void delay_ms(uint32_t ms)
{
    while (ms--)
        for (volatile uint32_t i = 0; i < 8000; i++);
}

void mv_to_str(uint16_t u, char *y)
{
	uint16_t a;
	a=u;
	if(a<0){
		a=-a;
		y[0] ='-';
	}
	else y[0] =' ';
	y[6] =a%10 +0x30;
	a=a/10;
	y[5] =a%10 +0x30;
	a=a/10;
	y[4] =a%10 +0x30;
	a=a/10;
	y[2] =a%10 +0x30;
	a=a/10;
	y[1] =a +0x30;
	y[3]='.';
}

int main(void)
{
    uint16_t adc;
    uint16_t mv;
    char lcd_buf[7];

    init_hw();
    LCD_Init();
    LCD_SetCursor(0, 0);
		LCD_SendString("DC Vol:");

    while (1)
    {
        adc = ADC_Read();
        float val = (adc * VREF_MV) / 4095;
				mv =(uint16_t)val;
        mv_to_str(mv, lcd_buf);

        LCD_SetCursor(0, 7);
        LCD_SendString(lcd_buf);
        LCD_SendString("V");

        delay_ms(500);
    }
}

void init_hw(void)
{
    GPIO_InitTypeDef gpio;
    ADC_InitTypeDef adc;
    ADC_CommonInitTypeDef adc_common;
    I2C_InitTypeDef i2c;

    RCC_AHB1PeriphClockCmd(RCC_AHB1Periph_GPIOA |
                           RCC_AHB1Periph_GPIOB, ENABLE);
    RCC_APB2PeriphClockCmd(RCC_APB2Periph_ADC1, ENABLE);
    RCC_APB1PeriphClockCmd(RCC_APB1Periph_I2C1, ENABLE);

    // ADC PA0
    gpio.GPIO_Pin = GPIO_Pin_0;
    gpio.GPIO_Mode = GPIO_Mode_AN;
    gpio.GPIO_PuPd = GPIO_PuPd_NOPULL;
    GPIO_Init(GPIOA, &gpio);

    adc_common.ADC_Mode = ADC_Mode_Independent;
    adc_common.ADC_Prescaler = ADC_Prescaler_Div4;
    ADC_CommonInit(&adc_common);

    adc.ADC_Resolution = ADC_Resolution_12b;
    adc.ADC_ContinuousConvMode = DISABLE;
    adc.ADC_DataAlign = ADC_DataAlign_Right;
    adc.ADC_NbrOfConversion = 1;
    ADC_Init(ADC1, &adc);

    ADC_RegularChannelConfig(
        ADC1, ADC_Channel_0, 1, ADC_SampleTime_84Cycles
    );

    ADC_Cmd(ADC1, ENABLE);

    // I2C1 PB6 / PB7 
    gpio.GPIO_Pin = GPIO_Pin_6 | GPIO_Pin_7;
    gpio.GPIO_Mode = GPIO_Mode_AF;
    gpio.GPIO_OType = GPIO_OType_OD;
    gpio.GPIO_PuPd = GPIO_PuPd_UP;
    GPIO_Init(GPIOB, &gpio);

    GPIO_PinAFConfig(GPIOB, GPIO_PinSource6, GPIO_AF_I2C1);
    GPIO_PinAFConfig(GPIOB, GPIO_PinSource7, GPIO_AF_I2C1);

    i2c.I2C_ClockSpeed = 100000;
    i2c.I2C_Mode = I2C_Mode_I2C;
    i2c.I2C_OwnAddress1 = 0;
    i2c.I2C_Ack = I2C_Ack_Enable;
    i2c.I2C_AcknowledgedAddress = I2C_AcknowledgedAddress_7bit;
    I2C_Init(I2C1, &i2c);
    I2C_Cmd(I2C1, ENABLE);
}

uint16_t ADC_Read(void)
{
    ADC_SoftwareStartConv(ADC1);
    while (!ADC_GetFlagStatus(ADC1, ADC_FLAG_EOC));
    return ADC_GetConversionValue(ADC1);
}

static void I2C_WriteBytes(uint8_t *data, uint8_t len)
{
    while (I2C_GetFlagStatus(I2C1, I2C_FLAG_BUSY));

    I2C_GenerateSTART(I2C1, ENABLE);
    while (!I2C_CheckEvent(I2C1, I2C_EVENT_MASTER_MODE_SELECT));

    I2C_Send7bitAddress(I2C1, LCD_ADDR, I2C_Direction_Transmitter);
    while (!I2C_CheckEvent(I2C1,
           I2C_EVENT_MASTER_TRANSMITTER_MODE_SELECTED));

    while (len--)
    {
        I2C_SendData(I2C1, *data++);
        while (!I2C_CheckEvent(I2C1,
               I2C_EVENT_MASTER_BYTE_TRANSMITTED));
    }

    I2C_GenerateSTOP(I2C1, ENABLE);
}
void LCD_SendCmd(uint8_t cmd)
{
    uint8_t d[4];
    d[0] = (cmd & 0xF0) | 0x0C;
    d[1] = (cmd & 0xF0) | 0x08;
    d[2] = ((cmd << 4) & 0xF0) | 0x0C;
    d[3] = ((cmd << 4) & 0xF0) | 0x08;
    I2C_WriteBytes(d, 4);
    delay_ms(2);
}

void LCD_SendData(uint8_t data)
{
    uint8_t d[4];
    d[0] = (data & 0xF0) | 0x0D;
    d[1] = (data & 0xF0) | 0x09;
    d[2] = ((data << 4) & 0xF0) | 0x0D;
    d[3] = ((data << 4) & 0xF0) | 0x09;
    I2C_WriteBytes(d, 4);
}

void LCD_SendString(char *s)
{
    while (*s) LCD_SendData(*s++);
}

void LCD_SetCursor(uint8_t row, uint8_t col)
{
    LCD_SendCmd((row ? 0xC0 : 0x80) + col);
}

void LCD_Init(void)
{
    delay_ms(50);
    LCD_SendCmd(0x30);
    delay_ms(5);
    LCD_SendCmd(0x30);
    delay_ms(1);
    LCD_SendCmd(0x30);
    delay_ms(10);
    LCD_SendCmd(0x20);

    LCD_SendCmd(0x28);
    LCD_SendCmd(0x0C);
    LCD_SendCmd(0x06);
    LCD_SendCmd(0x01);
}
