#include "EyeChart.h"
#include "stdlib.h"
#include "string.h"

// --- 全局变量定义 ---
EyeTest_HandleTypeDef eye_test;
extern HCSR04_Handle_t sensor;
// --- 视力等级配置表 ---
// 针对 128x64 OLED 屏幕配置
const VisualLevel_TypeDef visual_levels[] = {
    {64, 0.1f, 1, 1}, // 最大字号，占满全屏高度
    {56, 0.2f, 2, 3},
    {48, 0.3f, 2, 3},
    {40, 0.4f, 2, 3},
    {32, 0.5f, 2, 3},
    {28, 0.6f, 2, 3},
    {24, 0.8f, 2, 3},
    {20, 1.0f, 2, 3}, // 标准视力 1.0
    {16, 1.2f, 2, 3},
    {12, 1.5f, 2, 3}, // 较小字号
    {8, 2.0f, 2, 3}   // 极限挑战 (8像素)
};

#define LEVEL_COUNT (sizeof(visual_levels) / sizeof(visual_levels[0]))

/**
 * @brief  初始化视力检测模块
 */
void EyeTest_Init(void)
{
    memset(&eye_test, 0, sizeof(eye_test));
    eye_test.current_level = 0;
		eye_test.test_complete = 0;
    eye_test.final_result = 0.1f;
}



/**
 * @brief  开始视力检测
 */
void EyeTest_Start(void)
{
    eye_test.test_started = 1;
    eye_test.error_count = 0;
    eye_test.test_complete = 0;
    eye_test.current_level = 0;
    eye_test.final_result = visual_levels[0].visual_acuity;

    // 随机种子建议在 main.c 中使用 srand(HAL_GetTick()) 初始化
    eye_test.current_direction = rand() % 4;

    OLED_Clear();
    EyeTest_DisplayCurrentE();
	 // 播报“视力检测开始，请识别E字方向”
    Voice_SendCmd(VOICE_CMD_START, 0, NULL);
		HAL_Delay(200);
}

/**
 * @brief  在指定位置绘制E字 (核心修复函数)
 * @param x: 左上角 X 坐标
 * @param y: 左上角 Y 坐标
 * @param size: E字边长 (像素)
 * @param direction: 开口方向 (0=上, 1=右, 2=下, 3=左)
 */
void EyeTest_DrawE(int16_t x, int16_t y, uint8_t size, uint8_t direction)
{
    // 标准视力表 E 字遵循 5x5 网格比例
    // 线宽 = 边长 / 5
    uint8_t w = size / 5;
    if (w < 1)
        w = 1; // 确保最小线宽为1像素

    // 辅助变量：方便计算腿的间距
    // 腿的位置：起始、中间、结束
    // 这里使用相对坐标偏移量

    switch (direction)
    {
    case DIRECTION_UP: // 开口朝上 (类似"山")
        // 1. 底部横线 (脊背)
        OLED_DrawRectangle(x, y + size - w, size, w, OLED_FILLED);
        // 2. 左竖线
        OLED_DrawRectangle(x, y, w, size, OLED_FILLED);
        // 3. 中竖线
        OLED_DrawRectangle(x + (size - w) / 2, y, w, size, OLED_FILLED);
        // 4. 右竖线
        OLED_DrawRectangle(x + size - w, y, w, size, OLED_FILLED);
        break;

    case DIRECTION_DOWN: // 开口朝下 (类似"m")
        // 1. 顶部横线 (脊背)
        OLED_DrawRectangle(x, y, size, w, OLED_FILLED);
        // 2. 左竖线
        OLED_DrawRectangle(x, y, w, size, OLED_FILLED);
        // 3. 中竖线
        OLED_DrawRectangle(x + (size - w) / 2, y, w, size, OLED_FILLED);
        // 4. 右竖线
        OLED_DrawRectangle(x + size - w, y, w, size, OLED_FILLED);
        break;

    case DIRECTION_RIGHT: // 开口朝右 (标准"E")
        // 1. 左侧竖线 (脊背)
        OLED_DrawRectangle(x, y, w, size, OLED_FILLED);
        // 2. 顶部横线
        OLED_DrawRectangle(x, y, size, w, OLED_FILLED);
        // 3. 中间横线
        OLED_DrawRectangle(x, y + (size - w) / 2, size, w, OLED_FILLED);
        // 4. 底部横线
        OLED_DrawRectangle(x, y + size - w, size, w, OLED_FILLED);
        break;

    case DIRECTION_LEFT: // 开口朝左 (反"E")
        // 1. 右侧竖线 (脊背)
        OLED_DrawRectangle(x + size - w, y, w, size, OLED_FILLED);
        // 2. 顶部横线
        OLED_DrawRectangle(x, y, size, w, OLED_FILLED);
        // 3. 中间横线
        OLED_DrawRectangle(x, y + (size - w) / 2, size, w, OLED_FILLED);
        // 4. 底部横线
        OLED_DrawRectangle(x, y + size - w, size, w, OLED_FILLED);
        break;
    }
}

