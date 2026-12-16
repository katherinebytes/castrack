#ifndef CASTRACK_PLATFORM_H
#define CASTRACK_PLATFORM_H
#include <stdint.h>

enum { CLOCK_NORMAL, CLOCK_HIGH, CLOCK_VERY_HIGH, CLOCK_TURBO, CLOCK_MAX,
       CLOCK_EXTREME, CLOCK_ECO, CLOCKS };
typedef enum { CLOCK_OK, CLOCK_LOCKED, CLOCK_CHANGED, CLOCK_FAULT } ClockState;
typedef struct {
    const char *name;
    int cpu,bus;             /* Nominal MHz rounded to whole numbers */
    int preset,fll;          /* gint preset, or a CG50 FLL multiplier */
    int lcd_steps;           /* Reduction in clocks per line on R61524 */
} ClockOption;
extern const ClockOption clocks[CLOCKS];

ClockState clock_probe(void);
int clock_race(int profile);
int clock_leave(void);
int clock_mhz(void);
int clock_bus_mhz(void);
int clock_panel(void);
int clock_target_cpl(int profile,int launch_cpl);
uint16_t today(void);
#endif
