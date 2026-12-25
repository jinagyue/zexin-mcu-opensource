#include <REGX52.H>
#include "LCD1602.h"
#include "Delay.h"
#include "MFRC522.h"
#include <stdio.h>
#include "MatrixKey.h"
#include "SystemManager.h"

extern SystemMode currentMode; // 声明外部变量

unsigned char KeyNum = 0;
unsigned int Password = 0, Count = 0;
unsigned char cardUID[4];		 // 存储卡UID
unsigned char tagType[2];		 // 存储卡片类型
unsigned int rechargeAmount = 0; // 充值金额
unsigned int newFare = 0;		 // 新票价

int main(void)
{
	currentMode = NORMAL_MODE;
	// 硬件初始化
	MFRC522_Init();		  // 初始化RFID模块
	LCD_Init();			  // 初始化LCD显示模块
	SystemManager_Init(); // 初始化系统管理模块

	// 显示欢迎信息
	LCD_ShowString(1, 1, "Password:"); // 在LCD上显示密码输入提示
	MFRC522_Reset();				   // 重置RFID模块
	MFRC522_AntennaOff();			   // 关闭天线
	MFRC522_AntennaOn();			   // 打开天线

	while (1)
	{
		// 检查是否有卡靠近
		if (currentMode == NORMAL_MODE)
		{
			if (MFRC522_Request(PICC_REQIDL, tagType) == MI_OK && MFRC522_Anticoll(cardUID) == MI_OK)
			{
				ProcessPayment(cardUID);				// 处理支付逻辑
				LCD_ShowString(1, 1, "Normal Mode         "); // 清除之前的显示内容
			}
		}

		KeyNum = MatrixKey(); // 获取按键输入
		if (KeyNum)
		{
			if (KeyNum <= 10) // 数字键输入
			{
				if (currentMode == NORMAL_MODE) // 正常模式下处理密码输入
				{
					if (Count < 4) // 密码长度限制为4位
					{
						Password *= 10;			 // 将当前密码左移一位
						Password += KeyNum % 10; // 添加新按下的数字
						Count++;				 // 计数器加1
						LCD_ShowString(2, 1, "              ");
						Delay(100);
						LCD_ShowNum(2, 1, Password, 4); // 在LCD上显示当前密码
					}
				}
				else if (currentMode == ADMIN_MODE) // 管理员模式下处理充值金额输入
				{
					if (rechargeAmount <= 9999) // 限制最大充值金额为9999
					{
						rechargeAmount *= 10;		   // 将当前充值金额左移一位
						rechargeAmount += KeyNum % 10; // 添加新按下的数字
						LCD_ShowString(2, 1, "              ");
						Delay(100);
						LCD_ShowNum(2, 1, rechargeAmount, 4); // 在LCD上显示当前充值金额
					}
				}
			}
			else if (KeyNum == 11) // 确认键
			{
				if (currentMode == NORMAL_MODE) // 正常模式下验证管理员密码
				{
					if (VerifyAdminPassword(Password)) // 验证密码是否正确
					{
						LCD_ShowString(2, 1, "              ");
						Delay(100);
						EnterAdminMode(); // 进入管理员模式
					}
					else
					{
						LCD_ShowString(2, 1, "              ");
						Delay(100);
						LCD_ShowString(1, 14, "ERR"); // 显示错误信息
					}
					Password = 0; // 清空密码
					Count = 0;	  // 重置计数器
					LCD_ShowString(2, 1, "              ");
					Delay(100);
					LCD_ShowNum(2, 1, Password, 4); // 清空LCD上的密码显示
				}
				else if (currentMode == ADMIN_MODE) // 管理员模式下处理充值逻辑
				{
					if (MFRC522_Request(PICC_REQIDL, tagType) == MI_OK && MFRC522_Anticoll(cardUID) == MI_OK)
					{
						RechargeCard(cardUID, rechargeAmount); // 对卡片进行充值操作
					}
					rechargeAmount = 0; // 清空充值金额
				}
			}
			else if (KeyNum == 12) // 取消键
			{
				if (currentMode == NORMAL_MODE) // 正常模式下清空密码输入
				{
					Password = 0;					// 清空密码
					Count = 0;						// 重置计数器
					LCD_ShowNum(2, 1, Password, 4); // 清空LCD上的密码显示
				}
				else if (currentMode == ADMIN_MODE) // 管理员模式下退出管理员模式
				{
					ExitAdminMode();	// 退出管理员模式
					rechargeAmount = 0; // 清空充值金额
				}
			}
			else if (KeyNum == 13 && currentMode == ADMIN_MODE) // 设置票价
			{
				SetFare(rechargeAmount); // 设置新的票价
				rechargeAmount = 0;		 // 清空充值金额
			}
		}
	}
}