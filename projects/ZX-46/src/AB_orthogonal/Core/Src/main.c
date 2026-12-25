/* USER CODE BEGIN Header */
/**
 ******************************************************************************
 * @file           : main.c
 * @brief          : 正交编码器(AB相)信号发生器 - 主程序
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
#include "OLED.h"
#include "Key.h"
#include "threshold_setting.h"
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */
// ===== 阈值项索引枚举，方便代码中调用 =====
typedef enum
{
  IDX_FREQ = 0, // 频率参数索引 (对应 threshold_config[0])
  IDX_DIR,      // 方向参数索引 (对应 threshold_config[1])
  IDX_COUNT     // 总参数数量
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

// ===== 定义系统的可调参数表 =====
// 这里注册了2个参数：频率 和 方向
ThresholdItemConfig threshold_config[] = {
    // 将倒数第三个参数（步进值）从 10 改为 100
    {"Freq(Hz)", 1000, 1, 60000, 100, -1, 0},
    {"Direction",   0, 0,     1,   1, -1, 0},
};
// 计算参数个数
uint8_t threshold_count = sizeof(threshold_config) / sizeof(ThresholdItemConfig);

// 缓存当前正在底层硬件运行的参数，用于对比是否被修改
uint32_t running_freq = 0;
uint8_t  running_dir = 255;

/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
/* USER CODE BEGIN PFP */

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */

/**
 * @brief  [全频段自适应精度版 - 纯硬件影子寄存器版] 统一更新编码器模拟器的频率和方向
 * @param  htim: 定时器句柄指针 (传入 &htim2)
 * @param  freq_hz: 目标波形频率 (Hz)
 * @param  dir: 方向 (0: A相超前B相, 1: B相超前A相)
 */
void Update_Encoder_Output(TIM_HandleTypeDef *htim, uint32_t freq_hz, uint8_t dir)
{
    // 1. 防呆保护
    if (freq_hz == 0) freq_hz = 1; 

    // 2. 基础计算 (你的 main.c 配置的是 72MHz 主频)
    uint32_t timer_clock = 72000000; 
    uint32_t toggle_freq = 2 * freq_hz;
    uint32_t psc = 0;
    
    // 3. 四舍五入计算 ARR
    uint32_t arr_val = (timer_clock + (toggle_freq / 2)) / toggle_freq - 1;
    
    // 4. 动态防溢出计算 (针对低频段)
    while (arr_val > 65535)
    {
        psc++;
        arr_val = (timer_clock / (psc + 1) + (toggle_freq / 2)) / toggle_freq - 1;
    }
    
    uint32_t phase_offset = (arr_val + 1) / 2;

    // ==========================================================
    // 👑 极简操作：只管把新参数丢进“影子寄存器”，剩下的全交给硬件！
    // ==========================================================
    htim->Instance->PSC = psc;
    htim->Instance->ARR = arr_val;

    if (dir == 0) 
    {
        // 正向 (A超前B)
        htim->Instance->CCR1 = 0;
        htim->Instance->CCR2 = phase_offset;
    }
    else 
    {
        // 反向 (B超前A)
        htim->Instance->CCR1 = phase_offset;
        htim->Instance->CCR2 = 0;
    }
    
}
/**
 * @brief 将 PA0/PA1 恢复为普通 GPIO 并强制输出
 * @param state: GPIO_PIN_SET(高) 或 GPIO_PIN_RESET(低)
 */
void Test_Force_GPIO_Level(GPIO_PinState state)
{
    GPIO_InitTypeDef GPIO_InitStruct = {0};

    // 1. 停用定时器通道，防止它继续干扰
    HAL_TIM_OC_Stop(&htim2, TIM_CHANNEL_1);
    HAL_TIM_OC_Stop(&htim2, TIM_CHANNEL_2);

    // 2. 将 PA0 和 PA1 重新初始化为 普通开漏输出 (OUTPUT_OD，去掉 AF)
    GPIO_InitStruct.Pin = GPIO_PIN_0 | GPIO_PIN_1;
    GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_OD; 
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_HIGH;
    HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

    // 3. 使用标准 GPIO 函数输出高或低
    HAL_GPIO_WritePin(GPIOA, GPIO_PIN_0 | GPIO_PIN_1, state);
}

/* USER CODE END 0 */

/**
  * @brief  The application entry point.
  * @retval int
  */
int main(void)
{

  /* USER CODE BEGIN 1 */

  /* USER CODE END 1 */

  /* MCU Configuration--------------------------------------------------------*/

  /* Reset of all peripherals, Initializes the Flash interface and the Systick. */
  HAL_Init();

  /* USER CODE BEGIN Init */

  /* USER CODE END Init */

  /* Configure the system clock */
  SystemClock_Config();

  /* USER CODE BEGIN SysInit */

  /* USER CODE END SysInit */

  /* Initialize all configured peripherals */
  MX_GPIO_Init();
  MX_DMA_Init();
  MX_I2C1_Init();
  MX_TIM2_Init();
  MX_TIM4_Init();
  MX_USART1_UART_Init();
  /* USER CODE BEGIN 2 */
  OLED_Init();
  Key_Init();

  OLED_Clear();
  OLED_Printf(0, 0, OLED_8X16, "Encoder Sim");
  OLED_Printf(0, 16, OLED_8X16, "System Init..");
  OLED_Update();
//  HAL_Delay(500);

  // 1. 初始化阈值设置模块（自动从 Flash 加载上一次断电前保存的频率和方向）
  ThresholdSetting_Init(threshold_config, threshold_count);

  // 2. 获取当前载入的参数
  running_freq = ThresholdSetting_GetCurrentValue(IDX_FREQ);
  running_dir  = ThresholdSetting_GetCurrentValue(IDX_DIR);

  // 3. 启动硬件 TIM2 的输出比较翻转功能 (生成纯硬件 AB 相波形)
  HAL_TIM_OC_Start(&htim2, TIM_CHANNEL_1);
  HAL_TIM_OC_Start(&htim2, TIM_CHANNEL_2);
  
	// ============ 测试代码 ============
//  Test_Force_GPIO_Level(GPIO_PIN_SET);   // 测高电平 (应为 5V)
//  // Test_Force_GPIO_Level(GPIO_PIN_RESET); // 测低电平
//  while(1) {} 
  // 4. 将初始参数写入底层硬件，开始输出波形
  Update_Encoder_Output(&htim2, running_freq, running_dir);

  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {

      // 核心交互：将4个按键的索引传给模块。
      // threshold_setting.c 内部已经实现了: 
      // 【长按 KEY_1】进入设置 -> 【短按 KEY_2/3】调节 -> 【短按 KEY_4】退出保存
      ThresholdSetting_HandleKey(KEY_1, KEY_2, KEY_3, KEY_4);

      // ==========================================================
      // 2. 界面与逻辑路由：设置模式 vs 正常运行模式
      // ==========================================================
      if (ThresholdSetting_GetMode() != THRESHOLD_SETTING_NORMAL)
      {
          // --------------------------------------------------
          // 【状态 A：用户正在设置界面中】
          // --------------------------------------------------
          
          // 获取是否有加/减操作意图 (带步进值)
          int adjust_value = ThresholdSetting_NeedAdjust();
          if (adjust_value != 0)
          {
              // 获取当前正在编辑的参数索引
              uint8_t current_index = ThresholdSetting_GetCurrentIndex();
              int current_val = ThresholdSetting_GetCurrentValue(current_index);
              
              // 基础计算新值
              int new_value = current_val + adjust_value;
              
              // ======== 【新增核心修复：消除步进零头】 ========
              // 如果当前调节的是频率参数
              if (current_index == IDX_FREQ)
              {
                  // 获取当前的步进值（对应你配置里的 100）
                  int step = threshold_config[current_index].step; 
                  
                  // 情况1：从 1Hz 往上加，直接跳到 100Hz，而不是 101Hz
                  // 【注意这里：已将 .min 修正为 .min_value】
                  if (adjust_value > 0 && current_val == threshold_config[current_index].min_value) 
                  {
                      new_value = step; 
                  }
                  // 情况2：如果当前值带有零头（比如之前残留的 101、201），强制抹平向下对齐
                  else if (new_value % step != 0) 
                  {
                      // 利用整数除法特性抹除尾数：101 / 100 * 100 = 100
                      new_value = (new_value / step) * step; 
                  }
              }
              // ================================================
              
              // 写入新值（ThresholdSetting_SetCurrentValue 内部依然会做 1~60000 的限幅）
              ThresholdSetting_SetCurrentValue(current_index, new_value);
          }
          
          // 刷新设置界面的专属 UI (模块自带，显示 "SET:xxx" 格式)
          ThresholdSetting_Display();
      }
      else
      {
          // --------------------------------------------------
          // 【状态 B：正常运行监控界面】
          // --------------------------------------------------
          
          // 读取设置模块中最新的参数 (当用户按下 KEY_4 退出设置时，这里会读到新值)
          uint32_t set_freq = ThresholdSetting_GetCurrentValue(IDX_FREQ);
          uint8_t  set_dir  = ThresholdSetting_GetCurrentValue(IDX_DIR);
          
          // 判断参数是否被修改过
          if ((set_freq != running_freq) || (set_dir != running_dir))
          {
              // 同步参数
              running_freq = set_freq;
              running_dir  = set_dir;
              
              // 瞬间更新底层硬件波形，实现无缝切换
              Update_Encoder_Output(&htim2, running_freq, running_dir);
          }

          // 刷新正常工作状态的 OLED 界面
          OLED_Clear();
          OLED_Printf(0, 0,  OLED_8X16, "= Encoder Sim =");
          // %5d 表示预留5位数字宽度，防止频率从 10000 降到 100 出现末尾残影
          OLED_Printf(0, 16, OLED_8X16, "Freq: %5d Hz", running_freq);
          // 动态显示当前的方向状态
          OLED_Printf(0, 32, OLED_8X16, "Dir : %s", running_dir == 0 ? "FWD (A>B)" : "REV (B>A)");
          // 提示用户如何进入设置
          OLED_Printf(0, 48, OLED_8X16, "Hold K1 to SET");
          OLED_Update();
      }

      // 决定了 Key_Tick() 的扫描间隔。配合你 Key.c 里 Count>=20 的逻辑，
      // 5ms延时意味着每 100ms 确认一次按键长按或重复，手感适中。
      HAL_Delay(5); 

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
}

/* USER CODE BEGIN 4 */
// 保留你原有的注释代码，以免丢失
// void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim)
// {
//   if (htim == &htim3) // 编码器
//   {
//   }
//   else if (htim == &htim5)
//   {

//     // 1. 获取TIM3当前计数值（编码器模式下的脉冲数）
//     tim3_cnt = __HAL_TIM_GetCounter(&htim3);
//     CNT += tim3_cnt;

//     // 4. 清零TIM3计数器，准备下一次计数
//     __HAL_TIM_SET_COUNTER(&htim3, 0);
//   }
// }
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
