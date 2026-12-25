/* USER CODE BEGIN Header */
/**
 ******************************************************************************
 * @file           : main.c
 * @brief          : Smart Street Light System (With DHT11 & Temp Alarm)
 ******************************************************************************
 */
/* USER CODE END Header */
/* Includes ------------------------------------------------------------------*/
#include "main.h"
#include "dma.h"
#include "i2c.h"
#include "tim.h"
#include "usart.h"
#include "gpio.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

// ========== 外设和阈值设置头文件 ==========
#include "threshold_setting.h" // 阈值设置模块
#include "Key.h"               // 按键驱动
#include "OLED.h"              // OLED驱动
#include "BHT1750.h"           // 光照传感器头文件
#include "DHT11.h"             // DHT11温湿度传感器头文件
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */
typedef enum
{
  SYSTEM_MODE_AUTO = 0,
  SYSTEM_MODE_MANUAL
} SystemMode_t;

// 显示页面枚举
typedef enum
{
  DISPLAY_PAGE_OVERVIEW = 0,
  DISPLAY_PAGE_DEVICE,
  DISPLAY_PAGE_COUNT
} DisplayPage_t;
/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */
// Pin Definitions
#define PIR_PORT GPIOB
#define PIR_PIN GPIO_PIN_7

#define BUZZER_PORT GPIOA // 蜂鸣器端口 PA9
#define BUZZER_PIN GPIO_PIN_9

// Logic Parameters
#define LED_PWM_PERIOD 1000
#define LED_BRIGHTNESS_HIGH (LED_PWM_PERIOD - 1)
#define LED_BRIGHTNESS_LOW (LED_PWM_PERIOD / 5) // 20%
#define PERSON_LEAVE_TIMEOUT_MS 30000U          // 30 seconds

// Timing
#define SENSOR_READ_PERIOD_MS 200U
#define HEARTBEAT_LED_PERIOD_MS 500U

// Alarm Flags
#define ALARM_NONE 0U
#define ALARM_BH1750_FAIL (1U << 0)
#define ALARM_LED_FAIL (1U << 1) // Placeholder for future use

// Threshold Index
#define IDX_LIGHT_THRESHOLD 0
#define IDX_TEMP_THRESHOLD 1 // 温度阈值索引

#define LIGHT_THRESHOLD_DEFAULT 100 // 默认光照阈值
#define TEMP_THRESHOLD_DEFAULT 40   // 默认温度报警阈值 (℃)
/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */
/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/

/* USER CODE BEGIN PV */
char json_buffer[512];

static float light_lux = 0.0f;
static float temperature = 0.0f; // 温度值
static float humidity = 0.0f;    // 湿度值

static bool is_person_detected = false;
static uint16_t led_brightness = 0;

static uint8_t wifi_flag = 0U;
static uint8_t buzzer_state = 0U; // 蜂鸣器当前状态
static volatile uint8_t upload_pending = 0U;

static SystemMode_t system_mode = SYSTEM_MODE_AUTO;
static uint16_t manual_led_brightness = 0;
static uint16_t alarm_flags = ALARM_NONE;

static uint32_t last_sensor_tick = 0U;
static uint32_t last_dht_tick = 0U;      // DHT11读取时间戳
static uint32_t buzzer_toggle_tick = 0U; // 蜂鸣器闪鸣时间戳
static uint32_t last_person_detected_tick = 0U;
static uint32_t heartbeat_led_tick = 0U;

// 显示相关变量
static DisplayPage_t display_page = DISPLAY_PAGE_OVERVIEW;

// ========== 阈值配置数组 ==========
ThresholdItemConfig threshold_config[] = {
    {"LightLux", LIGHT_THRESHOLD_DEFAULT, 0, 10000, -1, 0}, // 光照阈值
    {"Temp_Hi", TEMP_THRESHOLD_DEFAULT, 0, 100, -1, 0}      // 温度报警阈值
};
uint8_t threshold_count = sizeof(threshold_config) / sizeof(ThresholdItemConfig);
/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
/* USER CODE BEGIN PFP */
static uint8_t ExtractIntField(const char *json, const char *key, int *value);
static void HeartbeatLed_Process(void);
static void UpdateSensors(void);
static void SystemLogic_Process(void);
static void Buzzer_Process(void); // 蜂鸣器超温报警处理函数
static void SetLedBrightness(uint16_t brightness);
static void SetBuzzer(uint8_t state); // 蜂鸣器底层控制函数
static void Display_Process(void);
static void RemoteCommand_Parse(const uint8_t *data, uint16_t len);
static void BuildAndSendStatusFrame(void);
/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */
/**
 * @brief  从JSON字符串中提取整数字段值
 */
