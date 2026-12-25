/* USER CODE BEGIN Header */
/**
 ******************************************************************************
 * @file           : main.c
 * @brief          : Smart Fish Tank Water Quality Control System (Auto/Manual + Dynamic Alarms)
 ******************************************************************************
 */
/* USER CODE END Header */
/* Includes ------------------------------------------------------------------*/
#include "main.h"
#include "adc.h"
#include "dma.h"
#include "i2c.h"
#include "tim.h"
#include "usart.h"
#include "gpio.h"
#include "math.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include <stdio.h>
#include <string.h>
#include "DS18B20.h"
#include "Key.h"
#include "Serial.h"
#include "oled.h"
#include "threshold_setting.h"
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

//-------------------- System Mode Enum --------------------
typedef enum {
    SYSTEM_MODE_AUTO = 0,
    SYSTEM_MODE_MANUAL
} SystemMode_t;

//-------------------- Manual Target Enum --------------------
typedef enum {
    MANUAL_TARGET_HEAT = 0,
    MANUAL_TARGET_WATER,    // 舵机补排水
    MANUAL_TARGET_OXYGEN,   // 继电器增氧
    MANUAL_TARGET_LED,      // 照明
    MANUAL_TARGET_COUNT
} ManualTarget_t;

//-------------------- Threshold Index Enum --------------------
typedef enum {
    IDX_TEMP_HIGH = 0,      // 加热控制：停止加热温度
    IDX_TEMP_LOW,           // 加热控制：开始加热温度
    IDX_WATER_HIGH,         // 补水控制：停止补水水位
    IDX_WATER_LOW,          // 补水控制：开始补水水位
    IDX_ALARM_TEMP_HI,      // 报警：温度上限
    IDX_ALARM_TEMP_LO,      // 报警：温度下限
    IDX_ALARM_PH_HI,        // 报警：PH上限 (存整数,实际值x10)
    IDX_ALARM_PH_LO,        // 报警：PH下限 (存整数,实际值x10)
    IDX_ALARM_TS_HI,        // 报警：浊度上限
    IDX_COUNT
} ThresholdIndex_t;

//-------------------- Variables --------------------
uint8_t key1_flag = 0;                   // 页面索引 0:数据, 1:控制, 2:报警
uint8_t wifi_flag = 0;                   
volatile uint8_t upload_pending = 0;     // JSON打包发送标志位(防栈溢出)
char json_buffer[512];                   // JSON数据缓冲区(因参数增加扩大至512)

uint32_t ADC_Value[3];                   
float temperature = 0;                   
float PH = 0;                            
float TS = 0;                            
int Level = 0;                           

uint8_t predict_change_days = 7;         
uint16_t alarm_status = 0;               // 报警状态字

// 模式与手动控制变量
SystemMode_t system_mode = SYSTEM_MODE_AUTO;
ManualTarget_t manual_target = MANUAL_TARGET_HEAT;
uint8_t manual_heat_state = 0;
uint8_t manual_water_state = 0;   // 舵机状态
uint8_t manual_oxygen_state = 0;  // 增氧状态
uint8_t manual_led_state = 0;

#define TS_READ_TIMES 20                 
#define PH_READ_TIMES 20                 
#define WATER_READ_TIMES 20              
#define TS_K 2047.19                     

// -------------------------- Pin Definitions --------------------------
#define HEAT_PORT       GPIOA
#define HEAT_PIN        GPIO_PIN_6       
#define OXYGEN_PORT     GPIOA            
#define OXYGEN_PIN      GPIO_PIN_7       
#define LED_PORT        GPIOB
#define LED_PIN         GPIO_PIN_6       
#define BUZZER_PORT     GPIOB
#define BUZZER_PIN      GPIO_PIN_7       

#define DEVICE_ON(PORT, PIN)  HAL_GPIO_WritePin(PORT, PIN, GPIO_PIN_SET)   
#define DEVICE_OFF(PORT, PIN) HAL_GPIO_WritePin(PORT, PIN, GPIO_PIN_RESET) 

// 蜂鸣器低电平触发专用宏
#define BUZZER_ON()     HAL_GPIO_WritePin(BUZZER_PORT, BUZZER_PIN, GPIO_PIN_RESET)
#define BUZZER_OFF()    HAL_GPIO_WritePin(BUZZER_PORT, BUZZER_PIN, GPIO_PIN_SET)

