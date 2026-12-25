#include "JW01.h"
#include "string.h"
#include <stdint.h>


GasConcentration gasData;

/**
 * @brief 解析UART3接收缓冲区中的气体传感器数据
 * @param rxBuf  UART3接收缓冲区（需确保至少9字节有效数据）
 * @param result 输出参数：存储解析后的浓度结果
 */
void ParseGasSensorData(uint8_t *rxBuf, GasConcentration *result) {
    // 初始化校验结果为失败
    result->check = 0;

    // 1. 检查数据长度是否为9字节
    if (rxBuf[8]==NULL) {
        return;
    }
    
    // 2. 验证模块固定地址（0x2C, 0xE4）
    uint8_t targetAddr[2] = {0x2C, 0xE4};
    if (memcmp(rxBuf, targetAddr, 2) != 0) {
        return;
    }
    
    // 3. 计算校验和（前8字节之和）
    uint8_t checkSum = 0;
    for (uint8_t i = 0; i < 8; i++) {
        checkSum += rxBuf[i];
    }
    if (checkSum != rxBuf[8]) {
        return;
    }
    
    // 4. 解析各气体浓度
    // TVOC浓度：(高字节*256 + 低字节)
    result->tvoc = (rxBuf[2] * 256 + rxBuf[3]);
    // CH2O浓度：(高字节*256 + 低字节)
    result->ch2o = (rxBuf[4] * 256 + rxBuf[5]);
    // CO2浓度：(高字节*256 + 低字节)
    result->co2 = (rxBuf[6] * 256 + rxBuf[7]);
    
    // 校验成功
    result->check = 1;
}