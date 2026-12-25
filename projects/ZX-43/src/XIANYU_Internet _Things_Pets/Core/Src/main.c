/* USER CODE BEGIN Header */
/**
 ******************************************************************************
 * @file           : main.c
 * @brief          : Main program body
 ******************************************************************************
 * @attention
 *
 * Copyright (c) 2025 STMicroelectronics.
 * All rights reserved.
 *
 * This software is licensed under terms that can be found in the LICENSE file
 * in the root directory of this software component.
 * If no LICENSE file comes with this software, it is provided AS-IS.
 *
 ******************************************************************************
 */
/* USER CODE END Header */
/* Includes ------------------------------------------------------------------*/
#include "main.h"
#include "adc.h"
#include "dma.h"
#include "i2c.h"
#include "rtc.h"
#include "tim.h"
#include "usart.h"
#include "gpio.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include "math.h"
#include "OLED.h"
#include "Key.h"
#include "threshold_setting.h"

// ===== 基于STM32的物联网宠物投喂系统 =====
#include "Serial.h"
#include "DHT11.h"
#include "hx711.h"
#include <stdbool.h>
#include <string.h>
#include "Delay.h"
#include "My_RTC.h"

// ===== 宠物投喂系统阈值默认值 =====
#define FEED_WEIGHT_DEFAULT 50 // 单次投喂重量(g)
#define FEED_HOUR_DEFAULT 8    // 定时投喂-时(H)
#define FEED_MINUTE_DEFAULT 0  // 定时投喂-分(M)
#define WATER_LOW_DEFAULT 10   // 水位下限阈值(%)
#define WATER_HIGH_DEFAULT 50  // 水位上限阈值(%)

// ===== 舵机角度定义 =====
#define SERVO_CLOSE_PULSE 500 // 舵机关闭位置(0.5ms → 0°)
#define SERVO_OPEN_PULSE 2500 // 舵机打开位置(2.0ms → 135°)

// ===== HX711称重校准参数 =====
#define HX711_SCALE_FACTOR 430.0f // 每克对应的ADC计数值(需实际标定)
#define FOOD_EMPTY_THRESHOLD 5.0f // 食物不足报警阈值(g)

/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */
// ===== 串口JSON数据缓冲 =====
char json_buffer[512];

// ===== ADC采集缓冲 =====
uint32_t ADC_Vlue[1]; // ADC DMA缓冲区：[0]=PA7 水位传感器(CH7)

// ===== WIFI连接标识 =====
uint8_t wifi_flag;

// ===== 传感器数据 =====
float temperature = 0.0f; // DHT11温度(℃)
float humidity = 0.0f;    // DHT11湿度(%)
float food_weight = 0.0f; // HX711食物重量(g)
float water_level = 0.0f; // 水位百分比(%)

// ===== HX711校准 =====
static int32_t hx711_offset = 0;               // 去皮偏移值
static float hx711_scale = HX711_SCALE_FACTOR; // 比例系数

// ===== 执行器状态 =====
uint8_t servo_open = 0;   // 舵机(投食口): 0关 1开 (PA8 TIM1_CH1)
uint8_t pump_state = 0;   // 水泵:   0关 1开 (PA6)
uint8_t buzzer_state = 0; // 蜂鸣器: 0关 1开 (PB7)

// ===== 系统模式与状态 =====
PetMode_t system_mode = PET_MODE_AUTO;    // 自动/手动模式
FeedState_t feed_state = FEED_IDLE;       // 投喂状态机
PetAlarmType_t active_alarm = ALARM_NONE; // 当前报警类型

// ===== RTC实时时钟（由RTC秒中断自动更新） =====
volatile uint8_t rtc_hour = 0;
volatile uint8_t rtc_min = 0;
volatile uint8_t rtc_sec = 0;

// ===== 定时投喂控制 =====
static uint8_t feed_triggered_today = 0; // 本次定时投喂已执行标志
static uint8_t last_feed_day = 0xFF;     // 上次投喂的日期（用于跨天重置）
static uint32_t feed_start_tick = 0;     // 投喂开始时间戳
#define FEED_TIMEOUT_MS 15000            // 投喂超时15秒(防卡死)

// ===== 蜂鸣器间歇报警 =====
static uint32_t buzzer_toggle_tick = 0;

