/**
  ******************************************************************************
  * @file    stusb4710.h
  * @brief   STUSB4710 USB PD 控制器 I2C 驱动头文件
  * @note    器件地址 0x28 (7-bit, ADDR0=GND) 或 0x29 (7-bit, ADDR0=HIGH)
  *          通信接口: 软件模拟 I2C (Bit-banging)
  ******************************************************************************
  */

#ifndef __STUSB4710_H
#define __STUSB4710_H

#include "sys.h"
#include "soft_i2c.h"

/* ======================== I2C 器件地址 ======================== */
/*
 * STUSB4710 的 7-bit I2C 地址前缀固定为 0101 00x
 * bit0 由 ADDR0 引脚决定: ADDR0=GND → 0x28, ADDR0=HIGH → 0x29
 * 通过左移 1 位生成 8-bit 写地址 (bit0=0) 和读地址 (bit0=1)
 */
#define STUSB4710_ADDR_7BIT    0x28
#define STUSB4710_ADDR_WRITE   ((STUSB4710_ADDR_7BIT) << 1)      /* 0x50 */
#define STUSB4710_ADDR_READ    ((STUSB4710_ADDR_7BIT) << 1 | 1)  /* 0x51 */

/* ======================== 寄存器地址映射 (Register Map) ======================== */

/* --- 状态与控制寄存器 --- */

/* 0x0B : ALERT_STATUS — 告警状态 (RC: 读后自动清除) */
#define STUSB4710_REG_ALERT_STATUS              0x0B
#define ALERT_STATUS_MASK_POR                   (1 << 0)   /* 上电复位完成 */
#define ALERT_STATUS_MASK_HW_FAULT              (1 << 1)   /* 硬件故障告警 */
#define ALERT_STATUS_MASK_CC_FAULT              (1 << 2)   /* CC 线路故障 */
#define ALERT_STATUS_MASK_VBUS_FAULT            (1 << 3)   /* VBUS 故障 */
#define ALERT_STATUS_MASK_MONITORING_FAULT      (1 << 4)   /* 监控故障 */

/* 0x0C : ALERT_STATUS_MASK_CTRL — 告警屏蔽控制 (R/W) */
#define STUSB4710_REG_ALERT_STATUS_MASK_CTRL    0x0C
#define ALERT_MASK_CTRL_POR_DIS                 (1 << 0)   /* 屏蔽 POR 告警 */
#define ALERT_MASK_CTRL_HW_FAULT_DIS            (1 << 1)   /* 屏蔽硬件故障告警 */
#define ALERT_MASK_CTRL_CC_FAULT_DIS            (1 << 2)   /* 屏蔽 CC 线路故障告警 */
#define ALERT_MASK_CTRL_VBUS_FAULT_DIS          (1 << 3)   /* 屏蔽 VBUS 故障告警 */
#define ALERT_MASK_CTRL_MONITORING_FAULT_DIS    (1 << 4)   /* 屏蔽监控故障告警 */
#define ALERT_MASK_CTRL_SRC_ACTIVITY_DIS        (1 << 7)   /* 屏蔽源活动状态 */

/* 0x0D : CC_CONNECTION_STATUS_TRANS — CC 连接状态 (RC) */
#define STUSB4710_REG_CC_CONNECTION_STATUS_TRANS 0x0D

/* 0x0E : CC_CONNECTION_STATUS — CC 连接状态 (RO) */
#define STUSB4710_REG_CC_CONNECTION_STATUS      0x0E
/* --- bit 定义 --- */
#define CC_STATE_ATTACH         (1 << 0)    /* Attach 检测完成 */
#define CC_STATE_ORIENTATION    (1 << 1)    /* 线缆方向: 0=CC1, 1=CC2 */
#define CC_STATE_POWER_MODE_SHIFT  (2)      /* 供电模式位偏移 */
#define CC_STATE_POWER_MODE_MASK (0x03 << CC_STATE_POWER_MODE_SHIFT)
#define CC_POWER_MODE_DEFAULT   (0x00)      /* 默认 USB */
#define CC_POWER_MODE_1_5A      (0x01)      /* 1.5A @ 5V */
#define CC_POWER_MODE_3_0A      (0x02)      /* 3.0A @ 5V */
#define CC_POWER_MODE_PD        (0x03)      /* USB PD 供电 */
#define CC_STATE_ACTIVE         (1 << 4)    /* 活动连接 */
#define CC_STATE_VBUS_READY     (1 << 5)    /* VBUS 已准备就绪 */

/* 0x0F : MONITORING_STATUS_TRANS — VBUS 监控状态 (RC) */
#define STUSB4710_REG_MONITORING_STATUS_TRANS 0x0F

/* 0x10 : MONITORING_STATUS — VBUS 电压监控状态 (RO) */
#define STUSB4710_REG_MONITORING_STATUS       0x10
#define MONITOR_VBUS_DISCHG_FAULT   (1 << 0)    /* VBUS 放电故障 */
#define MONITOR_VBUS_OVP_FAULT      (1 << 1)    /* VBUS 过压故障 */
#define MONITOR_VBUS_UVP_FAULT      (1 << 2)    /* VBUS 欠压故障 */
#define MONITOR_VBUS_VALID          (1 << 3)    /* VBUS 有效 (在有效范围) */
#define MONITOR_VBUS_VSAFE0V        (1 << 4)    /* VBUS 安全 0V */

/* 0x12 : HW_FAULT_STATUS_TRANS — 硬件故障传输状态 (RC) */
#define STUSB4710_REG_HW_FAULT_STATUS_TRANS    0x12

