/* Stream WAV data so memory use stays independent of duration. */
#include <desk_file.h>
#include <pek_app.h>
#include <stdlib.h>

enum { LINE=256, FS_IO=-5, FS_MISSING=-2, FS_INVALID=-22 };
static int min(int a,int b) { return a<b?a:b; }
static int max(int a,int b) { return a>b?a:b; }
static int clamp(int x,int a,int b) { return min(b,max(x,a)); }
static int dirty=1,owned;
static const char *notice;

static void message(const char *text) {
    notice=text;
    dirty=1;
}
static void error_box(int code) {
    message(code==-12?"Не хватает ОЗУ, выделенной плееру":code==FS_MISSING?"Запись не найдена":"Ошибка чтения");
}

typedef struct {
    FILE *file;
    int offset,rate,channels,bits,step,frames;
    int position,buffered,playing,progress;
    char name[LINE];
    short samples[4096*2];
} Track;

static Track *track;
enum { QUEUE=32 };
static char playlist[QUEUE][LINE],list_file[LINE];
static int width=378,height=215;
static int rows(void) { return min(15,3+(height-215)/25); }
static int seek_width(void) { return width-145; }
static int volume_width(void) { return width-164; }
static int available,count,playing,first,repeat,gain=100,dragging,preview,resume;
static int bottom(void) { return max(0,count-rows()); }
static int visible_start(void) { return min(first,bottom()); }
static desk_scroll queue_bar(void) { return desk_track(width-14,11,height-135,count,rows(),visible_start()); }
static void select_track(int index);

static unsigned word(const unsigned char *p) { return p[0]+256u*p[1]; }
static unsigned number(const unsigned char *p) { return word(p)+65536u*word(p+2); }

static int parse(Track *t) {
    unsigned char head[16];
    FILE *f=t->file;
    if (fseek(f,0,SEEK_END)) return FS_IO;
    long len=ftell(f);
    if (len<44 || len>134217728 || fseek(f,0,SEEK_SET) || fread(head,1,12,f)!=12 ||
        memcmp(head,"RIFF",4) || memcmp(head+8,"WAVE",4)) return FS_INVALID;
    unsigned end=number(head+4);
    if (end>(unsigned)len-8) return FS_INVALID;
    end+=8;
    for (unsigned pos=12,i=0;pos+8<=end && i<256;i++) {
        if (fseek(f,pos,SEEK_SET) || fread(head,1,8,f)!=8) return FS_IO;
        pos+=8;
        unsigned n=number(head+4);
        if (n>end-pos) return FS_INVALID;
        if (!memcmp(head,"fmt ",4)) {
            if (n<16 || fread(head,1,16,f)!=16 || word(head)!=1) return FS_INVALID;
            t->channels=word(head+2);
            t->rate=number(head+4);
            t->bits=word(head+14);
            t->step=word(head+12);
            if ((t->channels!=1 && t->channels!=2) || (t->bits!=8 && t->bits!=16) ||
                t->rate<4000 || t->rate>48000 || t->step!=t->channels*t->bits/8) return FS_INVALID;
        } else if (!memcmp(head,"data",4) && t->step && n>=(unsigned)t->step) {
            t->frames=n/t->step;
            t->offset=pos;
            return 0;
        }
        pos+=n+(n&1);
    }
    return FS_INVALID;
}

static int position(void) {
    if (!track) return 0;
    int queued=track->playing?max(0,d2_pcm_pending()):0;
    return max(0,track->position-queued);
}

static void release(void) {
    if (owned) d2_audio_release();
    owned=0;
}

static void seek_to(int frame,int play) {
    Track *t=track;
    if (owned) d2_pcm_close();
    if (play && !owned) {
        int caps=d2_audio_acquire();
        if (caps<0 || !(caps&D2_AUDIO_STREAM)) {
            if (caps>=0) d2_audio_release();
            message(caps==-16?"Звуковая карта занята":"Нет звукового выхода PCM");
            play=0;
        } else {
            owned=1;
            notice=NULL;
        }
    }
    if (!play) release();
    t->position=clamp(frame,0,t->frames);
    t->buffered=0;
    t->playing=play;
    if (fseek(t->file,t->offset+t->position*t->step,SEEK_SET)) {
        t->playing=0;
        release();
        error_box(FS_IO);
    }
    dirty=1;
}

