#ifndef FOC_STM32_H
#define FOC_STM32_H
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
typedef struct foc_app foc_app;
/* Return nonzero on success. All I/O except gate/critical executes in task context.
 * critical_enter returns the previous IRQ mask; exit restores it, never blindly enables IRQs.
 * gate_write must be ISR-safe. No blocking HAL/RTOS call is allowed in these three callbacks. */
typedef struct {
    void *context;
    int (*initialize)(void*,unsigned axes,int encoder,int current);
    int (*pwm)(void*,unsigned axis,const float duty[3]);
    int (*encoder)(void*,unsigned axis,float *radians,int check_magnet);
    int (*current_volts)(void*,unsigned axis,float volts[2]);
    uint64_t (*time_us)(void*);
    void (*sleep_us)(void*,uint32_t);
    void (*gate_write)(void*,int enabled);
    uint32_t (*critical_enter)(void*);
    void (*critical_exit)(void*,uint32_t previous_mask);
} foc_callbacks;
typedef struct {
    float bus_voltage,voltage_limit,alignment_voltage,current_limit,velocity_limit;
    float shunt_ohms,amplifier_gain,current_p,current_i,velocity_p,velocity_i,position_p;
    int pole_pairs[2];
    uint32_t openloop_timeout_ms,max_step_gap_us;
} foc_settings;
void foc_default_settings(foc_settings*);
unsigned foc_example_count(void);
const char* foc_example_name(unsigned index);
/* Create/initialize/calibrate/command/tick/destroy are single control-context operations.
 * One live app per process; allocation occurs only during create. Boot leaves gate disabled. */
foc_app* foc_create(unsigned example_index,const foc_settings*,const foc_callbacks*);
void foc_destroy(foc_app*);
const char* foc_command(foc_app*,const char* line);
int foc_tick(foc_app*); /* 0 ready, 1 running, -1 fault. Call every 1 ms. */
int foc_state(const foc_app*);
/* Sole ISR-safe entry point, after create and before destroy. Cancels pending start. */
void foc_emergency_stop(foc_app*);
#ifdef __cplusplus
}
#endif
#endif
