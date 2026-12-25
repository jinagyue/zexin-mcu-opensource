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
#include "tim.h"
#include "usart.h"
#include "gpio.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include "math.h"
#include "OLED.h"
#include "Key.h"
#include "threshold_setting.h"

// ===== 基于STM32的智能鞋柜系统 =====
#include "Serial.h"
#include "DHT11.h"
#include "PM_25.h"
#include <stdbool.h>
#include <string.h>
#include "Delay.h"

// ADC采样平均次数
#define ADC_SAMPLE_TIMES 20

// ===== 智能鞋柜阈值默认值 =====
#define TEMP_THRESHOLD_DEFAULT 15   // 温度下限阈值(℃)，低于此值开启加热
#define HUMI_THRESHOLD_DEFAULT 70   // 湿度上限阈值(%)，高于此值开启加热+通风
#define DUST_THRESHOLD_DEFAULT 400  // 粉尘浓度上限(ug/m3)，高于此值开启通风
#define AIR_THRESHOLD_DEFAULT 200   // MQ135空气质量阈值(PPM)，高于此值开启UV杀菌
#define LIGHT_THRESHOLD_DEFAULT 500 // 光照阈值(ADC值)，低于开灯

/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */
// ===== 串口JSON数据缓冲 =====
char json_buffer[512];

// ===== ADC采集缓冲 =====
uint32_t ADC_Vlue[2]; // ADC DMA缓冲区：[0]=PB0光敏传感器(CH8), [1]=PB1 MQ135(CH9)

// ===== 传感器数据 =====
float temperature = 0.0f; // DHT11温度(℃)
float humidity = 0.0f;    // DHT11湿度(%)
float mq135_ppm = 0.0f;   // MQ135空气质量(PPM)
uint32_t light_adc = 0;   // 光敏传感器ADC原始值(0~4095，值越大越暗)
float dust_pm25 = 0.0f;   // PM2.5粉尘浓度(ug/m3) - 串口3接收

// ===== 执行器状态 =====
uint8_t heater_state = 0;    // 加热片: 0关 1开 (PA6)
uint8_t fan_state = 0;       // 风扇:   0关 1开 (PA7)
uint8_t uv_lamp_state = 0;   // UV消毒灯: 0关 1开 (PA11)
uint16_t led_brightness = 0; // 照明灯PWM亮度 0~999 (PA8 TIM1_CH1)
uint8_t buzzer_state = 0;    // 蜂鸣器: 0关 1开 (PB7)
bool door_opened = false;    // 柜门状态: true=开 false=关 (PB4干簧管)

// ===== 系统模式 =====
ShoeMode_t system_mode = SHOE_MODE_AUTO; // 自动/手动模式
AlarmType_t active_alarm = ALARM_NONE;   // 当前报警类型

// ===== 蜂鸣器间歇报警 =====
static uint32_t buzzer_toggle_tick = 0;

// ===== OLED显示页面 =====
uint8_t display_page = 0;
#define DISPLAY_PAGE_COUNT 3 // 0:温湿度&空气 1:粉尘&光照&门 2:执行器状态

// ===== 阈值项索引枚举 =====
typedef enum
{
  IDX_TEMP_LOW = 0, // 温度下限阈值(℃)
  IDX_HUMI_HIGH,    // 湿度上限阈值(%)
  IDX_DUST_HIGH,    // 粉尘浓度上限(ug/m3)
  IDX_AIR_QUALITY,  // MQ135空气质量阈值(PPM)
  IDX_LIGHT_LOW,    // 光照阈值(ADC值，高于此值说明暗，开灯)
  IDX_COUNT         // 阈值项数量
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
 * @brief  控制加热片 (PA6, 高电平开启)
 */
void Control_Heater(uint8_t state)
{
  HAL_GPIO_WritePin(GPIOA, GPIO_PIN_6, state ? GPIO_PIN_SET : GPIO_PIN_RESET);
  heater_state = state;
}

/**
 * @brief  控制风扇 (PA7, 高电平开启)
 */
void Control_Fan(uint8_t state)
{
  HAL_GPIO_WritePin(GPIOA, GPIO_PIN_7, state ? GPIO_PIN_SET : GPIO_PIN_RESET);
  fan_state = state;
}

/**
 * @brief  控制UV消毒灯 (PA11, 高电平开启)
 */
void Control_UVLamp(uint8_t state)
{
  HAL_GPIO_WritePin(GPIOA, GPIO_PIN_11, state ? GPIO_PIN_SET : GPIO_PIN_RESET);
  uv_lamp_state = state;
}

/**
 * @brief  控制照明灯PWM亮度 (PA8, TIM1_CH1, 0~999)
 */
void Control_LED(uint16_t brightness)
{
  if (brightness > 999)
    brightness = 999;
  __HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_1, brightness);
  led_brightness = brightness;
}

