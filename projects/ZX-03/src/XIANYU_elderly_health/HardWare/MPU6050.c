/*
 * mpu6050.c
 *
 *  Created on: Mar 5, 2022
 *      Author: LX
 */

#include "MPU6050.h"
#include "tim.h"
#include "inv_mpu.h"
#include "inv_mpu_dmp_motion_driver.h"
#include <math.h>
#include "Serial.h"
#include "OLED.h"
IMU_Parameter IMU_Data;
extern IMU_Parameter IMU_Data;
#define MPU_ADDR 0xD0

float gyrox, gyroy, gyroz, accelx, accely, accelz, temp;

uint8_t MPU_Write_Byte(uint8_t reg, uint8_t data)
{
	if (HAL_I2C_Mem_Write(&hi2c2, MPU_ADDR, reg, 1, &data, 1, 0xFF) == HAL_OK)
		return 0;
	else
		return 1;
}
uint8_t MPU_Read_Byte(uint8_t reg)
{
	uint8_t data;
	if (HAL_I2C_Mem_Read(&hi2c2, MPU_ADDR, reg, 1, &data, 1, 0xFF) == HAL_OK)
		return data;
	else
		return 1;
}
// 设置MPU6050陀螺仪传感器满量程范围
// fsr:0,±250dps;1,±500dps;2,±1000dps;3,±2000dps
// 返回值:0,设置成功
//     其他,设置失败
uint8_t MPU_Set_Gyro_Fsr(uint8_t fsr)
{
	return MPU_Write_Byte(MPU_GYRO_CFG_REG, fsr << 3); // 设置陀螺仪满量程范围
}
// 设置MPU6050加速度传感器满量程范围
// fsr:0,±2g;1,±4g;2,±8g;3,±16g
// 返回值:0,设置成功
//     其他,设置失败
uint8_t MPU_Set_Accel_Fsr(uint8_t fsr)
{
	return MPU_Write_Byte(MPU_ACCEL_CFG_REG, fsr << 3); // 设置加速度传感器满量程范围
}
// 设置MPU6050的数字低通滤波器
// lpf:数字低通滤波频率(Hz)
// 返回值:0,设置成功
//     其他,设置失败
uint8_t MPU_Set_LPF(uint16_t lpf)
{
	uint8_t data = 0;
	if (lpf >= 188)
		data = 1;
	else if (lpf >= 98)
		data = 2;
	else if (lpf >= 42)
		data = 3;
	else if (lpf >= 20)
		data = 4;
	else if (lpf >= 10)
		data = 5;
	else
		data = 6;
	return MPU_Write_Byte(MPU_CFG_REG, data); // 设置数字低通滤波器
}
// 设置MPU6050的采样率(假定Fs=1KHz)
// rate:4~1000(Hz)
// 返回值:0,设置成功
//     其他,设置失败
uint8_t MPU_Set_Rate(uint16_t rate)
{
	uint8_t data;
	if (rate > 1000)
		rate = 1000;
	if (rate < 4)
		rate = 4;
	data = 1000 / rate - 1;
	data = MPU_Write_Byte(MPU_SAMPLE_RATE_REG, data); // 设置数字低通滤波器
	return MPU_Set_LPF(rate / 2);					  // 自动设置LPF为采样率的一半
}

