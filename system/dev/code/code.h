#ifndef PEK_CODE_H
#define PEK_CODE_H
#include "../../desk/edit/edit.h"
#include <ctype.h>
#include <d2_build.h>

enum { OUTPUT=1, ERRORS, MATCHES, ASSEMBLY };
enum { FIND_PROJECT=0x120000, SAVE_ALL, PROJECT_C, PROJECT_WINDOW, PROJECT_LUA, PROJECT_ASM,
       OPEN_IMAGE, SHOW_OUTPUT, SHOW_ERRORS, SHOW_MATCHES, SET_TARGET };
enum { TREE=200, BOTTOM=300, RESULT=310, SUGGEST=330 };
enum { TREE_UP=100, TREE_REFRESH, TREE_HIDE, PICK_BINARY, SHOW_SOURCE, FOLLOW, BACK,
       GOTO_ENTRY, SHOW_CODE, SHOW_DATA, SHOW_HEX, SHOW_STRINGS, SHOW_INFO, FIND_FUNC, TO_SOURCE };
enum { KIND_TEXT, KIND_C, KIND_LUA, KIND_ASM, KIND_MAKE, KIND_D2 };
enum { STRING_COLOR=33, COMMENT_COLOR=35, KEYWORD_COLOR=46 };

static inline int ident(unsigned char c) { return isalnum(c) || c=='_'; }

static inline int literal(int color) {
    return color==STRING_COLOR || color==COMMENT_COLOR;
}

extern int width,height,side,menu,panel,panel_y,hide_tree;
extern char root[LINE],recipe[LINE],goal[LINE],binary[LINE];
extern unsigned char colors[D2_CALL_MAX+1];

int file_kind(const char *path);
int join(char *out,const char *folder,const char *name);
int in_project(const char *path);
void folder_of(char *out,const char *path);
void trim_label(char *out,int cap,const char *src,int cells);
void set_status(const char *format,...);
void tool(desk_view *v,int id,int x,int y,int w,const char *text,int selected);
void label(desk_view *v,int id,int x,int y,int w,const char *text,int color);
void draw_bar(desk_view *v,desk_scroll *bar);
int drag_bar(const desk_scroll *bar,desk_event *e,int *grip,int *first);
int open_file(const char *path);
void show_line(int line,int column,int bytes);
int save_all(int project);

const char *keywords(int lua);
void highlight(const char *text,unsigned char *out,int kind);
void bracket_colors(void);
void edit_command(int key,int shift);

void assembly_highlight(const char *text,unsigned char *out);
int assembly_assist(int mode,int *begin,void (*add)(const char *,int),char *tip);
int assembly_label(const char *name,int *line,int *column);
int assembly_definition(const char *text,const char *name,int *line,int *column);
int assembly_position(char *name);
void assembly_source(int pc,int count);

void project_root(const char *folder);
void project_sync(int force);
void project_pick(void);
void project_new(int kind);
void project_target(void);
void project_draw(desk_view *v,int budget);
int project_input(desk_event *e);
int project_content(const char *path);
int project_scan(int (*visit)(const char *,const char *,int));

void project_build(int run);
int build_failed(const char *target);
void project_search(int jump);
void panel_draw(desk_view *v);
int panel_input(desk_event *e);
void toggle_panel(int which);
void definition_back(void);
int find_definition(const char *word);
void current_function(char *name);

int sdk_location(const char *word,char *path,int *line);
void assist_update(void);
void assist_close(void);
void assist_draw(desk_view *v);
int assist_input(desk_event *e);
int assist_items(void);

int inspecting(void);
void inspect_build(void);
int inspect_open(const char *path,const char *symbol);
int inspect_show(void);
void inspect_close(void);
void inspect_input(desk_event *e);
void inspect_pick(void);
#endif