/**
 * @brief  控制蜂鸣器 (PB7, 低电平触发有源蜂鸣器)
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

// ================== 传感器读取函数 ==================

/**
 * @brief  读取干簧管传感器判断柜门状态 (PB4)
 * @return true=柜门打开, false=柜门关闭
 * @note   干簧管：门关闭时磁铁靠近导通低电平；门打开断开高电平(上拉)
 */
bool ReedSwitch_IsDoorOpened(void)
{
  return (HAL_GPIO_ReadPin(GPIOB, GPIO_PIN_4) == GPIO_PIN_RESET);
}

/**
 * @brief  读取光敏传感器ADC值 (PB0, ADC_CH8)
 * @return ADC值 (0~4095, 值越大越暗)
 */
uint32_t LightSensor_GetADC(void)
{
  return ADC_Vlue[0];
}

/**
 * @brief  读取MQ135空气质量传感器PPM (PB1, ADC_CH9)
 * @return 空气质量PPM估算值
 */
float MQ135_GetPPM(void)
{
  float adc_value = (float)ADC_Vlue[1];
  float voltage = adc_value * 3.3f / 4096.0f;
  float RS = (3.3f - voltage) / (voltage + 0.001f) * 1.0f;
  float R0 = 3.6f;
  float ratio = RS / R0;
  float ppm = 116.6020682f * pow(ratio, -2.769034857f);
  if (ppm < 0)
    ppm = 0;
  if (ppm > 9999)
    ppm = 9999;
  return ppm;
}

// ================== 自动控制逻辑 ==================

/**
 * @brief  智能鞋柜自动控制逻辑
 *
 * 1. 温度低于阈值 → 开启加热
 * 2. 湿度高于阈值 → 开启加热+通风
 * 3. PM2.5粉尘浓度高于阈值 → 开启通风
 * 4. MQ135空气质量差(PPM高) → 开启UV杀菌
 * 5. 柜门关闭 → 自动开启消毒灯；柜门打开 → 消毒灯关闭
 * 6. 光照值低(ADC高)且柜门打开 → 开启照明灯
 */
void AutoControl_Process(void)
{
  int temp_low = ThresholdSetting_GetCurrentValue(IDX_TEMP_LOW);
  int humi_high = ThresholdSetting_GetCurrentValue(IDX_HUMI_HIGH);
  int dust_high = ThresholdSetting_GetCurrentValue(IDX_DUST_HIGH);
  int air_high = ThresholdSetting_GetCurrentValue(IDX_AIR_QUALITY);
  int light_low = ThresholdSetting_GetCurrentValue(IDX_LIGHT_LOW);

  bool need_heat = false;
  bool need_fan = false;
  active_alarm = ALARM_NONE;

  // 温度低于阈值 → 加热
  if (temperature < (float)temp_low)
  {
    need_heat = true;
    active_alarm = ALARM_LOW_TEMP;
  }

  // 湿度高于阈值 → 加热 + 通风
  if (humidity > (float)humi_high)
  {
    need_heat = true;
    need_fan = true;
    active_alarm = ALARM_HIGH_HUMIDITY;
  }

  // PM2.5粉尘浓度高于阈值 → 通风
  if (dust_pm25 > (float)dust_high)
  {
    need_fan = true;
    active_alarm = ALARM_HIGH_DUST;
  }

  // MQ135空气质量差 → UV杀菌(门关时)
  bool need_uv_air = false;
  if (mq135_ppm > (float)air_high)
  {
    need_uv_air = true;
    active_alarm = ALARM_BAD_AIR;
  }

  // 柜门状态控制UV消毒灯
  if (!door_opened)
  {
    // 柜门关闭：开UV消毒
    Control_UVLamp(1);
  }
  else
  {
    // 柜门打开：关UV消毒（安全）
    Control_UVLamp(0);
  }

  // 光照控制：暗(ADC值高)且柜门打开 → 开灯
  if (door_opened && (int)light_adc > light_low)
  {
    Control_LED(500);
  }
  else
  {
    Control_LED(0);
  }

  Control_Heater(need_heat ? 1 : 0);
  Control_Fan(need_fan ? 1 : 0);
}