uint8_t MPU6050_Init(void)
{
	uint8_t res = 0;
	MPU_Write_Byte(MPU_PWR_MGMT1_REG, 0X80); // 复位MPU6050
	MPU_Write_Byte(MPU_PWR_MGMT1_REG, 0X00); // 唤醒MPU6050
	MPU_Set_Gyro_Fsr(3);					 // 陀螺仪传感器,±2000dps
	MPU_Set_Accel_Fsr(0);					 // 加速度传感器,±2g
	MPU_Set_Rate(100);						 // 设置采样率50Hz
	MPU_Write_Byte(MPU_INT_EN_REG, 0X00);	 // 关闭所有中断
	MPU_Write_Byte(MPU_USER_CTRL_REG, 0X00); // I2C主模式关闭
	MPU_Write_Byte(MPU_FIFO_EN_REG, 0X00);	 // 关闭FIFO
	MPU_Write_Byte(MPU_INTBP_CFG_REG, 0X80); // INT引脚低电平有效
	res = MPU_Read_Byte(MPU_DEVICE_ID_REG);
	printf("MPU_ADDR=%d", res);
	if (res == 0x70) // 器件ID正确
	{
		MPU_Write_Byte(MPU_PWR_MGMT1_REG, 0X01); // 设置CLKSEL,PLL X轴为参考
		MPU_Write_Byte(MPU_PWR_MGMT2_REG, 0X00); // 加速度与陀螺仪都工作
		MPU_Set_Rate(100);						 // 设置采样率为50Hz
	}
	else
		return res;
	return 0;
}
void MPU6050_GET_Data(void)
{
	uint8_t buf[14] = {0};

	HAL_I2C_Mem_Read(&hi2c2, MPU_ADDR, MPU_ACCEL_XOUTH_REG, 1, buf, 14, 1000);

	accelx = (float)((int16_t)(buf[0] << 8) + buf[1]);
	accely = (float)((int16_t)(buf[2] << 8) + buf[3]);
	accelz = (float)((int16_t)(buf[4] << 8) + buf[5]);
	temp = (float)(((int16_t)(buf[6] << 8) + buf[7]) / 340 + 36.53f);
	gyrox = (float)((int16_t)(buf[8] << 8) + buf[9]);
	gyroy = (float)((int16_t)(buf[10] << 8) + buf[11]);
	gyroz = (float)((int16_t)(buf[12] << 8) + buf[13]);

	IMU_Data.Accel_X = accelx - IMU_Data.offset_Accel_X;
	IMU_Data.Accel_Y = accely - IMU_Data.offset_Accel_Y;
	IMU_Data.Accel_Z = accelz - IMU_Data.offset_Accel_Z;
	IMU_Data.Temp = temp;
	IMU_Data.Gyro_X = gyrox - IMU_Data.offset_Gyro_X;
	IMU_Data.Gyro_Y = gyroy - IMU_Data.offset_Gyro_Y;
	IMU_Data.Gyro_Z = gyroz - IMU_Data.offset_Gyro_Z;
}

#define DEFAULT_MPU_HZ (100) // 定义输出速度
// 陀螺仪方向设置
static signed char gyro_orientation[9] = {1, 0, 0,
										  0, 1, 0,
										  0, 0, 1};
#define q30 1073741824.0f

