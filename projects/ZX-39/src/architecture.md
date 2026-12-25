# BUCK 数字电源控制器 — 软件架构文档

## 1. 软件分层架构

```mermaid
graph TB
    subgraph 应用层["应用层 (Application Layer)"]
        MAIN["main.c<br/>初始化 + 主循环<br/>┈┈┈┈┈┈┈┈┈┈┈┈┈┈┈<br/>• 系统初始化编排<br/>• 状态监控打印<br/>• JSON 数据上报"]
    end

    subgraph 硬件控制层["硬件控制层 (Hardware Control Layer)"]
        subgraph 核心控制["核心控制模块"]
            CORE["core.c<br/>┈┈┈┈┈┈┈┈┈┈┈┈┈┈┈<br/>• 状态机调度<br/>• ADC 采样滤波<br/>• 故障保护判断<br/>• 参考电压缓升"]
            PID["pid.c<br/>┈┈┈┈┈┈┈┈┈┈┈┈┈┈┈<br/>• 增量式 PID<br/>  算法实现<br/>• 输出限幅"]
        end

        subgraph 功率外设["功率级外设驱动"]
            ADC_DRV["adc.c<br/>┈┈┈┈┈┈┈┈┈┈┈┈┈┈┈<br/>• ADC1+DMA<br/>  双通道连续采样<br/>• CH1=输出电压<br/>• CH4=输出电流"]
            PWM["pwm.c<br/>┈┈┈┈┈┈┈┈┈┈┈┈┈┈┈<br/>• TIM1 互补PWM<br/>  100kHz 输出<br/>• 死区时间 500ns<br/>• BUCK_SD 关断控制"]
            TIMER["timer.c<br/>┈┈┈┈┈┈┈┈┈┈┈┈┈┈┈<br/>• TIM3 10μs ISR<br/>  (ADC采样+PID)<br/>• TIM2 5ms ISR<br/>  (状态机+保护)"]
        end

        subgraph 通信外设["通信与传感器驱动"]
            SOFT_I2C["soft_i2c.c<br/>┈┈┈┈┈┈┈┈┈┈┈┈┈┈┈<br/>• 软件 I2C 主机<br/>  PB6=SCL, PB7=SDA<br/>• Start/Stop/Ack<br/>• ~250kHz 速率"]
            STUSB["stusb4710.c<br/>┈┈┈┈┈┈┈┈┈┈┈┈┈┈┈<br/>• USB PD 控制器<br/>  I2C 读写接口<br/>• PDO 配置/RDO 读取<br/>• 连接/故障状态查询"]
            DS18B20["ds18b20.c<br/>┈┈┈┈┈┈┈┈┈┈┈┈┈┈┈<br/>• 单总线温度传感器<br/>  PA0 = DQ<br/>• 12-bit 分辨率<br/>• 读取范围 -55~125°C"]
            ESP8266["esp8266.c<br/>┈┈┈┈┈┈┈┈┈┈┈┈┈┈┈<br/>• USART2 WiFi 模块<br/>  PA2=TX, PA3=RX<br/>• AT 指令集 + JSON<br/>• 环形缓冲区接收"]
        end
    end

    subgraph 系统层["系统服务层 (System Services)"]
        DELAY["delay.c<br/>SysTick 微秒/毫秒延时"]
        USART1["usart.c<br/>USART1 printf 调试输出"]
        SYS["sys.c<br/>位带操作 GPIO 宏<br/>PAout/PAin 等"]
    end

    subgraph 固件库["CMSIS + 标准外设库 (FWLib)"]
        CMSIS["core_cm3.c<br/>startup_stm32f10x_ld.s"]
        SPL["STM32F10x Standard<br/>Peripheral Library<br/>(ADC/TIM/GPIO/DMA/USART)"]
    end

    MAIN --> CORE
    MAIN --> ADC_DRV
    MAIN --> PWM
    MAIN --> TIMER
    MAIN --> SOFT_I2C
    MAIN --> STUSB
    MAIN --> DS18B20
    MAIN --> ESP8266
    MAIN -.-> USART1

    CORE --> PID
    CORE --> ADC_DRV
    CORE --> PWM

    STUSB --> SOFT_I2C

    DELAY --> CMSIS
    SYS --> CMSIS
    ADC_DRV --> SPL
    PWM --> SPL
    TIMER --> SPL
    ESP8266 --> SPL
    USART1 --> SPL

    style MAIN fill:#e74c3c,color:#fff
    style CORE fill:#e67e22,color:#fff
    style PID fill:#e67e22,color:#fff
    style ADC_DRV fill:#f39c12,color:#fff
    style PWM fill:#f39c12,color:#fff
    style TIMER fill:#f39c12,color:#fff
    style SOFT_I2C fill:#3498db,color:#fff
    style STUSB fill:#3498db,color:#fff
    style DS18B20 fill:#3498db,color:#fff
    style ESP8266 fill:#3498db,color:#fff
```