// ================== 传感器数据更新 ==================

/**
 * @brief  更新所有传感器数据
 */
static void UpdateSensorData(void)
{
  DHT11_Read(&temperature, &humidity);
  mq135_ppm = MQ135_GetPPM();
  light_adc = LightSensor_GetADC();
  door_opened = ReedSwitch_IsDoorOpened();
}

// ================== OLED显示页面 ==================

/**
 * @brief  OLED显示 - 温湿度&空气质量页面
 */
static void DisplayPage_TempHumi(void)
{
  OLED_Printf(0, 0, OLED_8X16, "=Shoe Cabinet=");
  OLED_Printf(0, 16, OLED_8X16, "T:%.1fC H:%.1f%%", temperature, humidity);
  OLED_Printf(0, 32, OLED_8X16, "Air:%.0fPPM", mq135_ppm);
  OLED_Printf(0, 48, OLED_8X16, "Mode:%s", system_mode == SHOE_MODE_AUTO ? "AUTO" : "MANUAL");
}

/**
 * @brief  OLED显示 - 粉尘&光照&门状态页面
 */
static void DisplayPage_DustLight(void)
{
  OLED_Printf(0, 0, OLED_8X16, "PM2.5:%.0fug/m3", dust_pm25);
  OLED_Printf(0, 16, OLED_8X16, "Light:%d", (int)light_adc);
  OLED_Printf(0, 32, OLED_8X16, "Door:%s", door_opened ? "OPEN" : "CLOSE");
  switch (active_alarm)
  {
  case ALARM_NONE:
    OLED_Printf(0, 48, OLED_8X16, "Status:Normal");
    break;
  case ALARM_HIGH_HUMIDITY:
    OLED_Printf(0, 48, OLED_8X16, "ALM:HighHumi!");
    break;
  case ALARM_LOW_TEMP:
    OLED_Printf(0, 48, OLED_8X16, "ALM:LowTemp!");
    break;
  case ALARM_HIGH_DUST:
    OLED_Printf(0, 48, OLED_8X16, "ALM:HighDust!");
    break;
  case ALARM_BAD_AIR:
    OLED_Printf(0, 48, OLED_8X16, "ALM:BadAir!");
    break;
  }
}

/**
 * @brief  OLED显示 - 执行器状态页面
 */
static void DisplayPage_Actuator(void)
{
  OLED_Printf(0, 0, OLED_8X16, "=Actuator=");
  OLED_Printf(0, 16, OLED_8X16, "Heat:%s Fan:%s",
              heater_state ? "ON" : "OFF",
              fan_state ? "ON" : "OFF");
  OLED_Printf(0, 32, OLED_8X16, "UV:%s LED:%d",
              uv_lamp_state ? "ON" : "OFF",
              (int)led_brightness);
  OLED_Printf(0, 48, OLED_8X16, "Buzzer:%s",
              buzzer_state ? "ON" : "OFF");
}

// ================== 远程控制接口 ==================