// 方向转换
unsigned short inv_row_2_scale(const signed char *row)
{
	unsigned short b;

	if (row[0] > 0)
		b = 0;
	else if (row[0] < 0)
		b = 4;
	else if (row[1] > 0)
		b = 1;
	else if (row[1] < 0)
		b = 5;
	else if (row[2] > 0)
		b = 2;
	else if (row[2] < 0)
		b = 6;
	else
		b = 7; // error
	return b;
}
// MPU6050自测试
// 返回值:0,正常
//     其他,失败
unsigned char run_self_test(void)
{
	int result;
	// char test_packet[4] = {0};
	long gyro[3], accel[3];
	result = mpu_run_self_test(gyro, accel);
	if (result == 0x3)
	{

		float sens;
		unsigned short accel_sens;
		mpu_get_gyro_sens(&sens);
		accel_sens = 0;
		gyro[0] = (long)(gyro[0] * sens);
		gyro[1] = (long)(gyro[1] * sens);
		gyro[2] = (long)(gyro[2] * sens);
		dmp_set_gyro_bias(gyro);
		mpu_get_accel_sens(&accel_sens);
		accel[0] *= accel_sens;
		accel[1] *= accel_sens;
		accel[2] *= accel_sens;
		dmp_set_accel_bias(accel);
		return 0;
	}
	else
		return 1;
}
// 陀螺仪方向控制
uint8_t inv_orientation_matrix_to_scalar(const signed char *mtx)
{
	unsigned short scalar;

	scalar = inv_row_2_scale(mtx);
	scalar |= inv_row_2_scale(mtx + 3) << 3;
	scalar |= inv_row_2_scale(mtx + 6) << 6;

	return scalar;
}
uint8_t mpu_dmp_init(void)
{
	uint8_t res = 0;
	if (mpu_init() == 0) // 初始化MPU6050
	{
		res = mpu_set_sensors(INV_XYZ_GYRO | INV_XYZ_ACCEL); // 设置所需要的传感器
		if (res)
			return 1;
		res = mpu_configure_fifo(INV_XYZ_GYRO | INV_XYZ_ACCEL); // 设置FIFO
		if (res)
			return 2;
		res = mpu_set_sample_rate(DEFAULT_MPU_HZ); // 设置采样率
		if (res)
			return 3;
		res = dmp_load_motion_driver_firmware(); // 加载dmp固件
		if (res)
			return 4;
		res = dmp_set_orientation(inv_orientation_matrix_to_scalar(gyro_orientation)); // 设置陀螺仪方向
		if (res)
			return 5;
		res = dmp_enable_feature(DMP_FEATURE_6X_LP_QUAT | DMP_FEATURE_TAP | // 设置dmp功能
								 DMP_FEATURE_ANDROID_ORIENT | DMP_FEATURE_SEND_RAW_ACCEL | DMP_FEATURE_SEND_CAL_GYRO |
								 DMP_FEATURE_GYRO_CAL);
		if (res)
			return 6;
		res = dmp_set_fifo_rate(DEFAULT_MPU_HZ); // 设置DMP输出速率(最大不超过200Hz)
		if (res)
			return 7;
		res = run_self_test(); // 自检
		//		if(res)return 8;
		res = mpu_set_dmp_state(1); // 使能DMP
		if (res)
			return 9;
	}
	return 0;
}
// 得到dmp处理后的数据
// pitch:俯仰角 精度:0.1°   范围:-90.0° <---> +90.0°
// roll:横滚角  精度:0.1°   范围:-180.0°<---> +180.0°
// yaw:航向角   精度:0.1°   范围:-180.0°<---> +180.0°
// 返回值:0,正常
//     其他,失败
uint8_t mpu_dmp_get_data(IMU_Parameter *IMU_Data)
{
	float q0 = 1.0f, q1 = 0.0f, q2 = 0.0f, q3 = 0.0f;
	unsigned long sensor_timestamp;
	short gyro[3], accel[3], sensors;
	unsigned char more;
	long quat[4];
	if (dmp_read_fifo(gyro, accel, quat, &sensor_timestamp, &sensors, &more))
		return 1;

	if (sensors & INV_WXYZ_QUAT)
	{
		q0 = quat[0] / q30; // q30格式转换为浮点数
		q1 = quat[1] / q30;
		q2 = quat[2] / q30;
		q3 = quat[3] / q30;
		// 计算得到俯仰角/横滚角/航向角
		IMU_Data->pitch = asin(-2 * q1 * q3 + 2 * q0 * q2) * 57.3;									  // pitch
		IMU_Data->roll = atan2(2 * q2 * q3 + 2 * q0 * q1, -2 * q1 * q1 - 2 * q2 * q2 + 1) * 57.3;	  // roll
		IMU_Data->yaw = atan2(2 * (q1 * q2 + q0 * q3), q0 * q0 + q1 * q1 - q2 * q2 - q3 * q3) * 57.3; // yaw
	}
	else
		return 2;
	return 0;
}

