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
#include "INA226.h"
// 振动传感器和红外传感器已内联实现，无需外部头文件
#include "GPS.h"
#include "Serial.h"
#include "DHT11.h"
#include <stdbool.h>
#include <string.h>
#include "ocv.h"
#include "Delay.h"

// MQ2烟雾传感器ADC读取次数
#define MQ2_READ_TIMES 50

// ===== 原油抽油设备监控系统阈值默认值 =====
#define CURRENT_THRESHOLD_LOW 0.1f   // 电流下限阈值(A)，低于此值判定停机
#define CURRENT_THRESHOLD_HIGH 5.0f  // 电流上限阈值(A)，高于此值判定过载
#define VOLTAGE_THRESHOLD_LOW 18.0f  // 电压下限阈值(V)
#define VOLTAGE_THRESHOLD_HIGH 26.0f // 电压上限阈值(V)
#define SMOKE_THRESHOLD 100.0f       // 烟雾浓度阈值(PPM)

/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */
// ===== 串口JSON数据缓冲 =====
char json_buffer[512];

// ===== ADC采集缓冲 =====
uint32_t ADC_Vlue[1]; // ADC DMA缓冲区（通道0:MQ2烟雾传感器）

// ===== 烟雾传感器数据 =====
float MQ2_PPM = 0.0f; // MQ2烟雾浓度(PPM)

// ===== 蜂鸣器状态 =====
uint8_t buzzer_state = 0; // 0:关闭 1:开启

// ===== 阈值项索引枚举 =====
typedef enum
{
  IDX_CURRENT_LOW = 0, // 电流下限阈值(mA)
  IDX_CURRENT_HIGH,    // 电流上限阈值(mA)
  IDX_VOLTAGE_LOW,     // 电压下限阈值(mV)
  IDX_VOLTAGE_HIGH,    // 电压上限阈值(mV)
  IDX_SMOKE,           // 烟雾浓度阈值(PPM)
  IDX_COUNT            // 阈值项数量
} ThresholdIndex;

// 阈值通过 ThresholdSetting_GetCurrentValue(index) 获取
// 初始化时自动从Flash加载，无需本地缓存

// ===== 原油抽油设备监控数据 =====
float oil_current = 0.0f;  // 当前电机电流(A)
float oil_voltage = 0.0f;  // 当前电机电压(V)
float oil_power = 0.0f;    // 当前电机功率(W)
float last_gps_lat = 0.0f; // GPS纬度
float last_gps_lon = 0.0f; // GPS经度
bool gps_valid = false;    // GPS信号有效标志
bool door_opened = false;  // 舱门开启状态

// ===== GPS位移检测 =====
#define GPS_ALARM_DIFF_THRESHOLD 1.0f   // 经纬度报警差值阈值
static bool gps_last_point_set = false; // 上一次有效坐标是否已记录
static bool gps_move_alarm = false;     // GPS位移报警标志

// ===== DHT11温湿度数据 =====
float temperature = 0.0f; // 温度(℃)
float humidity = 0.0f;    // 湿度(%)
EquipmentStatus_t equipment_status = EQUIPMENT_STATUS_NORMAL;
AlarmType_t active_alarm = ALARM_TYPE_NONE;

// ===== 振动传感器（GPIO轮询） =====
#define VIBRATION_SENSOR_PORT GPIOA
#define VIBRATION_SENSOR_PIN GPIO_PIN_6 // PA6

// ===== 红外传感器（GPIO轮询） =====
#define INFRARED_SENSOR_PORT GPIOA
#define INFRARED_SENSOR_PIN GPIO_PIN_7 // PA7

// ===== 蜂鸣器500ms间歇报警 =====
static uint32_t buzzer_toggle_tick = 0; // 上次蜂鸣器翻转时刻

// ===== OLED显示页面 =====
uint8_t display_page = 0; // 当前显示页面 0:运行状态 1:GPS/环境信息 2:报警信息
#define DISPLAY_PAGE_COUNT 3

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

// ================== 内联传感器函数 ==================