// ===== OLED显示页面 =====
uint8_t display_page = 0;
#define DISPLAY_PAGE_COUNT 3 // 0:时间+温湿度 1:重量+水位 2:设备状态

// ===== 阈值项索引枚举 =====
typedef enum
{
  IDX_FEED_WEIGHT = 0, // 单次投喂重量(g)
  IDX_FEED_HOUR,       // 定时投喂-时
  IDX_FEED_MINUTE,     // 定时投喂-分
  IDX_WATER_LOW,       // 水位下限阈值(%)
  IDX_WATER_HIGH,      // 水位上限阈值(%)
  IDX_COUNT            // 阈值项数量
} ThresholdIndex;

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

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */

// ================== 执行器控制函数 ==================

/**
 * @brief  控制水泵 (PA6, 高电平开启)
 */
void Control_Pump(uint8_t state)
{
  HAL_GPIO_WritePin(GPIOA, GPIO_PIN_6, state ? GPIO_PIN_SET : GPIO_PIN_RESET);
  pump_state = state;
}

/**
 * @brief  控制投食口舵机 (PA8 TIM1_CH1)
 */
void Control_Servo(uint8_t state)
{
  if (state)
  {
    __HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_1, SERVO_OPEN_PULSE);
    servo_open = 1;
  }
  else
  {
    __HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_1, SERVO_CLOSE_PULSE);
    servo_open = 0;
  }
}

/**
 * @brief  控制蜂鸣器 (PB7, 低电平触发)
 */
void Control_Buzzer(uint8_t state)
{
  if (state)
  {
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_7, GPIO_PIN_RESET);
    buzzer_state = 1;
  }
  else
  {
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_7, GPIO_PIN_SET);
    buzzer_state = 0;
  }
}

/**
 * @brief  语音播报接口
 * @param  voice_id  语音指令编号 (1=开始投喂, 2=定时投喂, 3=结束进食)
 */
void Voice_Play_MealTime(uint8_t voice_id)
{
  Serial_Printf_huart1("%d", voice_id);
}

// ================== 传感器读取函数 ==================

/**
 * @brief  读取水位传感器百分比 (PA7, ADC_CH7)
 */
static float WaterLevel_GetPercent(void)
{
  float adc_value = (float)ADC_Vlue[0];
  // 传感器满量程对应 ADC ~2047 (50% ADC range)，线性映射到 0~100%
  float percent = (adc_value / 2047.5f) * 100.0f;
  if (percent > 100.0f)
    percent = 100.0f;
  if (percent < 0.0f)
    percent = 0.0f;
  return percent;
}

/**
 * @brief  重置HX711称重去皮偏移
 */
void HX711_Tare(void)
{
  hx711_offset = HX711_GetData();
}

/**
 * @brief  获取食物重量 (接HX711, 返回克)
 */
static float HX711_GetWeight(void)
{
  int32_t val = (int32_t)HX711_GetData();
  float weight = (float)(val - hx711_offset) / hx711_scale;
  if (weight < 0)
    weight = 0.0f;
  return weight;
}

// ================== 投喂控制与状态机 ==================

void Start_Feeding(void)
{
  if (feed_state == FEED_IDLE)
  {
    feed_state = FEED_OPENING;
    Control_Servo(1); // 打开投食口
    feed_start_tick = HAL_GetTick();
  }
}

void Feeding_StateMachine(void)
{
  int target_weight = ThresholdSetting_GetCurrentValue(IDX_FEED_WEIGHT);
  uint32_t now = HAL_GetTick();

  switch (feed_state)
  {
  case FEED_IDLE:
    break;
  case FEED_OPENING:
    if (now - feed_start_tick >= 500) // 等待舵机转到位
    {
      feed_state = FEED_DISPENSING;
    }
    break;
  case FEED_DISPENSING:
    // 重量达到预设值，或超时(15秒防卡死)
    if (food_weight >= target_weight || (now - feed_start_tick >= FEED_TIMEOUT_MS))
    {
      Control_Servo(0);
      feed_state = FEED_CLOSING;
      feed_start_tick = now;
    }
    break;
  case FEED_CLOSING:
    if (now - feed_start_tick >= 500) // 等待舵机关闭到位
    {
      feed_state = FEED_IDLE;
      Voice_Play_MealTime(3); // 结束进食发送3
    }
    break;
  }
}

