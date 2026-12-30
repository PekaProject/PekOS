#ifndef PEK_EDIT_H
#define PEK_EDIT_H
#define DESK_SHARED_INPUT editor_input
#include <desk_file.h>
#include <d2_document.h>

enum { LINE=256, PAGES=6, TAB_WIDTH=4, TAB=40, CLOSE_TAB=50, ADD_TAB=60 };
extern Document doc;
extern desk_canvas canvas;
extern char file[LINE],buffer[D2_CALL_MAX+1];
extern int active,page_count,anchor,tracking,error_line;
extern unsigned revision;
extern const char *status;

static inline int min(int a,int b) { return a<b?a:b; }
static inline int max(int a,int b) { return a>b?a:b; }
static inline int start(void) { return min(anchor,doc.caret); }
static inline int end(void) { return max(anchor,doc.caret); }
static inline void alert(const char *text) { desk_ask(DESK_ALERT,text,"",NULL); }

int show(void);
int handle(desk_event *e,const char *drop);
const char *suggestion(void);

int edit_run(void);
int decode_text(char *text,int size,int *bom_size,int *has_crlf);
int load(const char *name);
int open_page(const char *name);
int switch_page(int index);
int close_page(void);
int close_all(void);
int save(int ask);
int page_room(void);
int page_dirty(int index);
const char *page_name(int index,char *name);
const char *page_path(int index);
const char *page_text(int index,int *length);
int tab_key(const desk_event *e);
int word_at(int pos);
int change(int a,int b,const char *src,int bytes);
void replace(const char *src,int bytes);
int move_cursor(int k,int ctrl,int shift);
void edit_key(int k);
int edit_gutter(void);
void edit_area(int x,int y,int w,int h,int code);
void edit_view(const unsigned char *colors);
void edit_pointer(desk_event *e);
void scroll(void);
#endif
