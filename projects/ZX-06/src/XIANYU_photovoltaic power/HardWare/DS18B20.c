#include "DS18b20.h"
#include "Delay.h"

#define DS18B20_RESET_LOW_US            520U
#define DS18B20_PRESENCE_SAMPLE_US      70U
#define DS18B20_PRESENCE_RELEASE_US     410U
#define DS18B20_WRITE_1_LOW_US          6U
#define DS18B20_WRITE_0_LOW_US          65U
#define DS18B20_WRITE_SLOT_US           60U
#define DS18B20_READ_INIT_LOW_US        3U
#define DS18B20_READ_SAMPLE_US          10U
#define DS18B20_READ_SLOT_US            60U
#define DS18B20_CONVERT_TIMEOUT_MS      750U
#define DS18B20_RETRY_COUNT             3U

static float g_last_valid_temperature = 25.0f;
static uint8_t g_has_valid_temperature = 0U;

static void Ds18b20_BusRelease(void);
static uint8_t Ds18b20_ResetPulse(void);
static void Ds18B20_WriteBit(uint8_t bit_value);
static uint8_t Ds18b20_WaitReady(uint32_t timeout_ms);
static uint8_t Ds18b20_ReadScratchpad(uint8_t *scratchpad);
static uint8_t Ds18b20_Crc8(const uint8_t *data, uint8_t length);
static float Ds18b20_ConvertRawTemperature(int16_t raw_temperature);

/**
 * @brief  初始化DQ端口
 * @param  无
 * @return 无
 * @note   1-Wire 总线空闲态为高电平，输出时使用开漏更稳妥
 */
void DQ_GPIO_Init(void)
{
    GPIO_InitTypeDef GPIO_InitStruct = {0};

    HAL_GPIO_WritePin(DQ_GPIO_Port, DQ_Pin, GPIO_PIN_SET);

    GPIO_InitStruct.Pin = DQ_Pin;
    GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_OD;
    GPIO_InitStruct.Pull = GPIO_PULLUP;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_HIGH;
    HAL_GPIO_Init(DQ_GPIO_Port, &GPIO_InitStruct);
}

/**
 * @brief  将 DQ 设置为开漏输出模式
 * @param  无
 * @return 无
 */
void DQ_GPIO_OUT(void)
{
    GPIO_InitTypeDef GPIO_InitStruct = {0};

    GPIO_InitStruct.Pin = DQ_Pin;
    GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_OD;
    GPIO_InitStruct.Pull = GPIO_PULLUP;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_HIGH;
    HAL_GPIO_Init(DQ_GPIO_Port, &GPIO_InitStruct);
}

/**
 * @brief  将 DQ 设置为输入模式
 * @param  无
 * @return 无
 */
void DQ_GPIO_IN(void)
{
    GPIO_InitTypeDef GPIO_InitStruct = {0};

    GPIO_InitStruct.Pin = DQ_Pin;
    GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
    GPIO_InitStruct.Pull = GPIO_PULLUP;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_HIGH;
    HAL_GPIO_Init(DQ_GPIO_Port, &GPIO_InitStruct);
}

static void Ds18b20_BusRelease(void)
{
    DQ_Write(DQ_LEVEL_HIGHT);
}

/**
 * @brief  DS18B20 复位
 * @param  无
 * @return 无
 */
void Ds18b20_Reset(void)
{
    (void)Ds18b20_ResetPulse();
}

/**
 * @brief  发送复位脉冲并检测存在脉冲
 * @param  无
 * @return 存在脉冲: 0, 不存在脉冲: 1
 */
static uint8_t Ds18b20_ResetPulse(void)
{
    uint8_t presence_detected;

    __disable_irq();
    DQ_GPIO_OUT();
    DQ_Write(DQ_LEVEL_LOW);
    Delay_us(DS18B20_RESET_LOW_US);
    Ds18b20_BusRelease();
    DQ_GPIO_IN();
    Delay_us(DS18B20_PRESENCE_SAMPLE_US);
    presence_detected = (DQ_Read == GPIO_PIN_RESET) ? 0U : 1U;
    __enable_irq();

    Delay_us(DS18B20_PRESENCE_RELEASE_US);
    return presence_detected;
}

/**
 * @brief  检测存在脉冲
 * @param  无
 * @return 存在脉冲: 0, 不存在脉冲: 1
 */
uint8_t Ds18B20_CheckPulse(void)
{
    return Ds18b20_ResetPulse();
}

static void Ds18B20_WriteBit(uint8_t bit_value)
{
    __disable_irq();
    DQ_GPIO_OUT();
    DQ_Write(DQ_LEVEL_LOW);

    if (bit_value != 0U)
    {
        Delay_us(DS18B20_WRITE_1_LOW_US);
        Ds18b20_BusRelease();
        Delay_us(DS18B20_WRITE_SLOT_US - DS18B20_WRITE_1_LOW_US);
    }
    else
    {
        Delay_us(DS18B20_WRITE_0_LOW_US);
        Ds18b20_BusRelease();
        Delay_us(DS18B20_WRITE_SLOT_US - DS18B20_WRITE_0_LOW_US + 5U);
    }

    __enable_irq();
}

/**
 * @brief  读取1bit数据
 * @param  无
 * @return 读取到1Bit的数据
 */