/* 0x13 : HW_FAULT_STATUS — 硬件故障状态 (RO) */
#define STUSB4710_REG_HW_FAULT_STATUS          0x13
#define HW_FAULT_OVERVOLT       (1 << 0)    /* 过压故障 */
#define HW_FAULT_UNDERVOLT      (1 << 1)    /* 欠压故障 */
#define HW_FAULT_OVERTEMP       (1 << 2)    /* 过温故障 */
#define HW_FAULT_CC_SHORT       (1 << 3)    /* CC 线路短路 */
#define HW_FAULT_VBUS_SHORT     (1 << 4)    /* VBUS 对地短路 */
#define HW_FAULT_VBUS_DISCHG    (1 << 5)    /* VBUS 放电故障 */

/* 0x18 : CC_CAPABILITY_CTRL — CC 能力控制 (R/W) */
#define STUSB4710_REG_CC_CAPABILITY_CTRL       0x18

/* 0x23 : RESET_CTRL — 软件复位控制 (R/W) */
#define STUSB4710_REG_RESET_CTRL               0x23
#define RESET_CTRL_SW_RESET         (1 << 0)    /* 软件复位位 */
#define RESET_CTRL_TCPC_RESET       (1 << 1)    /* TCPC 复位位 */
#define RESET_CTRL_PD_RESET         (1 << 2)    /* PD 协议复位位 */

/* 0x25 : VBUS_DISCHARGE_TIME_CTRL — VBUS 放电时间控制 (R/W) */
#define STUSB4710_REG_VBUS_DISCHARGE_TIME_CTRL 0x25

/* 0x26 : VBUS_DISCHARGE_CTRL — VBUS 放电控制 (R/W) */
#define STUSB4710_REG_VBUS_DISCHARGE_CTRL      0x26

/* 0x27 : VBUS_ENABLE_STATUS — VBUS 电源路径激活状态 (RO) */
#define STUSB4710_REG_VBUS_ENABLE_STATUS       0x27
#define VBUS_ENABLE_POWER_PATH      (1 << 0)    /* VBUS 电源路径已使能 */
#define VBUS_ENABLE_DISCHG_PATH     (1 << 1)    /* VBUS 放电路径已使能 */

/* 0x2E : VBUS_MONITORING_CTRL — VBUS 监控控制 (R/W) */
#define STUSB4710_REG_VBUS_MONITORING_CTRL     0x2E

/* --- PDO (Power Data Object) 寄存器 --- */
/* 每个 PDO 占用 4 个连续字节 (小端序) */

/* 0x71 : SRC_PDO1 (R/W) — PDO1 能力配置 (4 字节) */
#define STUSB4710_REG_SRC_PDO1                 0x71

/* 0x75 : SRC_PDO2 (R/W) — PDO2 能力配置 (4 字节) */
#define STUSB4710_REG_SRC_PDO2                 0x75

/* 0x79 : SRC_PDO3 (R/W) — PDO3 能力配置 (4 字节) */
#define STUSB4710_REG_SRC_PDO3                 0x79

/* 0x7D : SRC_PDO4 (R/W) — PDO4 能力配置 (4 字节) */
#define STUSB4710_REG_SRC_PDO4                 0x7D

/* 0x81 : SRC_PDO5 (R/W) — PDO5 能力配置 (4 字节) */
#define STUSB4710_REG_SRC_PDO5                 0x81

/* 0x91 : SRC_RDO (RO) — PDO 请求状态 (4 字节) */
#define STUSB4710_REG_SRC_RDO                  0x91

/* --- PDO 类型定义 (用于构建 PDO 数据) --- */
#define PDO_TYPE_FIXED          0x00    /* 固定电压供电 */
#define PDO_TYPE_BATTERY        0x01    /* 电池供电 */
#define PDO_TYPE_VARIABLE       0x02    /* 可调电压供电 */
#define PDO_TYPE_APDO           0x03    /* 增强型可调供电 (PPS) */

/* 构建固定电压 PDO (Fixed Supply PDO) 的宏 */
/*
 * voltage: 电压值 (单位: 50mV), 如 5V → 5*20=100
 * current: 电流值 (单位: 10mA), 如 3A → 3*100=300
 */
#define PDO_FIXED_BUILD(voltage_50mv, current_10ma)  \
    (((uint32_t)PDO_TYPE_FIXED << 30)  |              \
     ((uint32_t)(voltage_50mv) << 10) |              \
     ((uint32_t)(current_10ma) << 0))

/* ======================== API 函数声明 ======================== */

/* --- 底层 I2C 读写接口 --- */
uint8_t STUSB4710_WriteReg(uint8_t regAddr, uint8_t data);
uint8_t STUSB4710_ReadReg(uint8_t regAddr, uint8_t *data);
uint8_t STUSB4710_WriteMultiReg(uint8_t startRegAddr, uint8_t *data, uint8_t len);
uint8_t STUSB4710_ReadMultiReg(uint8_t startRegAddr, uint8_t *data, uint8_t len);

/* --- 应用层接口 --- */
void STUSB4710_Init(void);
void STUSB4710_SoftwareReset(void);
uint8_t STUSB4710_GetConnectionStatus(void);
uint8_t STUSB4710_GetHardwareFaultStatus(void);
void STUSB4710_SetPDO(uint8_t pdo_index, uint32_t pdo_data);
uint32_t STUSB4710_GetRequestedPDO(void);

#endif /* __STUSB4710_H */
