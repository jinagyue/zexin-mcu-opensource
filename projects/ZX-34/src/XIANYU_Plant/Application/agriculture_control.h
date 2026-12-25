#ifndef AGRICULTURE_CONTROL_H
#define AGRICULTURE_CONTROL_H

#include "agriculture_data.h"

void agriculture_control_init(void);
void agriculture_control_process_keys(uint32_t now_ms);
void agriculture_control_apply_command(const agriculture_command_t *command, uint32_t now_ms);
void agriculture_control_update(uint32_t now_ms);
const char *agriculture_control_mode_text(agriculture_run_mode_t run_mode);
const char *agriculture_control_target_text(agriculture_manual_target_t target);
const char *agriculture_control_alarm_text(uint16_t alarm_flags);

#endif /* AGRICULTURE_CONTROL_H */
