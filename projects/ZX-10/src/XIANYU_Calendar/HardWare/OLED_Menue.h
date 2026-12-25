#ifndef _menu_H_
#define _menu_H_
#include "main.h"
#include "tim.h"

extern struct tm *now;
extern char message[200];
extern uint8_t KeyNum;

// 倒计时事件结构体
typedef struct
{
    char *name;
    int duration; // in seconds
} CountdownEvent;

extern CountdownEvent events[];
extern int num_events;

int First_Page_Clock(void);
int Update_Page_Clock(void);
int Countdown_Page(void);
int Settings_Page(void);
void Edit_Event_Page(int event_index);

#endif /* INC_KK_RTC_H_ */