static uint8_t ExtractIntField(const char *json, const char *key, int *value)
{
  const char *found = strstr(json, key);
  const char *colon;
  if (found == NULL)
    return 0U;
  colon = strchr(found, ':');
  if (colon == NULL)
    return 0U;
  return (sscanf(colon + 1, "%d", value) == 1) ? 1U : 0U;
}

/**
 * @brief  设置LED路灯亮度
 */
static void SetLedBrightness(uint16_t brightness)
{
  led_brightness = (brightness > LED_PWM_PERIOD) ? LED_PWM_PERIOD : brightness;
  __HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_1, led_brightness);
}

/**
 * @brief  控制蜂鸣器开关 (PA9)
 * @param  state: 1开启蜂鸣器，0关闭蜂鸣器
 */
static void SetBuzzer(uint8_t state)
{
  HAL_GPIO_WritePin(BUZZER_PORT, BUZZER_PIN, state ? GPIO_PIN_RESET : GPIO_PIN_SET);
  buzzer_state = state ? 1U : 0U;
}

/**
 * @brief  非阻塞心跳灯处理
 */
static void HeartbeatLed_Process(void)
{
  uint32_t now = HAL_GetTick();
  if (heartbeat_led_tick == 0U || (now - heartbeat_led_tick) >= HEARTBEAT_LED_PERIOD_MS)
  {
    heartbeat_led_tick = now;
    HAL_GPIO_TogglePin(GPIOC, GPIO_PIN_13);
  }
}

/**
 * @brief  更新传感器数据 (含光照、人体和温湿度)
 */
static void UpdateSensors(void)
{
  uint32_t now = HAL_GetTick();

  if ((now - last_sensor_tick) >= SENSOR_READ_PERIOD_MS)
  {
    last_sensor_tick = now;
    light_lux = LIght_Intensity();
    if (light_lux < 0)
    {
      alarm_flags |= ALARM_BH1750_FAIL;
      light_lux = 0;
    }
    else
    {
      alarm_flags &= ~ALARM_BH1750_FAIL;
    }

    if (HAL_GPIO_ReadPin(PIR_PORT, PIR_PIN) == GPIO_PIN_SET)
    {
      is_person_detected = true;
      last_person_detected_tick = now;
    }
    else
    {
      is_person_detected = false;
    }
  }

  if (last_dht_tick == 0U || (now - last_dht_tick) >= 1000U)
  {
    float new_temp, new_humi;
    if (DHT11_Read(&new_temp, &new_humi))
    {
      temperature = new_temp;
      humidity = new_humi;
    }
    last_dht_tick = now;
  }
}

/**
 * @brief  系统核心逻辑处理 (路灯控制)
 */
static void SystemLogic_Process(void)
{
  if (system_mode == SYSTEM_MODE_MANUAL)
  {
    SetLedBrightness(manual_led_brightness);
    return;
  }

  uint16_t target_brightness = 0;
  uint32_t now = HAL_GetTick();
  float day_light_threshold = (float)ThresholdSetting_GetCurrentValue(IDX_LIGHT_THRESHOLD);

  if (light_lux > day_light_threshold)
  {
    target_brightness = 0; // 白天关灯
  }
  else
  {
    if (is_person_detected || (now - last_person_detected_tick < PERSON_LEAVE_TIMEOUT_MS))
    {
      target_brightness = LED_BRIGHTNESS_HIGH; // 黑夜有人
    }
    else
    {
      target_brightness = LED_BRIGHTNESS_LOW; // 黑夜无人节能
    }
  }
  SetLedBrightness(target_brightness);
}

/**
 * @brief  蜂鸣器报警逻辑处理
 */
static void Buzzer_Process(void)
{
  if (system_mode == SYSTEM_MODE_MANUAL)
  {
    buzzer_toggle_tick = 0U;
    return;
  }

  uint32_t now = HAL_GetTick();
  float temp_threshold = (float)ThresholdSetting_GetCurrentValue(IDX_TEMP_THRESHOLD);

  if (temperature > temp_threshold)
  {
    if (buzzer_toggle_tick == 0U || (now - buzzer_toggle_tick) >= 200U)
    {
      buzzer_toggle_tick = now;
      SetBuzzer(buzzer_state ? 0U : 1U);
    }
  }
  else
  {
    if (buzzer_state != 0U)
    {
      SetBuzzer(0U);
    }
    buzzer_toggle_tick = 0U;
  }
}

/**
 * @brief  显示概览页面
 */
static void DisplayPage_Overview(void)
{
  OLED_Clear();
  OLED_Printf(0, 0, OLED_8X16, "Smart-Light W:%s", wifi_flag ? "Y" : "N");
  OLED_Printf(0, 16, OLED_8X16, "L:%.0f T:%.1fC", light_lux, temperature);
  OLED_Printf(0, 32, OLED_8X16, "H:%.1f%% PIR:%s", humidity, is_person_detected ? "Y" : "N");
  OLED_Printf(0, 48, OLED_8X16, "LED:%d M:%s", led_brightness, (system_mode == SYSTEM_MODE_AUTO) ? "Auto" : "Man");
}