static void stop_playback(void) {
    if (track && track->playing) seek_to(position(),0);
}

static void clear_track(void) {
    dragging=0;
    if (!track) return;
    if (owned) d2_pcm_close();
    release();
    fclose(track->file);
    free(track);
    track=NULL;
}

static int fill(Track *t) {
    int n=min(min(t->frames-t->position,t->rate/4),4096);
    unsigned char *raw=(unsigned char *)t->samples;
    if (fread(raw,t->step,n,t->file)!=(unsigned)n) return FS_IO;
    if (t->step!=4) {
        for (int i=n-1;i>=0;i--) {
            unsigned char *p=raw+i*t->step;
            short l=t->bits==8?(p[0]-128)*256:(short)word(p);
            short r=t->channels==1?l:t->bits==8?(p[1]-128)*256:(short)word(p+2);
            t->samples[2*i]=l;
            t->samples[2*i+1]=r;
        }
    }
    if (gain!=100) for (int i=0;i<2*n;i++) t->samples[i]=t->samples[i]*gain/100;
    t->buffered=n;
    return 0;
}

static void pump(void) {
    Track *t=track;
    if (!t || !t->playing) return;
    int pending=d2_pcm_pending();
    if (pending<0) {
        seek_to(t->position,0);
        message("Звуковой выход отключён");
        return;
    }
    int at=max(0,t->position-pending);
    if (at==t->frames) {
        if (playing+1<count) select_track(playing+1);
        else if (repeat && count>1) select_track(0);
        else seek_to(0,repeat);
        return;
    }
    int units=at/(t->rate/5);
    if (t->progress!=units) { t->progress=units; dirty=1; }
    if (t->position==t->frames || t->position-at>t->rate/6) return;
    if (!t->buffered && fill(t)) {
        clear_track();
        error_box(FS_IO);
        return;
    }
    int sent=d2_pcm_write(t->rate,t->samples,t->buffered);
    if (sent<0) { clear_track(); message("Нет звукового выхода PCM"); return; }
    if (sent>0) {
        t->position+=sent;
        t->buffered-=sent;
        if (t->buffered) memmove(t->samples,t->samples+sent*2,t->buffered*4);
    }
}

static int prepare(const char *name,int play) {
    int caps=d2_audio_caps();
    available=caps>0 && (caps&D2_AUDIO_STREAM);
    if (!available) { message("Для воспроизведения нужна звуковая карта"); return 0; }
    Track *next=calloc(1,sizeof(Track));
    if (!next) { error_box(-12); return 0; }
    strcpy(next->name,name);
    next->file=fopen(name,"rb");
    int rc=next->file?parse(next):FS_MISSING;
    if (rc) {
        if (next->file) fclose(next->file);
        free(next);
        if (rc==FS_INVALID) message("Нужен WAV с PCM 8 или 16 бит, 4-48 кГц");
        else error_box(rc);
        return 0;
    }
    clear_track();
    track=next;
    notice=NULL;
    seek_to(0,play);
    return 1;
}

static void select_track(int index) {
    if (!count) return;
    index=(index+count)%count;
    if (!prepare(playlist[index],1)) { stop_playback(); return; }
    playing=index;
    first=clamp(index-1,0,bottom());
}

static void remove_track(int index) {
    if (index<0 || index>=count) return;
    int play=track && track->playing;
    count--;
    if (index<count) memmove(playlist[index],playlist[index+1],(count-index)*LINE);
    first=min(first,bottom());
    notice=NULL;
    if (playing>index) playing--;
    else if (playing==index) {
        clear_track();
        playing=count?min(index,count-1):0;
        if (count) prepare(playlist[playing],play);
    }
    dirty=1;
}

static void play_file(const char *name) {
    if (!*name || !prepare(name,1)) return;
    count=1;
    first=playing=0;
    strcpy(playlist[0],name);
    list_file[0]=0;
    desk_document(name);
    pump();
}

static void append(const char *name) {
    if (!count) { play_file(name); return; }
    if (count==QUEUE) { message("В списке уже 32 записи"); return; }
    const char *ext=strrchr(name,'.');
    if (!ext || strcasecmp(ext,".wav")) { message("Выберите файл WAV"); return; }
    strcpy(playlist[count++],name);
    first=bottom();
    dirty=1;
}

