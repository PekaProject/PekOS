/* History and memory belong to the window. */
#include <desk.h>
#include <stdlib.h>
#include <stdio.h>

enum { MC=256, MR, PLUS, MINUS, CE, SIGN, CLEAR, RECALL, LIMIT=32 };
typedef struct { char expr[48],result[24]; } Record;
static Record history[LIMIT];
static int count,top,selected=-1,width=406,height=290;
static int split(void) { return 231+(width-406)/5; }
static int row_height(void) { return width-split()>=300?24:46; }
static int rows(void) { return (height-142)/row_height(); }
static int bottom(void) { return count>rows()?count-rows():0; }
static int first(void) { return top<bottom()?top:bottom(); }
static char value[48]="0",expression[48];
static double total,memory;
static int op,replace=1,failed;

static void reset(void) {
    strcpy(value,"0");
    expression[0]=0;
    total=0;
    replace=1;
    op=failed=0;
}

static int range(double x) { return x>=-1e99 && x<=1e99; }

static void paste(void) {
    char text[64],*end;
    int n=d2_clip_get(text,sizeof(text)-1);
    if (n<=0 || memchr(text,0,n)) return;
    text[n]=0;
    for (int i=0;i<n;i++) if (text[i]==',') text[i]='.';
    double x=strtod(text,&end);
    if (end==text || !range(x)) return;
    while (*end==' ' || *end=='\n' || *end=='\r' || *end=='\t') end++;
    if (*end) return;
    if (failed) reset();
    snprintf(value,sizeof(value),"%.12g",x);
    if (!op) expression[0]=0;
    replace=0;
}

static void record(void) {
    if (count==LIMIT) {
        count--;
        memmove(history,history+1,count*sizeof(Record));
    }
    strcpy(history[count].expr,expression);
    strcpy(history[count].result,value);
    count++;
    top=bottom();
    selected=-1;
}

static void press(int key) {
    if (key==3) { if (!failed) d2_clip_set(value,strlen(value)); return; }
    if (key==22) { paste(); return; }
    if (key==CLEAR) { count=top=0; selected=-1; return; }
    if (key==MC) { memory=0; return; }
    if (d2_command_key(key)=='c' || key==D2_DELETE) { reset(); return; }
    if (failed) reset();
    if (key==MR || (key>=RECALL && key<RECALL+count)) {
        if (key==MR) snprintf(value,sizeof(value),"%.12g",memory);
        else {
            selected=key-RECALL;
            strcpy(value,history[selected].result);
        }
        replace=0;
        if (!op) expression[0]=0;
        return;
    }
    if (key==PLUS || key==MINUS) {
        double n=memory+atof(value)*(key==PLUS?1:-1);
        if (!range(n)) { failed=1; strcpy(value,"Предел памяти"); return; }
        memory=n;
        replace=1;
        return;
    }
    if (key==CE) { strcpy(value,"0"); replace=0; if (!op) expression[0]=0; return; }
    if (key==SIGN) {
        if (replace && op) strcpy(value,"0");
        if (*value=='-') memmove(value,value+1,strlen(value));
        else { memmove(value+1,value,strlen(value)+1); value[0]='-'; }
        replace=0;
        return;
    }
    if (key==',' || key=='.' || (key>='0' && key<='9')) {
        if (replace || strchr(value,'e')) { strcpy(value,"0"); replace=0; if (!op) expression[0]=0; }
        if (key==',') key='.';
        if (key=='.' && strchr(value,'.')) return;
        int n=strlen(value);
        if (n>=16) return;
        if (key!='.' && !strcmp(value+(*value=='-'),"0")) n--;
        value[n]=key;
        value[n+1]=0;
    } else if (key==8) {
        if (!replace && !strchr(value,'e') && strlen(value)>1+(*value=='-')) value[strlen(value)-1]=0;
        else strcpy(value,"0");
        if (!op) expression[0]=0;
        replace=0;
    } else if (key=='+' || key=='-' || key=='*' || key=='/' || key=='=' || key==13) {
        if (!replace || !op) {
            double x=atof(value);
            if (op) snprintf(expression,sizeof(expression),"%.12g %c %.12g",total,op,x);
            if (op=='+') total+=x;
            else if (op=='-') total-=x;
            else if (op=='*') total*=x;
            else if (op=='/') {
                if (x==0) { strcpy(value,"Деление на ноль"); failed=1; return; }
                total/=x;
            } else total=x;
            if (!range(total)) { strcpy(value,"Переполнение"); failed=1; return; }
            snprintf(value,sizeof(value),"%.12g",total);
            if (op) record();
        }
        op=(key=='=' || key==13)?0:key;
        if (op) snprintf(expression,sizeof(expression),"%.12g %c",total,op);
        replace=1;
    }
}