## 2. 系统状态机

```mermaid
stateDiagram-v2
    [*] --> Init : 上电复位

    state Init {
        [*] --> 参数初始化
        参数初始化 : Buck_ValInit()
        参数初始化 : • 关闭 PWM + TIM3
        参数初始化 : • 清除故障标志
        参数初始化 : • BuckMaxDuty = 50
        参数初始化 : • PID 参数复位
        参数初始化 --> Wait状态 : Buck_SMFlag = Wait
    }

    state Wait {
        [*] --> 校准电流偏移
        校准电流偏移 : Buck_StateMWait()
        校准电流偏移 : • PWM 保持关断
        校准电流偏移 : • 256 次 ADC 累加
        校准电流偏移 : • 计算 IoutOffset 均值
        校准电流偏移 --> 完成后等待 : cnt >= 256
        完成后等待 : 检查故障标志
        完成后等待 : Buck_ErrFlag == F_NOERR ?
        完成后等待 --> Rise状态 : 无故障,进入软启动
        完成后等待 --> 校准电流偏移 : 有故障,等待恢复
    }

    state Rise {
        [*] --> SSInit
        SSInit : Buck_StateMRise()
        SSInit : • 关闭 PWM + TIM3
        SSInit : • BuckMaxDuty = 50
        SSInit : • PID 参数复位
        SSInit --> SSWait : Buck_STState = SSWait

        SSWait : • 等待 100ms
        SSWait : • 计数器 Buck_Cnt++
        SSWait --> SSRun : cnt >= 20
        SSWait : Set_Start_Vout = Run_Vout / 2

        SSRun : • 使能 PWM (TIM1 CH1/CH1N)
        SSRun : • 使能 BUCK_SD
        SSRun : • 启动 TIM3 (10μs PID 调节)
        SSRun : • BuckMaxDuty 逐步递增
        SSRun : BuckMaxDuty += cnt*2
        SSRun --> Run状态 : BuckMaxDuty >= 670
    }

    Run : Buck_StateMRun()
    Run : • 恒压闭环运行
    Run : • TIM3 每 10μs 执行 PID
    Run : • TIM2 每 5ms 巡检故障
    Run : • VrefGet() 步进逼近目标电压

    state Run {
        [*] --> 恒压模式
        恒压模式 : 目标电压 = Buck_Set_Run_Vout
        恒压模式 : PID 维持输出电压恒定
        恒压模式 --> 恒压模式 : 持续运行
    }

    Err : Buck_StateMErr()
    Err : • 关闭 PWM + TIM3
    Err : • 关闭 BUCK_SD
    Err : • 等待 2 秒后尝试重试
    Err : • 最多重试 10 次

    Init --> Wait : 自动转换
    Wait --> Rise : 1s 校准完成
    Rise --> Run : 软启动完成
    Run --> Err : 短路/过流/过压
    Err --> Rise : 故障清除 (重试<10次)
    Err --> [*] : 故障锁死 (重试≥10次)

    note right of Rise
        软启动策略:
        1. 起始 Vref = 目标/2
        2. BuckMaxDuty: 50→670
           每一步递增 2*步数
        3. Vref 每 5ms 步进 0.4V
        4. PID 动态调节占空比
    end note

    note right of Run
        稳态运行:
        • 100kHz PWM 输出
        • 最小占空比 50/720 ≈ 6.9%
        • 最大占空比 670/720 ≈ 93%
        • PID: Kp=10 Ki=0.3 Kd=2
    end note
```