// -------------------------- Default Thresholds --------------------------
static ThresholdItemConfig threshold_config[] = {
    // ---- 自动控制类阈值 ----
    {"Temp_Hi(C)", 26, 15, 35},  
    {"Temp_Lo(C)", 24, 10, 30},  
    {"WaterHi(%)", 80, 50, 100}, 
    {"WaterLo(%)", 30, 0, 50},   
    // ---- 安全报警类阈值 ----
    {"Alm_TmpHi",  32, 20, 45},  // 默认 >32度报警
    {"Alm_TmpLo",  15, 0, 25},   // 默认 <15度报警
    {"Alm_PH_Hi",  90, 70, 140}, // 默认 >9.0报警 (界面上设为90)
    {"Alm_PH_Lo",  50, 0, 60},   // 默认 <5.0报警 (界面上设为50)
    {"Alm_TS_Hi",  800, 20, 1000} // 默认 >100NTU报警
};
static uint8_t threshold_count = sizeof(threshold_config) / sizeof(ThresholdItemConfig);

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/

/* USER CODE BEGIN PV */

/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
/* USER CODE BEGIN PFP */
static uint8_t ExtractIntField(const char *json, const char *key, int *value);
static void ApplyThresholdConstraints(void);
static void Set_Water_Servo(uint8_t state);
/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */

/**
 * @brief 提取 JSON 字段
 */
static uint8_t ExtractIntField(const char *json, const char *key, int *value)
{
    const char *found = strstr(json, key);
    if (found == NULL) return 0;
    
    const char *colon = strchr(found, ':');
    if (colon == NULL) return 0;
    
    return (sscanf(colon + 1, "%d", value) == 1) ? 1 : 0;
}

/**
 * @brief 应用阈值约束,防止逻辑冲突
 */
static void ApplyThresholdConstraints(void)
{
    // 控制阈值约束
    if (ThresholdSetting_GetCurrentValue(IDX_TEMP_HIGH) <= ThresholdSetting_GetCurrentValue(IDX_TEMP_LOW)) {
        ThresholdSetting_SetCurrentValue(IDX_TEMP_HIGH, ThresholdSetting_GetCurrentValue(IDX_TEMP_LOW) + 1);
    }
    if (ThresholdSetting_GetCurrentValue(IDX_WATER_HIGH) <= ThresholdSetting_GetCurrentValue(IDX_WATER_LOW)) {
        ThresholdSetting_SetCurrentValue(IDX_WATER_HIGH, ThresholdSetting_GetCurrentValue(IDX_WATER_LOW) + 10);
    }
    // 报警阈值约束
    if (ThresholdSetting_GetCurrentValue(IDX_ALARM_TEMP_HI) <= ThresholdSetting_GetCurrentValue(IDX_ALARM_TEMP_LO)) {
        ThresholdSetting_SetCurrentValue(IDX_ALARM_TEMP_HI, ThresholdSetting_GetCurrentValue(IDX_ALARM_TEMP_LO) + 1);
    }
    if (ThresholdSetting_GetCurrentValue(IDX_ALARM_PH_HI) <= ThresholdSetting_GetCurrentValue(IDX_ALARM_PH_LO)) {
        ThresholdSetting_SetCurrentValue(IDX_ALARM_PH_HI, ThresholdSetting_GetCurrentValue(IDX_ALARM_PH_LO) + 10);
    }
}

/**
 * @brief 舵机控制函数 (补水排水)
 * @param state 1:开启水阀(90度), 0:关闭水阀(0度)
 */
static void Set_Water_Servo(uint8_t state)
{
    if (state) {
        __HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_1, 1500); // 打开水阀
    } else {
        __HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_1, 500);  // 关闭水阀
    }
}

