# ESP32-C3 云网关说明

这个目录提供给 `ESP32-C3 mini` 的云端网关代码，用来把 STM32 串口数据转成 MQTT 上报，同时把云端控制命令透传回 STM32。

## 功能

- WiFi 联网后向 STM32 发送 `WIFI=1`
- WiFi 断开时向 STM32 发送 `WIFI=0`
- 把 STM32 串口输出的一行 JSON 发布到 MQTT 遥测主题
- 订阅 MQTT 命令主题，并把收到的 JSON 原样转发给 STM32

## 默认串口连接

- `ESP32-C3 GPIO20` -> `STM32 PA2`
- `ESP32-C3 GPIO21` -> `STM32 PA3`
- 波特率 `115200`

如果你的 ESP32-C3 mini 接线不同，只需要修改 `ESP32C3_PoultryGateway.ino` 里的 `STM32_UART_RX_PIN / STM32_UART_TX_PIN`。

## 依赖库

- `WiFi`（Arduino ESP32 自带）
- `PubSubClient`

## 需要修改的配置

在烧录前，先改这几个参数：

- `WIFI_SSID`
- `WIFI_PASSWORD`
- `MQTT_HOST`
- `MQTT_PORT`
- `MQTT_CLIENT_ID`
- `MQTT_USERNAME`
- `MQTT_PASSWORD`
- `TOPIC_TELEMETRY`
- `TOPIC_COMMAND`
- `TOPIC_GATEWAY`

## STM32 上报示例

STM32 会发送一行 JSON，例如：

```json
{
  "device":"poultry_controller",
  "temperature":27.3,
  "humidity":61.0,
  "co2_ppm":1260,
  "nh3_ppm":8.4,
  "h2s_ppm":1.6,
  "water_level":70,
  "fan":0,
  "humidifier":1,
  "window":0,
  "mode":"auto",
  "alarm":"normal"
}
```

## 云端下发命令示例

向命令主题发布：

```json
{
  "mode":"manual",
  "fan":1,
  "humidifier":0,
  "window":1,
  "buzzer":1,
  "temp_high":31,
  "humi_low":58,
  "co2_high":1400,
  "nh3_high":15,
  "h2s_high":8,
  "water_low":25
}
```

STM32 收到后会立即更新工作模式、执行器状态和阈值。