/**
 * @brief  解析WiFi模块(串口2)下发的JSON指令
 *
 * 设备控制:
 *   {"heater":1,"fan":0,"uv":1,"led":500,"buzzer":0,"mode":"auto"}
 *
 * 阈值设置:
 *   {"temp_low":20,"humi_high":70,"dust_high":100,"air_high":200,"light_low":500}
 */
static void RemoteCommand_Parse(const char *data, uint16_t len)
{
  const char *json_start = strchr(data, '{');
  if (json_start == NULL)
    return;

  int ival;
  bool control_cmd = false;

  // ===== 模式切换 =====
  const char *p = strstr(json_start, "\"mode\"");
  if (p)
  {
    if (strstr(p, "\"auto\""))
    {
      system_mode = SHOE_MODE_AUTO;
      control_cmd = true;
    }
    else if (strstr(p, "\"manual\""))
    {
      system_mode = SHOE_MODE_MANUAL;
      control_cmd = true;
    }
  }

  // ===== 手动控制指令（仅手动模式有效） =====
  p = strstr(json_start, "\"heater\"");
  if (p)
  {
    p = strchr(p, ':');
    if (p && sscanf(p + 1, "%d", &ival) == 1)
    {
      if (system_mode == SHOE_MODE_MANUAL)
        Control_Heater(ival ? 1 : 0);
      control_cmd = true;
    }
  }

  p = strstr(json_start, "\"fan\"");
  if (p)
  {
    p = strchr(p, ':');
    if (p && sscanf(p + 1, "%d", &ival) == 1)
    {
      if (system_mode == SHOE_MODE_MANUAL)
        Control_Fan(ival ? 1 : 0);
      control_cmd = true;
    }
  }

  p = strstr(json_start, "\"uv\"");
  if (p)
  {
    p = strchr(p, ':');
    if (p && sscanf(p + 1, "%d", &ival) == 1)
    {
      if (system_mode == SHOE_MODE_MANUAL)
        Control_UVLamp(ival ? 1 : 0);
      control_cmd = true;
    }
  }

  p = strstr(json_start, "\"led\"");
  if (p)
  {
    p = strchr(p, ':');
    if (p && sscanf(p + 1, "%d", &ival) == 1)
    {
      if (system_mode == SHOE_MODE_MANUAL)
        Control_LED((uint16_t)ival);
      control_cmd = true;
    }
  }

  p = strstr(json_start, "\"buzzer\"");
  if (p)
  {
    p = strchr(p, ':');
    if (p && sscanf(p + 1, "%d", &ival) == 1)
    {
      Control_Buzzer(ival ? 1 : 0);
      control_cmd = true;
    }
  }
}

// ================== 智能鞋柜主逻辑 ==================

/**
 * @brief  智能鞋柜主循环逻辑
 */
void ShoesCabinet_Process(void)
{
  UpdateSensorData();

  if (system_mode == SHOE_MODE_AUTO)
  {
    AutoControl_Process();
  }

  // 报警蜂鸣器控制（500ms间隔）
  if (active_alarm != ALARM_NONE)
  {
    uint32_t now = HAL_GetTick();
    if (now - buzzer_toggle_tick >= 500)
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
    DisplayPage_TempHumi();
    break;
  case 1:
    DisplayPage_DustLight();
    break;
  case 2:
    DisplayPage_Actuator();
    break;
  default:
    DisplayPage_TempHumi();
    break;
  }
  OLED_Update();
}

// ================== 阈值配置 ==================
/**
 * @brief 定义系统中可配置的阈值项
 */
