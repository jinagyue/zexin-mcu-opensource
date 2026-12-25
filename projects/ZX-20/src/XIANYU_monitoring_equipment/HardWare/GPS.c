#include "GPS.h"
#include "Serial.h"
extern DMA_HandleTypeDef hdma_usart3_rx;
extern Uart_Tpye_t Uart3;
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <stdbool.h>
#include <ctype.h>
#include <math.h> // 添加数学函数库

/* 定义GPS数据结构体
 * 注意：time字段需要包含毫秒（hhmmss.sss格式）
 * date格式为ddmmyy（6字符）*/
GPSData gps = {
    .valid = false,
    .latitude = 0.0,
    .longitude = 0.0,
    .altitude = 0.0,
    .speed = 0.0f,
    .date = {'\0'},
    .time = {'\0'},
    .course = 0.0f,
    .satellites = 0};

// 前置声明（避免内部函数先用后定义导致编译告警/错误）
void parse_gngga(char *data, GPSData *gps);
void parse_gnrmc(char *data, GPSData *gps);

/* 度分格式转十进制
 * 参数：nmea_coord - 原始度分数值（DDMM.MMMMM格式）
 * 返回：十进制坐标（double）*/
double nmea_to_decimal(double nmea_coord)
{
    // 提取度数部分
    int degrees = (int)(nmea_coord / 100);
    // 提取分钟部分
    double minutes = nmea_coord - degrees * 100;
    // 转换公式：度 + 分/60
    return degrees + minutes / 60.0;
}

/* 就地处理单条NMEA语句
 * 参数：
 *   sentence - 以$开头的NMEA语句（可被strtok修改）
 *   gps - GPS数据结构体指针
 *   gga_seen/gga_valid/rmc_seen/rmc_valid - 语句有效性聚合状态 */
static void process_nmea_sentence(char *sentence, GPSData *gps,
                                  bool *gga_seen, bool *gga_valid,
                                  bool *rmc_seen, bool *rmc_valid)
{
    if (sentence == NULL || sentence[0] != '$')
        return;

    if (strstr(sentence, "$GNGGA") != NULL || strstr(sentence, "$GPGGA") != NULL)
    {
        parse_gngga(sentence, gps);
        *gga_seen = true;
        *gga_valid = gps->valid;
    }
    else if (strstr(sentence, "$GNRMC") != NULL || strstr(sentence, "$GPRMC") != NULL)
    {
        parse_gnrmc(sentence, gps);
        *rmc_seen = true;
        *rmc_valid = gps->valid;
    }
}

/* 解析GNGGA语句（主要定位信息）
 * 参数：
 *   data - 单条GGA语句（必须以$开头）
 *   gps - 要更新的数据结构指针 */
void parse_gngga(char *data, GPSData *gps)
{
    // 首次分割字符串
    char *token = strtok(data, ",");
    int field = 0;
    int fix_status = 0;

    while (token != NULL)
    {
        switch (field)
        {
        case 1: // UTC时间（hhmmss.sss）
            // 复制时间信息到GPS数据结构
            strncpy(gps->time, token, sizeof(gps->time) - 1);
            // 确保字符串终止
            gps->time[sizeof(gps->time) - 1] = '\0';
            break;
        case 2: // 纬度（DDMM.MMMMM）
            // 将度分格式的纬度转换为十进制
            gps->latitude = nmea_to_decimal(atof(token));
            break;
        case 3: // 纬度半球（N/S）
            // 如果是南纬，纬度值取负
            if (*token == 'S')
                gps->latitude *= -1;
            break;
        case 4: // 经度（DDDMM.MMMMM）
            // 将度分格式的经度转换为十进制
            gps->longitude = nmea_to_decimal(atof(token));
            break;
        case 5: // 经度半球（E/W）
            // 如果是西经，经度值取负
            if (*token == 'W')
                gps->longitude *= -1;
            break;
        case 6: // 定位状态（0=无效，1=GPS，2=差分）
            // 获取定位状态
            fix_status = atoi(token);
            // 有效性初步判断
            gps->valid = (fix_status > 0);
            break;
        case 7: // 使用卫星数量
            // 获取使用的卫星数量
            gps->satellites = atoi(token);
            break;
        case 9: // 海拔高度（可能有负值）
            // 获取海拔高度
            gps->altitude = atof(token);
            break;
        }
        // 继续分割字符串
        token = strtok(NULL, ",");
        field++;
    }
}

