/**
 * @file config_types.h
 * @brief 定义持久化设置在内存中的字段和单位。
 * @details 照度为勒克斯，延时为秒，模拟开关为零或一。
 * @note 参数按字段编码后再写入 Flash。
 */
#ifndef CONFIG_TYPES_H
#define CONFIG_TYPES_H
#include <stdint.h>
typedef struct {
    uint16_t lux, delay;
    uint8_t simulated;
} Config;
#endif