// ================== 传感器数据更新 ==================

/**
 * @brief  更新所有传感器数据
 */
static void UpdateSensorData(void)
{
  // DHT11 采样间隔至少 1500ms，避免过于频繁导致传感器无响应
  static uint32_t dht11_last_tick = 0;
  uint32_t now_tick = HAL_GetTick();
  if (now_tick - dht11_last_tick >= 1500)
  {
    dht11_last_tick = now_tick;
    DHT11_Read(&temperature, &humidity);
  }
  water_level = WaterLevel_GetPercent();
  food_weight = HX711_GetWeight();

  // 更新RTC时间（从秒中断自动更新的全局变量读取）
  rtc_hour = g_rtc_time.Hours;
  rtc_min = g_rtc_time.Minutes;
  rtc_sec = g_rtc_time.Seconds;

  // 跨天重置定时投喂标志（日期变化时自动重置）
  uint8_t today = g_rtc_date.Date;
  if (last_feed_day != today)
  {
    last_feed_day = today;
    feed_triggered_today = 0;
  }
}

// ================== 自动控制逻辑 ==================

/**
 * @brief  宠物投喂系统自动控制逻辑
 */
void AutoControl_Process(void)
{
  int feed_h = ThresholdSetting_GetCurrentValue(IDX_FEED_HOUR);
  int feed_m = ThresholdSetting_GetCurrentValue(IDX_FEED_MINUTE);
  int w_low = ThresholdSetting_GetCurrentValue(IDX_WATER_LOW);
  int w_high = ThresholdSetting_GetCurrentValue(IDX_WATER_HIGH);

  active_alarm = ALARM_NONE;

  // 1. RTC定时投喂逻辑
  //    当RTC时间到达设定的投喂时间时，自动触发投喂
  //    feed_triggered_today 标志确保每天只投喂一次
  //    跨天后由 UpdateSensorData() 中日期变化自动重置
  if (rtc_hour == feed_h && rtc_min == feed_m)
  {
    if (!feed_triggered_today)
    {
      feed_triggered_today = 1;
      Voice_Play_MealTime(2); // 定时投喂发送2
      Start_Feeding();
    }
  }

  // 3. 自动加水逻辑
  if (water_level < (float)w_low)
  {
    Control_Pump(1);
  }
  else if (water_level >= (float)w_high)
  {
    Control_Pump(0);
  }

  // 4. 重量不足时自动触发投喂（需求：重量不足时触发投食动作）
  if (food_weight < FOOD_EMPTY_THRESHOLD && feed_state == FEED_IDLE)
  {
    Voice_Play_MealTime(1); // 开始投喂发送1
    Start_Feeding();
  }

  // 5. 报警判断

  if (food_weight < FOOD_EMPTY_THRESHOLD)
  {
    active_alarm = ALARM_LOW_FOOD;
  }
  else if (temperature > 40.0f)
  {
    active_alarm = ALARM_HIGH_TEMP;
  }
}

// ================== OLED显示页面 ==================

static void DisplayPage_TimeTemp(void)
{
  OLED_Printf(0, 0, OLED_8X16, "=Pet Feeder=");
  OLED_Printf(0, 16, OLED_8X16, "Time: %02d:%02d:%02d", rtc_hour, rtc_min, rtc_sec);
  OLED_Printf(0, 32, OLED_8X16, "T:%dC H:%d%%", (int)temperature, (int)humidity);
  // 显示定时投喂设定时间
  int feed_h_disp = ThresholdSetting_GetCurrentValue(IDX_FEED_HOUR);
  int feed_m_disp = ThresholdSetting_GetCurrentValue(IDX_FEED_MINUTE);
  OLED_Printf(0, 48, OLED_8X16, "Feed:%02d:%02d %s", feed_h_disp, feed_m_disp,
              system_mode == PET_MODE_AUTO ? "AUTO" : "MAN");
}