float TS_GetData(void)
{
  float tempData = 0;
  for (uint8_t i = 0; i < TS_READ_TIMES; i++) {
    tempData += ADC_Value[1];
    HAL_Delay(1);
  }
  tempData /= TS_READ_TIMES;
  float TS_DAT = (tempData / 4096.0) * 3.3;
  TS_DAT = -865.68 * TS_DAT + TS_K;
  // 4. 限制输出范围：下限为 0，上限为 1000
  if (TS_DAT < 0.0f) {
    TS_DAT = 0.0f;
  } else if (TS_DAT > 1000.0f) {
    // 如果你希望保留 +30 的溢出容差，这里可以改成 > 1030.0f 并且赋值为 1030.0f
    TS_DAT = 1000.0f; 
  }
  
  return TS_DAT;
}

float PH_GetData(void)
{
  float tempData = 0;
  for (uint8_t i = 0; i < PH_READ_TIMES; i++) {
    tempData += ADC_Value[0];
    HAL_Delay(1);
  }
  tempData /= PH_READ_TIMES;
  float PH_DAT = (tempData / 4096.0) * 3.3;
  PH_DAT = -5.7541 * PH_DAT + 16.654;
  if (PH_DAT > 14.0) PH_DAT = 14.0;
  if (PH_DAT < 0) PH_DAT = 0.0;
  return PH_DAT;
}

int WaterLevel_GetData(void)
{
  uint32_t tempData = 0;
  for (uint8_t i = 0; i < WATER_READ_TIMES; i++) {
    tempData += ADC_Value[2];
    HAL_Delay(1);
  }
  tempData /= WATER_READ_TIMES;
  int level = (tempData * 100) / 2662  ; 
	
  return (level>100)?100:level;
}
/**
 * @brief 水质智能预测与具体报警状态生成
 */
void Smart_Water_Predict(void)
{
    alarm_status = 0; // 每一轮清空状态，重新评估

    // 1. 读取报警阈值参数
    float a_temp_hi = (float)ThresholdSetting_GetCurrentValue(IDX_ALARM_TEMP_HI);
    float a_temp_lo = (float)ThresholdSetting_GetCurrentValue(IDX_ALARM_TEMP_LO);
    float a_ph_hi   = ThresholdSetting_GetCurrentValue(IDX_ALARM_PH_HI) / 10.0f; // 90转为9.0
    float a_ph_lo   = ThresholdSetting_GetCurrentValue(IDX_ALARM_PH_LO) / 10.0f; // 50转为5.0
    float a_ts_hi   = (float)ThresholdSetting_GetCurrentValue(IDX_ALARM_TS_HI);

    // 2. 环境异常判断 (生成报警标志位)
    if (temperature < a_temp_lo) alarm_status |= 0x01; // 温度过低
    if (temperature > a_temp_hi) alarm_status |= 0x02; // 温度过高
    if (PH < a_ph_lo) alarm_status |= 0x04;            // PH过低
    if (PH > a_ph_hi) alarm_status |= 0x08;            // PH过高

    // 3. --- 动态比例参数计算 ---
    // 浊度预警线：单向
    float ts_warning_level_high = a_ts_hi * 0.8f; // 达到报警阈值的 80%
    float ts_warning_level_low  = a_ts_hi * 0.5f; // 达到报警阈值的 50%

    // PH 预警线：双向 (计算安全区间的跨度)
    float ph_span = a_ph_hi - a_ph_lo; 
    float ph_margin_high = ph_span * 0.2f; // 距离极限仅剩 20% 的余量
    float ph_margin_low  = ph_span * 0.4f; // 距离极限仅剩 40% 的余量

    // 4. --- 综合预测换水天数判定 ---
    // 级别0：极差。浊度超标，或者酸碱度已经越界
    if (TS >= a_ts_hi || PH <= a_ph_lo || PH >= a_ph_hi) {
        predict_change_days = 0; 
        if (TS >= a_ts_hi) {
            alarm_status |= 0x10; // 浊度超标报警
        }
    } 
    // 级别1：较差 (2天)。浊度达80%，或者 PH 逼近极限 (进入上下限的20%危险区)
    else if (TS >= ts_warning_level_high || 
             PH > (a_ph_hi - ph_margin_high) || 
             PH < (a_ph_lo + ph_margin_high)) {
        predict_change_days = 2; 
    } 
    // 级别2：一般 (4天)。浊度达50%，或者 PH 开始偏离理想值 (进入上下限的40%边缘区)
    else if (TS >= ts_warning_level_low || 
             PH > (a_ph_hi - ph_margin_low) || 
             PH < (a_ph_lo + ph_margin_low)) {
        predict_change_days = 4; 
    } 
    // 级别3：良好 (7天)。水质清澈，且 PH 处于最安全的正中间地带
    else {
        predict_change_days = 7; 
    }

    // 5. 蜂鸣器控制 (有任何报警时低电平响)
    if(alarm_status > 0) {
        BUZZER_ON();
    } else {
        BUZZER_OFF();
    }
}

