# ZX-35 GPS 定位与 PyQt5 上位机

> **完整演示视频、高清原理图、国内免梯子百度网盘直领 & 平价成品参考**：[点击进入泽芯官网 ZX-35 详情页](https://www.zexin-mcu-shop.cn/?from=github#project-35)

- **完整题目**：ATGM336H-5N + CH340 + PyQt5 卫星定位解析与回放系统
- **主控芯片**：`ATGM336H-5N · Python PyQt5`（仿真 / 基础实验）
- **B 站实拍演示**：[BV1ZpUFzTEVf](https://www.bilibili.com/video/BV1ZpUFzTEVf)
- **项目简介**：拆解卫星定位模组串口链路、NMEA 度分转十进制度、无效信号拦截与 PyQt5 离线回放。

## 核心功能

- 完整梳理 USB 5V 供电、ATGM336H-5N 模组、CH340 串口转换到 PC Python 后台线程的软硬件通信链路。
- 利用正则自动拆分粘连串口流中的独立 NMEA 语句，精准提取 GNGGA 时间、经纬度、半球、质量、卫星数和海拔。
- 实现 DDMM.MMMMM 度分格式转十进制度与 S/W 半球负号处理，并以 fix_status > 0 拦截无效定位防漂移。
- PyQt5 桌面看板分卡片实时展示各项参数，内置 JSON 持续保存与 1000ms 间隔历史回放线程便于离线测试。

## 主要硬件器件（BOM）

- ATGM336H-5N 北斗/GPS 双模定位模组
- CH340 USB 转串口模块
- USB 5V 直流供电链路
- Python pyserial 串口接收线程
- NMEA-0183 解析引擎（gps_parser.py）
- PyQt5 桌面监控看板（gps_gui.py）
- JSON 持续保存与 HistoryPlayer 离线回放

## 快速获取完整资料包（国内高速）

如遇 GitHub 下载慢，请直接打开官网项目页免费扫码领取百度网盘打包资料：
- 官网详情页：https://www.zexin-mcu-shop.cn/?from=github#project-35
- 技术交流 / 定制与成品咨询微信：`yeyu_zx8888`