static int extension(const char *path,const char *suffix) {
    const char *dot=strrchr(pek_leaf(path),'.');
    return dot && !strcasecmp(dot,suffix);
}

static void open_list(const char *path) {
    FILE *f=fopen(path,"rb");
    if (!f) { error_box(FS_MISSING); return; }
    char next[QUEUE][LINE],line[LINE+8],cache[BUFSIZ];
    setbuf(f,cache);
    int n=0,ok=1,start=1;
    while (fgets(line,sizeof(line),f)) {
        char *s=line;
        if (start && !strncmp(s,"\xef\xbb\xbf",3)) s+=3;
        start=0;
        int len=strlen(s);
        while (len && (s[len-1]=='\r' || s[len-1]=='\n')) s[--len]=0;
        if (!len || *s=='#') continue;
        if (n==QUEUE || !extension(s,".wav")) { ok=0; break; }
        for (char *p=s;*p;p++) if (*p=='\\') *p='/';
        if (s[1]==':' && s[2]=='/') ok=!pek_path(next[n],s);
        else if (*s=='/') ok=snprintf(next[n],LINE,"%.2s%s",path,s)<LINE;
        else ok=!pek_resource_at(next[n],path,s);
        if (!ok) break;
        n++;
    }
    if (ferror(f)) ok=0;
    fclose(f);
    if (!ok || !n) { message("Нужен список M3U из 1-32 файлов WAV"); return; }
    if (!prepare(next[0],1)) return;
    memcpy(playlist,next,n*LINE);
    strcpy(list_file,path);
    count=n;
    playing=first=0;
    desk_document(path);
    pump();
}

static void save_list(void) {
    if (!count) { message("Список пуст"); return; }
    char path[LINE],text[QUEUE*LINE];
    if (desk_ask(DESK_SAVE,"Сохранить список",*list_file?list_file:"music.m3u",path)!=1) return;
    if (!extension(path,".m3u")) { message("Укажите расширение .m3u"); return; }
    char *data=malloc(D2_CALL_MAX);
    if (!data) { error_box(-12); return; }
    int rc=pek_read(path,NULL,data);
    free(data);
    if (rc<0 && rc!=FS_MISSING) { error_box(rc); return; }
    if (rc>=0 && desk_ask(DESK_CONFIRM,"Список уже есть. Заменить?","Заменить",NULL)!=1) return;
    int n=0;
    unsigned prefix=pek_leaf(path)-path;
    for (int i=0;i<count;i++) {
        const char *name=playlist[i];
        if (!strncasecmp(name,path,prefix) && name[prefix]!='#') name+=prefix;
        int len=strlen(name);
        memcpy(text+n,name,len);
        n+=len;
        text[n++]='\n';
    }
    if (d2_request(D2_SAVE,0,0,0,text,n,0)<0) { message("Не удалось сохранить список"); return; }
    strcpy(list_file,path);
    desk_document(path);
    notice=NULL;
}

static void shuffle(void) {
    if (count<2) return;
    char name[LINE];
    for (int i=count-1;i>0;i--) {
        int j=rand()%(i+1);
        strcpy(name,playlist[j]);
        strcpy(playlist[j],playlist[i]);
        strcpy(playlist[i],name);
        if (playing==i) playing=j;
        else if (playing==j) playing=i;
    }
    first=clamp(playing-1,0,bottom());
}

static void add(int list) {
    char name[LINE];
    const char *initial=list?list_file:track?track->name:"C:/home/";
    if (desk_choose(list?"Открыть список":"Добавить WAV",initial,list?"M3U":"WAV",name)==1) {
        if (list) open_list(name);
        else append(name);
    }
    dirty=1;
}

static void toggle(void) {
    if (!count) add(0);
    else if (!track) select_track(playing);
    else if (track->playing) stop_playback();
    else seek_to(track->position,1);
}

static void volume(int value) {
    int next=clamp(value,0,100);
    if (next==gain) return;
    gain=next;
    if (track && track->playing) seek_to(position(),1);
    dirty=1;
}

