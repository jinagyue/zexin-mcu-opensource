#include "DHT11.h"
#include "main.h" // 包含 HAL 库头文件和 Delay 函数声明
#include <stdint.h>
#include "Delay.h" // 包含延时函数声明

// ---------- 引脚配置 ----------
#define DHT11_PIN GPIO_PIN_5  // DHT11 数据引脚：PA5
#define DHT11_GPIO_PORT GPIOA // DHT11 GPIO 端口

// ---------- 全局变量 ----------
uint8_t DHT11_Data[5] = {0}; // 存储湿度整数、小数、温度整数、小数、校验和

/**
 * @brief 设置 DHT11 IO 为推挽输出模式
 * @details 配置GPIO引脚为推挽输出，用于主机发送启动信号
 */
static void DHT11_Set_Output_Mode(void)
{
    GPIO_InitTypeDef GPIO_InitStruct = {0};
    GPIO_InitStruct.Pin = DHT11_PIN;
    GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;   // 推挽输出
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_HIGH; // 高速
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    HAL_GPIO_Init(DHT11_GPIO_PORT, &GPIO_InitStruct);
}

/**
 * @brief 设置 DHT11 IO 为浮空输入模式
 * @details 配置GPIO引脚为输入模式，用于接收传感器返回的数据
 */
static void DHT11_Set_Input_Mode(void)
{
    GPIO_InitTypeDef GPIO_InitStruct = {0};
    GPIO_InitStruct.Pin = DHT11_PIN;
    GPIO_InitStruct.Mode = GPIO_MODE_INPUT; // 输入模式
    GPIO_InitStruct.Pull = GPIO_PULLUP;
    HAL_GPIO_Init(DHT11_GPIO_PORT, &GPIO_InitStruct);
}

/**
 * @brief 从 DHT11 读取一个字节 (8 bits)
 * @return 读取到的字节数据
 * @note 每个bit由低电平开始，高电平持续时间决定bit值（>40us为1，<40us为0）
 */
static uint8_t DHT11_Read_Byte(void)
{
    uint8_t byte = 0;
    uint8_t retry;

    for (int i = 0; i < 8; i++)
    {
        retry = 0;
        // 1. 等待上一位的高电平或者响应的高电平结束
        while (HAL_GPIO_ReadPin(DHT11_GPIO_PORT, DHT11_PIN) == GPIO_PIN_SET && retry < 100)
        {
            Delay_us(1);
            retry++;
        }
        if (retry >= 100)
            return 0xFF; // 超时错误标记

        retry = 0;
        // 2. 等待低电平结束（50us的开始位），等待上升沿
        while (HAL_GPIO_ReadPin(DHT11_GPIO_PORT, DHT11_PIN) == GPIO_PIN_RESET && retry < 100)
        {
            Delay_us(1);
            retry++;
        }
        if (retry >= 100)
            return 0xFF; // 超时错误标记

        // 3. 延时约 40us 后读电平状态
        Delay_us(40);

        if (HAL_GPIO_ReadPin(DHT11_GPIO_PORT, DHT11_PIN) == GPIO_PIN_SET)
        {
            byte |= (1 << (7 - i)); // 高电平持续久 → 数据为 '1'
        }
    }

    return byte;
}

/**
 * @brief 读取一次完整的 DHT11 数据（40bit）
 * @param[out] temperature 温度值指针（单位：°C）
 * @param[out] humidity    湿度值指针（单位：%）
 * @return 0: 失败, 1: 成功
 *
 * 改进点：
 * - 加强超时检测
 * - 多次尝试机制（可选）
 * - 屏蔽全局中断防止被打断（可选）
 */
uint8_t DHT11_Read(float *temperature, float *humidity)
{
    uint8_t data[5];
    uint8_t checksum;
    int attempts = 3; // 最多重试 3 次

    while (attempts--)
    {
        // 步骤 1: 主机发送启动信号（拉低至少 18ms，再拉高 20~40us）
        DHT11_Set_Output_Mode();
        HAL_GPIO_WritePin(DHT11_GPIO_PORT, DHT11_PIN, GPIO_PIN_RESET);
        HAL_Delay(20); // 拉低至少18ms

        HAL_GPIO_WritePin(DHT11_GPIO_PORT, DHT11_PIN, GPIO_PIN_SET);
        Delay_us(30); // 拉高20-40us

        // 步骤 2: 切换到输入模式，等待DHT11响应
        DHT11_Set_Input_Mode();

        uint16_t retry = 0;
        // 等待DHT11拉低总线（响应信号起始，80us）
        while (HAL_GPIO_ReadPin(DHT11_GPIO_PORT, DHT11_PIN) == GPIO_PIN_SET)
        {
            Delay_us(1);
            retry++;
            if (retry > 200)
                goto read_failed; // 超时退出
        }

        retry = 0;
        // 等待DHT11拉高总线（响应信号拉高，80us）
        while (HAL_GPIO_ReadPin(DHT11_GPIO_PORT, DHT11_PIN) == GPIO_PIN_RESET)
        {
            Delay_us(1);
            retry++;
            if (retry > 200)
                goto read_failed; // 超时退出
        }

        // 步骤 3: 读取40位数据（5字节）
        for (int i = 0; i < 5; i++)
        {
            data[i] = DHT11_Read_Byte();
            if (data[i] == 0xFF) // 读取失败
                goto read_failed;
        }

        // 步骤 4: 校验数据
        checksum = data[0] + data[1] + data[2] + data[3];
        if (checksum != data[4])
            goto read_failed;

        // 步骤 5: 提取温度和湿度值
        *humidity = (float)data[0];    // 湿度整数部分
        *temperature = (float)data[2]; // 温度整数部分

        return 1; // 读取成功

    read_failed:
        HAL_Delay(100); // 失败后延时再重试
    }

    return 0; // 所有重试都失败
}

uint8_t dht11_read_data(float *temperature_c, float *humidity_percent)
{
    return DHT11_Read(temperature_c, humidity_percent);
}
