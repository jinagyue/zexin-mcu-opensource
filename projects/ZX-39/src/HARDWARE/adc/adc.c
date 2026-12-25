#include "adc.h"
#include "delay.h"	   
 
u16 ADCConvertedValue[ARRAYSIZE];
 
void RCC_Configuration(void)
{
  /* ADCCLK = PCLK2/4 */
  RCC_ADCCLKConfig(RCC_PCLK2_Div4); 
  /* Enable peripheral clocks ------------------------------------------------*/
  /* Enable DMA1 clock */
  RCC_AHBPeriphClockCmd(RCC_AHBPeriph_DMA1, ENABLE);
  /* Enable ADC1 and GPIOC clock */
  RCC_APB2PeriphClockCmd(RCC_APB2Periph_ADC1 | RCC_APB2Periph_GPIOA, ENABLE);
}
 
void GPIO_Configuration(void)
{
  GPIO_InitTypeDef GPIO_InitStructure;
  /* Configure PA.00 (ADC Channel0) as analog input -------------------------*/
  GPIO_InitStructure.GPIO_Pin  = GPIO_Pin_1 | GPIO_Pin_4;
  GPIO_InitStructure.GPIO_Mode = GPIO_Mode_AIN;//ģ����������
  GPIO_Init(GPIOA, &GPIO_InitStructure);
}




void ADCx_InitConfig(void)
{
	ADC_InitTypeDef ADC_InitStructure;
	 DMA_InitTypeDef DMA_InitStructure;
	
	/* System clocks configuration ---------------------------------------------*/
  RCC_Configuration();
 
  /* GPIO configuration ------------------------------------------------------*/
  GPIO_Configuration();
  
  /* ADC1 configuration ------------------------------------------------------*/
  
  ADC_InitStructure.ADC_Mode = ADC_Mode_Independent;
  //We will convert multiple channels
  ADC_InitStructure.ADC_ScanConvMode = ENABLE;
  ADC_InitStructure.ADC_ContinuousConvMode = ENABLE;
  ADC_InitStructure.ADC_ExternalTrigConv = ADC_ExternalTrigConv_None;
  //right 12-bit data alignment in ADC data register
  ADC_InitStructure.ADC_DataAlign = ADC_DataAlign_Right;
  // Set it to the number of channels
  ADC_InitStructure.ADC_NbrOfChannel = 2;
  ADC_Init(ADC1, &ADC_InitStructure);
 
  /* ADC1 regular channel0 configuration, rank decides the order in ADCConvertedValue, start from 1 */
  ADC_RegularChannelConfig(ADC1, ADC_Channel_1, 1, ADC_SampleTime_41Cycles5);
  /* ADC1 regular channel1 configuration */
  ADC_RegularChannelConfig(ADC1, ADC_Channel_4, 2, ADC_SampleTime_41Cycles5);
 
  /* Enable ADC1 DMA */
  ADC_DMACmd(ADC1, ENABLE);
  
  /* Enable ADC1 */
  ADC_Cmd(ADC1, ENABLE);
 
  /* Enable ADC1 reset calibration register */   
  ADC_ResetCalibration(ADC1);
  /* Check the end of ADC1 reset calibration register */
  while(ADC_GetResetCalibrationStatus(ADC1));
 
  /* Start ADC1 calibration */
  ADC_StartCalibration(ADC1);
  /* Check the end of ADC1 calibration */
  while(ADC_GetCalibrationStatus(ADC1));
     
  /* Start ADC1 Software Conversion */ 
  ADC_SoftwareStartConvCmd(ADC1, ENABLE);
 
  /* DMA1 channel1 configuration ----------------------------------------------*/
 
  DMA_DeInit(DMA1_Channel1);
  // ADC1_DR_Address    ((uint32_t)0x4001244C)
  DMA_InitStructure.DMA_PeripheralBaseAddr = (u32)&(ADC1->DR);
  DMA_InitStructure.DMA_MemoryBaseAddr     = (uint32_t)ADCConvertedValue;
  /* Direction:
      DMA_DIR_PeripheralSRC:from peripheral, 
      DMA_DIR_PeripheralDST:to peripheral
  */
  DMA_InitStructure.DMA_DIR                = DMA_DIR_PeripheralSRC;
  /* Specifies the buffer size, in data unit, of the specified Stream. 
     The data unit is equal to the configuration set in DMA_PeripheralDataSize 
     or DMA_MemoryDataSize members depending in the transfer direction. 
     Set it to the number of channels
  */
  DMA_InitStructure.DMA_BufferSize         = ARRAYSIZE;
  DMA_InitStructure.DMA_PeripheralInc      = DMA_PeripheralInc_Disable;
  // Specifies whether the memory address register should be incremented or not
  DMA_InitStructure.DMA_MemoryInc          = DMA_MemoryInc_Enable;
  DMA_InitStructure.DMA_PeripheralDataSize = DMA_PeripheralDataSize_HalfWord;
  DMA_InitStructure.DMA_MemoryDataSize     = DMA_MemoryDataSize_HalfWord;
  DMA_InitStructure.DMA_Mode               = DMA_Mode_Circular;
  // Priority among DMA channels
  DMA_InitStructure.DMA_Priority           = DMA_Priority_High;
  // From Memory to Memory
  DMA_InitStructure.DMA_M2M                = DMA_M2M_Disable;
  DMA_Init(DMA1_Channel1, &DMA_InitStructure);
  /* Enable DMA1 channel1 */
  DMA_Cmd(DMA1_Channel1, ENABLE);
}
void ADC1_IRQHandler(void)
{
  ADC_ClearITPendingBit(ADC1, ADC_IT_EOC);
  ADC_SoftwareStartConvCmd(ADC1,ENABLE);
}
























