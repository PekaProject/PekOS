#include "code.h"
#include "image.h"
#include <unistd.h>

enum { LINKS=32, STRINGS=2048, OVERVIEW=11 };
/* Function IDs and instruction numbers start at one, rows at zero. */
typedef struct { int id,mode,row,top,byte; } Place;
typedef struct { unsigned start,bytes; } String;
static Image *image;
static Place here,links[LINKS];
static String strings[STRINGS];
static int depth,found,part,rail,first,slots,rows,stride,grip,thumb;
static char path[LINE],query[LINE];
static const char *notice;
static desk_scroll list,page;

int inspecting(void) { return image!=NULL; }

void inspect_close(void) {
    image_close(image);
    image=NULL;
}

static int length(void) {
    if (here.mode==SHOW_CODE) return image->functions[here.id].count;
    if (here.mode==SHOW_STRINGS) return found;
    if (here.mode==SHOW_INFO) return OVERVIEW;
    unsigned n=here.mode==SHOW_HEX?image->size:image->data;
    return (n+stride-1)/stride;
}

static void reveal(void) {
    here.row=max(0,min(here.row,length()-1));
    if (here.mode==SHOW_HEX || here.mode==SHOW_DATA) {
        int size=here.mode==SHOW_HEX?image->size:image->data;
        here.byte=max(0,min(here.byte,size-here.row*stride-1));
    }
    if (here.row<here.top || here.row>=here.top+rows) here.top=here.row-rows/3;
    here.top=max(0,min(here.top,length()-rows));
    if (here.id<=first || here.id>first+slots) first=here.id-1-slots/3;
}

static void push(void) {
    if (depth==LINKS) {
        depth--;
        memmove(links,links+1,depth*sizeof(Place));
    }
    links[depth++]=here;
}

static int select_place(const Place *next) {
    if (!image_select(image,next->id)) {
        inspect_close();
        alert("Не удалось прочитать функцию. Откройте файл заново.");
        return 0;
    }
    here=*next;
    reveal();
    return 1;
}

static void jump(int id,int pc) {
    if (id==here.id && here.mode==SHOW_CODE && pc==here.row+1) return;
    push();
    select_place(&(Place){id,SHOW_CODE,pc-1,pc==1?0:pc-1-rows/3,0});
}

static void back(void) {
    if (depth) select_place(&links[--depth]);
    else notice="Начало истории";
}

int inspect_open(const char *name,const char *symbol) {
    char absolute[LINE];
    if (pek_path(absolute,name)<0) { alert("Проверьте путь к программе"); return 0; }
    const char *error;
    Image *next=image_open(absolute,&error);
    if (!next) { alert(error); return 0; }
    inspect_close();
    image=next;
    strcpy(path,absolute);
    assist_close();
    depth=first=part=grip=thumb=menu=tracking=0;
    *query=0;
    notice=build_failed(path)?"После ошибки показана предыдущая сборка":NULL;
    stride=8;
    found=-1;
    int id=image->entry;
    if (symbol && *symbol) {
        for (unsigned i=1;i<=image->count;i++) {
            const char *s=image->functions[i].name;
            if (s && !strcmp(s,symbol)) { id=i; break; }
        }
    }
    if (!select_place(&(Place){id,SHOW_CODE,0,0,0})) return 0;
    first=max(0,id-4);
    return 1;
}

void inspect_pick(void) {
    char name[LINE],initial[LINE];
    if (!join(initial,root,*goal?goal:"")) *initial=0;
    if (desk_choose("Открыть в дизассемблере",image?path:initial,"D2",name)==1 && *name)
        inspect_open(name,NULL);
}

void inspect_build(void) {
    char target[LINE]={0},symbol[LINE];
    if (*recipe && file_kind(goal)==KIND_D2) {
        if (!join(target,root,goal)) *target=0;
    } else if (d2_source(file) && strlen(file)<LINE-1) {
        strcpy(target,file);
        strcpy(strrchr(target,'.'),".d2");
    } else if (*binary) strcpy(target,binary);
    if (!*target || access(target,F_OK)) { inspect_pick(); return; }
    int pc=0;
    if (file_kind(file)==KIND_ASM) pc=assembly_position(symbol);
    else current_function(symbol);
    if (!inspect_open(target,symbol)) return;
    const Function *f=image->functions+here.id;
    if (build_failed(path)) return;
    if (doc.dirty) notice="Последняя сборка. Есть несохранённые правки";
    else if (pc && pc<=f->count && f->name && !strcmp(f->name,symbol)) {
        here.row=pc-1;
        reveal();
    }
}

