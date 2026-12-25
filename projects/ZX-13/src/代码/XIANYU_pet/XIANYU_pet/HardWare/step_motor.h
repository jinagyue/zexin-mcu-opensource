#ifndef __STEP_MOTOR_H
#define __STEP_MOTOR_H

#include "main.h"

// 选择驱动模式：8表示8拍（半步），4表示4拍（整步）
#define STEP_DRIVE_MODE  4 // 修改此值切换驱动模式

// 引脚配置（用户修改）
#define STEP_A_PIN         GPIO_PIN_3
#define STEP_A_PORT        GPIOB
#define STEP_B_PIN         GPIO_PIN_4
#define STEP_B_PORT        GPIOB
#define STEP_C_PIN         GPIO_PIN_5
#define STEP_C_PORT        GPIOB
#define STEP_D_PIN         GPIO_PIN_6
#define STEP_D_PORT        GPIOB

// 方向枚举
typedef enum {
    STEP_DIR_FORWARD = 0,  // 正转
    STEP_DIR_BACKWARD      // 反转
} Step_DirTypeDef;

// 持续旋转控制结构体（非阻塞用）
typedef struct {
    uint8_t running;       // 运行标志：0-停止，1-运行
    Step_DirTypeDef dir;   // 当前方向
    uint16_t delay_us;     // 步间延时（转速）
} Step_ContinuousTypeDef;

// 全局持续旋转控制变量（外部可访问）
extern Step_ContinuousTypeDef Step_Continuous;

// 函数声明
void StepMotor_Init(void);
void HAL_Delay_us(uint32_t us);

// 新增函数
void StepMotor_ContinuousUpdate(void);                  // 持续旋转刷新（需在主循环调用）
void StepMotor_StartContinuous(Step_DirTypeDef dir, uint16_t delay_us); // 启动持续旋转
void StepMotor_StopContinuous(void);                    // 停止持续旋转


void StepMotor_RotateAngle(Step_DirTypeDef dir, float angle, uint16_t delay_us); // 旋转指定角度
void StepMotor_RotateCircle(Step_DirTypeDef dir, float circles, uint16_t delay_us); // 旋转指定圈数
void StepMotor_ContinuousUpdate_timer(void);
#endif
