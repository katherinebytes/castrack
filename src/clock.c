#include "platform.h"
#include <string.h>

/* Only the three combined profiles change LCD scan timing. Bphi clocks
   both SDRAM and the display interface. CPL controls the panel itself. */
const ClockOption clocks[CLOCKS]={
    [CLOCK_NORMAL]   ={"NORMAL",   118, 59,1,  0,0},
    [CLOCK_HIGH]     ={"HIGH",     192, 96,5,  0,0},
    [CLOCK_VERY_HIGH]={"VERY HIGH",236, 59,4,  0,0},
    [CLOCK_TURBO]    ={"TURBO",    236,118,0,900,2},
    [CLOCK_MAX]      ={"MAX",      246,123,0,940,4},
    [CLOCK_EXTREME]  ={"EXTREME",  252,126,0,960,6},
    [CLOCK_ECO]      ={"ECO",       59, 29,2,  0,0}
};

enum { LCD_MIN_CPL=18, LCD_MAX_CPL=63, LCD_TIMING=0x010 };

int clock_target_cpl(int profile,int launch_cpl) {
    if(profile<0 || profile>=CLOCKS ||
       launch_cpl<LCD_MIN_CPL || launch_cpl>LCD_MAX_CPL) return 0;
    int target=launch_cpl-clocks[profile].lcd_steps;
    return target<LCD_MIN_CPL?LCD_MIN_CPL:target;
}

#ifdef __sh__
#include <gint/clock.h>
#include <gint/hardware.h>
#include <gint/dma.h>
#include <gint/drivers/r61524.h>
static int supported(void) {
    if(gint[HWCALC]!=HWCALC_FXCG50 || gint[HWMPU]!=HWMPU_SH7305) return 0;
    const uint32_t model=*(volatile const uint32_t*)0x80000300u;
    return model==0x38313041u || model==0x38313046u || model==0x38313141u;
}
static int panel_detect(void) {
    /* The second RDID1 read identifies the newer HX3298 variants. Their
       timing commands differ. Only operate on the original R61524. */
    dma_transfer_wait(0);
    r61524_get(0xda);
    return *(volatile const uint16_t *)0xb4000000u==0;
}
int clock_mhz(void) { return (clock_freq()->Iphi_f+500000)/1000000; }
int clock_bus_mhz(void) { return (clock_freq()->Bphi_f+500000)/1000000; }
#endif

#if defined(__sh__) || defined(CLOCK_TEST)
static struct cpg_overclock_setting original;
static int saved_cpl;

int clock_panel(void) {
    if(!supported() || !panel_detect()) return 0;
    int cpl=r61524_get(LCD_TIMING);
    if(cpl<LCD_MIN_CPL || cpl>LCD_MAX_CPL || cpl!=r61524_get(LCD_TIMING)) return 0;
    return cpl;
}

static int matches(const struct cpg_overclock_setting *wanted) {
    struct cpg_overclock_setting actual;
    cpg_get_overclock_setting(&actual);
    return !memcmp(&actual,wanted,sizeof(actual));
}

static int apply(int profile) {
    const ClockOption *option=&clocks[profile];
    cpg_get_overclock_setting(&original);
    if(option->preset) {
        clock_set_speed(option->preset);
        return clock_get_speed()==option->preset;
    }

    /* Access the panel only with DMA idle and the launch bus timings.
       Leave unreadable and already-fast panels alone. */
    int before=clock_panel(), after=clock_target_cpl(profile,before);
    if(after!=before) {
        saved_cpl=before;
        r61524_set(LCD_TIMING,after);
        if(r61524_get(LCD_TIMING)!=after) return 0;
    }

    /* CG50 only. PLL x32, CPU /2, SuperHyway and bus /4, peripheral /16.
       Use the gint fast-bus BCRs, retaining live CS5A setup/hold and wait
       counts. At 118-126 MHz allow 12 ROM waits and 9 SDRAM row cycles
       (Xtune CG50 tables, see README). No changes to CAS latency. */
    struct cpg_overclock_setting target=original;
    target.FLLFRQ=0x4000u+option->fll;
    target.FRQCR=0x1f001103;
    target.CS0BCR=0x24920400;
    target.CS2BCR=0x24923400;
    target.CS3BCR=0x24924400;
    target.CS0WCR=0x000004c0;
    target.CS3WCR=0x000024d3;
    cpg_set_overclock_setting(&target);
    return matches(&target) && clock_mhz()==option->cpu && clock_bus_mhz()==option->bus;
}

static int restore(void) {
    /* gint synchronizes DMA before the clock change and rescales timers.
       Never issue an LCD command on an unverified bus after a failure. */
    cpg_set_overclock_setting(&original);
    if(!matches(&original)) return 0;
    if(saved_cpl) {
        r61524_set(LCD_TIMING,saved_cpl);
        if(r61524_get(LCD_TIMING)!=saved_cpl) return 0;
        saved_cpl=0;
    }
    return 1;
}
#else
static int supported(void) { return 0; }
static int clock_get_speed(void) { return 1; }
static int apply(int profile) { (void)profile; return 0; }
static int restore(void) { return 1; }
int clock_panel(void) { return 0; }
int clock_mhz(void) { return 0; }
int clock_bus_mhz(void) { return 0; }
#endif

static int owned,failed;
ClockState clock_probe(void) {
    if(failed) return CLOCK_FAULT;
    if(!supported()) return CLOCK_LOCKED;
    return !owned && clock_get_speed()!=1 ? CLOCK_CHANGED : CLOCK_OK;
}

int clock_leave(void) {
    if(!owned) return 1;
    if(!restore()) { failed=1; return 0; }
    owned=0;
    return 1;
}

int clock_race(int profile) {
    if(profile<0 || profile>=CLOCKS) return 0;
    if(owned==profile) return !owned || !failed;
    if(!clock_leave()) return 0;
    if(profile==CLOCK_NORMAL) return 1;
    if(clock_probe()!=CLOCK_OK) return 0;
    owned=profile;
    if(apply(profile)) return 1;
    failed=1;
    clock_leave();
    return 0;
}