## 3. 中断驱动控制时序

```mermaid
sequenceDiagram
    participant TIM3 as TIM3 ISR<br/>(10μs / 100kHz)
    participant ADC as ADC1 + DMA
    participant PID as PID 控制器
    participant PWM as TIM1 PWM
    participant TIM2 as TIM2 ISR<br/>(5ms / 200Hz)
    participant CORE as 状态机
    participant VREF as 参考电压

    loop 每 10μs
        TIM3->>ADC: 读取 ADCConvertedValue[]
        ADC-->>TIM3: Vout_raw, Iout_raw
        TIM3->>TIM3: ADCSample() 滤波处理
        Note over TIM3: 去极值+IIR低通<br/>校准转换为 V/A
        TIM3->>PID: Buck_PID1_realize(Vref)
        Note over PID: u += Kp*Δe + Ki*e₀ + Kd*(e₀-2e₁+e₂)
        PID-->>TIM3: pid1.u (占空比)
        TIM3->>TIM3: 占空比限幅 (50~BuckMaxDuty)
        TIM3->>PWM: TIM_SetCompare1(pid1.u)
    end

    loop 每 5ms
        TIM2->>TIM2: 检查 PWM 使能状态
        alt PWM 关断中
            TIM2->>ADC: ADCSample() 采样
        end
        TIM2->>CORE: 故障检测
        Note over CORE: 短路: I>5A & V<3V<br/>过流: I>3A 持续50ms<br/>过压: V>32V 持续10ms
        alt 检测到故障
            CORE->>CORE: 设置故障标志位
            CORE->>PWM: 关闭 PWM 输出
            CORE->>CORE: 状态转 Err
        end
        TIM2->>CORE: Buck_StateM() 状态机推进
        TIM2->>VREF: VrefGet() 步进缓升
        Note over VREF: Vref += 0.4V/次<br/>逐渐逼近目标电压
    end
```

## 4. 数据流总览

```mermaid
flowchart LR
    subgraph 输入["传感器输入"]
        ADC1[ADC1_CH1<br/>PA1<br/>输出电压采样]
        ADC2[ADC1_CH4<br/>PA4<br/>输出电流采样]
        DS[DS18B20<br/>PA0<br/>温度传感器]
        CC[STUSB4710<br/>PB6/PB7 I2C<br/>CC 连接状态]
    end

    subgraph 控制["PID 闭环控制回路 (100kHz)"]
        FILTER[去极值+IIR滤波]
        PID_CALC[增量式 PID 计算]
        LIMIT[占空比限幅<br/>50~BuckMaxDuty]
    end

    subgraph 输出["功率输出"]
        TIM1[TIM1 CH1/CH1N<br/>PA8/PB13<br/>互补 PWM 100kHz]
        HALF_BRIDGE[IR2101 半桥驱动]
        BUCK_LC[BUCK LC 滤波]
        LOAD[负载]
    end

    subgraph 通信["数据上报"]
        ESP[ESP8266<br/>PA2/PA3 USART2<br/>WiFi AT 指令]
        UART[USART1<br/>PA9/PA10<br/>调试串口 printf]
        SERVER[远程服务器<br/>JSON 数据]
    end

    ADC1 --> FILTER
    ADC2 --> FILTER
    FILTER --> PID_CALC
    PID_CALC --> LIMIT
    LIMIT --> TIM1
    TIM1 --> HALF_BRIDGE
    HALF_BRIDGE --> BUCK_LC
    BUCK_LC --> LOAD
    BUCK_LC -.-> ADC1
    BUCK_LC -.-> ADC2

    DS --> MAIN[主循环<br/>500ms 周期]
    CC --> MAIN
    ADC1 -.-> MAIN
    ADC2 -.-> MAIN
    MAIN --> ESP
    ESP --> SERVER
    MAIN --> UART

    style FILTER fill:#e67e22,color:#fff
    style PID_CALC fill:#e67e22,color:#fff
    style LIMIT fill:#e67e22,color:#fff
    style MAIN fill:#e74c3c,color:#fff
```

## 5. 初始化流程时序