/**
 * @brief 检测振动传感器是否检测到移动（GPIO轮询）
 * @return true=检测到振动(高电平), false=静止(低电平)
 */
bool VibrationSensor_IsMoving(void)
{
  return (HAL_GPIO_ReadPin(VIBRATION_SENSOR_PORT, VIBRATION_SENSOR_PIN) == GPIO_PIN_SET);
}

/**
 * @brief 检测红外传感器舱门是否打开
 * @return true=舱门打开, false=舱门关闭
 */
bool InfraredSensor_IsDoorOpened(void)
{
  // 高电平=关闭, 低电平=打开
  return (HAL_GPIO_ReadPin(INFRARED_SENSOR_PORT, INFRARED_SENSOR_PIN) != GPIO_PIN_SET);
}

/**
 * @brief  控制蜂鸣器
 * @param  state 1开启，0关闭
 */
void ControlBuzzer(uint8_t state)
{
  if (state)
  {
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_7, GPIO_PIN_RESET); // 低电平触发
    buzzer_state = 1;
  }
  else
  {
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_7, GPIO_PIN_SET); // 高电平关闭
    buzzer_state = 0;
  }
}

/**
 * @brief  读取MQ2烟雾传感器PPM值
 * @return 烟雾浓度PPM
 */
float MQ2_GetData_PPM(void)
{
  float tempData = 0;
  for (uint8_t i = 0; i < MQ2_READ_TIMES; i++)
  {
    tempData += ADC_Vlue[0];
    HAL_Delay(5);
  }
  tempData /= MQ2_READ_TIMES;

  float Vol = (tempData * 5.0f / 4096.0f);
  float RS = (5.0f - Vol) / (Vol * 0.5f);
  float R0 = 6.64f;
  float ppm = pow(11.5428f * R0 / RS, 0.6549f);
  return ppm;
}

/**
 * @brief  读取INA226传感器数据（电流/电压/功率）
 */
void ReadINA226Data(void)
{
  Get_Vol(); // 获取电压
  Get_Cur(); // 获取电流
  Get_Pow(); // 获取功率
  // 获取电流值(A)
  oil_current = (float)CC.current_A + ((float)CC.current_mA / 1000);

  // 获取电压值(V)
  oil_voltage = ((float)CC.voltage_V + ((float)CC.voltage_mV / 100));

  // 获取功率值(W)
  oil_power = ((float)CC.power_W + ((float)CC.power_mW / 100));
}

/**
 * @brief  获取GPS位置信息并检测位移
 * @note   每次将当前坐标与上一次有效坐标比较
 *         纬度或经度变化达到阈值(>=1)触发移动报警
 */
void CheckGPSPosition(void)
{
  GPS_sensor(); // 解析串口GPS数据
  if (gps.valid)
  {
    gps_valid = true;
    float current_lat = (float)gps.latitude;
    float current_lon = (float)gps.longitude;

    if (!gps_last_point_set)
    {
      gps_move_alarm = false;
      gps_last_point_set = true;
    }
    else
    {
      float lat_diff = fabsf(current_lat - last_gps_lat);
      float lon_diff = fabsf(current_lon - last_gps_lon);
      gps_move_alarm = (lat_diff >= GPS_ALARM_DIFF_THRESHOLD) ||
                       (lon_diff >= GPS_ALARM_DIFF_THRESHOLD);
    }

    // 更新“上一次有效坐标”
    last_gps_lat = current_lat;
    last_gps_lon = current_lon;
  }
  else
  {
    gps_valid = false;
    // GPS信号无效时，清除报警状态，避免因GPS信号不稳定导致误报
    gps_move_alarm = false;
    gps_last_point_set = false;
  }
}

/**
 * @brief  综合检查设备运行状态，判断报警类型
 */