uint8_t HAL_i2c_write(unsigned char slave_addr, unsigned char reg_addr, unsigned char length, unsigned char const *data)
{
	HAL_I2C_Mem_Write(&hi2c2, ((slave_addr << 1) | 0), reg_addr, 1, (unsigned char *)data, length, 0xFF);
	return 0;
}
uint8_t HAL_i2c_read(unsigned char slave_addr, unsigned char reg_addr, unsigned char length, unsigned char const *data)
{
	HAL_I2C_Mem_Read(&hi2c2, ((slave_addr << 1) | 1), reg_addr, 1, (unsigned char *)data, length, 0xFF);
	return 0;
}
void Get_Angle(void)
{
	MPU6050_GET_Data();
	int erro = mpu_dmp_get_data(&IMU_Data); // 读取加速度、角速度、倾角
											//	user_main_info("mpu_dmp_get_data=%d ",erro);
											//		Pitch=IMU_Data.pitch;             	 //更新平衡倾角,前倾为fu，后倾为zheng
											//		Gyroy=IMU_Data.Gyro_Y;              //更新平衡倾角,前倾为fu，后倾为zheng
											//		Gyroz=IMU_Data.Gyro_Z;
}
void MPU6050_Serial(void)
{
	//	user_main_info("MPU6050---argument");
	//	user_main_info("Accel_X=%.2f",IMU_Data.Accel_X);
	//	user_main_info("Accel_Y=%.2f",IMU_Data.Accel_Y);
	//	user_main_info("Gyro_X=%.2f",IMU_Data.Gyro_X);
	//	user_main_info("Gyro_Y=%.2f",IMU_Data.Gyro_Y);
	OLED_Printf(0, 0, OLED_8X16, "roll=%.2f      ", IMU_Data.roll);
	OLED_Printf(0, 16, OLED_8X16, "pitch=%.2f    ", IMU_Data.pitch);
	// OLED_Printf(0, 32, OLED_8X16, "yaw=%.2f      ", IMU_Data.yaw);
}

/**
 * @brief 根据三轴加速度检测是否跌倒（姿态角参数预留但未使用）
 * @param ax x轴加速度（单位：g）
 * @param ay y轴加速度（单位：g）
 * @param az z轴加速度（单位：g）
 * @param roll 横滚角（单位：度，仅占位未使用）
 * @param pitch 俯仰角（单位：度，仅占位未使用）
 * @param yaw 偏航角（单位：度，仅占位未使用）
 * @param smv_threshold SMV阈值（默认3.0g）
 * @return 1表示跌倒，0表示正常
 */
int detect_fall(float ax, float ay, float az)
{
	float smv = sqrtf(ax * ax + ay * ay + az * az);
	return (int)smv;
}

// void MPU6050_OLED(void)
//{
//	  uint8_t roll_flag=0,pitch_flag=0,yaw_flag=0;
//		float roll,pitch,yaw;
//		if(IMU_Data.roll<0)
//		{
//			roll=-IMU_Data.roll;
//			roll_flag=1;
//		}
//		else
//			roll=IMU_Data.roll;
//		if(IMU_Data.pitch<0)
//		{
//			pitch=-IMU_Data.pitch;
//			pitch_flag=1;
//		}
//		else
//			pitch=IMU_Data.pitch;
//		if(IMU_Data.yaw<0)
//		{
//			yaw=-IMU_Data.yaw;
//			yaw_flag=1;
//		}
//		else
//			yaw=IMU_Data.yaw;
//			OLED_ShowString(2,1,"roll:");
//			if(roll_flag==1)
//			{
//				OLED_ShowChar(2,6,'-');
//				roll_flag=0;
//			}
//			else
//			{
//				OLED_ShowChar(2,6,'+');
//			}
//			OLED_ShowNum(2,7,roll,2);
//			OLED_ShowChar(2,9,'.');
//			OLED_ShowNum(2,10,(uint16_t)(roll*100)%100,2);
//			OLED_ShowString(3,1,"pitch:");
//			if(pitch_flag==1)
//			{
//				OLED_ShowChar(3,7,'-');
//				pitch_flag=0;
//			}
//			else
//			{
//				OLED_ShowChar(3,7,'+');
//			}
//			OLED_ShowNum(3,8,pitch,2);
//			OLED_ShowChar(3,10,'.');
//			OLED_ShowNum(3,11,(uint16_t)(pitch*100)%100,2);
//			OLED_ShowString(4,1,"yaw:");
//			if(yaw_flag==1)
//			{
//				OLED_ShowChar(4,5,'-');
//				yaw_flag=0;
//			}
//			else
//			{
//				OLED_ShowChar(4,5,'+');
//			}
//			OLED_ShowNum(4,6,yaw,2);
//			OLED_ShowChar(4,8,'.');
//			OLED_ShowNum(4,9,(uint16_t)(uint16_t)(yaw*100)%100,2);
//
// }