uint8_t Ds18b20_Read_Bit(void)
{
    uint8_t bit_value;

    __disable_irq();
    DQ_GPIO_OUT();
    DQ_Write(DQ_LEVEL_LOW);
    Delay_us(DS18B20_READ_INIT_LOW_US);
    Ds18b20_BusRelease();
    DQ_GPIO_IN();
    Delay_us(DS18B20_READ_SAMPLE_US);
    bit_value = (DQ_Read == GPIO_PIN_SET) ? 1U : 0U;
    __enable_irq();

    Delay_us(DS18B20_READ_SLOT_US - DS18B20_READ_INIT_LOW_US - DS18B20_READ_SAMPLE_US + 5U);
    return bit_value;
}

/**
 * @brief  从 DS18B20 上读取 1Byte
 * @param  无
 * @return 读到的8位数据
 * @note   低位到高位
 */
uint8_t Ds18B20_Read_Byte(void)
{
    uint8_t data = 0x00;
    uint8_t mask;

    for (mask = 0x01; mask != 0; mask <<= 1)
    {
        if (Ds18b20_Read_Bit() != 0U)
        {
            data |= mask;
        }
    }

    return data;
}

/**
 * @brief  写入一字节数据，低位先行
 * @param  data 写入的数据
 * @return 无
 */
void Ds18B20_Write_Byte(uint8_t data)
{
    uint8_t mask;

    for (mask = 0x01; mask != 0; mask <<= 1)
    {
        Ds18B20_WriteBit((data & mask) ? 1U : 0U);
    }
}

static uint8_t Ds18b20_WaitReady(uint32_t timeout_ms)
{
    uint32_t start_tick = HAL_GetTick();

    while ((HAL_GetTick() - start_tick) < timeout_ms)
    {
        if (Ds18b20_Read_Bit() != 0U)
        {
            return 0U;
        }
        HAL_Delay(1);
    }

    return 1U;
}

static uint8_t Ds18b20_ReadScratchpad(uint8_t *scratchpad)
{
    uint8_t index;

    if (scratchpad == NULL)
    {
        return 1U;
    }

    if (Ds18b20_ResetPulse() != 0U)
    {
        return 1U;
    }

    Ds18B20_Write_Byte(SKIP_ROM);
    Ds18B20_Write_Byte(READ_SCRATCHPAD);

    for (index = 0; index < 9U; index++)
    {
        scratchpad[index] = Ds18B20_Read_Byte();
    }

    if (Ds18b20_Crc8(scratchpad, 8U) != scratchpad[8])
    {
        return 1U;
    }

    return 0U;
}

static uint8_t Ds18b20_Crc8(const uint8_t *data, uint8_t length)
{
    uint8_t crc = 0U;
    uint8_t bit_index;
    uint8_t byte_index;

    for (byte_index = 0U; byte_index < length; byte_index++)
    {
        crc ^= data[byte_index];
        for (bit_index = 0U; bit_index < 8U; bit_index++)
        {
            if ((crc & 0x01U) != 0U)
            {
                crc = (crc >> 1) ^ 0x8CU;
            }
            else
            {
                crc >>= 1;
            }
        }
    }

    return crc;
}

static float Ds18b20_ConvertRawTemperature(int16_t raw_temperature)
{
    return (float)raw_temperature * 0.0625f;
}

/**
 * @brief  DS18B20 初始化
 * @param  无
 * @return 存在脉冲: 0, 不存在脉冲: 1
 */
uint8_t Ds18b20_Init(void)
{
    return Ds18b20_ResetPulse();
}

/**
 * @brief  启动温度转换
 * @param  无
 * @return 无
 */
void DS18B20_ConvertT(void)
{
    if (Ds18b20_ResetPulse() != 0U)
    {
        return;
    }

    Ds18B20_Write_Byte(SKIP_ROM);
    Ds18B20_Write_Byte(CONVERT_TEMP);
}

/**
 * @brief  带重试与校验的温度读取接口
 * @param  temperature 输出温度指针
 * @return true: 读取成功, false: 读取失败
 */
bool Ds18b20_ReadTemp(float *temperature)
{
    uint8_t attempt;
    uint8_t scratchpad[9];
    int16_t raw_temperature;
    float converted_temperature;

    if (temperature == NULL)
    {
        return false;
    }

    for (attempt = 0U; attempt < DS18B20_RETRY_COUNT; attempt++)
    {
        if (Ds18b20_ResetPulse() != 0U)
        {
            HAL_Delay(2);
            continue;
        }

        Ds18B20_Write_Byte(SKIP_ROM);
        Ds18B20_Write_Byte(CONVERT_TEMP);

        if (Ds18b20_WaitReady(DS18B20_CONVERT_TIMEOUT_MS) != 0U)
        {
            HAL_Delay(2);
            continue;
        }

        if (Ds18b20_ReadScratchpad(scratchpad) != 0U)
        {
            HAL_Delay(2);
            continue;
        }

        raw_temperature = (int16_t)(((uint16_t)scratchpad[1] << 8) | scratchpad[0]);
        converted_temperature = Ds18b20_ConvertRawTemperature(raw_temperature);

        if ((converted_temperature < -55.0f) || (converted_temperature > 125.0f))
        {
            HAL_Delay(2);
            continue;
        }

        *temperature = converted_temperature;
        g_last_valid_temperature = converted_temperature;
        g_has_valid_temperature = 1U;
        return true;
    }

    if (g_has_valid_temperature != 0U)
    {
        *temperature = g_last_valid_temperature;
    }

    return false;
}

/**
 * @brief  获取温度
 * @param  无
 * @return 从DS18B20上读取到的温度值
 * @note   读取失败时回退到最近一次有效温度
 */
float Ds18b20_Get_Temp(void)
{
    float temperature = g_last_valid_temperature;

    (void)Ds18b20_ReadTemp(&temperature);
    return temperature;
}