static void source(void) {
    const char *symbol=image->functions[here.id].name;
    if (!symbol) { notice="Нет карты функций .map"; return; }
    char name[100];
    strcpy(name,symbol);
    int pc=here.mode==SHOW_CODE?here.row+1:0,count=image->functions[here.id].count;
    if (!find_definition(name)) notice="В проекте нет определения этой функции";
    else if (pc && file_kind(file)==KIND_ASM) {
        if (build_failed(path)) status="Сначала исправьте ошибку сборки";
        else assembly_source(pc,count);
    }
}

static void copy_instruction(void) {
    Instruction ins;
    if (!image_decode(image,here.row+1,&ins)) { notice="Неверная команда"; return; }
    char text[LINE];
    int n=snprintf(text,sizeof(text),"%s ",ins.name);
    image_operands(image,&ins,text+n,sizeof(text)-n,1);
    int rc=d2_clip_set(text,strlen(text));
    notice=rc<0?problem(rc):"Команда скопирована";
}

static void collect(void) {
    if (found>=0) return;
    found=0;
    unsigned start=0,chars=0,need=0;
    for (unsigned pos=0;pos<=image->data;) {
        unsigned n=min(IMAGE_PAGE,image->data-pos);
        const unsigned char *p=image_bytes(image,IMAGE_HEADER+pos,n);
        if (!p) { notice="Ошибка чтения данных"; return; }
        for (unsigned i=0;i<n || pos+i==image->data;i++) {
            unsigned c=i<n?p[i]:0;
            if (need && c>=128 && c<=191) { need--; continue; }
            if (!need && ((c>=32 && c<127) || (c>=194 && c<=244))) {
                if (c>=194) need=c<224?1:c<240?2:3;
                chars++;
                continue;
            }
            if (chars>=4 && !need) {
                strings[found++]=(String){start,pos+i-start};
                if (found==STRINGS) { part=1; return; }
            }
            start=pos+i+1;
            chars=need=0;
        }
        pos+=n;
        if (pos>=image->data) break;
    }
}

static int offset(void) {
    if (here.mode==SHOW_CODE) return image->offsets[here.row];
    if (here.mode==SHOW_HEX) return stride*here.row+here.byte;
    if (here.mode==SHOW_DATA) return IMAGE_HEADER+stride*here.row+here.byte;
    if (here.mode==SHOW_STRINGS && found) return IMAGE_HEADER+strings[here.row].start;
    return 0;
}

static void view(int mode) {
    if (mode==here.mode) return;
    int at=offset();
    if (mode==SHOW_STRINGS) collect();
    if (mode==SHOW_CODE && here.mode==SHOW_HEX) {
        for (unsigned id=1;id<=image->count;id++) {
            Function *f=image->functions+id;
            if ((unsigned)at<f->offset || (unsigned)at>=f->end) continue;
            push();
            if (!select_place(&(Place){id,mode,0,0,0})) return;
            while (here.row+1<f->count && image->offsets[here.row+1]<=(unsigned)at) here.row++;
            reveal();
            return;
        }
    }
    int row=0,byte=0;
    if (mode==SHOW_CODE) {
        for (int i=depth-1;i>=0;i--)
            if (links[i].mode==SHOW_CODE && links[i].id==here.id) { row=links[i].row; break; }
    } else if (mode==SHOW_HEX) { row=at/stride; byte=at%stride; }
    else if (mode==SHOW_DATA && at>=IMAGE_HEADER && (unsigned)at<IMAGE_HEADER+image->data) {
        row=(at-IMAGE_HEADER)/stride;
        byte=(at-IMAGE_HEADER)%stride;
    }
    push();
    select_place(&(Place){here.id,mode,row,0,byte});
}

static void follow(void) {
    if (here.mode==SHOW_CODE) {
        Instruction ins;
        if (!image_decode(image,here.row+1,&ins)) { notice="Повреждённая команда"; return; }
        if (ins.callee) jump(ins.callee,1);
        else if (ins.target) jump(here.id,ins.target);
        else if (ins.signature) notice="Косвенный вызов. Адрес станет известен при исполнении";
        else view(SHOW_HEX);
    } else if (here.mode==SHOW_STRINGS && found) view(SHOW_DATA);
    else if (here.mode==SHOW_HEX) view((unsigned)offset()<IMAGE_HEADER+image->data?SHOW_DATA:SHOW_CODE);
    else if (here.mode==SHOW_DATA) view(SHOW_HEX);
    else if (here.mode==SHOW_INFO) jump(image->entry,1);
}

