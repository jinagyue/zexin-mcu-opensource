#include "O2.h"                  // Device header


void BubbleSort(uint16_t *pbuf, uint8_t len)      
{
    uint16_t i = 0, j = 0, temp = 0;
    for (i = 0; i < len - 1; i++)
    {

        for (j = i + 1; j < len; j++)                         
        {
            if (pbuf[i] > pbuf[j])
            {
                temp = pbuf[i];
                pbuf[i] = pbuf[j];                                
                pbuf[j] = temp;
            }
        }
    }
}

u16 Get_Adc_Average(u8 times)
{
	uint16_t buf[100];
	u32 temp_val=0;
	u8 t;
	for(t=0;t<times;t++)
	{
		//temp_val+=Get_Adc(ch);
		buf[t]=ADC_Value[2];
		//Delay_us(10);
	}
	BubbleSort(buf,times);
	for(t=20;t<times-20;t++)
	temp_val+=buf[t];
	return temp_val/(times-40);
} 	 

