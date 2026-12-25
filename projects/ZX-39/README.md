# ZX-39 STM32 同步 Buck 快充电源

> **完整演示视频、高清原理图、国内免梯子百度网盘直领 & 平价成品参考**：[点击进入泽芯官网 ZX-39 详情页](https://www.zexin-mcu-shop.cn/?from=github#project-39)

- **完整题目**：基于 STM32 的同步 Buck 数字快充电源系统
- **主控芯片**：`STM32 · 同步 Buck + USB-PD`（STM32 / 基础实验）
- **项目简介**：100kHz TIM1 互补 PWM（500ns 死区）驱动双 HY3410 同步 Buck，结合 STUSB4710A USB-PD 协议、10μs 增量 PID 闭环与过压/过流/短路三重保护。

## 核心功能

- 功率级采用双 HY3410 同步降压拓扑与 IR2110 半桥驱动，TIM1 输出 100kHz 互补 PWM 与 500ns 死区时间，占空比硬限幅 93%。
- ADC1+DMA 连续采集输出电压与电流，TIM3 每 10μs 运行增量式 PID 算法（Kp=10, Ki=0.3, Kd=2），启动阶段按 VrefGet 缓升参考电压防过冲。
- TIM2 每 5ms 驱动 Init/Wait/Rise/Run/Err 五态状态机，内置 32V 过压、3A 过流与 5A/<3V 短路三重软件保护，异常立即拉低 SD 关断。
- STUSB4710A 经软件 I2C 完成 Type-C CC 连接与故障监测，配合 DS18B20 测温与 ESP8266 每 5 秒定时上报 JSON 运行遥测。

## 主要硬件器件（BOM）

- STM32F103C8T6 核心主控芯片
- HY3410 双 N-MOS 同步 Buck 功率开关管
- IR2110STRPBF 高低边半桥驱动芯片与自举电路
- 100uH 功率电感、SR3100 肖特基与 3×220uF/35V 滤波电容
- LM358DR 输出电流放大与 30K/3.3K 电压分压采样
- STUSB4710AQTR USB-PD 协议芯片与 24P Type-C 接口
- STR2P3LLH6 三路 VBUS 开关管与泄放回路
- DS18B20 温度传感器与 ESP8266 Wi-Fi 无线模块

## 快速获取完整资料包（国内高速）

如遇 GitHub 下载慢，请直接打开官网项目页免费扫码领取百度网盘打包资料：
- 官网详情页：https://www.zexin-mcu-shop.cn/?from=github#project-39
- 技术交流 / 定制与成品咨询微信：`yeyu_zx8888`
