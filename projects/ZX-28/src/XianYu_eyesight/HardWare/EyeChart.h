#ifndef __EYECHART_H
#define __EYECHART_H

#include "main.h" // 确保包含你的主头文件以获取 uint8_t 等定义
#include "OLED.h" // 确保包含 OLED 驱动头文件

// 语音指令宏定义

#define VOICE_CMD_CORRECT  0x01  // 播报“对”
#define VOICE_CMD_WRONG    0x02  // 播报“错”
#define VOICE_CMD_CURRENT  0x03  // 播报“当前视力X.Y”
#define VOICE_CMD_NEXT     0x04  // 播报“请识别下一个E字方向”
#define VOICE_CMD_FINAL    0x05  // 播报“最终视力结果X.Y”
#define VOICE_CMD_START    0x06  // 播报“视力检测开始，请识别E字方向”
#define VOICE_CMD_DISTANCE  0x07  // 播报“当前距离X.Y厘米”

// --- 方向枚举 ---
typedef enum
{
    DIRECTION_UP = 0,    // 开口朝上
    DIRECTION_RIGHT = 1, // 开口朝右
    DIRECTION_DOWN = 2,  // 开口朝下
    DIRECTION_LEFT = 3   // 开口朝左
} Direction_TypeDef;

// --- 视力等级配置结构体 ---
typedef struct
{
    uint8_t size;          // 字符大小（像素，正方形边长）
    float visual_acuity;   // 视力值 (0.1 ~ 2.0)
    uint8_t correct_count; // 正确识别次数要求 (暂保留，逻辑中主要用error_count)
    uint8_t total_count;   // 总测试次数
} VisualLevel_TypeDef;

// --- 视力检测运行状态结构体 ---
typedef struct
{
    uint8_t current_level;     // 当前测试等级索引
    uint8_t current_direction; // 当前生成的E字方向
    uint8_t error_count;       // 当前等级累计错误次数
    uint8_t test_complete;     // 测试完成标志 (1=完成)
    float final_result;        // 最终视力结果
    uint8_t test_started;      // 测试进行中标志
} EyeTest_HandleTypeDef;

// --- 外部变量声明 ---
extern EyeTest_HandleTypeDef eye_test;

// --- 函数声明 ---
void EyeTest_Init(void);
void EyeTest_Start(void);
void EyeTest_HandleKeyInput(uint8_t key);
void EyeTest_DisplayCurrentE(void);

// 内部函数，通常不需要外部调用，但如果需要在其他地方画E也可以暴露
void EyeTest_DrawE(int16_t x, int16_t y, uint8_t size, uint8_t direction);
void EyeTest_NextLevel(void);
void EyeTest_ShowResult(void);
void Voice_SendCmd(uint8_t cmd, uint8_t data_len, uint8_t *data);
void Voice_SendDistance(float distance);
#endif // __EYECHART_H