void CheckEquipmentStatus(void)
{
  // 获取阈值（mA转A, mV转V）- 直接从模块读取
  float current_low = (float)ThresholdSetting_GetCurrentValue(IDX_CURRENT_LOW) / 1000.0f;
  float current_high = (float)ThresholdSetting_GetCurrentValue(IDX_CURRENT_HIGH) / 1000.0f;
  float smoke_limit = (float)ThresholdSetting_GetCurrentValue(IDX_SMOKE);

  // 读取传感器数据
  ReadINA226Data();
  door_opened = InfraredSensor_IsDoorOpened();
  bool vibration_detected = VibrationSensor_IsMoving();

  // === 报警优先级判断 ===

  // 1. 设备停机判断：电流低于阈值且无振动
  if (oil_current < current_low)
  {
    equipment_status = EQUIPMENT_STATUS_STOPPED;
    active_alarm = ALARM_TYPE_EQUIPMENT_STOP;
    return;
  }

  // 2. 电流过载判断
  if (oil_current > current_high)
  {
    equipment_status = EQUIPMENT_STATUS_STOPPED;
    active_alarm = ALARM_TYPE_EQUIPMENT_STOP;
    return;
  }

  if (vibration_detected || gps_move_alarm)
  {
    equipment_status = EQUIPMENT_STATUS_MOVING;
    active_alarm = ALARM_TYPE_ILLEGAL_MOVE;
    return;
  }

  // 4. 入侵检测：红外传感器检测到舱门开启
  if (door_opened)
  {
    equipment_status = EQUIPMENT_STATUS_INTRUSION;
    active_alarm = ALARM_TYPE_INTRUSION;
    return;
  }

  // 5. 环境安全报警：烟雾浓度超限
  if (MQ2_PPM > smoke_limit)
  {
    equipment_status = EQUIPMENT_STATUS_ENVIRONMENT;
    active_alarm = ALARM_TYPE_ENVIRONMENT;
    return;
  }

  // 无报警
  equipment_status = EQUIPMENT_STATUS_NORMAL;
  active_alarm = ALARM_TYPE_NONE;
}

/**
 * @brief  更新所有传感器数据
 */
static void UpdateSensorData(void)
{
  MQ2_PPM = MQ2_GetData_PPM();
  DHT11_Read(&temperature, &humidity); // 读取DHT11温湿度
  CheckEquipmentStatus();
}

/**
 * @brief  OLED显示 - 运行状态页面
 */
static void DisplayPage_Status(void)
{
  const char *status_str;
  switch (equipment_status)
  {
  case EQUIPMENT_STATUS_NORMAL:
    status_str = "NORMAL";
    break;
  case EQUIPMENT_STATUS_STOPPED:
    status_str = "STOPPED";
    break;
  case EQUIPMENT_STATUS_MOVING:
    status_str = "MOVING!";
    break;
  case EQUIPMENT_STATUS_INTRUSION:
    status_str = "INTRUDE!";
    break;
  case EQUIPMENT_STATUS_ENVIRONMENT:
    status_str = "ENV ALM";
    break;
  default:
    status_str = "UNKNOWN";
    break;
  }

  OLED_Printf(0, 0, OLED_8X16, "ST:%s", status_str);
  OLED_Printf(0, 16, OLED_8X16, "I:%.2fA V:%.1fV", oil_current, oil_voltage);
  OLED_Printf(0, 32, OLED_8X16, "T:%.1fC H:%.1f%%", temperature, humidity);
  OLED_Printf(0, 48, OLED_8X16, "SM:%.0f DOOR:%s",
              MQ2_PPM, door_opened ? "OPEN" : "SHUT");
}

/**
 * @brief  OLED显示 - GPS/环境信息页面
 */
static void DisplayPage_GPS(void)
{
  OLED_Printf(0, 0, OLED_8X16, "=== GPS/ENV ===");

  if (gps_valid)
  {
    OLED_Printf(0, 16, OLED_8X16, "LAT:%.4f", last_gps_lat);
    OLED_Printf(0, 32, OLED_8X16, "LON:%.4f", last_gps_lon);
  }
  else
  {
    OLED_Printf(0, 16, OLED_8X16, "GPS:Searching");
    OLED_Printf(0, 32, OLED_8X16, "No signal");
  }
  OLED_Printf(0, 48, OLED_8X16, "P:%.1fW VIB:%s",
              oil_power, VibrationSensor_IsMoving() ? "Y" : "N");
}

