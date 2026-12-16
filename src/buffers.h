#ifndef CASTRACK_BUFFERS_H
#define CASTRACK_BUFFERS_H
#include <gint/display.h>
#include <gint/kmalloc.h>
#include <gint/dma.h>
#include <gint/defs/util.h>

static void *backing;
static uint16_t *first_vram;
static void setup_display(void) {
    /* Match gint's VRAM alignment, margins and uncached addressing. The
       optional second frame allows LCD DMA to overlap the next draw. */
    first_vram=gint_vram;
    backing=kmalloc(DWIDTH*DHEIGHT*2+96,"_ostk");
    if(!backing) return;
    uintptr_t base=((uintptr_t)backing+63)&~(uintptr_t)31;
    dsetvram(first_vram,(uint16_t*)((base&0x1fffffff)|0xa0000000));
}

/* CPU rasterization reads the backdrop for reflections, the brake lights
   and text. Use the cacheable P1 mapping of the same aligned framebuffer.
   gint retains the P2 mapping for LCD DMA and the buffer swap. */
static uint16_t *draw_buffer(void) {
    uintptr_t addr=(uintptr_t)gint_vram;
    if((addr&0xe000001fu)!=0xa0000000u) return gint_vram;
    return (uint16_t *)(addr-0x20000000u);
}

static void present_buffer(uint16_t *pixels) {
    if(pixels!=gint_vram) {
        _Static_assert((DWIDTH*DHEIGHT*2)%32==0,"complete SH4 cache lines");
        /* OCBP writes dirty data back and invalidates each 32-byte line.
           Finish all writes before DMA starts reading the buffer. */
        for(int i=0;i<DWIDTH*DHEIGHT;i+=16)
            __asm__ volatile("ocbp @%0"::"r"(pixels+i):"memory");
        synco();
    }
    dupdate();
}

static void stop_display(void) {
    dma_transfer_wait(0);
    if(backing) {
        dsetvram(first_vram,NULL);
        kfree(backing);
        backing=NULL;
    }
}
#endif