enum { BACK=1, PLAY, NEXT, LOOP, ADD, SHUFFLE, OPEN_LIST, SAVE_LIST, ROW=10, DROP=ROW+QUEUE };

static int show(void) {
    desk_view v;
    desk_begin(&v,"Проигрыватель",width,height);
    v.features=DESK_ON_CLOSE|DESK_TRACK|DESK_ON_FOCUS;
    desk_resize(&v,378,215);
    if (count<QUEUE) desk_accept(&v,"WAV",QUEUE-count);
    desk_accept(&v,"M3U",1);
    int y=height-215,w=width-12;
    desk_rect(&v,6,7,w,88+y,DESK_PAPER);
    if (!count) desk_label(&v,21,42,available?"Нет записей":"Нет звуковой карты",DESK_SLATE);
    int step=(height-140)/rows(),start=visible_start();
    for (int i=0;i<rows() && start+i<count;i++) {
        int row=12+i*step,n=start+i;
        desk_control(&v,DESK_MENU,ROW+n,11,row,w-38,pek_leaf(playlist[n]),n==playing);
        desk_control(&v,DESK_MENU,DROP+n,width-38,row,22,"×",0);
    }
    desk_scrollbar(&v,queue_bar());
    Track *t=track;
    int frame=dragging==2?preview:position(),sec=t?frame/t->rate:0,total=t?t->frames/t->rate:0;
    char s[60];
    snprintf(s,sizeof(s),"%02d:%02d / %02d:%02d",sec/60,sec%60,total/60,total%60);
    desk_label(&v,width-123,y+104,s,DESK_INK);
    desk_rect(&v,11,y+108,seek_width(),7,DESK_FAINT);
    if (t) {
        int at=(int)((double)frame*seek_width()/t->frames);
        if (at) desk_rect(&v,11,y+108,at,7,DESK_TEAL);
        desk_rect(&v,9+at,y+105,5,13,DESK_INK);
    }
    desk_button(&v,BACK,9,y+127,33,"←");
    desk_control(&v,DESK_BUTTON,PLAY,48,y+127,78,t && t->playing?"Пауза":"Играть",t && t->playing);
    desk_button(&v,NEXT,132,y+127,33,"→");
    desk_control(&v,DESK_BUTTON,LOOP,173,y+127,85,"Повтор",repeat);
    desk_button(&v,ADD,width-114,y+127,104,"Добавить");
    desk_button(&v,SHUFFLE,9,y+154,117,"Перемешать");
    desk_button(&v,OPEN_LIST,132,y+154,126,"Открыть M3U");
    desk_button(&v,SAVE_LIST,width-114,y+154,104,"Сохранить");
    desk_hint(&v,9,y+127,33,21,"Предыдущая запись");
    desk_hint(&v,132,y+127,33,21,"Следующая запись");
    if (count) desk_hint(&v,width-38,12,22,min(rows(),count-start)*step-4,"Убрать из очереди");
    if (notice) desk_label(&v,12,y+186,notice,DESK_RED);
    else {
        desk_label(&v,12,y+186,"Громкость",DESK_SLATE);
        desk_rect(&v,96,y+191,volume_width(),6,DESK_FAINT);
        if (gain) desk_rect(&v,96,y+191,volume_width()*gain/100,6,DESK_TEAL);
        desk_rect(&v,94+volume_width()*gain/100,y+187,5,14,DESK_INK);
        snprintf(s,sizeof(s),"%d%%",gain);
        desk_label(&v,width-52,y+186,s,DESK_INK);
    }
    return desk_show(&v);
}

static int saved_gain,saved_repeat;

static void preferences(int save) {
    char path[LINE],s[64];
    if (save && saved_gain==gain && saved_repeat==repeat) return;
    if (pek_profile(path,"player","player.ini",save)) return;
    FILE *f=fopen(path,save?"w":"r");
    if (f) {
        if (save) fprintf(f,"volume=%d\nrepeat=%d\n",gain,repeat);
        else while (fgets(s,sizeof(s),f)) {
            if (!strncmp(s,"volume=",7)) gain=clamp(atoi(s+7),0,100);
            if (!strncmp(s,"repeat=",7)) repeat=!!atoi(s+7);
        }
        fclose(f);
    }
    saved_gain=gain;
    saved_repeat=repeat;
}