static void go_to(void) {
    char text[LINE],*end;
    int code=here.mode==SHOW_CODE;
    int bytes=here.mode==SHOW_DATA || here.mode==SHOW_HEX;
    if (bytes) snprintf(text,sizeof(text),"0x%x",here.row*stride+here.byte);
    else snprintf(text,sizeof(text),"%d",here.row+1);
    if (desk_ask(DESK_PROMPT,code?"Номер команды":bytes?"Смещение в байтах":"Номер строки",text,text)!=1) return;
    unsigned value=strtoul(text,&end,bytes && !strncmp(text,"0x",2)?16:10);
    if (end==text || *end || !*text ||
        (bytes?value>=(here.mode==SHOW_DATA?image->data:image->size):(!value || value>(unsigned)length()))) {
        notice="Вне диапазона";
        return;
    }
    push();
    here.row=bytes?value/stride:value-1;
    here.byte=bytes?value%stride:0;
    reveal();
}

static int contains(const char *s,const char *term) {
    int n=strlen(term);
    for (;*s;s++) if (!strncasecmp(s,term,n)) return 1;
    return 0;
}

static void find(int again) {
    char text[LINE];
    int data=here.mode==SHOW_STRINGS;
    if (!again || !*query) {
        if (desk_ask(DESK_PROMPT,data?"Найти строку":"Имя или номер функции",query,text)!=1 || !*text) return;
        strcpy(query,text);
    }
    if (data) {
        for (int i=1;i<=found;i++) {
            int index=(here.row+i)%found;
            String *s=strings+index;
            int n=min(s->bytes,1024);
            const unsigned char *p=image_bytes(image,IMAGE_HEADER+s->start,n);
            if (!p) break;
            memcpy(buffer,p,n);
            buffer[n]=0;
            if (contains(buffer,query)) { push(); here.row=index; reveal(); return; }
        }
    } else {
        char *end;
        unsigned id=strtoul(query,&end,10);
        if (!*end && id && id<=image->count) { jump(id,1); return; }
        for (unsigned i=0;i<image->count;i++) {
            id=(here.id+i)%image->count+1;
            image_label(image,id,text,sizeof(text));
            if (contains(text,query)) { jump(id,1); return; }
        }
    }
    notice="Ничего не найдено";
}

static void overview(char *s,int i) {
    Function *f=image->functions+here.id;
    char name[100];
    image_label(image,image->entry,name,sizeof(name));
    switch (i) {
    case 0: snprintf(s,LINE,"D2IR v%u   %s",image->version,pek_leaf(path)); break;
    case 1: snprintf(s,LINE,"Файл         %u Б",image->size); break;
    case 2:
        if (image->ram%1024) snprintf(s,LINE,"Память       %u Б",image->ram);
        else snprintf(s,LINE,"Память       %u КиБ",image->ram/1024);
        break;
    case 3: snprintf(s,LINE,"Данные       %u Б",image->data); break;
    case 4: snprintf(s,LINE,"Код          %u Б",image->size-IMAGE_HEADER-image->data); break;
    case 5: snprintf(s,LINE,"Команды      %u",image->instructions); break;
    case 6: snprintf(s,LINE,"Функции      %u",image->count); break;
    case 7: snprintf(s,LINE,"Вход         %u  %s",image->entry,name); break;
    case 8: snprintf(s,LINE,"Карта .map   %s",f->name?"загружена":"нет"); break;
    case 9: snprintf(s,LINE,"Функция %d   %u команд",here.id,f->count); break;
    case 10: {
        int n=snprintf(s,LINE,"Регистры     ");
        for (int j=0;j<f->regs;j++) s[n++]=image_type(f,j+1);
        s[n]=0;
        break;
    }
    }
}

