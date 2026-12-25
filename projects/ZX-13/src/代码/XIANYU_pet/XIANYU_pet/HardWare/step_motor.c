#include "step_motor.h"



// 8拍驱动相序表（半步模式）
const uint8_t StepPhase_Half[8][4] = {
    {1, 0, 0, 0}, {1, 1, 0, 0}, {0, 1, 0, 0}, {0, 1, 1, 0},
    {0, 0, 1, 0}, {0, 0, 1, 1}, {0, 0, 0, 1}, {1, 0, 0, 1}
};

// 4拍驱动相序表（整步模式）
const uint8_t StepPhase_Full[4][4] = {
    {1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}, {0, 0, 0, 1}
};

// 根据驱动模式选择相序表
#if STEP_DRIVE_MODE == 8
const uint8_t (*StepPhase)[4] = StepPhase_Half;
const uint8_t STEP_TOTAL_STEPS = 8;
#else
const uint8_t (*StepPhase)[4] = StepPhase_Full;
const uint8_t STEP_TOTAL_STEPS = 4;
#endif

// 电机参数：28BYJ-48半步驱动下，1圈=4096步
#if STEP_DRIVE_MODE == 8
#define STEP_PER_CIRCLE 4096
#else
#define STEP_PER_CIRCLE 2048  // 4拍驱动下，1圈=2048步
#endif


// 静态变量
static uint8_t s_current_step = 0;          // 当前步序
Step_ContinuousTypeDef Step_Continuous = {0}; // 持续旋转控制（初始停止）


// 初始化函数（不变）
void StepMotor_Init(void) {
    GPIO_InitTypeDef GPIO_InitStruct = {0};
    __HAL_RCC_GPIOB_CLK_ENABLE();
    GPIO_InitStruct.Pin = STEP_A_PIN | STEP_B_PIN | STEP_C_PIN | STEP_D_PIN;
    GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_MEDIUM;
    HAL_GPIO_Init(STEP_A_PORT, &GPIO_InitStruct);
    // 初始全低
    HAL_GPIO_WritePin(STEP_A_PORT, STEP_A_PIN, GPIO_PIN_RESET);
    HAL_GPIO_WritePin(STEP_B_PORT, STEP_B_PIN, GPIO_PIN_RESET);
    HAL_GPIO_WritePin(STEP_C_PORT, STEP_C_PIN, GPIO_PIN_RESET);
    HAL_GPIO_WritePin(STEP_D_PORT, STEP_D_PIN, GPIO_PIN_RESET);
}


/**
 * 持续旋转刷新函数（核心非阻塞逻辑）
 * 需在主循环中调用，根据Step_Continuous状态执行单步动作
 */
void StepMotor_ContinuousUpdate_timer(void) {
    if (Step_Continuous.running == 0) return; // 未运行则退出

    // 根据方向更新步序
    if (Step_Continuous.dir == STEP_DIR_FORWARD) {
        s_current_step = (s_current_step + 1) % STEP_TOTAL_STEPS;
    } else {
        s_current_step = (s_current_step + STEP_TOTAL_STEPS - 1) % STEP_TOTAL_STEPS;
    }

    // 输出当前相序
    HAL_GPIO_WritePin(STEP_A_PORT, STEP_A_PIN, StepPhase[s_current_step][0] ? GPIO_PIN_SET : GPIO_PIN_RESET);
    HAL_GPIO_WritePin(STEP_B_PORT, STEP_B_PIN, StepPhase[s_current_step][1] ? GPIO_PIN_SET : GPIO_PIN_RESET);
    HAL_GPIO_WritePin(STEP_C_PORT, STEP_C_PIN, StepPhase[s_current_step][2] ? GPIO_PIN_SET : GPIO_PIN_RESET);
    HAL_GPIO_WritePin(STEP_D_PORT, STEP_D_PIN, StepPhase[s_current_step][3] ? GPIO_PIN_SET : GPIO_PIN_RESET);
}

/**
 * 持续旋转刷新函数（核心非阻塞逻辑）
 * 需在主循环中调用，根据Step_Continuous状态执行单步动作
 */
void StepMotor_ContinuousUpdate(void) {
    if (Step_Continuous.running == 0) return; // 未运行则退出

    // 根据方向更新步序
    if (Step_Continuous.dir == STEP_DIR_FORWARD) {
        s_current_step = (s_current_step + 1) % STEP_TOTAL_STEPS;
    } else {
        s_current_step = (s_current_step + STEP_TOTAL_STEPS - 1) % STEP_TOTAL_STEPS;
    }

    // 输出当前相序
    HAL_GPIO_WritePin(STEP_A_PORT, STEP_A_PIN, StepPhase[s_current_step][0] ? GPIO_PIN_SET : GPIO_PIN_RESET);
    HAL_GPIO_WritePin(STEP_B_PORT, STEP_B_PIN, StepPhase[s_current_step][1] ? GPIO_PIN_SET : GPIO_PIN_RESET);
    HAL_GPIO_WritePin(STEP_C_PORT, STEP_C_PIN, StepPhase[s_current_step][2] ? GPIO_PIN_SET : GPIO_PIN_RESET);
    HAL_GPIO_WritePin(STEP_D_PORT, STEP_D_PIN, StepPhase[s_current_step][3] ? GPIO_PIN_SET : GPIO_PIN_RESET);

    // 步间延时（控制转速）
    Delay_us(Step_Continuous.delay_us);
}