static void DisplayPage_WeightWater(void)
{
  OLED_Printf(0, 0, OLED_8X16, "Food: %.1fg", food_weight);

  if (feed_state != FEED_IDLE)
    OLED_Printf(0, 16, OLED_8X16, "Status: FEEDING");
  else
    OLED_Printf(0, 16, OLED_8X16, "Status: IDLE");

  OLED_Printf(0, 32, OLED_8X16, "Water: %.1f%%", water_level);

  switch (active_alarm)
  {
  case ALARM_NONE:
    OLED_Printf(0, 48, OLED_8X16, "ALM: NONE");
    break;
  case ALARM_LOW_FOOD:
    OLED_Printf(0, 48, OLED_8X16, "ALM: NO FOOD!");
    break;
  case ALARM_LOW_WATER:
    OLED_Printf(0, 48, OLED_8X16, "ALM: LOW WATER");
    break;
  case ALARM_HIGH_TEMP:
    OLED_Printf(0, 48, OLED_8X16, "ALM: HIGH TEMP");
    break;
  }
}

static void DisplayPage_Devices(void)
{
  OLED_Printf(0, 0, OLED_8X16, "=Device Stat=");
  OLED_Printf(0, 16, OLED_8X16, "Pump: %s", pump_state ? "ON" : "OFF");
  OLED_Printf(0, 32, OLED_8X16, "Servo:%s", servo_open ? "OPEN" : "CLOSE");
  OLED_Printf(0, 48, OLED_8X16, "Buzzer:%s", buzzer_state ? "ON" : "OFF");
  if (wifi_flag)
  {
    OLED_Printf(90, 48, OLED_8X16, "WIFI");
  }
}

// ================== 远程控制接口 ==================

/**
 * @brief  解析WiFi模块(串口2)下发的JSON指令
 */
static void RemoteCommand_Parse(const char *data, uint16_t len)
{
  if (strncmp((char *)data, "WIFI=", 5) == 0)
  {
    // 2. 检查等号后面是否为'1'（索引5的位置）
    // 同时确保字符串有效（避免越界）
    if (data[5] == '1')
    {
      wifi_flag = 1; // 解析到WIFI=1
    }
    else if (data[5] == '0')
    {
      wifi_flag = 0;
    }
  }
  const char *json_start = strchr(data, '{');
  if (json_start == NULL)
    return;

  int ival;

  // ===== 模式切换 =====
  const char *p = strstr(json_start, "\"mode\"");
  if (p)
  {
    if (strstr(p, "\"auto\""))
    {
      system_mode = PET_MODE_AUTO;
    }
    else if (strstr(p, "\"manual\""))
    {
      system_mode = PET_MODE_MANUAL;
    }
  }

  // ===== 手动控制指令 =====
  p = strstr(json_start, "\"pump\"");
  if (p && system_mode == PET_MODE_MANUAL)
  {
    p = strchr(p, ':');
    if (p && sscanf(p + 1, "%d", &ival) == 1)
      Control_Pump(ival ? 1 : 0);
  }

  p = strstr(json_start, "\"feed\"");
  if (p && system_mode == PET_MODE_MANUAL)
  {
    p = strchr(p, ':');
    if (p && sscanf(p + 1, "%d", &ival) == 1)
    {
      if (ival == 1)
      {
        Voice_Play_MealTime(1); // 开始投喂发送1
        Start_Feeding();
      }
    }
  }

  // ===== 远程阈值设置 =====
  p = strstr(json_start, "\"feed_w\"");
  if (p)
  {
    p = strchr(p, ':');
    if (p && sscanf(p + 1, "%d", &ival) == 1)
      ThresholdSetting_SetCurrentValue(IDX_FEED_WEIGHT, ival);
  }

  p = strstr(json_start, "\"f_hour\"");
  if (p)
  {
    p = strchr(p, ':');
    if (p && sscanf(p + 1, "%d", &ival) == 1)
      ThresholdSetting_SetCurrentValue(IDX_FEED_HOUR, ival);
  }

  p = strstr(json_start, "\"f_min\"");
  if (p)
  {
    p = strchr(p, ':');
    if (p && sscanf(p + 1, "%d", &ival) == 1)
      ThresholdSetting_SetCurrentValue(IDX_FEED_MINUTE, ival);
  }

  p = strstr(json_start, "\"w_low\"");
  if (p)
  {
    p = strchr(p, ':');
    if (p && sscanf(p + 1, "%d", &ival) == 1)
      ThresholdSetting_SetCurrentValue(IDX_WATER_LOW, ival);
  }

  p = strstr(json_start, "\"w_high\"");
  if (p)
  {
    p = strchr(p, ':');
    if (p && sscanf(p + 1, "%d", &ival) == 1)
      ThresholdSetting_SetCurrentValue(IDX_WATER_HIGH, ival);
  }

  // ===== 远程RTC校时 =====
  // 支持单独下发任意字段，未下发的字段保持当前值
  // 示例：
  // {"rtc_h":12}              → 只改小时
  // {"rtc_m":30}              → 只改分钟
  // {"rtc_s":15}              → 只改秒
  // {"rtc_h":12,"rtc_m":30}   → 同时改时和分
  // {"rtc_h":12,"rtc_m":30,"rtc_s":0} → 全部修改
  {
    uint8_t need_set_time = 0;
    // 以当前RTC时间为默认值
    int rtc_h = (int)g_rtc_time.Hours;
    int rtc_m_val = (int)g_rtc_time.Minutes;
    int rtc_s_val = (int)g_rtc_time.Seconds;

    p = strstr(json_start, "\"rtc_h\"");
    if (p)
    {
      p = strchr(p, ':');
      if (p && sscanf(p + 1, "%d", &ival) == 1 && ival >= 0 && ival <= 23)
      {
        rtc_h = ival;
        need_set_time = 1;
      }
    }

    p = strstr(json_start, "\"rtc_m\"");
    if (p)
    {
      p = strchr(p, ':');
      if (p && sscanf(p + 1, "%d", &ival) == 1 && ival >= 0 && ival <= 59)
      {
        rtc_m_val = ival;
        need_set_time = 1;
      }
    }

    p = strstr(json_start, "\"rtc_s\"");
    if (p)
    {
      p = strchr(p, ':');
      if (p && sscanf(p + 1, "%d", &ival) == 1 && ival >= 0 && ival <= 59)
      {
        rtc_s_val = ival;
        need_set_time = 1;
      }
    }

    if (need_set_time)
    {
      MyRTC_SetTime((uint8_t)rtc_h, (uint8_t)rtc_m_val, (uint8_t)rtc_s_val);
    }
  }
}