ThresholdItemConfig threshold_config[] = {
    {"温度下限(C)", TEMP_THRESHOLD_DEFAULT, 0, 50},
    {"湿度上限(%)", HUMI_THRESHOLD_DEFAULT, 0, 100},
    {"粉尘上限ug", DUST_THRESHOLD_DEFAULT, 0, 1000},
    {"空气阈值PPM", AIR_THRESHOLD_DEFAULT, 0, 2000},
    {"光照阈值ADC", LIGHT_THRESHOLD_DEFAULT, 0, 4095},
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
  MX_USART3_UART_Init();
  MX_TIM1_Init();
  /* USER CODE BEGIN 2 */

  OLED_Init();

  // 启动ADC DMA连续采集（2通道：光敏PB0 + MQ135 PB1）
  HAL_ADC_Start_DMA(&hadc1, ADC_Vlue, 2);

  // 启动定时器1 PWM输出（照明灯 PA8）
  HAL_TIM_PWM_Start(&htim1, TIM_CHANNEL_1);

  // 启动定时器3中断（用于周期性数据上传到WiFi）
  HAL_TIM_Base_Start_IT(&htim3);

  OLED_Clear();
  OLED_Printf(0, 0, OLED_8X16, "Smart Shoe");
  OLED_Printf(0, 16, OLED_8X16, "Cabinet Init..");
  OLED_Update();

  // 初始化所有执行器关闭
  Control_Heater(0);
  Control_Fan(0);
  Control_UVLamp(0);
  Control_LED(0);
  Control_Buzzer(0);

  Serial_Init();

  // 初始化阈值设置模块（自动从Flash加载保存的阈值，若无有效数据则用默认值）
  ThresholdSetting_Init(threshold_config, threshold_count);

  HAL_Delay(500);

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

    // ===== 处理PM2.5串口数据（UART3） =====
    if (Uart3.RxFlag == 1)
    {
      Uart3.RxFlag = 0;
      // 解析PM2.5传感器帧数据（4字节帧: 0xA5 DataH DataL Checksum）
      PM25_Parse(Uart3.RxBuf, Uart3.RxLen, &dust_pm25);
      Serial_BUF_Clear((char *)Uart3.RxBuf, Uart3.RxLen);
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

      // KEY2短按：手动模式下依次切换执行器开关
      // 顺序：加热片 → 风扇 → UV消毒灯 → 照明灯
      if (Key_Check(KEY_2, KEY_SINGLE))
      {
        if (system_mode == SHOE_MODE_MANUAL)
        {
          static uint8_t manual_toggle_idx = 0;
          switch (manual_toggle_idx)
          {
          case 0: // 切换加热片
            Control_Heater(heater_state ? 0 : 1);
            break;
          case 1: // 切换风扇
            Control_Fan(fan_state ? 0 : 1);
            break;
          case 2: // 切换UV消毒灯
            Control_UVLamp(uv_lamp_state ? 0 : 1);
            break;
          case 3: // 切换照明灯
            Control_LED(led_brightness > 0 ? 0 : 500);
            break;
          }
          manual_toggle_idx = (manual_toggle_idx + 1) % 4;
        }
      }

      // KEY4长按：切换自动/手动模式
      if (Key_Check(KEY_4, KEY_SINGLE))
      {
        if (system_mode == SHOE_MODE_AUTO)
          system_mode = SHOE_MODE_MANUAL;
        else
          system_mode = SHOE_MODE_AUTO;
        Control_Buzzer(1);
        HAL_Delay(100);
        Control_Buzzer(0);
        HAL_Delay(100);
        Control_Buzzer(1);
        HAL_Delay(100);
        Control_Buzzer(0);
      }

      // 执行智能鞋柜主逻辑
      ShoesCabinet_Process();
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
  PeriphClkInit.PeriphClockSelection = RCC_PERIPHCLK_ADC;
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
                       "\"mq135_ppm\":%.1f,"
                       "\"pm25\":%.1f,"
                       "\"light\":%d,"
                       "\"door\":%d,"
                       "\"heater\":%d,"
                       "\"fan\":%d,"
                       "\"uv\":%d,"
                       "\"led\":%d,"
                       "\"mode\":\"%s\""
                       "}",
                       temperature, humidity,
                       mq135_ppm, dust_pm25,
                       (int)light_adc,
                       door_opened ? 1 : 0,
                       heater_state, fan_state,
                       uv_lamp_state, (int)led_brightness,
                       system_mode == SHOE_MODE_AUTO ? "auto" : "manual");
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