/**
 * @brief  显示设备状态页面
 */
static void DisplayPage_Device(void)
{
  OLED_Clear();
  OLED_Printf(0, 0, OLED_8X16, "Device Status");
  OLED_Printf(0, 16, OLED_8X16, "LED:%d BUZ:%s", led_brightness, buzzer_state ? "ON" : "OFF");
  OLED_Printf(0, 32, OLED_8X16, "Mode:%s", (system_mode == SYSTEM_MODE_AUTO) ? "AUTO" : "MANUAL");
  OLED_Printf(0, 48, OLED_8X16, "Wifi:%s", wifi_flag ? "Y" : "N");
}

/**
 * @brief  处理按键输入
 */
static void HandleKeys(void)
{
  if (ThresholdSetting_GetMode() != THRESHOLD_SETTING_NORMAL)
  {
    ThresholdSetting_HandleKey(KEY_1, KEY_2, KEY_3, KEY_4);
    int adjust_value = ThresholdSetting_NeedAdjust();
    if (adjust_value != 0)
    {
      uint8_t current_index = ThresholdSetting_GetCurrentIndex();
      int current_value = ThresholdSetting_GetCurrentValue(current_index);
      ThresholdSetting_SetCurrentValue(current_index, current_value + adjust_value);
    }
    return;
  }

  if (Key_Check(KEY_1, KEY_LONG))
  {
    ThresholdSetting_Enter();
    return;
  }

  if (Key_Check(KEY_1, KEY_SINGLE))
  {
    display_page = (DisplayPage_t)((display_page + 1U) % DISPLAY_PAGE_COUNT);
  }

  if (Key_Check(KEY_2, KEY_SINGLE))
  {
    system_mode = (system_mode == SYSTEM_MODE_AUTO) ? SYSTEM_MODE_MANUAL : SYSTEM_MODE_AUTO;
    SetBuzzer(0);
  }

  if (system_mode == SYSTEM_MODE_MANUAL)
  {
    if (Key_Check(KEY_3, KEY_SINGLE))
    {
      if (manual_led_brightness < LED_PWM_PERIOD - 100)
        manual_led_brightness += 100;
    }
    if (Key_Check(KEY_4, KEY_SINGLE))
    {
      if (manual_led_brightness >= 100)
        manual_led_brightness -= 100;
      else
        manual_led_brightness = 0;
    }
  }
}

/**
 * @brief  解析通过串口接收的远程命令 (修复：接收阈值后触发Flash保存)
 */
static void RemoteCommand_Parse(const uint8_t *data, uint16_t len)
{
  char frame[RX_MAXLEN_UART2 + 1];
  const char *json_start;
  uint16_t copy_len = len;
  int value = 0;
  uint8_t threshold_changed = 0; // ★ 新增：阈值更改标记

  if (copy_len > RX_MAXLEN_UART2)
    copy_len = RX_MAXLEN_UART2;
  memcpy(frame, data, copy_len);
  frame[copy_len] = '\0';

  if (strncmp(frame, "WIFI=1", 6) == 0)
    wifi_flag = 1U;
  else if (strncmp(frame, "WIFI=0", 6) == 0)
    wifi_flag = 0U;

  json_start = strchr(frame, '{');
  if (json_start == NULL)
    return;

  if (strstr(json_start, "\"mode\"") != NULL)
  {
    if (strstr(json_start, "\"manual\"") != NULL)
    {
      if (system_mode != SYSTEM_MODE_MANUAL)
      {
        system_mode = SYSTEM_MODE_MANUAL;
        SetBuzzer(0);
      }
    }
    else if (strstr(json_start, "\"auto\"") != NULL)
    {
      if (system_mode != SYSTEM_MODE_AUTO)
      {
        system_mode = SYSTEM_MODE_AUTO;
        SetBuzzer(0);
      }
    }
  }

  if (ExtractIntField(json_start, "\"wifi\"", &value))
    wifi_flag = value ? 1U : 0U;

  if (system_mode == SYSTEM_MODE_MANUAL)
  {
    if (ExtractIntField(json_start, "\"led_brightness\"", &value))
    {
      if (value >= 0 && value < LED_PWM_PERIOD)
        manual_led_brightness = value;
    }
    if (ExtractIntField(json_start, "\"buzzer_state\"", &value))
    {
      SetBuzzer(value ? 1U : 0U);
    }
  }

  // 解析下发的阈值，并标记更改
  if (ExtractIntField(json_start, "\"light_threshold\"", &value))
  {
    ThresholdSetting_SetCurrentValue(IDX_LIGHT_THRESHOLD, value);
    threshold_changed = 1;
  }
  if (ExtractIntField(json_start, "\"temp_threshold\"", &value))
  {
    ThresholdSetting_SetCurrentValue(IDX_TEMP_THRESHOLD, value);
    threshold_changed = 1;
  }

  // 如果有阈值更新，则保存至 Flash
  if (threshold_changed)
  {
    ThresholdSetting_SaveToFlash();
  }
}

