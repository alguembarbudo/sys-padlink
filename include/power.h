#ifndef PADLINK_POWER_H
#define PADLINK_POWER_H
#include <stdbool.h>
bool power_init(void);
bool power_is_ready(void);
void power_process_event(void);
bool power_take_resume_request(void);
void power_prepare_resume(void);
void power_try_recover(void);
void power_drop_socket(void);
void power_exit(void);
#endif