static void dump(char *line,int row) {
    unsigned at=row*stride;
    unsigned size=here.mode==SHOW_HEX?image->size:image->data;
    int n=min(stride,size-at);
    const unsigned char *p=image_bytes(image,at+(here.mode==SHOW_HEX?0:IMAGE_HEADER),n);
    if (!p) { strcpy(line,"Ошибка чтения"); return; }
    int pos=snprintf(line,LINE,"%06x   ",at);
    for (int i=0;i<stride;i++) {
        if (i<n) snprintf(line+pos,4,"%02x ",p[i]);
        else memcpy(line+pos,"   ",3);
        pos+=3;
    }
    line[pos++]=' ';
    for (int i=0;i<n;i++) line[pos++]=p[i]>=32 && p[i]<127?p[i]:'.';
    line[pos]=0;
}

static int row_text(char *line,int index) {
    if (here.mode==SHOW_CODE) {
        Instruction ins;
        if (!image_decode(image,index+1,&ins)) { strcpy(line,"?"); return DESK_RED; }
        char operands[160];
        image_operands(image,&ins,operands,sizeof(operands),0);
        snprintf(line,LINE,"%-9s %s",ins.name,operands);
        return ins.target?KEYWORD_COLOR:ins.callee || ins.signature?DESK_TEAL:DESK_NAVY;
    }
    if (here.mode==SHOW_INFO) overview(line,index);
    else if (here.mode==SHOW_STRINGS) {
        String *s=strings+index;
        int n=min(s->bytes,200);
        const unsigned char *p=image_bytes(image,IMAGE_HEADER+s->start,n);
        if (p) {
            snprintf(line,LINE,"%06x   ",s->start);
            memcpy(line+9,p,n);
            line[9+n]=0;
        } else strcpy(line,"Ошибка чтения");
    } else dump(line,index);
    return DESK_INK;
}

static void content(int x,int y,int w,int h) {
    int code=here.mode==SHOW_CODE;
    int old=stride;
    stride=w>=626?16:w>=355?8:4;
    if (old!=stride) {
        for (int i=0;i<=depth;i++) {
            Place *p=i==depth?&here:links+i;
            if (p->mode==SHOW_HEX || p->mode==SHOW_DATA) {
                p->top=p->top*old/stride;
                int at=p->row*old+p->byte;
                p->row=at/stride;
                p->byte=at%stride;
            }
        }
    }
    rows=max(1,(h-22)/17);
    int total=length();
    here.top=max(0,min(here.top,total-rows));
    canvas.view.content=code?DESK_CODE:DESK_TEXT;
    canvas.x=x;
    canvas.y=y;
    canvas.w=w;
    canvas.h=h;
    canvas.rows=rows;
    canvas.cols=max(1,(w-22-(code?38:0))/8);
    canvas.caret_x=-1;
    canvas.caret_y=code?here.row-here.top:-1;
    canvas.first=canvas.last=0;
    canvas.total=total<=32769?total:0;
    canvas.scroll=total<=32769?here.top:0;
    page=desk_track(width-9,y+3,h-6,total,rows,here.top);
    if (total>32769) draw_bar(&canvas.view,&page);
    unsigned char *tint=canvas.data+DESK_PIXELS/2;
    int n=0;
    for (int i=0;i<rows && here.top+i<total;i++) {
        char line[LINE],text[LINE];
        int color=row_text(line,here.top+i);
        trim_label(text,sizeof(text),line,canvas.cols);
        int size=strlen(text);
        if (n+size+2>DESK_PIXELS/(code?2:1)) break;
        if (!code && here.top+i==here.row && here.mode!=SHOW_INFO) {
            int hex=here.mode==SHOW_DATA || here.mode==SHOW_HEX;
            canvas.first=hex?n+9+3*here.byte:n;
            canvas.last=hex?canvas.first+2:n+size;
            if (canvas.last>(unsigned)(n+size)) canvas.first=canvas.last=0;
        }
        if (code) {
            memset(tint+n,DESK_INK,size+1);
            memset(tint+n,color,min(9,size));
        }
        memcpy(canvas.data+n,text,size);
        n+=size;
        canvas.data[n++]='\n';
    }
    if (!total) {
        strcpy((char *)canvas.data,"Нет данных");
        n=strlen((char *)canvas.data);
    }
    canvas.data[n++]=0;
    canvas.bytes=n;
    if (code) {
        tint[n-1]=0;
        memmove(canvas.data+n,tint,n);
        canvas.bytes+=n;
    }
}