/**
 * 启动持续旋转
 * @param dir：方向（STEP_DIR_FORWARD/STEP_DIR_BACKWARD）
 * @param delay_us：步间延时（转速，500~2000us）
 */
void StepMotor_StartContinuous(Step_DirTypeDef dir, uint16_t delay_us) {
    Step_Continuous.dir = dir;
    Step_Continuous.delay_us = delay_us;
    Step_Continuous.running = 1; // 启动标志
}

/**
 * 停止持续旋转
 */
void StepMotor_StopContinuous(void) {
    Step_Continuous.running = 0; // 清除运行标志
    // 可选：停止后断电（全低）
    HAL_GPIO_WritePin(STEP_A_PORT, STEP_A_PIN, GPIO_PIN_RESET);
    HAL_GPIO_WritePin(STEP_B_PORT, STEP_B_PIN, GPIO_PIN_RESET);
    HAL_GPIO_WritePin(STEP_C_PORT, STEP_C_PIN, GPIO_PIN_RESET);
    HAL_GPIO_WritePin(STEP_D_PORT, STEP_D_PIN, GPIO_PIN_RESET);
}

/**
 * 旋转指定角度（阻塞式，完成后自动停止）
 * @param dir：方向
 * @param angle：角度（如90.0→90度）
 * @param delay_us：步间延时
 * 注：28BYJ-48驱动下，1度≈(STEP_PER_CIRCLE/360)步
 */
void StepMotor_RotateAngle(Step_DirTypeDef dir, float angle, uint16_t delay_us) {
    if (angle <= 0) return; // 角度无效
    
    // 计算所需步数（根据驱动模式自动调整）
    uint32_t steps = (uint32_t)((angle * STEP_PER_CIRCLE / 360.0f) + 0.5f);
    
    // 执行指定步数
    for (uint32_t i = 0; i < steps; i++) {
        if (dir == STEP_DIR_FORWARD) {
            s_current_step = (s_current_step + 1) % STEP_TOTAL_STEPS;
        } else {
            s_current_step = (s_current_step + STEP_TOTAL_STEPS - 1) % STEP_TOTAL_STEPS;
        }
        // 输出相序
        HAL_GPIO_WritePin(STEP_A_PORT, STEP_A_PIN, StepPhase[s_current_step][0] ? GPIO_PIN_SET : GPIO_PIN_RESET);
        HAL_GPIO_WritePin(STEP_B_PORT, STEP_B_PIN, StepPhase[s_current_step][1] ? GPIO_PIN_SET : GPIO_PIN_RESET);
        HAL_GPIO_WritePin(STEP_C_PORT, STEP_C_PIN, StepPhase[s_current_step][2] ? GPIO_PIN_SET : GPIO_PIN_RESET);
        HAL_GPIO_WritePin(STEP_D_PORT, STEP_D_PIN, StepPhase[s_current_step][3] ? GPIO_PIN_SET : GPIO_PIN_RESET);
        Delay_us(delay_us);
    }
}

/**
 * 旋转指定圈数（阻塞式）
 * @param dir：方向
 * @param circles：圈数（如1.5→1.5圈）
 * @param delay_us：步间延时
 * 注：1圈=STEP_PER_CIRCLE步（根据驱动模式自动调整）   8相延时时间1000-1500
 */
void StepMotor_RotateCircle(Step_DirTypeDef dir, float circles, uint16_t delay_us) {
    if (circles <= 0) return; // 圈数无效
    
    // 计算所需步数（根据驱动模式自动调整）
    uint32_t steps = (uint32_t)((circles * STEP_PER_CIRCLE) + 0.5f);
    
    // 执行指定步数
    for (uint32_t i = 0; i < steps; i++) {
        if (dir == STEP_DIR_FORWARD) {
            s_current_step = (s_current_step + 1) % STEP_TOTAL_STEPS;
        } else {
            s_current_step = (s_current_step + STEP_TOTAL_STEPS - 1) % STEP_TOTAL_STEPS;
        }
        HAL_GPIO_WritePin(STEP_A_PORT, STEP_A_PIN, StepPhase[s_current_step][0] ? GPIO_PIN_SET : GPIO_PIN_RESET);
        HAL_GPIO_WritePin(STEP_B_PORT, STEP_B_PIN, StepPhase[s_current_step][1] ? GPIO_PIN_SET : GPIO_PIN_RESET);
        HAL_GPIO_WritePin(STEP_C_PORT, STEP_C_PIN, StepPhase[s_current_step][2] ? GPIO_PIN_SET : GPIO_PIN_RESET);
        HAL_GPIO_WritePin(STEP_D_PORT, STEP_D_PIN, StepPhase[s_current_step][3] ? GPIO_PIN_SET : GPIO_PIN_RESET);
        Delay_us(delay_us);
    }
}
