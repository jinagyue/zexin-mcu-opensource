#ifndef __GPS_H
#define __GPS_H

#include "main.h"
// 定义定位数据结构体
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <stdbool.h>  // 引入布尔类型支持

// 定义存储定位数据的结构体
typedef struct {
    bool valid;         // GPS有效性标志
    double latitude;    // 纬度（十进制）
    double longitude;   // 经度（十进制）
    double altitude;    // 高度（米）
    float speed;        // 速度（公里/小时）
    char date[7];       // 日期（ddmmyy）
    char time[11];      // 时间（hhmmss.sss）
    float course;       // 航向（度）
    int satellites;     // 使用卫星数量
} GPSData; 
extern GPSData gps;  // 确保GPSData类型已定义

int GPS_TEST(void);
void GPS_sensor(void);
void UART2_IDLECallBack(UART_HandleTypeDef *huart);
#endif