static void functions(desk_view *v) {
    slots=min((height-89)/18,DESK_ITEMS-(int)v->count-7);
    if (!rail) return;
    desk_rect(v,0,45,rail-1,height-86,DESK_PAPER);
    desk_rect(v,rail-1,45,1,height-86,DESK_EDGE);
    first=max(0,min(first,(int)image->count-slots));
    for (int i=0;i<slots && first+i<(int)image->count;i++) {
        char text[120],name[96],shorter[76];
        int id=first+i+1;
        image_label(image,id,name,sizeof(name));
        trim_label(shorter,sizeof(shorter),name,(rail-18)/8-6);
        if (image->functions[id].name) snprintf(text,sizeof(text),"%c%4d %s",id==here.id?'>':' ',id,shorter);
        else snprintf(text,sizeof(text),"%c %s",id==here.id?'>':' ',shorter);
        int color=id==here.id?DESK_TEAL:id==(int)image->entry?KEYWORD_COLOR:DESK_INK;
        label(v,TREE+i,4,48+i*18,rail-14,text,color);
    }
    list=desk_track(rail-9,46,height-89,image->count,slots,first);
    draw_bar(v,&list);
}

static void details(desk_view *v) {
    char text[LINE],line[120],name[96];
    Function *f=image->functions+here.id;
    image_label(image,here.id,name,sizeof(name));
    int n=length();
    if (here.mode==SHOW_CODE) {
        snprintf(text,LINE,"%s  %u арг. -> %c    %u рег.    @%d/%d",name,f->args,f->result,f->regs,here.row+1,n);
    } else if (here.mode==SHOW_INFO) strcpy(text,"Регистры    i  целое    d  дробное");
    else if (here.mode==SHOW_STRINGS) snprintf(text,LINE,"Строки  %d/%d%s   Адрес в памяти",n?here.row+1:0,n,part?"+":"");
    else snprintf(text,LINE,"%s   0x%06x   %u Б",here.mode==SHOW_DATA?"Память":"Файл",here.row*stride+here.byte,
                  here.mode==SHOW_DATA?image->data:image->size);
    trim_label(line,sizeof(line),text,(width-12)/8);
    label(v,0,5,height-38,width-10,line,DESK_NAVY);
    if (notice) snprintf(text,LINE,"%s",notice);
    else if (here.mode==SHOW_CODE) {
        Instruction ins;
        if (image_decode(image,here.row+1,&ins)) {
            int pos=snprintf(text,LINE,"0x%06x  ",ins.offset);
            const unsigned char *p=image_bytes(image,ins.offset,ins.length);
            for (unsigned i=0;p && i<ins.length;i++) pos+=snprintf(text+pos,LINE-pos,"%02x ",p[i]);
            for (int i=0;ins.form[i];i++) if (strchr("rid",ins.form[i]))
                pos+=snprintf(text+pos,LINE-pos," r%d:%c",ins.args[i],image_type(f,ins.args[i]));
            if (ins.callee || ins.target) strcpy(text+pos,"   Enter  Перейти");
            else if (ins.signature) snprintf(text+pos,LINE-pos,"   Адрес в r%d",ins.args[1]);
        } else strcpy(text,"Неверная команда или операнд");
    } else strcpy(text,"Ctrl+G  Перейти     Ctrl+F  Найти     Backspace  Назад");
    trim_label(line,sizeof(line),text,(width-12)/8);
    label(v,FOLLOW,5,height-19,width-10,line,notice?DESK_TEAL:DESK_SLATE);
}

int inspect_show(void) {
    desk_view *v=&canvas.view;
    char title[80],text[64];
    snprintf(title,sizeof(title),"%s  -  D2IR  -  Код",pek_leaf(path));
    desk_begin(v,title,width,height);
    desk_resize(v,288,214);
    v->features|=DESK_ON_CLOSE|DESK_ON_FOCUS|DESK_TRACK|DESK_TABS;
    for (int i=0;i<page_count;i++) if (page_dirty(i)) v->features|=DESK_DIRTY;
    desk_accept(v,"D2",1);
    rail=width<484?0:min(230,width/4);
    tool(v,SHOW_SOURCE,0,0,76,"Закрыть",0);
    tool(v,PICK_BINARY,76,0,74,"Открыть",0);
    tool(v,BACK,150,0,58,"Назад",0);
    tool(v,GOTO_ENTRY,208,0,49,"Вход",0);
    if (width>=324) tool(v,FIND_FUNC,257,0,65,"Найти",0);
    if (width>=424) tool(v,TO_SOURCE,322,0,100,"К исходнику",0);
    if (width>=495) {
        snprintf(text,sizeof(text),"D2IR v%u",image->version);
        label(v,0,width-68,3,68,text,DESK_SLATE);
    }
    desk_rect(v,0,21,width,1,DESK_EDGE);
    if (rail) {
        snprintf(text,sizeof(text),"Функции   %u",image->count);
        tool(v,FIND_FUNC,0,23,rail,text,0);
    }
    int x=rail;
    const char *names[]={"Код","Данные","HEX","Строки","Обзор"};
    int widths[]={48,70,42,65,58};
    for (int i=0;i<5;i++) {
        int w=widths[i]+(width-rail>=340?8:0);
        tool(v,SHOW_CODE+i,x,23,w,names[i],here.mode==SHOW_CODE+i);
        x+=w;
    }
    content(rail,45,width-rail,height-86);
    details(v);
    functions(v);
    return desk_present(&canvas);
}