void Auto_Control_System(void)
{
    int temp_high = ThresholdSetting_GetCurrentValue(IDX_TEMP_HIGH);
    int temp_low  = ThresholdSetting_GetCurrentValue(IDX_TEMP_LOW);
    int water_high= ThresholdSetting_GetCurrentValue(IDX_WATER_HIGH);
    int water_low = ThresholdSetting_GetCurrentValue(IDX_WATER_LOW);

    if(temperature < (float)temp_low) {
        DEVICE_ON(HEAT_PORT, HEAT_PIN);   
    } else if (temperature > (float)temp_high) {
        DEVICE_OFF(HEAT_PORT, HEAT_PIN);  
    }

    if(Level < water_low) {
        Set_Water_Servo(1); 
    } else if(Level > water_high) {
        Set_Water_Servo(0); 
    }
    
    DEVICE_OFF(OXYGEN_PORT, OXYGEN_PIN);
    DEVICE_ON(LED_PORT, LED_PIN); 
}

void Manual_Control_System(void)
{
    if (manual_heat_state) DEVICE_ON(HEAT_PORT, HEAT_PIN);
    else DEVICE_OFF(HEAT_PORT, HEAT_PIN);

    Set_Water_Servo(manual_water_state);

    if (manual_oxygen_state) DEVICE_ON(OXYGEN_PORT, OXYGEN_PIN);
    else DEVICE_OFF(OXYGEN_PORT, OXYGEN_PIN);

    if (manual_led_state) DEVICE_ON(LED_PORT, LED_PIN);
    else DEVICE_OFF(LED_PORT, LED_PIN);
}

static void RemoteCommand_Parse(const uint8_t *data, uint16_t len)
{
    char frame[256];
    uint16_t copy_len = len > 255 ? 255 : len;
    int value = 0;
    uint8_t need_save = 0;

    memcpy(frame, data, copy_len);
    frame[copy_len] = '\0';

    if (strncmp(frame, "WIFI=1", 6) == 0) wifi_flag = 1;
    else if (strncmp(frame, "WIFI=0", 6) == 0) wifi_flag = 0;

    const char *json_start = strchr(frame, '{');
    if (json_start == NULL) return;

    if (strstr(json_start, "\"mode\":\"manual\"")) system_mode = SYSTEM_MODE_MANUAL;
    else if (strstr(json_start, "\"mode\":\"auto\"")) system_mode = SYSTEM_MODE_AUTO;

    // 手动控制命令
    if (ExtractIntField(json_start, "\"heat_state\"", &value)) manual_heat_state = value ? 1 : 0;
    if (ExtractIntField(json_start, "\"water_state\"", &value)) manual_water_state = value ? 1 : 0;
    if (ExtractIntField(json_start, "\"oxygen_state\"", &value)) manual_oxygen_state = value ? 1 : 0;
    if (ExtractIntField(json_start, "\"led_state\"", &value)) manual_led_state = value ? 1 : 0;

    // 解析控制阈值设定
    if (ExtractIntField(json_start, "\"temp_high\"", &value)) { ThresholdSetting_SetCurrentValue(IDX_TEMP_HIGH, value); need_save = 1; }
    if (ExtractIntField(json_start, "\"temp_low\"", &value)) { ThresholdSetting_SetCurrentValue(IDX_TEMP_LOW, value); need_save = 1; }
    if (ExtractIntField(json_start, "\"water_high\"", &value)) { ThresholdSetting_SetCurrentValue(IDX_WATER_HIGH, value); need_save = 1; }
    if (ExtractIntField(json_start, "\"water_low\"", &value)) { ThresholdSetting_SetCurrentValue(IDX_WATER_LOW, value); need_save = 1; }

    // 解析报警阈值设定
    if (ExtractIntField(json_start, "\"alm_temp_hi\"", &value)) { ThresholdSetting_SetCurrentValue(IDX_ALARM_TEMP_HI, value); need_save = 1; }
    if (ExtractIntField(json_start, "\"alm_temp_lo\"", &value)) { ThresholdSetting_SetCurrentValue(IDX_ALARM_TEMP_LO, value); need_save = 1; }
    if (ExtractIntField(json_start, "\"alm_ph_hi\"", &value)) { ThresholdSetting_SetCurrentValue(IDX_ALARM_PH_HI, value); need_save = 1; }
    if (ExtractIntField(json_start, "\"alm_ph_lo\"", &value)) { ThresholdSetting_SetCurrentValue(IDX_ALARM_PH_LO, value); need_save = 1; }
    if (ExtractIntField(json_start, "\"alm_ts_hi\"", &value)) { ThresholdSetting_SetCurrentValue(IDX_ALARM_TS_HI, value); need_save = 1; }

    if (need_save) {
        ApplyThresholdConstraints();
        ThresholdSetting_SaveToFlash(); 
    }
}

