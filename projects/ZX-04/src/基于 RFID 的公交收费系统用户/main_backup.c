#include <REGX52.H>
#include "LCD1602.h"
#include "Delay.h"
#include "MFRC522.h"
#include <stdio.h>
#include "MatrixKey.h"
#include "SystemManager.h"

unsigned char KeyNum;
unsigned int Password, Count;
unsigned char cardUID[4]; // 存储卡UID
unsigned int rechargeAmount = 0;
unsigned int newFare = 0;

int main(void)
{
	// 硬件初始化
	MFRC522_Init();
	LCD_Init();
	SystemManager_Init();

	// 显示欢迎信息
	LCD_ShowString(1, 1, "Password:");

	while (1)
	{
		// 检查是否有卡
		if (MFRC522_Check(cardUID) == MI_OK)
		{
			// 处理支付
			ProcessPayment(cardUID);
			LCD_ShowString(1, 1, "Normal Mode   ");
		}

		// 获取按键值
		KeyNum = MatrixKey();
		if (KeyNum)
		{
			// 数字键输入
			if (KeyNum <= 10)
			{
				if (currentMode == NORMAL_MODE)
				{
					// 密码输入
					if (Count < 4)
					{
						Password *= 10;
						Password += KeyNum % 10;
						Count++;
						LCD_ShowNum(2, 1, Password, 4);
					}
				}
				else if (currentMode == ADMIN_MODE)
				{
					// 充值金额输入
					if (rechargeAmount < 10000) // 限制最大充值金额
					{
						rechargeAmount *= 10;
						rechargeAmount += KeyNum % 10;
						LCD_ShowNum(2, 1, rechargeAmount, 5);
					}
				}
			}
			// 确认键
			else if (KeyNum == 11)
			{
				if (currentMode == NORMAL_MODE)
				{
					if (VerifyAdminPassword(Password))
					{
						EnterAdminMode();
					}
					else
					{
						LCD_ShowString(1, 14, "ERR");
					}
					Password = 0;
					Count = 0;
					LCD_ShowNum(2, 1, Password, 4);
				}
				else if (currentMode == ADMIN_MODE)
				{
					// 处理充值
					if (MFRC522_Check(cardUID) == MI_OK)
					{
						RechargeCard(cardUID, rechargeAmount);
					}
					rechargeAmount = 0;
				}
			}
			// 取消键
			else if (KeyNum == 12)
			{
				if (currentMode == NORMAL_MODE)
				{
					Password = 0;
					Count = 0;
					LCD_ShowNum(2, 1, Password, 4);
				}
				else if (currentMode == ADMIN_MODE)
				{
					ExitAdminMode();
					rechargeAmount = 0;
				}
			}
			// 设置票价
			else if (KeyNum == 13 && currentMode == ADMIN_MODE)
			{
				SetFare(rechargeAmount);
				rechargeAmount = 0;
			}
		}
	}
}