void inspect_input(desk_event *e) {
    int k=e->value;
    if (e->kind==DESK_KEY || e->kind==DESK_CLICK || e->kind==DESK_DOUBLE) notice=NULL;
    if (drag_bar(&page,e,&grip,&here.top) || (rail && drag_bar(&list,e,&thumb,&first))) return;
    if (e->kind==DESK_WHEEL) {
        if (e->x<rail) first=max(0,min((int)image->count-slots,first-k*3));
        else here.top=max(0,min(length()-rows,here.top-k*3));
    }
    if (e->kind==DESK_SIZE) reveal();
    if (e->kind==DESK_KEY) {
        if (k==27 || k==23 || k==D2_F9) inspect_close();
        else if (k==15) inspect_pick();
        else if (k==3 && here.mode==SHOW_CODE) copy_instruction();
        else if (k==10) source();
        else if (k==6 || k==D2_F3) find(k==D2_F3);
        else if (k==7) go_to();
        else if (k==8 || k==21) back();
        else if (k==13) follow();
        else if (k==9) view(SHOW_CODE+(here.mode-SHOW_CODE+(e->y?4:1))%5);
        else if ((here.mode==SHOW_HEX || here.mode==SHOW_DATA) && (k==D2_LEFT_ARROW || k==D2_RIGHT_ARROW)) {
            int size=here.mode==SHOW_HEX?image->size:image->data;
            int at=here.row*stride+here.byte+(k==D2_LEFT_ARROW?-1:1);
            at=max(0,min(size-1,at));
            here.row=at/stride;
            here.byte=at%stride;
            reveal();
        } else if (k==D2_LEFT_ARROW && here.id>1) jump(here.id-1,1);
        else if (k==D2_RIGHT_ARROW && here.id<(int)image->count) jump(here.id+1,1);
        else {
            if (k==D2_UP_ARROW) here.row--;
            if (k==D2_DOWN_ARROW) here.row++;
            if (k==D2_PAGE_UP) here.row-=rows;
            if (k==D2_PAGE_DOWN) here.row+=rows;
            if (k==D2_HOME) here.row=0;
            if (k==D2_END) here.row=length()-1;
            reveal();
        }
    }
    if (e->kind==DESK_CLICK || e->kind==DESK_DOUBLE) {
        if (k==SHOW_SOURCE) inspect_close();
        else if (k==TO_SOURCE) source();
        else if (k==PICK_BINARY) inspect_pick();
        else if (k==BACK) back();
        else if (k==GOTO_ENTRY) jump(image->entry,1);
        else if (k==FIND_FUNC) find(0);
        else if (k==FOLLOW) follow();
        else if (k>=SHOW_CODE && k<=SHOW_INFO) view(k);
        else if (k>=TREE && k<TREE+slots && first+k-TREE<(int)image->count) jump(first+k-TREE+1,1);
        else if (e->x>=rail && e->y>=canvas.y+12 && e->y<canvas.y+12+rows*17) {
            int row=here.top+(e->y-canvas.y-12)/17;
            if (row<length()) {
                here.row=row;
                if (here.mode==SHOW_DATA || here.mode==SHOW_HEX) {
                    int col=(e->x-rail-7)/8-9;
                    if (col>=3*stride+1) col-=3*stride+1;
                    else col/=3;
                    here.byte=max(0,min(stride-1,col));
                    reveal();
                }
                if (e->kind==DESK_DOUBLE) follow();
            }
        }
    }
}
