#include "hcsr04.h"

/**
 * @brief 初始化传感器结构体
 * @note  CubeMX中需将 Echo 引脚配置为 GPIO_MODE_AF_PP 并开启 Pull-Down (下拉电阻) !!!
 */
void HCSR04_Init(HCSR04_Handle_t *hcsr, TIM_HandleTypeDef *htim, uint32_t Channel, GPIO_TypeDef *TrigPort, uint16_t TrigPin)
{
    hcsr->Htim = htim;
    hcsr->Channel = Channel;
    hcsr->TrigPort = TrigPort;
    hcsr->TrigPin = TrigPin;

    // 映射 ActiveChannel，用于中断中判断来源
    switch (Channel)
    {
        case TIM_CHANNEL_1: hcsr->ActiveChannel = HAL_TIM_ACTIVE_CHANNEL_1; break;
        case TIM_CHANNEL_2: hcsr->ActiveChannel = HAL_TIM_ACTIVE_CHANNEL_2; break;
        case TIM_CHANNEL_3: hcsr->ActiveChannel = HAL_TIM_ACTIVE_CHANNEL_3; break;
        case TIM_CHANNEL_4: hcsr->ActiveChannel = HAL_TIM_ACTIVE_CHANNEL_4; break;
        default: hcsr->ActiveChannel = 0; break;
    }

    hcsr->State = HCSR04_STATE_IDLE;
    hcsr->Distance = 0.0f;
    hcsr->RisingTime = 0;
    hcsr->FallingTime = 0;
    hcsr->StartTick = 0;

    // 确保 Trig 拉低
    HAL_GPIO_WritePin(hcsr->TrigPort, hcsr->TrigPin, GPIO_PIN_RESET);
    
    // 此时不开启中断，由 Trigger 函数按需开启
}

/**
 * @brief 触发一次测距
 */
void HCSR04_Trigger(HCSR04_Handle_t *hcsr)
{
    // 如果处于忙碌状态，且没有超时，则跳过本次触发（防止重入）
    // 注意：超时检查函数会负责在卡死时重置状态，所以这里不需要复杂的防卡死逻辑
    if (hcsr->State == HCSR04_STATE_WAIT_RISING || hcsr->State == HCSR04_STATE_WAIT_FALLING)
    {
        return; 
    }

    // 1. 初始化本次测量状态
    hcsr->State = HCSR04_STATE_WAIT_RISING;
    hcsr->StartTick = HAL_GetTick(); // 记录起始时间，用于超时判断

    // 2. 设置捕获极性为上升沿
    __HAL_TIM_SET_CAPTUREPOLARITY(hcsr->Htim, hcsr->Channel, TIM_INPUTCHANNELPOLARITY_RISING);

    // 3. 【防死锁核心】清除定时器所有中断标志位
    // 必须清除 CCxOF (过捕获) 标志，否则拔插产生的抖动会永久锁死中断
    __HAL_TIM_CLEAR_FLAG(hcsr->Htim, TIM_FLAG_UPDATE | TIM_FLAG_CC1 | TIM_FLAG_CC2 | TIM_FLAG_CC3 | TIM_FLAG_CC4);
    __HAL_TIM_CLEAR_FLAG(hcsr->Htim, TIM_FLAG_CC1OF | TIM_FLAG_CC2OF | TIM_FLAG_CC3OF | TIM_FLAG_CC4OF);

    // 4. 开启输入捕获中断
    HAL_TIM_IC_Start_IT(hcsr->Htim, hcsr->Channel);

    // 5. 发送 Trig 脉冲 (10us - 20us)
    HAL_GPIO_WritePin(hcsr->TrigPort, hcsr->TrigPin, GPIO_PIN_SET);
    HCSR04_DELAY_US(20);
    HAL_GPIO_WritePin(hcsr->TrigPort, hcsr->TrigPin, GPIO_PIN_RESET);
}

/**
 * @brief 定时器中断回调处理
 * @note  请在 HAL_TIM_IC_CaptureCallback 中调用此函数
 */
