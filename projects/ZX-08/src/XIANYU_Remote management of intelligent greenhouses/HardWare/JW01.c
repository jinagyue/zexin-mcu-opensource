#include "JW01.h"
#include "string.h"
#include <stdint.h>


GasConcentration gasData;

/**
 * @brief 解析UART3接收缓冲区中的气体传感器数据
 * @param rxBuf  UART3接收缓冲区
 * @param len    有效数据长度
 * @param result 输出参数：存储解析后的浓度结果
 */
void ParseGasSensorData(const uint8_t *rxBuf, uint16_t len, GasConcentration *result) {
    uint16_t offset;

    if (result == NULL) {
        return;
    }

    // 初始化校验结果为失败
    result->check = 0;

    if (rxBuf == NULL || len < 9U) {
        return;
    }

    // 在接收缓冲区中查找合法的数据帧
    for (offset = 0U; offset <= (uint16_t)(len - 9U); offset++) {
        const uint8_t *frame = &rxBuf[offset];
        uint8_t checkSum = 0;
        uint8_t i;

        // 模块固定帧头
        if (frame[0] != 0x2C || frame[1] != 0xE4) {
            continue;
        }

        for (i = 0; i < 8U; i++) {
            checkSum += frame[i];
        }

        if (checkSum != frame[8]) {
            continue;
        }

        result->tvoc = (frame[2] * 256U + frame[3]);
        result->ch2o = (frame[4] * 256U + frame[5]);
        result->co2 = (frame[6] * 256U + frame[7]);
        result->check = 1;
        return;
    }
}