/**
 * @brief  显示当前测试的E字
 */
void EyeTest_DisplayCurrentE(void)
{
    if (!eye_test.test_started)
        return;

    OLED_Clear();

    const VisualLevel_TypeDef *level = &visual_levels[eye_test.current_level];

    // 居中计算
    int16_t x = (128 - level->size) / 2;
    int16_t y = (64 - level->size) / 2;

    EyeTest_DrawE(x, y, level->size, eye_test.current_direction);

    // 可选：在左上角显示当前等级的视力值提示，方便调试或医生查看
    OLED_Printf(0, 0, OLED_6X8, "%.1f", level->visual_acuity);
    OLED_Printf(0, 48, OLED_6X8, "%.1f", sensor.Distance);

    OLED_Update();
		
		// 拆分视力值为“整数+小数”（如0.5→0x00+0x05）
    uint8_t vision_data[2];
    vision_data[0] = (int)level->visual_acuity;
    vision_data[1] = (uint8_t)((level->visual_acuity - vision_data[0]) * 10);
    // 播报“当前视力X.Y”
    Voice_SendCmd(VOICE_CMD_CURRENT, 2, vision_data);
		
}

/**
 * @brief  进入下一级测试
 */
void EyeTest_NextLevel(void)
{
    // 记录当前通过的视力值
    eye_test.final_result = visual_levels[eye_test.current_level].visual_acuity;

    // 清除错误计数（新等级重新计算错误）
    eye_test.error_count = 0;

    // 提升等级
    eye_test.current_level++;

    // 检查是否通关
    if (eye_test.current_level >= LEVEL_COUNT)
    {
        eye_test.test_complete = 1;
        EyeTest_ShowResult();
        return;
    }
		// 播报“请识别下一个E字方向”
    Voice_SendCmd(VOICE_CMD_NEXT, 0, NULL);
    // 生成新方向并显示
    eye_test.current_direction = rand() % 4;
    EyeTest_DisplayCurrentE();
}

/**
 * @brief  处理按键输入
 * @param key: 传入的键值 (请确保 main.c 中的按键扫描返回对应的 KEY_ID)
 */