/**
 * @brief  OLED显示 - 报警信息页面
 */
static void DisplayPage_Alarm(void)
{
  OLED_Printf(0, 0, OLED_8X16, "=== ALARM ===");

  switch (active_alarm)
  {
  case ALARM_TYPE_NONE:
    OLED_Printf(0, 16, OLED_8X16, "No alarm");
    OLED_Printf(0, 32, OLED_8X16, "System OK");
    break;

  case ALARM_TYPE_EQUIPMENT_STOP:
    OLED_Printf(0, 16, OLED_8X16, "EQ STOPPED!");
    OLED_Printf(0, 32, OLED_8X16, "I:%.2fA V:%.1fV", oil_current, oil_voltage);
    OLED_Printf(0, 48, OLED_8X16, "Check motor!");
    break;

  case ALARM_TYPE_ILLEGAL_MOVE:
    OLED_Printf(0, 16, OLED_8X16, "ILLEGAL MOVE!");
    if (gps_move_alarm)
      OLED_Printf(0, 32, OLED_8X16, "GPS Changed!");
    else
      OLED_Printf(0, 32, OLED_8X16, "Vibration Det!");
    OLED_Printf(0, 48, OLED_8X16, "Check device!");
    break;

  case ALARM_TYPE_INTRUSION:
    OLED_Printf(0, 16, OLED_8X16, "DOOR OPENED!");
    OLED_Printf(0, 32, OLED_8X16, "Intrusion alert");
    OLED_Printf(0, 48, OLED_8X16, "Check cabin!");
    break;

  case ALARM_TYPE_ENVIRONMENT:
    OLED_Printf(0, 16, OLED_8X16, "SMOKE ALARM!");
    OLED_Printf(0, 32, OLED_8X16, "PPM:%.1f", MQ2_PPM);
    OLED_Printf(0, 48, OLED_8X16, "Evacuate area!");
    break;
  }
}

/**
 * @brief  原油抽油设备防盗监控系统主逻辑
 */
void OilEquipmentMonitoring(void)
{
  // 更新传感器数据
  UpdateSensorData();

  // 报警状态控制蜂鸣器（500ms间隔闪烁）
  if (active_alarm != ALARM_TYPE_NONE)
  {
    uint32_t now = HAL_GetTick();
    if (now - buzzer_toggle_tick >= 500)
    {
      buzzer_toggle_tick = now;
      if (buzzer_state)
        ControlBuzzer(0);
      else
        ControlBuzzer(1);
    }
  }
  else
  {
    ControlBuzzer(0);
    buzzer_toggle_tick = 0;
  }

  // OLED显示：有报警时自动跳转到报警页面
  OLED_Clear();
  if (active_alarm != ALARM_TYPE_NONE)
  {
    DisplayPage_Alarm();
  }
  else
  {
    switch (display_page)
    {
    case 0:
      DisplayPage_Status();
      break;
    case 1:
      DisplayPage_GPS();
      break;
    case 2:
      DisplayPage_Alarm();
      break;
    default:
      DisplayPage_Status();
      break;
    }
  }
  OLED_Update();
}

// ================== 远程控制接口 ==================
/**
 * @brief  解析云平台下发的JSON指令，控制阈值设置
 *
 * 支持云平台JSON格式下发：
 *   {"current_min":0.2,"current_max":5.0,"voltage_min":18.0,
 *    "voltage_max":26.0,"smoke_threshold":100}
 *   — 可只发部分字段，未发的字段保持不变
 *
 * 也支持简单指令：
 *   SAVE           — 保存当前阈值到Flash
 *   GPS:RESET      — 重置GPS基准点
 *
 * @param  data 接收到的字符串
 * @param  len  字符串长度
 */