/* 解析GNRMC语句（推荐最小定位信息）
 * 参数：
 *   data - 单条RMC语句
 *   gps - 要更新的数据结构指针 */
void parse_gnrmc(char *data, GPSData *gps)
{
    // 首次分割字符串
    char *token = strtok(data, ",");
    int field = 0;
    char status = 'V';

    while (token != NULL)
    {
        switch (field)
        {
        case 1: // UTC时间（可能覆盖GGA时间）
            // 复制时间信息到GPS数据结构
            strncpy(gps->time, token, sizeof(gps->time) - 1);
            gps->time[sizeof(gps->time) - 1] = '\0';
            break;
        case 2: // 状态指示（A=有效，V=无效）
            // 获取状态指示
            status = *token;
            break;
        case 3: // 纬度（DDMM.MMMMM）
            // 只在有效时更新坐标
            if (status == 'A')
            {
                gps->latitude = nmea_to_decimal(atof(token));
            }
            break;
        case 4: // 纬度半球
            if (status == 'A' && *token == 'S')
            {
                // 如果是南纬，纬度值取负
                gps->latitude *= -1;
            }
            break;
        case 5: // 经度（DDDMM.MMMMM）
            if (status == 'A')
            {
                // 将度分格式的经度转换为十进制
                gps->longitude = nmea_to_decimal(atof(token));
            }
            break;
        case 6: // 经度半球
            if (status == 'A' && *token == 'W')
            {
                // 如果是西经，经度值取负
                gps->longitude *= -1;
            }
            break;
        case 7: // 地面速度（节）
            // 将速度从节转换为km/h
            gps->speed = atof(token) * 1.852;
            break;
        case 8: // 地面航向
            // 获取地面航向
            gps->course = atof(token);
            break;
        case 9: // UTC日期（ddmmyy）
            // 复制日期信息到GPS数据结构
            strncpy(gps->date, token, sizeof(gps->date) - 1);
            // 确保字符串终止
            gps->date[sizeof(gps->date) - 1] = '\0';
            break;
        }
        // 继续分割字符串
        token = strtok(NULL, ",");
        field++;
    }

    // RMC有效性：A=有效，V=无效
    gps->valid = (status == 'A');
}

/* 主解析函数（处理完整数据流）
 * 参数：
 *   nmea_str - 原始NMEA字符串（可能包含多条语句）
 *   gps - 要更新的数据结构指针 */
void parse_full_nmea(char *nmea_str, GPSData *gps)
{
    if (nmea_str == NULL || gps == NULL)
    {
        return;
    }

    bool gga_seen = false;
    bool rmc_seen = false;
    bool gga_valid = false;
    bool rmc_valid = false;

    // 零堆内存解析：按'$'边界就地切分
    char *start = nmea_str;
    while (*start)
    {
        while (*start && *start != '$')
        {
            start++;
        }

        if (*start == '\0')
        {
            break;
        }

        char *next = strchr(start + 1, '$');
        if (next != NULL)
        {
            char backup = *next;
            *next = '\0';
            process_nmea_sentence(start, gps, &gga_seen, &gga_valid, &rmc_seen, &rmc_valid);
            *next = backup;
            start = next;
        }
        else
        {
            process_nmea_sentence(start, gps, &gga_seen, &gga_valid, &rmc_seen, &rmc_valid);
            break;
        }
    }

    // 最终有效性合并：
    // 同时收到GGA和RMC -> 两者都有效才有效
    // 只收到一种语句 -> 该语句有效即可
    // 都没收到 -> 保持上次状态不变（避免DMA拆包导致闪烁）
    if (gga_seen && rmc_seen)
    {
        gps->valid = gga_valid && rmc_valid;
    }
    else if (gga_seen)
    {
        gps->valid = gga_valid;
    }
    else if (rmc_seen)
    {
        gps->valid = rmc_valid;
    }
}

/* 格式化输出GPS信息
 * 参数：gps - 要打印的数据结构指针 */