uint8_t HCSR04_Process_IT(HCSR04_Handle_t *hcsr, TIM_HandleTypeDef *htim)
{
    // 1. 检查是不是这个定时器实例
    if (htim->Instance != hcsr->Htim->Instance) return 0;
    
    // 2. 检查通道是否匹配
    // 在中断回调中，htim->Channel 代表触发中断的通道
    if (htim->Channel != hcsr->ActiveChannel) return 0;

    // --- 状态机处理 ---
    if (hcsr->State == HCSR04_STATE_WAIT_RISING)
    {
        // [阶段1] 捕获到上升沿 (回波开始)
        hcsr->RisingTime = HAL_TIM_ReadCapturedValue(hcsr->Htim, hcsr->Channel);
        
        // 切换为捕获下降沿
        __HAL_TIM_SET_CAPTUREPOLARITY(hcsr->Htim, hcsr->Channel, TIM_INPUTCHANNELPOLARITY_FALLING);
        hcsr->State = HCSR04_STATE_WAIT_FALLING;
    }
    else if (hcsr->State == HCSR04_STATE_WAIT_FALLING)
    {
        // [阶段2] 捕获到下降沿 (回波结束)
        hcsr->FallingTime = HAL_TIM_ReadCapturedValue(hcsr->Htim, hcsr->Channel);

        // 立即关闭中断！
        // 任务已完成，避免引脚悬空噪声导致频繁进入中断
        HAL_TIM_IC_Stop_IT(hcsr->Htim, hcsr->Channel);

        // 恢复极性为默认的上升沿
        __HAL_TIM_SET_CAPTUREPOLARITY(hcsr->Htim, hcsr->Channel, TIM_INPUTCHANNELPOLARITY_RISING);

        // 计算高电平持续时间 (处理定时器溢出)
        uint32_t diff;
        if (hcsr->FallingTime >= hcsr->RisingTime)
        {
            diff = hcsr->FallingTime - hcsr->RisingTime;
        }
        else
        {
            // 溢出计算: (ARR - Rising) + Falling
            diff = (__HAL_TIM_GET_AUTORELOAD(hcsr->Htim) - hcsr->RisingTime) + hcsr->FallingTime;
        }

        // 计算距离: 1us 约等于 0.017cm (声速 340m/s)
        // 假设定时器频率为 1MHz (1us/tick)
        float temp_dist = (float)diff * 0.017f;

        // 简单的范围过滤
        if (temp_dist > 450.0f || temp_dist < 0.0f)
        {
            hcsr->Distance = -1.0f; // 标记为无效
        }
        else
        {
            hcsr->Distance = temp_dist;
        }

        hcsr->State = HCSR04_STATE_COMPLETE;
        return 1; // 表示处理成功
    }
    
    return 0;
}

/**
 * @brief 超时与异常检测 (防卡死核心函数)
 * @param timeout_ms 超时阈值，建议 60ms
 */
void HCSR04_Check_Timeout(HCSR04_Handle_t *hcsr, uint32_t timeout_ms)
{
    // 只有在“测量中”的状态才检测超时
    // 无论是卡在“等上升沿”还是“等下降沿”，只要超时统统复位
    if (hcsr->State == HCSR04_STATE_WAIT_RISING || hcsr->State == HCSR04_STATE_WAIT_FALLING)
    {
        uint32_t current_tick = HAL_GetTick();
        
        // 检查时间差
        if ((current_tick - hcsr->StartTick) > timeout_ms)
        {
            // --- 严重超时处理 ---
            
            // 1. 强制停止中断，防止干扰复位过程
            HAL_TIM_IC_Stop_IT(hcsr->Htim, hcsr->Channel);
            
            // 2. 标记数据为 Error
            hcsr->Distance = -1.0f;
            
            // 3. 强制恢复硬件配置 (极性复位)
            __HAL_TIM_SET_CAPTUREPOLARITY(hcsr->Htim, hcsr->Channel, TIM_INPUTCHANNELPOLARITY_RISING);
            
            // 4. 【至关重要】清除所有挂起的标志位
            // 特别是 CCxOF (Over-Capture Flag)，如果不清，HAL库下次可能拒绝启动中断
            __HAL_TIM_CLEAR_FLAG(hcsr->Htim, TIM_FLAG_CC1 | TIM_FLAG_CC2 | TIM_FLAG_CC3 | TIM_FLAG_CC4);
            __HAL_TIM_CLEAR_FLAG(hcsr->Htim, TIM_FLAG_CC1OF | TIM_FLAG_CC2OF | TIM_FLAG_CC3OF | TIM_FLAG_CC4OF);
            __HAL_TIM_CLEAR_FLAG(hcsr->Htim, TIM_FLAG_UPDATE);
            
            // 5. 状态机回到完成状态，允许下一次 Trigger
            hcsr->State = HCSR04_STATE_COMPLETE;
        }
    }
}

float HCSR04_ReadDistance(HCSR04_Handle_t *hcsr)
{
    return hcsr->Distance;
}