static void RemoteCommand_Parse(const char *data, uint16_t len)
{

  // JSON格式下发阈值：查找'{'
  const char *json_start = strchr(data, '{');
  if (json_start == NULL)
    return;

  float fval;
  bool changed = false;

  // 解析 current_min (单位:A → 内部mA)
  const char *p = strstr(json_start, "\"current_min\"");
  if (p)
  {
    p = strchr(p, ':');
    if (p && sscanf(p + 1, "%f", &fval) == 1)
    {
      ThresholdSetting_SetCurrentValue(IDX_CURRENT_LOW, (int)(fval * 1000));
      changed = true;
    }
  }

  // 解析 current_max (单位:A → 内部mA)
  p = strstr(json_start, "\"current_max\"");
  if (p)
  {
    p = strchr(p, ':');
    if (p && sscanf(p + 1, "%f", &fval) == 1)
    {
      ThresholdSetting_SetCurrentValue(IDX_CURRENT_HIGH, (int)(fval * 1000));
      changed = true;
    }
  }

  // 解析 voltage_min (单位:V → 内部mV)
  p = strstr(json_start, "\"voltage_min\"");
  if (p)
  {
    p = strchr(p, ':');
    if (p && sscanf(p + 1, "%f", &fval) == 1)
    {
      ThresholdSetting_SetCurrentValue(IDX_VOLTAGE_LOW, (int)(fval * 1000));
      changed = true;
    }
  }

  // 解析 voltage_max (单位:V → 内部mV)
  p = strstr(json_start, "\"voltage_max\"");
  if (p)
  {
    p = strchr(p, ':');
    if (p && sscanf(p + 1, "%f", &fval) == 1)
    {
      ThresholdSetting_SetCurrentValue(IDX_VOLTAGE_HIGH, (int)(fval * 1000));
      changed = true;
    }
  }

  // 解析 smoke_threshold (单位:ppm，无需转换)
  p = strstr(json_start, "\"smoke_threshold\"");
  if (p)
  {
    p = strchr(p, ':');
    if (p && sscanf(p + 1, "%f", &fval) == 1)
    {
      ThresholdSetting_SetCurrentValue(IDX_SMOKE, (int)fval);
      changed = true;
    }
  }

  if (changed)
  {
    // 自动保存到Flash
    ThresholdSetting_SaveToFlash();
    // 回复当前阈值
    Serial_Printf_huart2("{\"current_min\":%.1f,\"current_max\":%.1f,"
                         "\"voltage_min\":%.1f,\"voltage_max\":%.1f,"
                         "\"smoke_threshold\":%d}\r\n",
                         ThresholdSetting_GetCurrentValue(IDX_CURRENT_LOW) / 1000.0f,
                         ThresholdSetting_GetCurrentValue(IDX_CURRENT_HIGH) / 1000.0f,
                         ThresholdSetting_GetCurrentValue(IDX_VOLTAGE_LOW) / 1000.0f,
                         ThresholdSetting_GetCurrentValue(IDX_VOLTAGE_HIGH) / 1000.0f,
                         ThresholdSetting_GetCurrentValue(IDX_SMOKE));
  }
}

// ================== 阈值配置 ==================
/**
 * @brief 定义系统中可配置的阈值项
 * 顺序与 ThresholdIndex 枚举一致
 */
