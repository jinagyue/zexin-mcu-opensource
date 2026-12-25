#include "SystemManager.h"
#include "LCD1602.h"
#include "MFRC522.h"
#include "MatrixKey.h"
#include "Delay.h"
#include "string.h"
SystemMode currentMode = NORMAL_MODE;
static unsigned int fare = DEFAULT_FARE;

// 卡数据存储结构
typedef struct
{
    unsigned char UID[4];
    unsigned int balance;
} CardData;

// 模拟卡数据库
static CardData cardDB[] = {
    {{0x12, 0x34, 0x56, 0x78}, 100}, // 示例卡
    {{0x00, 0x00, 0x00, 0x00}, 0}    // 终止标记
};

/**
 * @brief 初始化系统管理器
 *
 * 此函数用于初始化系统管理器，设置系统当前模式为正常模式，并设置票价为默认值。
 */
void SystemManager_Init(void)
{
    currentMode = NORMAL_MODE;
    fare = DEFAULT_FARE;
}

void SystemManager_Run(void)
{
    // 主逻辑将在main.c中调用
}

/**
 * @brief 验证管理员密码
 *
 * 检查传入的密码是否与预设的管理员密码相匹配。
 *
 * @param password 要验证的密码
 * @return 如果密码匹配，返回1；否则返回0
 */
unsigned char VerifyAdminPassword(unsigned int password)
{
    return (password == ADMIN_PASSWORD);
}

/**
 * @brief 进入管理员模式
 *
 * 将当前模式设置为管理员模式，并在LCD上显示“Admin Mode”字符串。
 *
 * @note 无返回值。
 */
void EnterAdminMode(void)
{
    currentMode = ADMIN_MODE;
    LCD_ShowString(1, 1, "Admin Mode          ");
}

/**
 * @brief 退出管理员模式
 *
 * 该函数将当前模式设置为普通模式，并在LCD上显示“Normal Mode”。
 */
void ExitAdminMode(void)
{
    currentMode = NORMAL_MODE;
    LCD_ShowString(1, 1, "Normal Mode           ");
}

/**
 * @brief 对充值卡进行充值或注册新卡
 *
 * 根据提供的卡片UID查找对应的卡片，如果找到则对卡片余额进行充值；
 * 如果未找到，则将该卡片注册为新卡，并设置初始余额。
 *
 * @param cardUID 卡片UID指针，长度为4个字节
 * @param amount 充值金额
 */
void RechargeCard(unsigned char *cardUID, unsigned int amount)
{
	int i = 0;
	unsigned char lastIndex ;
    // 查找卡片
    for (i = 0; i < sizeof(cardDB) / sizeof(CardData); i++)
    {
        for (i = 0; i < sizeof(cardDB) / sizeof(CardData); i++)
            for (i = 0; i < sizeof(cardDB) / sizeof(CardData); i++)
                if (memcmp(cardDB[i].UID, cardUID, 4) == 0)
                {
                    cardDB[i].balance += amount;
										LCD_ShowString(2, 1, "              ");
										Delay(100);
                    LCD_ShowString(1, 1, "Recharge OK!  ");
										LCD_ShowString(2, 1, "balance:   ");
                    LCD_ShowNum(2, 9, cardDB[i].balance, 4);
                    Delay(1000);
                    return;
                }
    }

    // 新卡注册
    lastIndex = sizeof(cardDB) / sizeof(CardData) - 2;
    memcpy(cardDB[lastIndex].UID, cardUID, 4);
    cardDB[lastIndex].balance = amount;
    LCD_ShowString(1, 1, "New Card      ");
		LCD_ShowString(2, 1, "amount:     ");
    LCD_ShowNum(2, 8, amount, 4);
    Delay(2000);
		
}

/**
 * @brief 设置新的票价
 *
 * 设置一个新的票价，并在LCD上显示新的票价。
 *
 * @param newFare 新的票价（单位：元）
 */
void SetFare(unsigned int newFare)
{
    fare = newFare;
    LCD_ShowString(1, 1, "New Fare Set  ");
		LCD_ShowString(2, 1, "fare:            ");
    LCD_ShowNum(2, 6, fare, 4);
    Delay(2000);
}

/**
 * @brief 处理支付
 *
 * 该函数用于处理支付操作，通过比对卡UID和余额判断支付是否成功，并更新余额显示。
 *
 * @param cardUID 卡UID指针，指向一个包含4个字节的卡UID
 */
void ProcessPayment(unsigned char *cardUID)
{
	int i =0;
    for ( i = 0; i < sizeof(cardDB) / sizeof(CardData); i++)
    {
        if (memcmp(cardDB[i].UID, cardUID, 4) == 0)
        {
            if (cardDB[i].balance >= fare)
            {
                cardDB[i].balance -= fare;
                LCD_ShowString(1, 1, "Payment OK    ");
								LCD_ShowString(2, 1, "balance:   ");
                LCD_ShowNum(2, 9, cardDB[i].balance, 4);
            }
            else
            {
                LCD_ShowString(1, 1, "Insufficient  ");
                LCD_ShowString(2, 1, "Balance!      ");
            }
            Delay(2000);
            return;
        }
    }

    LCD_ShowString(1, 1, "Card Not Found");
    Delay(2000);
}