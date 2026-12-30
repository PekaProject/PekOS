#ifndef PEKOS_SYSTEM_H
#define PEKOS_SYSTEM_H

#include <d2_os.h>
#include <d2_video.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "fs.h"

enum { A, C, SHARED_S, SHARED_T, DATA_D, VOLUMES=D2_DRIVES, LINE=256, ROWS=25, COLS=80 };
static inline int shared_drive(int drive) { return drive==SHARED_S || drive==SHARED_T; }
enum { BLACK, BLUE, GREEN, CYAN, RED, MAGENTA, BROWN, PAPER,
       GRAY, ICE, MINT, SKY, PINK, LILAC, YELLOW, WHITE };
#define ATTR(fg,bg) ((fg)|((bg)<<4))
typedef struct {
    Volume *v;
    int dir;
    const char *path;
} Location;

typedef struct {
    int drive, dirs[VOLUMES];
    unsigned generation[VOLUMES];
} WorkingDir;

extern Volume volumes[VOLUMES];
extern WorkingDir initial;
extern int boot_drive;

const char *problem(int error);
int refresh(int drive);
int locate(WorkingDir *wd, const char *name, Location *out);
int lookup_path(WorkingDir *wd, const char *name, Location *out);
int discover(int drive,d2_device *d);
int reformat(int drive,unsigned generation);
int write_image(int file,unsigned generation);
int run_init(void);
int save_settings(Volume *v,const char *path,const void *data,unsigned bytes,unsigned flags);
void wifi_init(void);
unsigned wifi_poll(void);
int wifi_command(d2_mailbox *mail,unsigned *reply);
int import_app_image(Volume *src,const d2_call *request,const void *data);
int save_sources(const d2_call *request,const void *data);
int transfer(const d2_call *request,const void *data,Volume *image);
int directory_tree(Volume *v,int root,const d2_call *request,d2_tree *tree);
int copy_batch(const d2_call *request,const void *data,int owner);
void cancel_copy(int owner);
int in_use(Volume *v,int id,int writing);
int scheduler(void);
unsigned free_memory(void);

int utf8_get(const char **src);
int utf8_put(char *dst, unsigned ch);
static inline int text_lower(int ch) {
    if ((ch>='A' && ch<='Z') || (ch>=0x410 && ch<=0x42f)) return ch+32;
    return ch==0x401?0x451:ch;
}

static inline int text_contains(const char *text,const char *pattern) {
    if (!*pattern) return 1;
    while (*text) {
        const char *a=text,*b=pattern;
        while (*a && text_lower(utf8_get(&a))==text_lower(utf8_get(&b))) {
            if (!*b) return 1;
        }
        utf8_get(&text);
    }
    return 0;
}

int local_glyph(unsigned ch);
const d2_glyph *lookup_glyph(unsigned ch,int *width);
int cell_width(unsigned ch);
int cell_offset(const char *text,int columns);
unsigned cells_in(const char *src);
void console_init(void);
void clear(int attr);
void at(int x, int y, const char *str, int attr);
void area(int x, int y, int width, int height, int ch, int attr);
void banner(int bg, const char *title);
void output(const char *s, int color);
void print(const char *fmt, ...);
void status(int error);
void present(int x, int y);
void reset_input(void);
void tty_write(const char *s, unsigned size);
int key(void);
int edit_line(const char *prefix,char *line,int cursor,int power);
int prompt(const char *prefix, char *line, int history);
int prompt_bar(const char *prefix,char *line);

#endif