ThresholdItemConfig threshold_config[] = {
    {"电流下限(mA)", 100, 0, 10000},   // 默认100mA
    {"电流上限(mA)", 5000, 0, 10000},  // 默认5000mA
    {"电压下限(mV)", 18000, 0, 30000}, // 默认18000mV
    {"电压上限(mV)", 26000, 0, 30000}, // 默认26000mV
    {"烟雾阈值", 100, 0, 1000},        // 默认100PPM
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
  /* USER CODE BEGIN 2 */

  OLED_Init();

  // 启动ADC DMA连续采集（MQ2烟雾传感器）
  HAL_ADC_Start_DMA(&hadc1, ADC_Vlue, 1);

  // 启动定时器3中断（用于周期性数据上传）
  HAL_TIM_Base_Start_IT(&htim3);

  OLED_Clear();
  OLED_Printf(0, 0, OLED_8X16, "Oil Monitor");
  OLED_Printf(0, 16, OLED_8X16, "System Init...");
  OLED_Update();

  // 初始化蜂鸣器关闭
  ControlBuzzer(0);
  Serial_Init();
  // 传感器GPIO已由MX_GPIO_Init()初始化，无需额外Init调用
  // 读取INA226芯片ID
  uint16_t chipID = INA226_Get_ID(WRITE_ADDR);

  /**
   * @brief 验证INA226芯片ID
   * @note 正确ID应为0x2260
   */
  if (chipID == 0x2260)
  {
    // 芯片验证通过，执行测试程序
    Example_MeasureAll(); // 执行测量示例
  }
  else
  {
    // 芯片验证失败，显示错误信息
    OLED_Printf(0, 0, OLED_8X16, "INA226_error");
    OLED_Update();
    // 设置错误指示灯状态
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_7, GPIO_PIN_RESET);
  }

  // 初始化阈值设置模块（自动从Flash加载保存的阈值，若无有效数据则用默认值）
  ThresholdSetting_Init(threshold_config, threshold_count);

  HAL_Delay(500);

  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    // ===== 处理远程控制指令（UART2） =====
    if (Uart2.RxFlag == 1)
    {
      Uart2.RxFlag = 0;
      RemoteCommand_Parse((const char *)Uart2.RxBuf, Uart2.RxLen);
      Serial_BUF_Clear((char *)Uart2.RxBuf, Uart2.RxLen);
    }

    // ===== 处理GPS串口数据 =====
    if (Uart3.RxFlag == 1)
    {
      Uart3.RxFlag = 0;
      CheckGPSPosition(); // 获取GPS位置信息
      // 高频输出会占用串口带宽，影响主循环实时性
      printf("GPS:%s,%.2f,%.2f\r\n", gps.valid ? "valid" : "invalid", (float)gps.latitude, (float)gps.longitude);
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
      // 退出设置时Flash保存在Exit时自动完成，无需手动同步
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

      // KEY4短按：手动消除报警（复位蜂鸣器）
      if (Key_Check(KEY_4, KEY_SINGLE))
      {
        ControlBuzzer(0);
        // 短促提示
        ControlBuzzer(1);
        HAL_Delay(50);
        ControlBuzzer(0);
      }

      // 执行主监控逻辑
      OilEquipmentMonitoring();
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
 * @brief  定时器中断回调 - 周期性上传设备数据（JSON格式通过串口）
 */
void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim)
{
  if (htim->Instance == TIM3)
  {
    int len = snprintf(json_buffer, sizeof(json_buffer),
                       "{"
                       "\"oil_current\":%.2f,"
                       "\"oil_voltage\":%.1f,"
                       "\"oil_power\":%.1f,"
                       "\"temperature\":%.1f,"
                       "\"humidity\":%.1f,"
                       "\"smoke_ppm\":%.1f,"
                       "\"current_min\":%.1f,"
                       "\"current_max\":%.1f,"
                       "\"voltage_min\":%.1f,"
                       "\"voltage_max\":%.1f,"
                       "\"smoke_threshold\":%d"
                       "}",
                       oil_current, oil_voltage, oil_power,
                       temperature, humidity,
                       MQ2_PPM,
                       ThresholdSetting_GetCurrentValue(IDX_CURRENT_LOW) / 1000.0f,
                       ThresholdSetting_GetCurrentValue(IDX_CURRENT_HIGH) / 1000.0f,
                       ThresholdSetting_GetCurrentValue(IDX_VOLTAGE_LOW) / 1000.0f,
                       ThresholdSetting_GetCurrentValue(IDX_VOLTAGE_HIGH) / 1000.0f,
                       ThresholdSetting_GetCurrentValue(IDX_SMOKE));
    Serial_Printf_huart2("%s\r\n", json_buffer);
  }
}

// 振动传感器已改为GPIO轮询，无需EXTI回调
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