static void scrub(int x) {
    preview=(int)((double)clamp(x-11,0,seek_width())*(track->frames-1)/seek_width());
}

static void end_drag(void) {
    if (dragging==2 && track) seek_to(preview,resume);
    dragging=0;
}

static void input(desk_event *e) {
    static int grip;
    int a=e->value;
    dirty=1;
    if (desk_scrolling(queue_bar(),e,&grip,&first)) return;
    int y=e->y-height+215;
    if (e->kind==DESK_SIZE) {
        end_drag();
        width=e->x;
        height=e->y;
    } else if (e->kind==DESK_DROP) {
        end_drag();
        const char *path=desk_drop_path();
        if (extension(path,".m3u")) open_list(path);
        else append(path);
    } else if (e->kind==DESK_KEY) {
        end_drag();
        if (a==15) add(0);
        else if (a==19) save_list();
        else if (a==12) add(1);
        else if (d2_command_key(a)=='s') shuffle();
        else if (a==D2_DELETE) remove_track(playing);
        else if (a==32 || a==13) toggle();
        else if (d2_command_key(a)=='r') repeat=!repeat;
        else if (a=='+' || a=='-') volume(gain+(a=='+'?5:-5));
        else if (a==D2_HOME || a==D2_END) first=a==D2_HOME?0:bottom();
        else if (a==D2_PAGE_UP || a==D2_PAGE_DOWN) first=clamp(visible_start()+(a==D2_PAGE_UP?-rows():rows()),0,bottom());
        else if (a==D2_UP_ARROW || a==D2_DOWN_ARROW) select_track(playing+(a==D2_UP_ARROW?-1:1));
        else if (track && (a==D2_LEFT_ARROW || a==D2_RIGHT_ARROW))
            seek_to(position()+(a==D2_LEFT_ARROW?-5:5)*track->rate,track->playing);
    } else if (e->kind==DESK_WHEEL) first=clamp(visible_start()-a,0,bottom());
    else if (e->kind==DESK_CLICK || e->kind==DESK_DOUBLE) {
        end_drag();
        if (a==BACK) select_track(playing-1);
        else if (a==PLAY) toggle();
        else if (a==NEXT) select_track(playing+1);
        else if (a==LOOP) repeat=!repeat;
        else if (a==ADD) add(0);
        else if (a==SHUFFLE) shuffle();
        else if (a==OPEN_LIST) add(1);
        else if (a==SAVE_LIST) save_list();
        else if (a>=DROP) { if (e->kind==DESK_CLICK) remove_track(a-DROP); }
        else if (a>=ROW && a-ROW<count) select_track(a-ROW);
        else if (track && y>=102 && y<121 && e->x>=9 && e->x<width-131) {
            resume=track->playing;
            stop_playback();
            dragging=2;
            scrub(e->x);
        } else if (y>=181 && y<207 && e->x>=90 && e->x<width-62) {
            dragging=1;
            volume((e->x-96)*100/volume_width());
        }
    } else if (e->kind==DESK_DRAG && dragging==1) volume((e->x-96)*100/volume_width());
    else if (e->kind==DESK_DRAG && dragging==2) scrub(e->x);
    else if (e->kind==DESK_RELEASE || (e->kind==DESK_FOCUS && !a)) end_drag();
}

int main(void) {
    char name[LINE];
    preferences(0);
    int caps=d2_audio_caps();
    available=caps>0 && (caps&D2_AUDIO_STREAM);
    srand(d2_millis());
    if (pek_argument(name)>0) {
        char path[LINE];
        if (pek_path(path,name)) error_box(FS_INVALID);
        else if (extension(path,".m3u")) open_list(path);
        else play_file(path);
    }
    for (;;) {
        pump();
        if (dirty && show()<0) return 1;
        dirty=0;
        desk_event e;
        int n=desk_poll(&e);
        if (n<0) return 1;
        if (!n) { d2_sleep_ms(track && track->playing?16:30); continue; }
        do {
            if (e.kind==DESK_CLOSE || (e.kind==DESK_KEY && e.value==27)) {
                clear_track();
                preferences(1);
                return 0;
            }
            input(&e);
        } while (desk_poll(&e)>0);
    }
}
