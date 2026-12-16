#include "game.h"
#include "buffers.h"
#include <gint/bfile.h>
#include <gint/cpu.h>
#include <gint/gint.h>
#include <gint/keyboard.h>
#include <gint/rtc.h>
#include <string.h>

static Game game;
static const uint16_t *const files[]={
    u"\\\\fls0\\CTIME0.DAT",u"\\\\fls0\\CTIME1.DAT"
};

/* On the CG50, BFile_Read can give a full-length result even past EOF.
   Ask for the actual file length first. These calls run in the OS world. */
static int os_read(int slot,void *buf,int limit) {
    int fd=BFile_Open(files[slot],BFile_ReadOnly);
    if(fd<0) return fd==BFile_EntryNotFound ? -1 : -2;
    int n=BFile_Size(fd);
    if(n<=0 || n>limit || BFile_Read(fd,buf,n,0)!=n) n=-2;
    if(BFile_Close(fd)<0) n=-2;
    return n;
}
static int os_write(int slot,void *buf,int n) {
    const uint16_t *name=files[slot];
    int fd=BFile_Open(name,BFile_ReadOnly);
    if(fd>=0) {
        /* Never delete an unrelated file or a newer format. */
        _Alignas(4) uint8_t magic[8];
        int size=BFile_Size(fd);
        int ours=size>=8 && size<=SAVE_BYTES && BFile_Read(fd,magic,8,0)==8
                    && !memcmp(magic,buf,8);
        if(BFile_Close(fd)<0 || !ours || BFile_Remove(name)<0) return 0;
    } else if(fd!=BFile_EntryNotFound) return 0;
    int size=n;
    if(BFile_Create(name,BFile_File,&size)<0) return 0;
    fd=BFile_Open(name,BFile_WriteOnly);
    if(fd<0) return 0;
    int bytes=BFile_Write(fd,buf,n);
    int closed=BFile_Close(fd);
    if(bytes!=n && closed>=0) BFile_Remove(name);
    return bytes==n && closed>=0;
}

int read_slot(int i,void *buf,int n) {
    return gint_world_switch(GINT_CALL(os_read,i,buf,n));
}
int write_slot(int i,const void *buf,int n) {
    return gint_world_switch(GINT_CALL(os_write,i,(void*)buf,n));
}
uint16_t today(void) {
    rtc_time_t t;
    rtc_get_time(&t);
    if(t.year<2000 || t.year>2127 || t.month<1 || t.month>12 ||
            t.month_day<1 || t.month_day>31) return 0;
    return ((t.year-2000)<<9)|(t.month<<5)|t.month_day;
}

static unsigned button(int key) {
    switch(key) {
    case KEY_LEFT:  return K_LEFT;
    case KEY_RIGHT: return K_RIGHT;
    case KEY_UP:    return K_UP;
    case KEY_OPTN:  return K_OPTN;
    case KEY_VARS:  return K_VARS;
    case KEY_DOWN:  return K_DOWN;
    case KEY_EXE:   return K_OK;
    case KEY_ALPHA: return K_ALPHA;
    case KEY_SHIFT: return K_SHIFT;
    case KEY_EXIT:  return K_BACK;
    case KEY_DEL:   return K_DEL;
    case KEY_MENU:  return K_MENU;
    case KEY_F1:    return K_F1;
    case KEY_F2:    return K_F2;
    case KEY_F3:    return K_F3;
    case KEY_F4:    return K_F4;
    case KEY_F5:    return K_F5;
    case KEY_F6:    return K_F6;
    default:        return 0;
    }
}
static unsigned controls(void) {
    return (keydown(KEY_LEFT)?K_LEFT:0) | (keydown(KEY_RIGHT)?K_RIGHT:0) |
           (keydown(KEY_UP)?K_UP:0) | (keydown(KEY_DOWN)?K_DOWN:0) |
           (keydown(KEY_ALPHA)?K_ALPHA:0) | (keydown(KEY_SHIFT)?K_SHIFT:0) |
           (keydown(KEY_VARS)?K_VARS:0) | (keydown(KEY_OPTN)?K_OPTN:0) | (keydown(KEY_EXE)?K_OK:0);
}

int main(void) {
    /* An actual calculator needs the gint restart hook to relaunch directly
       from the OS menu. The headless simulator has no native OS menu. */
    if(clock_probe()!=CLOCK_LOCKED) gint_setrestart(1);
    game_init(&game);
    setup_display();
    clearevents();
    unsigned previous=rtc_ticks(),sample=previous,frames=0;
    while(game.page!=QUIT) {
        unsigned pressed=0;
        for(;;) {
            key_event_t event=pollevent();
            if(event.type==KEYEV_NONE) break;
            if(event.type==KEYEV_DOWN) pressed|=button(event.key);
        }
        unsigned now=rtc_ticks();
        int ticks=elapsed(now,previous);
        if(!ticks && !pressed && !game.dirty_screen) { sleep(); continue; }
        previous=now;
        if(elapsed(now,sample)>=HZ) {
            game.fps=(frames*HZ+elapsed(now,sample)/2)/elapsed(now,sample);
            sample=now;
            frames=0;
        }
        Page from=game.page;
        game_tick(&game,ticks,controls(),pressed);
        if(game.page!=from) {
            previous=sample=rtc_ticks();
            game.fps=0;
            frames=0;
        }
        if(!game.dirty_screen || game.page==QUIT) continue;
        uint16_t *pixels=draw_buffer();
        bind_frame(pixels);
        game_draw(&game);
        present_buffer(pixels);
        game.dirty_screen=0;
        frames++;
    }
    stop_display();
    return 1;
}
