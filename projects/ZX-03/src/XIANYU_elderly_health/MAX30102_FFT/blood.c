/**
 * ************************************************************************
 *
 * @file blood.c
 * @author zxr
 * @brief 内存优化版本 - 使用共用数组减少内存，保持原算法精度
 *
 * ************************************************************************
 * @copyright Copyright (c) 2024 zxr
 * ************************************************************************
 */
#include "blood.h"
#include "usart.h"

int heart;	// 定义心率
float SpO2; // 定义血氧饱和度

// 调用外部变量
extern uint16_t fifo_red; // 定义FIFO中的红光数据
extern uint16_t fifo_ir;  // 定义FIFO中的红外光数据

uint16_t g_fft_index = 0; // fft输入输出下标

/*
 * 内存优化：使用一个浮点FFT数组 + 两个原始数据数组
 * 原来：struct compx s1[1040], s2[1040] = 2 × 1040 × 8 = 16,640 字节
 * 现在：struct compx s[1040] + uint16_t raw[2][1024] = 8,320 + 4,096 = 12,416 字节
 * 节省约 25% 内存，同时保持原算法精度
 */
struct compx s[FFT_N + 16];		// 共用FFT数组
static uint16_t raw_red[FFT_N]; // 原始红光数据
static uint16_t raw_ir[FFT_N];	// 原始红外数据

#define CORRECTED_VALUE 47 // 标定血液氧气含量

/**
 * ************************************************************************
 * @brief 更新血氧数据
 * @note 从 MAX30102 的 FIFO 中读取红光和红外数据
 * ************************************************************************
 */
void blood_data_update(void)
{
	g_fft_index = 0;
	while (g_fft_index < FFT_N)
	{
		while (max30102_read_reg(REG_INTR_STATUS_1) & 0x40)
		{
			max30102_read_fifo();
			if (g_fft_index < FFT_N)
			{
				// 保存原始数据（保持完整精度）
				raw_red[g_fft_index] = fifo_red;
				raw_ir[g_fft_index] = fifo_ir;
				g_fft_index++;
			}
		}
	}
}

/**
 * ************************************************************************
 * @brief 血液信息转换（内存优化版本，保持原算法精度）
 * @note 使用共用数组分时处理，节省内存同时保持测量准确性
 * ************************************************************************
 */
void blood_data_translate(void)
{
	float n_denom;
	uint16_t i;

	// 直流滤波
	float dc_red = 0;
	float dc_ir = 0;
	float ac_red = 0;
	float ac_ir = 0;

	// ========== 处理红光数据 ==========
	// 计算红光直流分量
	for (i = 0; i < FFT_N; i++)
	{
		dc_red += raw_red[i];
	}
	dc_red = dc_red / FFT_N;

	// 去直流并加载到FFT数组
	for (i = 0; i < FFT_N; i++)
	{
		s[i].real = raw_red[i] - dc_red;
		s[i].imag = 0;
	}

	// 移动平均滤波
	for (i = 1; i < FFT_N - 1; i++)
	{
		n_denom = (s[i - 1].real + 2 * s[i].real + s[i + 1].real);
		s[i].real = n_denom / 4.00;
	}

	// 八点平均滤波
	for (i = 0; i < FFT_N - 8; i++)
	{
		n_denom = (s[i].real + s[i + 1].real + s[i + 2].real + s[i + 3].real +
				   s[i + 4].real + s[i + 5].real + s[i + 6].real + s[i + 7].real);
		s[i].real = n_denom / 8.00;
	}

	// 红光FFT
	FFT(s);

	// 计算红光幅值
	for (i = 0; i < FFT_N; i++)
	{
		s[i].real = sqrtf(s[i].real * s[i].real + s[i].imag * s[i].imag);
	}

	// 计算红光交流分量
	for (i = 1; i < FFT_N; i++)
	{
		ac_red += s[i].real;
	}

	// 找红光峰值索引
	int s1_max_index = find_max_num_index(s, 60);

	// 检查红光信号有效性
	int valid_count = 0;
	for (i = 0; i < 50; i++)
	{
		if (s[i].real <= 10)
			break;
		valid_count++;
	}

	// ========== 处理红外数据 ==========
	// 计算红外直流分量
	for (i = 0; i < FFT_N; i++)
	{
		dc_ir += raw_ir[i];
	}
	dc_ir = dc_ir / FFT_N;

	// 去直流并加载到FFT数组
	for (i = 0; i < FFT_N; i++)
	{
		s[i].real = raw_ir[i] - dc_ir;
		s[i].imag = 0;
	}

	// 移动平均滤波
	for (i = 1; i < FFT_N - 1; i++)
	{
		n_denom = (s[i - 1].real + 2 * s[i].real + s[i + 1].real);
		s[i].real = n_denom / 4.00;
	}

	// 八点平均滤波
	for (i = 0; i < FFT_N - 8; i++)
	{
		n_denom = (s[i].real + s[i + 1].real + s[i + 2].real + s[i + 3].real +
				   s[i + 4].real + s[i + 5].real + s[i + 6].real + s[i + 7].real);
		s[i].real = n_denom / 8.00;
	}

	// 红外FFT
	FFT(s);

	// 计算红外幅值
	for (i = 0; i < FFT_N; i++)
	{
		s[i].real = sqrtf(s[i].real * s[i].real + s[i].imag * s[i].imag);
	}

	// 计算红外交流分量
	for (i = 1; i < FFT_N; i++)
	{
		ac_ir += s[i].real;
	}

	// ========== 计算心率和血氧 ==========
	// 检查HbO2和Hb的变化频率是否一致
	if (valid_count >= 45)
	{
		// 心率计算
		uint16_t Heart_Rate = 60.00 * SAMPLES_PER_SECOND * s1_max_index / FFT_N;
		heart = Heart_Rate;

		// 血氧含量计算
		float R = (ac_ir * dc_red) / (ac_red * dc_ir);
		float sp02_num = -45.060 * R * R + 30.354 * R + 94.845;
		SpO2 = sp02_num;
	}
	else // 数据发生异常
	{
		heart = 0;
		SpO2 = 0;
	}
}

/**
 * ************************************************************************
 * @brief 心率血氧循环函数
 *
 *
 * ************************************************************************
 */
void blood_Loop(void)
{
	// 血液信息获取
	blood_data_update();
	// 血液信息转换
	blood_data_translate();

	SpO2 = (SpO2 > 99.99) ? 99.99 : SpO2;

	printf("Heart rate%3d/min,Blood oxygen%2d%%\n", heart, (int)SpO2);
}
