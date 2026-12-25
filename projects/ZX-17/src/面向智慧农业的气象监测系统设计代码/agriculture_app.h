#ifndef AGRICULTURE_APP_H                 /* 头文件宏保护 */
#define AGRICULTURE_APP_H

void agriculture_app_init(void);          /* 初始化业务层：按键、OLED、串口、传感器、4G 等 */
void agriculture_app_process(void);       /* 主循环调度函数，需要在 while(1) 中周期调用 */

#endif /* AGRICULTURE_APP_H */