```mermaid
sequenceDiagram
    participant MCU as STM32F103C6
    participant BUCK as BUCK 功率级
    participant SENSOR as 外设传感器
    participant WiFi as ESP8266
    participant Server as 远程服务器

    MCU->>MCU: delay_init() + SystemInit()
    MCU->>MCU: NVIC 优先级分组
    MCU->>MCU: uart_init(9600) 调试串口
    Note over MCU: === 阶段1: 系统基础 ===

    MCU->>BUCK: BUCK_SDIO_Init() PB12 关断脚
    MCU->>BUCK: ADCx_InitConfig() ADC+DMA
    MCU->>BUCK: TIM1_PWM_Init() 100kHz PWM
    MCU->>BUCK: TIM2_Int_Init() 5ms 控制循环
    MCU->>BUCK: TIM3_Int_Init() 10μs PID 调节
    Note over MCU,BUCK: === 阶段2: 功率级初始化 ===

    MCU->>BUCK: 状态机自动从 Init → Wait
    Note over BUCK: Wait: 1s 校准电流偏移

    MCU->>SENSOR: DS18B20_Init() PA0 复位检测
    MCU->>SENSOR: STUSB4710_Init() I2C 检测
    MCU->>WiFi: ESP8266_Init() AT 测试
    Note over MCU,WiFi: === 阶段3: 外设初始化 ===

    BUCK->>BUCK: Wait → Rise (状态机)
    Note over BUCK: Rise: 软启动开始

    MCU->>WiFi: ESP8266_ConnectWiFi()
    WiFi->>WiFi: AT+CWJAP 连接热点
    MCU->>WiFi: ESP8266_ConnectServer()
    WiFi->>Server: AT+CIPSTART TCP 连接
    Note over MCU,Server: === 阶段4: 网络连接 ===

    BUCK->>BUCK: Rise → Run (软启动完成)
    Note over BUCK: Run: 恒压闭环运行

    loop 主循环
        MCU->>SENSOR: DS18B20_ReadTemp()
        MCU->>SENSOR: STUSB4710_GetConnectionStatus()
        MCU->>MCU: printf 打印状态
        MCU->>WiFi: ESP8266_SendData(JSON)
        WiFi->>Server: 上传电压/电流/温度/故障
    end
```

## 6. 故障保护判断逻辑

```mermaid
flowchart TD
    FAULT_CHECK[故障检测入口<br/>TIM2 ISR 每 5ms]

    FAULT_CHECK --> SHORT{短路检测<br/>Iout > 5A<br/>且 Vout < 3V ?}
    SHORT -->|是| SHORT_ACT[立即关断 PWM<br/>设置 F_SW_SHORT 标志<br/>状态转 Err]
    SHORT -->|否| OCP{过流检测<br/>Iout > 3A<br/>持续 50ms ?}
    OCP -->|是| OCP_ACT[立即关断 PWM<br/>设置 F_SW_IOUT_OCP 标志<br/>状态转 Err]
    OCP -->|否| OVP{过压检测<br/>Vout > 32V<br/>持续 10ms ?}
    OVP -->|是| OVP_ACT[立即关断 PWM<br/>设置 F_SW_VOUT_OVP 标志<br/>状态转 Err]
    OVP -->|否| SAFE[无故障<br/>正常运行]

    SHORT_ACT --> ERR_STATE
    OCP_ACT --> ERR_STATE
    OVP_ACT --> ERR_STATE

    ERR_STATE[Err 状态] --> WAIT_2S[等待 2 秒<br/>计数器 RSCnt++]
    WAIT_2S --> CHECK_RETRY{重试次数<br/>RSNum > 10 ?}
    CHECK_RETRY -->|是| LOCK[永久锁死<br/>保持 PWM 关断<br/>无法自动恢复]
    CHECK_RETRY -->|否| RETRY[RSNum++<br/>清除故障标志<br/>状态转 Rise<br/>重新软启动]

    style SHORT_ACT fill:#e74c3c,color:#fff
    style OCP_ACT fill:#e74c3c,color:#fff
    style OVP_ACT fill:#e74c3c,color:#fff
    style LOCK fill:#c0392b,color:#fff
    style SAFE fill:#27ae60,color:#fff
    style RETRY fill:#f39c12,color:#fff
```