/**
 * @brief  构建并发送当前状态的JSON帧到串口
 */
static void BuildAndSendStatusFrame(void)
{
  (void)snprintf(json_buffer, sizeof(json_buffer),
                 "{"
                 "\"light_lux\":%.1f,"
                 "\"temperature\":%.1f,"
                 "\"humidity\":%.1f,"
                 "\"person_detected\":%d,"
                 "\"led_brightness\":%d,"
                 "\"buzzer_state\":%d,"
                 "\"mode\":\"%s\","
                 "\"light_threshold\":%d,"
                 "\"temp_threshold\":%d"
                 "}",
                 light_lux,
                 temperature,
                 humidity,
                 is_person_detected,
                 led_brightness,
                 buzzer_state,
                 (system_mode == SYSTEM_MODE_AUTO) ? "auto" : "manual",
                 ThresholdSetting_GetCurrentValue(IDX_LIGHT_THRESHOLD),
                 ThresholdSetting_GetCurrentValue(IDX_TEMP_THRESHOLD));

  Serial_Printf_huart2("%s\r\n", json_buffer);
}

/**
 * @brief  显示处理函数
 */
static void Display_Process(void)
{
  if (ThresholdSetting_GetMode() != THRESHOLD_SETTING_NORMAL)
  {
    ThresholdSetting_Display();
    OLED_Update();
  }
  else
  {
    switch (display_page)
    {
    case DISPLAY_PAGE_DEVICE:
      DisplayPage_Device();
      break;
    case DISPLAY_PAGE_OVERVIEW:
    default:
      DisplayPage_Overview();
      break;
    }
    OLED_Update();
  }
}
/* USER CODE END 0 */

int main(void)
{
  HAL_Init();
  SystemClock_Config();
  MX_GPIO_Init();
  MX_DMA_Init();
  MX_I2C1_Init();
  MX_TIM2_Init();
  MX_TIM3_Init();
  MX_USART2_UART_Init();
  MX_TIM1_Init();

  /* USER CODE BEGIN 2 */
  OLED_Init();
  Serial_Init();
  BH1750_Init();
  Key_Init();

  SetBuzzer(0);

  // 初始化阈值设置模块
  ThresholdSetting_Init(threshold_config, threshold_count);

  HAL_TIM_Base_Start_IT(&htim3);
  HAL_TIM_PWM_Start(&htim1, TIM_CHANNEL_1);

  SetLedBrightness(0);

  OLED_Clear();
  OLED_Printf(0, 0, OLED_8X16, "Smart Light");
  OLED_Printf(0, 16, OLED_8X16, "System Init...");
  OLED_Update();

  last_person_detected_tick = HAL_GetTick() - PERSON_LEAVE_TIMEOUT_MS - 1000;

  HAL_Delay(500);
  /* USER CODE END 2 */

  while (1)
  {
    HeartbeatLed_Process();

    if (Uart2.RxFlag == 1U)
    {
      Uart2.RxFlag = 0U;
      RemoteCommand_Parse(Uart2.RxBuf, Uart2.RxLen);
      Serial_BUF_Clear((char *)Uart2.RxBuf, Uart2.RxLen);
      Uart2.RxLen = 0U;
    }

    UpdateSensors();

    SystemLogic_Process();

    Buzzer_Process();

    HandleKeys();

    if (upload_pending != 0U)
    {
      upload_pending = 0U;
      BuildAndSendStatusFrame();
    }

    Display_Process();

    HAL_Delay(20);
  }
}

void SystemClock_Config(void)
{
  RCC_OscInitTypeDef RCC_OscInitStruct = {0};
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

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

  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK | RCC_CLOCKTYPE_SYSCLK | RCC_CLOCKTYPE_PCLK1 | RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV2;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_2) != HAL_OK)
  {
    Error_Handler();
  }
}

void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim)
{
  if (htim->Instance == TIM3)
  {
    upload_pending = 1U;
  }
}

void Error_Handler(void)
{
  __disable_irq();
  while (1)
  {
  }
}

#ifdef USE_FULL_ASSERT
void assert_failed(uint8_t *file, uint32_t line)
{
}
#endif /* USE_FULL_ASSERT */