/* USER CODE END 0 */

int main(void)
{
  /* MCU Configuration--------------------------------------------------------*/
  HAL_Init();
  SystemClock_Config();

  MX_GPIO_Init();
  MX_DMA_Init();
  MX_ADC1_Init();
  MX_I2C1_Init();
  MX_TIM2_Init();
  MX_TIM3_Init();
  MX_USART1_UART_Init();
  MX_USART2_UART_Init();
  MX_TIM1_Init();
  
  /* USER CODE BEGIN 2 */
  BUZZER_OFF(); // 初始化关闭蜂鸣器 (高电平)
  DEVICE_OFF(HEAT_PORT, HEAT_PIN);
  DEVICE_OFF(OXYGEN_PORT, OXYGEN_PIN);
  
  HAL_TIM_PWM_Start(&htim1, TIM_CHANNEL_1);
  Set_Water_Servo(0); 

  OLED_Init(); 
  OLED_Clear();

  // 载入Flash中存储的9组阈值参数
  ThresholdSetting_Init(threshold_config, threshold_count);
  ApplyThresholdConstraints();

  HAL_ADC_Start_DMA(&hadc1, (uint32_t*)ADC_Value, 3);               
  HAL_TIM_Base_Start_IT(&htim3);                         
  Serial_Init();
  
  DS18B20_ConvertT();                                    
  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
    // ------------------ 1. 数据采集 ------------------
    temperature = Ds18b20_Get_Temp();   
    PH = PH_GetData();                  
    TS = TS_GetData();                  
    Level = WaterLevel_GetData();       

    // ------------------ 2. 智能控制与报警判定 ------------------
    Smart_Water_Predict();              
    
    if (system_mode == SYSTEM_MODE_AUTO) {
        Auto_Control_System();
    } else {
        Manual_Control_System();
    }

    // ------------------ 3. 屏幕 UI 与按键 ------------------
    ThresholdSetting_HandleKey(KEY_1, KEY_2, KEY_3, KEY_4);

    if (ThresholdSetting_GetMode() != THRESHOLD_SETTING_NORMAL) 
    {
        // 阈值设定界面 (长按KEY1进入，动态显示所有的9项参数)
        int adjust = ThresholdSetting_NeedAdjust();
        if (adjust != 0) {
            uint8_t idx = ThresholdSetting_GetCurrentIndex();
            int current_val = ThresholdSetting_GetCurrentValue(idx);
            ThresholdSetting_SetCurrentValue(idx, current_val + adjust);
            ApplyThresholdConstraints();
        }
        ThresholdSetting_Display(); 
    } 
    else 
    {
        // 正常界面：0-概览页, 1-控制页, 2-报警页
        if (Key_Check(KEY_1, KEY_SINGLE)) {
            key1_flag = (key1_flag + 1) % 3; 
        }
        if (Key_Check(KEY_2, KEY_SINGLE)) {
            system_mode = (system_mode == SYSTEM_MODE_AUTO) ? SYSTEM_MODE_MANUAL : SYSTEM_MODE_AUTO;
        }

        if (system_mode == SYSTEM_MODE_MANUAL) {
            if (Key_Check(KEY_3, KEY_SINGLE)) {
                manual_target = (ManualTarget_t)((manual_target + 1) % MANUAL_TARGET_COUNT);
            }
            if (Key_Check(KEY_4, KEY_SINGLE)) {
                if (manual_target == MANUAL_TARGET_HEAT) manual_heat_state = !manual_heat_state;
                else if (manual_target == MANUAL_TARGET_WATER) manual_water_state = !manual_water_state;
                else if (manual_target == MANUAL_TARGET_OXYGEN) manual_oxygen_state = !manual_oxygen_state;
                else if (manual_target == MANUAL_TARGET_LED) manual_led_state = !manual_led_state;
            }
        }

        OLED_Clear();
        if (key1_flag == 0)
        {
            // 第 1 页：传感器概览
            OLED_Printf(0, 0,  OLED_8X16, "Temp:%.1f C", temperature);
            OLED_Printf(0, 16, OLED_8X16, "PH  :%.2f", PH);
            OLED_Printf(0, 32, OLED_8X16, "Turb:%.1f NTU", TS);
            OLED_Printf(0, 48, OLED_8X16, "L:%d%% M:%s", Level, (system_mode == SYSTEM_MODE_AUTO) ? "AUTO":"MAN");
        }
        else if (key1_flag == 1)
        {
            // 第 2 页：控制与状态页
            if (system_mode == SYSTEM_MODE_AUTO) {
                OLED_Printf(0, 0,  OLED_8X16, "[SYS] M:AUTO");
                OLED_Printf(0, 16, OLED_8X16, "Change in:%d d", predict_change_days);
                
                OLED_Printf(0, 32, OLED_8X16, "Wtr:%s Oxy:%s", 
                            (manual_water_state || (Level < ThresholdSetting_GetCurrentValue(IDX_WATER_LOW))) ? "ON":"OF", 
                            HAL_GPIO_ReadPin(OXYGEN_PORT,OXYGEN_PIN) ? "ON":"OF");
            } else {
                OLED_Printf(0, 0,  OLED_8X16, "[MANUAL] %cHeat:%d", (manual_target == MANUAL_TARGET_HEAT) ? '>' : ' ', manual_heat_state);
                OLED_Printf(0, 16, OLED_8X16, "%cWater:%d %cOxy:%d", 
                            (manual_target == MANUAL_TARGET_WATER) ? '>' : ' ', manual_water_state,
                            (manual_target == MANUAL_TARGET_OXYGEN) ? '>' : ' ', manual_oxygen_state);
                OLED_Printf(0, 32, OLED_8X16, "%cLED  :%d", (manual_target == MANUAL_TARGET_LED) ? '>' : ' ', manual_led_state);
            }
            OLED_Printf(0, 48, OLED_8X16, "WIFI:%s", wifi_flag ? "CONN" : "DISC");
        }
        else if (key1_flag == 2)
        {
            // 第 3 页：专用的报警状态页
            int line_y = 16;
            OLED_Printf(0, 0,  OLED_8X16, "[ ALARM STATUS ]");
            
            if (alarm_status == 0) {
                OLED_Printf(0, 16, OLED_8X16, "System OK :)");
            } else {
                // 根据状态字判断并显示所有错误 (最多显3条)
                if (alarm_status & 0x01) { OLED_Printf(0, line_y, OLED_8X16, "! Temp Too Low"); line_y+=16; }
                else if (alarm_status & 0x02) { OLED_Printf(0, line_y, OLED_8X16, "! Temp Too High"); line_y+=16; }
                
                if (line_y <= 48 && (alarm_status & 0x04)) { OLED_Printf(0, line_y, OLED_8X16, "! PH Too Low"); line_y+=16; }
                else if (line_y <= 48 && (alarm_status & 0x08)) { OLED_Printf(0, line_y, OLED_8X16, "! PH Too High"); line_y+=16; }
                
                if (line_y <= 48 && (alarm_status & 0x10)) { OLED_Printf(0, line_y, OLED_8X16, "! Need H2O Chg"); line_y+=16; }
            }
        }
        OLED_Update();
    }

    // ------------------ 4. WIFI 指令接收 ------------------
    if (Uart2.RxFlag == 1) 
    {
      Uart2.RxFlag = 0;
      RemoteCommand_Parse(Uart2.RxBuf, Uart2.RxLen); 
      Serial_BUF_Clear((char *)Uart2.RxBuf, Uart2.RxLen);
    }

    // ------------------ 5. 定时数据打包上传 ------------------
    if (upload_pending == 1)
    {
        upload_pending = 0; // 清除标志
        
        snprintf(json_buffer, sizeof(json_buffer),
             "{"
             "\"temperature\":%.2f,"
             "\"ph\":%.2f,"
             "\"turbidity\":%.2f,"
             "\"liquid_level\":%d,"
             "\"predict_days\":%d,"
             "\"mode\":\"%s\","
             "\"heat_state\":%d,"
             "\"water_state\":%d,"
             "\"oxygen_state\":%d,"
             "\"led_state\":%d,"
             "\"temp_high\":%d,"
             "\"temp_low\":%d,"
             "\"water_high\":%d,"
             "\"water_low\":%d,"
             "\"alm_temp_hi\":%d,"
             "\"alm_temp_lo\":%d,"
             "\"alm_ph_hi\":%d,"
             "\"alm_ph_lo\":%d,"
             "\"alm_ts_hi\":%d"
             "}",
             temperature, PH, TS, Level, predict_change_days,
             (system_mode == SYSTEM_MODE_AUTO) ? "auto" : "manual",
             HAL_GPIO_ReadPin(HEAT_PORT, HEAT_PIN),
             manual_water_state,
             HAL_GPIO_ReadPin(OXYGEN_PORT, OXYGEN_PIN),
             HAL_GPIO_ReadPin(LED_PORT, LED_PIN),
             ThresholdSetting_GetCurrentValue(IDX_TEMP_HIGH),
             ThresholdSetting_GetCurrentValue(IDX_TEMP_LOW),
             ThresholdSetting_GetCurrentValue(IDX_WATER_HIGH),
             ThresholdSetting_GetCurrentValue(IDX_WATER_LOW),
             ThresholdSetting_GetCurrentValue(IDX_ALARM_TEMP_HI),
             ThresholdSetting_GetCurrentValue(IDX_ALARM_TEMP_LO),
             ThresholdSetting_GetCurrentValue(IDX_ALARM_PH_HI),
             ThresholdSetting_GetCurrentValue(IDX_ALARM_PH_LO),
             ThresholdSetting_GetCurrentValue(IDX_ALARM_TS_HI));

        Serial_Printf_huart2("%s", json_buffer); 
    }

    HAL_Delay(50); // 略微降低延时使得按键响应更加流畅
  }
  /* USER CODE END 3 */
}

