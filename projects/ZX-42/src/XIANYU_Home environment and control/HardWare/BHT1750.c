#include "BHT1750.h"
#include "i2c.h"

/* BH1750 7 位设备地址与常用命令 */
#define BH1750_I2C_ADDRESS            0x23U
#define BH1750_CMD_POWER_ON           0x01U
#define BH1750_CMD_RESET              0x07U
#define BH1750_CMD_CONTINUOUS_HI_RES  0x10U
#define BH1750_MEASURE_DELAY_MS       180U

static HAL_StatusTypeDef bh1750_write_command(uint8_t command)
{
    /* 向 BH1750 发送单字节控制命令 */
    return HAL_I2C_Master_Transmit(&hi2c1,
                                   (uint16_t)(BH1750_I2C_ADDRESS << 1U),
                                   &command,
                                   1U,
                                   100U);
}

uint8_t BH1750_TestConnection(void)
{
    /* 通过 I2C 应答检测模块是否存在 */
    return (HAL_I2C_IsDeviceReady(&hi2c1,
                                  (uint16_t)(BH1750_I2C_ADDRESS << 1U),
                                  2U,
                                  100U) == HAL_OK) ? 0U : 1U;
}

HAL_StatusTypeDef bh1750_init(void)
{
    /* 上电前先做在线检测，避免后续读写一直超时 */
    if (BH1750_TestConnection() != 0U)
    {
        return HAL_ERROR;
    }

    /* 依次执行上电、复位、配置测量模式 */
    if (bh1750_write_command(BH1750_CMD_POWER_ON) != HAL_OK)
    {
        return HAL_ERROR;
    }
    HAL_Delay(10U);

    if (bh1750_write_command(BH1750_CMD_RESET) != HAL_OK)
    {
        return HAL_ERROR;
    }
    HAL_Delay(10U);

    if (bh1750_write_command(BH1750_CMD_CONTINUOUS_HI_RES) != HAL_OK)
    {
        return HAL_ERROR;
    }

    HAL_Delay(BH1750_MEASURE_DELAY_MS);
    return HAL_OK;
}

HAL_StatusTypeDef bh1750_read_lux(float *light_lux)
{
    uint8_t raw_data[2] = {0U, 0U};
    uint16_t raw_code;

    if (light_lux == NULL)
    {
        return HAL_ERROR;
    }

    /* 连续模式下直接读取两个数据字节 */
    if (HAL_I2C_Master_Receive(&hi2c1,
                               (uint16_t)(BH1750_I2C_ADDRESS << 1U),
                               raw_data,
                               2U,
                               100U) != HAL_OK)
    {
        return HAL_ERROR;
    }

    /* 按数据手册公式将原始码值换算为 lux */
    raw_code = (uint16_t)(((uint16_t)raw_data[0] << 8U) | raw_data[1]);
    *light_lux = ((float)raw_code) / 1.2f;
    return HAL_OK;
}

void BH1750_Init(void)
{
    /* 旧接口包装，保持向下兼容 */
    (void)bh1750_init();
}

float LIght_Intensity(void)
{
    float light_lux = 0.0f;

    if (bh1750_read_lux(&light_lux) != HAL_OK)
    {
        /* 读失败时返回 0，避免上层拿到未定义值 */
        light_lux = 0.0f;
    }

    return light_lux;
}
