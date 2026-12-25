#ifndef __SYSTEMMANAGER_H__
#define __SYSTEMMANAGER_H__

#define ADMIN_PASSWORD 1234 // 管理员默认密码
#define DEFAULT_FARE 2      // 默认票价

// 系统状态枚举
typedef enum
{
    NORMAL_MODE, // 普通模式
    ADMIN_MODE   // 管理模式
} SystemMode;

// 初始化系统管理器
void SystemManager_Init(void);

// 运行系统主逻辑
void SystemManager_Run(void);

// 验证管理员密码
unsigned char VerifyAdminPassword(unsigned int password);

// 进入管理模式
void EnterAdminMode(void);

// 退出管理模式
void ExitAdminMode(void);

// 充值卡余额
void RechargeCard(unsigned char *cardUID, unsigned int amount);

// 设置票价
void SetFare(unsigned int newFare);

// 处理刷卡消费
void ProcessPayment(unsigned char *cardUID);

#endif