// ================== 系统监测主逻辑 ==================

/**
 * @brief  宠物喂食器监测主循环逻辑
 */
void PetSystem_Process(void)
{
  UpdateSensorData();
  Feeding_StateMachine();

  if (system_mode == PET_MODE_AUTO)
  {
    AutoControl_Process();
  }
  else
  {
    // 手动模式报警检测
    active_alarm = ALARM_NONE;
    if (water_level < 10.0f)
      active_alarm = ALARM_LOW_WATER;
    else if (food_weight < FOOD_EMPTY_THRESHOLD)
      active_alarm = ALARM_LOW_FOOD;
  }

  // 报警蜂鸣器控制（间歇报警）
  if (active_alarm != ALARM_NONE)
  {
    uint32_t now = HAL_GetTick();
    uint32_t interval = 500;
    if (now - buzzer_toggle_tick >= interval)
    {
      buzzer_toggle_tick = now;
      if (buzzer_state)
        Control_Buzzer(0);
      else
        Control_Buzzer(1);
    }
  }
  else
  {
    Control_Buzzer(0);
    buzzer_toggle_tick = 0;
  }

  // OLED显示
  OLED_Clear();
  switch (display_page)
  {
  case 0:
    DisplayPage_TimeTemp();
    break;
  case 1:
    DisplayPage_WeightWater();
    break;
  case 2:
    DisplayPage_Devices();
    break;
  default:
    DisplayPage_TimeTemp();
    break;
  }

  OLED_Update();
}

// ================== 阈值配置 ==================
/**
 * @brief 定义系统中可配置的阈值项
 */
ThresholdItemConfig threshold_config[] = {
    {"投喂重量(g)", FEED_WEIGHT_DEFAULT, 10, 500},
    {"定时-时", FEED_HOUR_DEFAULT, 0, 23},
    {"定时-分", FEED_MINUTE_DEFAULT, 0, 59},
    {"水位下限(%)", WATER_LOW_DEFAULT, 0, 100},
    {"水位上限(%)", WATER_HIGH_DEFAULT, 0, 100},
};
uint8_t threshold_count = sizeof(threshold_config) / sizeof(ThresholdItemConfig);

/* USER CODE END 0 */

