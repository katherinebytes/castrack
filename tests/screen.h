#ifndef TEST_SCREEN_H
#define TEST_SCREEN_H
#include <stdlib.h>
#include <stdio.h>
#include "graphics.h"
static _Alignas(32) Ink framebuffer[W*H];
static void save_frame(const char *filename) {
    FILE *f=fopen(filename,"wb");
    if(!f) { perror(filename); exit(1); }
    fprintf(f,"P6\n%d %d\n255\n",W,H);
    for(int j=0;j<W*H;j++) {
        unsigned c=framebuffer[j];
        fputc((c>>11)*255/31,f);
        fputc(((c>>5)&63)*255/63,f);
        fputc((c&31)*255/31,f);
    }
    fclose(f);
}
#endif