// 打印解析结果
void print_gps_data(GPSData *gps)
{
    char year_str[3], hour_str[3];
    strncpy(year_str, &gps->date[4], 2);
    year_str[2] = '\0'; // 确保字符串终止
    int year = atoi(year_str) + 2000;
    strncpy(hour_str, &gps->time[0], 2);
    hour_str[2] = '\0'; // 确保字符串终止
    int hour = atoi(hour_str) + 8;
    if (!gps->valid)
    {
        printf("[Status] No valid GPS signal\n");
        return;
    }

    printf("[Status] GPS signal valid\n");
    printf("Latitude: %.6lf\n", gps->latitude);
    printf("Longitude: %.6lf\n", gps->longitude);
    printf("Altitude: %.1f meters\n", gps->altitude);
    printf("Speed: %.1f km/h\n", gps->speed);
    printf("Date: %d/%.2s/%.2s\n", year, &gps->date[2], &gps->date[0]);
    printf("Time: %d:%.2s:%.2s\n", hour, &gps->time[2], &gps->time[4]);
    printf("Course: %.1f degrees\n", gps->course);
    printf("Satellites in use: %d\n", gps->satellites);
}

/* 测试用例 */
int GSP_test(void)
{
    // 初始化数据结构

    // 测试数据（模拟真实设备输出）
    char valid_gga[] = "$GNGGA,154124.000,3300.99262,N,11400.19035,E,1,06,5.0,17.9,M,-17.9,M,,*57"
                       "$GNGLL,3300.99262,N,11400.19035,E,154124.000,A,A*4C"
                       "$GNGSA,A,3,10,23,24,,,,,,,,,,7.0,5.0,4.9,1*38"
                       "$GNGSA,A,3,21,42,43,,,,,,,,,,7.0,5.0,4.9,4*39"
                       "$GPGSV,2,1,07,05,05,124,,10,36,319,21,12,,,04,15,32,063,,0*5D"
                       "$GPGSV,2,2,07,23,75,014,11,24,62,054,14,32,,,18,0*6A"
                       "$BDGSV,2,1,05,13,,,14,21,62,011,19,22,,,06,42,31,304,22,0*7F"
                       "$BDGSV,2,2,05,43,16,294,22,0*4E"
                       "$GNRMC,154124.000,A,3300.99262,N,11400.19035,E,5.12,168.02,030425,,,A,V*0A"
                       " $GNVTG,168.02,T,,M,5.12,N,9.48,K,A*2D"
                       "$GNZDA,154124.000,03,04,2025,00,00*4D"
                       "$GPTXT,01,01,01,ANTENNA OK*35"
                       "$GNGGA,154125.000,3300.99111,N,11400.19066,E,1,05,5.2,17.9,M,-17.9,M,,*56"
                       "$GNGLL,3300.99111,N,11400.19066,E,154125.000,A,A*4C"
                       "$GNGSA,A,3,10,23,24,,,,,,,,,,7.3,5.2,5.2,1*33"
                       " $GNGSA,A,3,21,43,,,,,,,,,,,7.3,5.2,5.2,4*34"
                       " $GPGSV,2,1,07,05,05,124,,10,36,319,21,12,,,04,15,32,063,,0*5D"
                       "$GPGSV,2,2,07,23,75,014,11,24,62,054,14,32,,,18,0*6A"
                       "$BDGSV,2,1,05,13,,,14,21,62,011,19,22,,,06,42,31,304,07,0*78"
                       "$BDGSV,2,2,05,43,16,294,20,0*4C"
                       "$GNRMC,154125.000,A,3300.99111,N,11400.19066,E,5.26,169.24,030425,,,A,V*08"
                       "$GNVTG,169.24,T,,M,5.26,N,9.73,K,A*27"
                       "$GNZDA,154125.000,03,04,2025,00,00*4C"
                       "$GPTXT,01,01,01,ANTENNA OK*35";

    // 执行解析并输出
    parse_full_nmea(valid_gga, &gps);
    print_gps_data(&gps);

    return 0;
}
void GPS_sensor(void)
{
    if (Uart3.RxBuf == NULL || Uart3.RxLen == 0)
    {
        gps.valid = false;
        gps.latitude = 0.0;
        gps.longitude = 0.0;
        return;
    }

    // DMA接收缓冲确保字符串结束符，避免解析越界
    if (Uart3.RxLen >= RX_MAXLEN_UART3)
    {
        Uart3.RxBuf[RX_MAXLEN_UART3 - 1] = '\0';
    }
    else
    {
        Uart3.RxBuf[Uart3.RxLen] = '\0';
    }

    parse_full_nmea((char *)Uart3.RxBuf, &gps);
    if (!gps.valid)
    {
        gps.latitude = 0.0;
        gps.longitude = 0.0;
    }
    // 高频场景避免大量串口打印导致阻塞，如需调试可手动打开
    // print_gps_data(&gps);
}