/**
 * @brief  The application entry point.
 * @retval int
 */
int main(void)
{

  /* USER CODE BEGIN 1 */
  // 用户自定义初始化代码
  /* USER CODE END 1 */

  /* MCU Configuration--------------------------------------------------------*/

  /* Reset of all peripherals, Initializes the Flash interface and the Systick. */
  HAL_Init();

  /* USER CODE BEGIN Init */
  // 用户自定义初始化代码
  /* USER CODE END Init */

  /* Configure the system clock */
  SystemClock_Config();

  /* USER CODE BEGIN SysInit */
  // 用户自定义系统初始化代码
  /* USER CODE END SysInit */

  /* Initialize all configured peripherals */
  MX_GPIO_Init();
  MX_DMA_Init();
  MX_ADC1_Init();
  MX_I2C1_Init();
  MX_TIM2_Init();
  MX_TIM3_Init();
  MX_USART1_UART_Init();
  MX_USART2_UART_Init();
  MX_TIM1_Init();
  MX_RTC_Init();
  /* USER CODE BEGIN 2 */

  // RTC自定义初始化（BKP掉电保持 + 秒中断）
  MyRTC_Init();

  OLED_Init();

  // 启动ADC DMA连续采集（1通道：MQ2烟雾 PB1 CH9）
  HAL_ADC_Start_DMA(&hadc1, ADC_Vlue, 1);
  // 启动定时器1 PWM输出（用于控制舵机）
  HAL_TIM_PWM_Start(&htim1, TIM_CHANNEL_1);
  // 启动定时器3中断（用于周期性数据上传到WiFi）
  HAL_TIM_Base_Start_IT(&htim3);
  /* 开启 RTC 秒中断触发源 */
  HAL_RTCEx_SetSecond_IT(&hrtc);
  OLED_Clear();
  OLED_Printf(0, 0, OLED_8X16, "Pet Feeder    ");
  OLED_Printf(0, 16, OLED_8X16, "System Init..");
  OLED_Update();

  // 初始化所有执行器关闭
  Control_Pump(0);
  Control_Servo(0);
  Control_Buzzer(0);

  Serial_Init();

  Delay_us(50000); // 延时等待HX711稳定
  HX711_Tare();

  // 初始化阈值设置模块（自动从Flash加载保存的阈值，若无有效数据则用默认值）
  ThresholdSetting_Init(threshold_config, threshold_count);

  // 所有外设初始化完成，使能按键扫描（防止上电GPIO浮空导致误触发）
  Key_Init();

  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    // ===== 处理WiFi远程控制指令（UART2） =====
    if (Uart2.RxFlag == 1)
    {
      Uart2.RxFlag = 0;
      RemoteCommand_Parse((const char *)Uart2.RxBuf, Uart2.RxLen);
      Serial_BUF_Clear((char *)Uart2.RxBuf, Uart2.RxLen);
    }

    // ===== 处理阈值设置按键 =====
    ThresholdSetting_HandleKey(KEY_1, KEY_2, KEY_3, KEY_4);

    if (ThresholdSetting_GetMode() != THRESHOLD_SETTING_NORMAL)
    {
      // --- 阈值设置模式 ---
      int adjust_value = ThresholdSetting_NeedAdjust();
      if (adjust_value != 0)
      {
        uint8_t current_index = ThresholdSetting_GetCurrentIndex();
        int current_value = ThresholdSetting_GetCurrentValue(current_index);
        current_value += adjust_value;
        ThresholdSetting_SetCurrentValue(current_index, current_value);
      }
      ThresholdSetting_Display();
    }
    else
    {
      // --- 正常监控模式 ---

      // KEY3短按：切换OLED显示页面
      if (Key_Check(KEY_3, KEY_SINGLE))
      {
        display_page = (display_page + 1) % DISPLAY_PAGE_COUNT;
      }

      // KEY2短按：手动模式下舵机投喂(开关)
      if (Key_Check(KEY_2, KEY_SINGLE))
      {
        if (system_mode == PET_MODE_MANUAL)
        {
          if (servo_open)
          {
            Control_Servo(0);
            feed_state = FEED_IDLE;
          }
          else
          {
            Control_Servo(1);
            feed_state = FEED_IDLE; // 直接控制舵机，不使用自动称重状态机
          }
        }
      }

      // KEY2长按：手动模式下水泵(开关)
      if (Key_Check(KEY_2, KEY_LONG))
      {
        if (system_mode == PET_MODE_MANUAL)
        {
          Control_Pump(pump_state ? 0 : 1);
        }
      }

      // KEY4短按：切换自动/手动模式
      if (Key_Check(KEY_4, KEY_SINGLE))
      {
        if (system_mode == PET_MODE_AUTO)
          system_mode = PET_MODE_MANUAL;
        else
          system_mode = PET_MODE_AUTO;
        Control_Buzzer(1);
        HAL_Delay(100);
        Control_Buzzer(0);
      }

      // 执行宠物喂食器监测主逻辑
      PetSystem_Process();
    }

    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
  }
  /* USER CODE END 3 */
}

