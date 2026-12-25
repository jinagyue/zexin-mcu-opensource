#include "DHT11.h"
#include "main.h" // 包含 HAL 库头文件和 Delay 函数声明
#include <stdint.h>
#include "Delay.h" // 包含 HAL 库头文件和 Delay 函数声明
// ---------- 引脚配置 ----------
#define DHT11_PIN GPIO_PIN_6
#define DHT11_GPIO_PORT GPIOB

// ---------- 全局变量 ----------
uint8_t DHT11_Data[5] = {0}; // 存储湿度整数、小数、温度整数、小数、校验和

/**
 * @brief 设置 DHT11 IO 为推挽输出模式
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
 */
static void DHT11_Set_Input_Mode(void)
{
    GPIO_InitTypeDef GPIO_InitStruct = {0};
    GPIO_InitStruct.Pin = DHT11_PIN;
    GPIO_InitStruct.Mode = GPIO_MODE_INPUT; // 输入模式
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    HAL_GPIO_Init(DHT11_GPIO_PORT, &GPIO_InitStruct);
}

/**
 * @brief 从 DHT11 读取一个字节 (8 bits)
 * @return 读取到的字节数据
 */
static uint8_t DHT11_Read_Byte(void)
{
    uint8_t byte = 0;
    uint8_t retry;

    for (int i = 0; i < 8; i++)
    {
        retry = 0;
        // 等待低电平结束（即上升沿开始）
        while (HAL_GPIO_ReadPin(DHT11_GPIO_PORT, DHT11_PIN) == GPIO_PIN_RESET && retry < 100)
        {
            Delay_us(1);
            retry++;
        }
        if (retry >= 100)
            return 0xFF; // 超时错误标记

        retry = 0;
        Delay_us(40); // 进入数据判断窗口：延时约 40us 后读电平状态

        if (HAL_GPIO_ReadPin(DHT11_GPIO_PORT, DHT11_PIN) == GPIO_PIN_SET)
        {
            byte |= (1 << (7 - i)); // 高电平持续久 → 数据为 '1'
        }

        retry = 0;
        // 等待当前 bit 结束（下降沿到来）
        while (HAL_GPIO_ReadPin(DHT11_GPIO_PORT, DHT11_PIN) == GPIO_PIN_SET && retry < 100)
        {
            Delay_us(1);
            retry++;
        }
        if (retry >= 100)
            return 0xFF; // 超时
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
    uint32_t start_time;
    uint8_t checksum;
    int attempts = 3; // 最多重试 3 次

    while (attempts--)
    {
        // 步骤 1: 主机发送启动信号（拉低至少 18ms，再拉高 20~40us）
        DHT11_Set_Output_Mode();
        HAL_GPIO_WritePin(DHT11_GPIO_PORT, DHT11_PIN, GPIO_PIN_RESET);
        Delay_us(18000); // 至少 18ms

        HAL_GPIO_WritePin(DHT11_GPIO_PORT, DHT11_PIN, GPIO_PIN_SET);
        Delay_us(30); // 拉高 20~40us

        // 步骤 2: 切换为输入，等待 DHT11 响应
        DHT11_Set_Input_Mode();
        Delay_us(40); // 给 DHT11 时间响应

        // 检查 DHT11 是否发出响应：先拉低 80us，再拉高 80us
        if (HAL_GPIO_ReadPin(DHT11_GPIO_PORT, DHT11_PIN) != GPIO_PIN_RESET)
        {
            continue; // 无响应，重试
        }

        // 等待 DHT11 拉低完成（应答低电平 ~80us）
        start_time = HAL_GetTick(); // 使用滴答定时器做超时判断更安全
        while (HAL_GPIO_ReadPin(DHT11_GPIO_PORT, DHT11_PIN) == GPIO_PIN_RESET)
        {
            if ((HAL_GetTick() - start_time) > 2) // 超过 2ms 认为异常
                break;
        }
        if (HAL_GPIO_ReadPin(DHT11_GPIO_PORT, DHT11_PIN) != GPIO_PIN_SET)
            continue;

        // 等待 DHT11 拉高完成（应答高电平 ~80us）
        start_time = HAL_GetTick();
        while (HAL_GPIO_ReadPin(DHT11_GPIO_PORT, DHT11_PIN) == GPIO_PIN_SET)
        {
            if ((HAL_GetTick() - start_time) > 2)
                break;
        }
        if (HAL_GPIO_ReadPin(DHT11_GPIO_PORT, DHT11_PIN) != GPIO_PIN_RESET)
            continue;

        // 步骤 3: 开始接收 5 字节数据
        for (int i = 0; i < 5; i++)
        {
            data[i] = DHT11_Read_Byte();
            if (data[i] == 0xFF)
                goto READ_ERROR; // 超时错误
        }

        // 步骤 4: 校验
        checksum = data[0] + data[1] + data[2] + data[3];
        if (checksum == data[4])
        {
            // 解析数据（DHT11 小数部分通常为 0）
            *humidity = (float)data[0] + (float)data[1] * 0.1f;
            *temperature = (float)data[2] + (float)data[3] * 0.1f;

            // 可选：保存原始数据
            for (int i = 0; i < 5; i++)
                DHT11_Data[i] = data[i];

            return 1; // 成功
        }

    READ_ERROR:
        Delay_us(50000); // 每次失败后等待 50ms 再重试
    }

    return 0; // 所有尝试均失败
}

/**
 * @brief  检测 DHT11 设备是否存在
 * @return 1: 设备在线, 0: 设备无响应
 */
uint8_t DHT11_Check(void)
{
    uint8_t retry = 0;

    // 1. 主机发送启动信号
    DHT11_Set_Output_Mode();
    HAL_GPIO_WritePin(DHT11_GPIO_PORT, DHT11_PIN, GPIO_PIN_RESET);
    HAL_Delay(20); // 拉低至少 18ms，这里用 HAL_Delay 比较稳妥

    HAL_GPIO_WritePin(DHT11_GPIO_PORT, DHT11_PIN, GPIO_PIN_SET);
    Delay_us(30); // 拉高 20~40us

    // 2. 切换为输入模式，准备接收响应
    DHT11_Set_Input_Mode();

    // 3. 等待 DHT11 拉低总线 (响应信号开始)
    // DHT11 会拉低 80us，如果超过 100us 还没拉低，说明没接好或坏了
    while (HAL_GPIO_ReadPin(DHT11_GPIO_PORT, DHT11_PIN) == GPIO_PIN_SET && retry < 100)
    {
        retry++;
        Delay_us(1);
    }
    if (retry >= 100)
        return 0;

    // 4. 等待 DHT11 释放总线 (拉高 80us)
    retry = 0;
    while (HAL_GPIO_ReadPin(DHT11_GPIO_PORT, DHT11_PIN) == GPIO_PIN_RESET && retry < 100)
    {
        retry++;
        Delay_us(1);
    }
    if (retry >= 100)
        return 0;

    return 1; // 握手成功
}