void SystemClock_Config(void)
{
  RCC_OscInitTypeDef RCC_OscInitStruct = {0};
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};
  RCC_PeriphCLKInitTypeDef PeriphClkInit = {0};

  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSE;
  RCC_OscInitStruct.HSEState = RCC_HSE_ON;
  RCC_OscInitStruct.HSEPredivValue = RCC_HSE_PREDIV_DIV1;
  RCC_OscInitStruct.HSIState = RCC_HSI_ON;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSE;
  RCC_OscInitStruct.PLL.PLLMUL = RCC_PLL_MUL9;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV2;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_2) != HAL_OK)
  {
    Error_Handler();
  }
  PeriphClkInit.PeriphClockSelection = RCC_PERIPHCLK_ADC;
  PeriphClkInit.AdcClockSelection = RCC_ADCPCLK2_DIV6;
  if (HAL_RCCEx_PeriphCLKConfig(&PeriphClkInit) != HAL_OK)
  {
    Error_Handler();
  }
}

/* USER CODE BEGIN 4 */
void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim)
{
  if (htim->Instance == TIM3)
  {
    upload_pending = 1;
  }
}
/* USER CODE END 4 */

void Error_Handler(void)
{
  __disable_irq();
  while (1)
  {
  }
}

#ifdef  USE_FULL_ASSERT
void assert_failed(uint8_t *file, uint32_t line)
{
}
#endif /* USE_FULL_ASSERT */