/**
 * @brief System Clock Configuration
 * @retval None
 */
void SystemClock_Config(void)
{
  RCC_OscInitTypeDef RCC_OscInitStruct = {0};
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};
  RCC_PeriphCLKInitTypeDef PeriphClkInit = {0};

  /** Initializes the RCC Oscillators according to the specified parameters
   * in the RCC_OscInitTypeDef structure.
   */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSE | RCC_OSCILLATORTYPE_LSE;
  RCC_OscInitStruct.HSEState = RCC_HSE_ON;
  RCC_OscInitStruct.HSEPredivValue = RCC_HSE_PREDIV_DIV1;
  RCC_OscInitStruct.LSEState = RCC_LSE_ON;
  RCC_OscInitStruct.HSIState = RCC_HSI_ON;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSE;
  RCC_OscInitStruct.PLL.PLLMUL = RCC_PLL_MUL9;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  /** Initializes the CPU, AHB and APB buses clocks
   */
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK | RCC_CLOCKTYPE_SYSCLK | RCC_CLOCKTYPE_PCLK1 | RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV2;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_2) != HAL_OK)
  {
    Error_Handler();
  }
  PeriphClkInit.PeriphClockSelection = RCC_PERIPHCLK_RTC | RCC_PERIPHCLK_ADC;
  PeriphClkInit.RTCClockSelection = RCC_RTCCLKSOURCE_LSE;
  PeriphClkInit.AdcClockSelection = RCC_ADCPCLK2_DIV6;
  if (HAL_RCCEx_PeriphCLKConfig(&PeriphClkInit) != HAL_OK)
  {
    Error_Handler();
  }
}

/* USER CODE BEGIN 4 */
/**
 * @brief  定时器中断回调 - 周期性上传传感器数据（JSON格式通过WiFi串口2）
 */
void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim)
{
  if (htim->Instance == TIM3)
  {
    int len = snprintf(json_buffer, sizeof(json_buffer),
                       "{"
                       "\"temperature\":%.1f,"
                       "\"humidity\":%.1f,"
                       "\"weight\":%.1f,"
                       "\"water\":%.1f,"
                       "\"pump\":%d,"
                       "\"feed\":%d,"
                       "\"mode\":\"%s\"}",
                       temperature, humidity,
                       food_weight, water_level,
                       pump_state,
                       feed_state == FEED_IDLE ? 0 : 1,
                       system_mode == PET_MODE_AUTO ? "auto" : "manual");
    Serial_Printf_huart2("%s\r\n", json_buffer);
  }
}
/* USER CODE END 4 */

/**
 * @brief  This function is executed in case of error occurrence.
 * @retval None
 */
void Error_Handler(void)
{
  /* USER CODE BEGIN Error_Handler_Debug */
  /* User can add his own implementation to report the HAL error return state */
  __disable_irq();
  while (1)
  {
  }
  /* USER CODE END Error_Handler_Debug */
}
#ifdef USE_FULL_ASSERT
/**
 * @brief  Reports the name of the source file and the source line number
 *         where the assert_param error has occurred.
 * @param  file: pointer to the source file name
 * @param  line: assert_param error line source number
 * @retval None
 */
void assert_failed(uint8_t *file, uint32_t line)
{
  /* USER CODE BEGIN 6 */
  /* User can add his own implementation to report the file name and line number,
     ex: printf("Wrong parameters value: file %s on line %d\r\n", file, line) */
  /* USER CODE END 6 */
}
#endif /* USE_FULL_ASSERT */