void EyeTest_HandleKeyInput(uint8_t key)
{
    if (!eye_test.test_started || eye_test.test_complete)
        return;

    uint8_t user_direction = 0xFF; // 初始化为无效值

    // --- 按键映射 (请根据实际硬件调整) ---
    // 假设: KEY_1=上, KEY_2=下, KEY_3=左, KEY_4=右
    switch (key)
    {
    case KEY_1:
        user_direction = DIRECTION_UP;
        break;
    case KEY_2:
        user_direction = DIRECTION_DOWN;
        break;
    case KEY_3:
        user_direction = DIRECTION_LEFT;
        break;
    case KEY_4:
        user_direction = DIRECTION_RIGHT;
        break;
    default:
        return; // 无效按键
    }

    // 判断正误
    if (user_direction == eye_test.current_direction)
    {
				// 答对：播报“对”
        Voice_SendCmd(VOICE_CMD_CORRECT, 0, NULL);
        // 答对了 -> 进入下一关
        EyeTest_NextLevel();
		
    }
    else
    {
			// 答错：播报“错”
        Voice_SendCmd(VOICE_CMD_WRONG, 0, NULL);
        // 答错了
        eye_test.error_count++;

        // 连续错误3次则结束
        if (eye_test.error_count >= 3)
        {
            eye_test.test_complete = 1;
        }
        else
        {
            // 错误未满3次，换个方向重试，但不升级
            // 避免用户瞎蒙同一个方向
            uint8_t new_dir;
            do
            {
                new_dir = rand() % 4;
            } while (new_dir == eye_test.current_direction); // 确保换一个不同的方向

            eye_test.current_direction = new_dir;
            EyeTest_DisplayCurrentE();
        }
    }
}

/**
 * @brief  显示测试结果
 */
void EyeTest_ShowResult(void)
{
    OLED_Clear();

    // 绘制简单的结果界面
    OLED_ShowString(20, 10, "Test Finished", OLED_8X16);

    OLED_ShowString(20, 30, "Result:", OLED_8X16);

    // 显示浮点数结果 (假设你的OLED库有 float 打印功能，如果没有，需自行转换)
    // 这里简单拆分为整数和小数部分显示
    int integer_part = (int)eye_test.final_result;
    int decimal_part = (int)((eye_test.final_result - integer_part) * 10);

    // 手动拼接显示: "X.Y"
    OLED_ShowNum(80, 30, integer_part, 1, OLED_8X16);
    OLED_ShowChar(88, 30, '.', OLED_8X16);
    OLED_ShowNum(96, 30, decimal_part, 1, OLED_8X16);

    // 添加退出提示
    OLED_ShowString(20, 48, "Press Key4 Exit", OLED_6X8);

    OLED_Update();
		 // 拆分最终视力值，播报“最终视力结果X.Y”
    uint8_t final_data[2];
    final_data[0] = integer_part;
    final_data[1] = decimal_part;
    Voice_SendCmd(VOICE_CMD_FINAL, 2, final_data);
}



// 向语音模块发送指令帧
void Voice_SendCmd(uint8_t cmd, uint8_t data_len, uint8_t *data)
{
    uint8_t frame[8] = {0};  // 帧缓存（足够容纳最大帧）
    uint8_t frame_len = 4 + data_len;  // 帧总长度=起始1+指令1+长度1+数据n+结束1
    
    // 组装帧
    frame[0] = 0xAA;          // 起始符
    frame[1] = cmd;           // 功能指令
    frame[2] = data_len;      // 数据长度
    for(uint8_t i=0; i<data_len; i++)
    {
        frame[3 + i] = data[i];  // 填充数据
    }
    frame[3 + data_len] = 0x55;  // 结束符
    
    // 通过USART2发送（需确保语音模块接USART1）
    HAL_UART_Transmit(&huart1, frame, frame_len, 100);
}

// 播报超声波测距结果（拆分浮点数为整数+小数部分发送）
void Voice_SendDistance(float distance)
{
    // 限制距离范围（避免异常值，根据传感器量程调整）
    if(distance < 0 || distance > 400) 
    {
        distance = 0.0f; // 异常值播报“0.0厘米”
    }
    
    // 拆分距离为：整数部分 + 小数部分（保留1位）
    uint8_t int_part = (uint8_t)distance;          // 整数部分（如25.5→25）
    uint8_t dec_part = (uint8_t)((distance - int_part) * 10); // 小数部分（如25.5→5）
    
    uint8_t data[2] = {int_part, dec_part};
    // 发送超声波距离播报帧
    Voice_SendCmd(VOICE_CMD_DISTANCE, 2, data);
}