static desk_scroll history_bar(void) {
    return desk_track(width-8,96,height-141,count,rows(),first());
}

static int show(void) {
    static const char *names[]={"MC","MR","M+","M-","C","CE","<-","/","7","8","9","x","4","5","6","-","1","2","3","+","+/-","0",".","="};
    static const int keys[]={MC,MR,PLUS,MINUS,'C',CE,8,'/','7','8','9','*','4','5','6','-','1','2','3','+',SIGN,'0','.','='};
    desk_view v;
    desk_begin(&v,"Калькулятор",width,height);
    desk_resize(&v,406,290);
    v.features|=DESK_TRACK;
    int scale=height>=370?2:1;
    desk_rect(&v,5,7,width-10,scale==2?58:47,DESK_PAPER);
    if (memory) desk_label(&v,17,13,"M",DESK_TEAL);
    desk_label(&v,width-17-8*strlen(expression),11,expression,DESK_SLATE);
    int field=8*scale*(failed?16:strlen(value));
    desk_add(&v,DESK_MONO,0,width-17-field,scale==2?29:31,field,16*scale,value,failed?DESK_RED:DESK_INK);
    int step=(split()-15)/4,x=split()+12,w=width-x-11;
    int pitch=(height-75)/6;
    for (int i=0;i<24;i++) {
        if (!desk_add(&v,DESK_BUTTON,keys[i],6+i%4*step,69+i/4*pitch,step-5,pitch-5,names[i],DESK_FACE))
            v.items[v.count-1].value=i==23;
    }
    desk_rect(&v,split(),65,1,height-72,DESK_EDGE);
    desk_label(&v,x,68,"История",DESK_INK);
    int start=first();
    for (int i=0;i<rows() && start+i<count;i++) {
        int index=start+i,y=99+i*row_height();
        Record *record=history+index;
        if (index==selected) desk_rect(&v,x-4,y-2,w+4,row_height()-4,DESK_FAINT);
        if (row_height()==24) {
            char text[80];
            int space=w/8-3-strlen(record->result);
            if ((int)strlen(record->expr)>space)
                snprintf(text,sizeof(text),"%.*s... = %s",space-3,record->expr,record->result);
            else snprintf(text,sizeof(text),"%s = %s",record->expr,record->result);
            desk_add(&v,DESK_MONO,RECALL+index,x,y,w,16,text,DESK_INK);
        } else {
            desk_add(&v,DESK_LABEL,RECALL+index,x,y,w,16,record->expr,DESK_SLATE);
            desk_add(&v,DESK_MONO,RECALL+index,x+1,y+19,w-1,16,record->result,DESK_INK);
        }
    }
    desk_scrollbar(&v,history_bar());
    desk_button(&v,CLEAR,x+1,height-37,144,"Очистить");
    static const char *hints[]={"Очистить память","Вызвать из памяти",
                                "Прибавить к памяти","Вычесть из памяти"};
    for (int i=0;i<4;i++) desk_hint(&v,6+i*step,69,step-5,pitch-5,hints[i]);
    return desk_show(&v);
}

int main(void) {
    int grip=0;
    for (;;) {
        if (show()<0) return 1;
        desk_event e;
        int n;
        while (!(n=desk_poll(&e))) d2_sleep_ms(20);
        if (n<0) return 1;
        do {
            if (desk_scrolling(history_bar(),&e,&grip,&top)) continue;
            if (e.kind==DESK_SIZE) {
                int visible=selected>=first() && selected<first()+rows();
                width=e.x; height=e.y;
                if (visible && selected<first()) top=selected;
                if (visible && selected>=first()+rows()) top=selected-rows()+1;
            } else if (e.kind==DESK_WHEEL) {
                top=first()-e.value;
                if (top>bottom()) top=bottom();
                if (top<0) top=0;
            } else if (e.kind==DESK_KEY) {
                if (e.value==27) return 0;
                if (e.value<128 || e.value==D2_DELETE) press(e.value);
                else if (d2_command_key(e.value)=='c') press('c');
            } else if (e.kind==DESK_CLICK || e.kind==DESK_DOUBLE) {
                if (e.x>=split()+8 && e.x<width-10 && e.y>=97 && e.y<97+rows()*row_height()) {
                    int i=first()+(e.y-97)/row_height();
                    if (i<count) press(RECALL+i);
                } else if (e.value) press(e.value);
            }
        } while (desk_poll(&e)>0);
    }
}
