/* Integration template: board_* are intentionally supplied by the future board port.
 * Compile this inside a Cube application only after implementing those functions. */
#include "foc_stm32.h"
extern foc_callbacks board_foc_callbacks(void);
extern void board_report_fault(void);
static foc_app* motor_app;
void application_motor_init(void) {
    foc_settings settings;
    foc_default_settings(&settings);
    /* Set actual motor, supply, shunt and amplifier parameters here. */
    foc_callbacks callbacks=board_foc_callbacks();
    motor_app=foc_create(1,&settings,&callbacks); /* 05_openloop_velocity */
    if(!motor_app) board_report_fault();
}
void application_motor_command(const char* line) {
    /* Main/task context, same owner as application_motor_tick. */
    (void)foc_command(motor_app,line);
}
void application_motor_tick(void) {
    /* Main/task context, scheduled every 1 ms. */
    if(foc_tick(motor_app)<0) board_report_fault();
}
void application_emergency_stop_isr(void) {
    foc_emergency_stop(motor_app);
}
