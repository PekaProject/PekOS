#include <desk.h>
#include "../video/player.h"

enum { OPEN=1, BACK, PLAY, FORWARD, SOUND, TIMELINE, VOLUME };
static desk_canvas canvas,packet;
static uint8_t pixels[FRAME_BYTES],sending[FRAME_BYTES];
static int pending,queued;
static unsigned last_input,last_send;
static char path[256];
static int drag,preview,was_paused,opening,replace,loaded,loading;

static int clamp(int x,int max) {
    return x<0?0:x>max?max:x;
}

enum { PANEL=46, NIGHT=26, TRACK=32, WHITE=30, GREEN=34 };
static int full,available,visible;
static unsigned revealed,click_time;

static int panel_y(void) {
    return full?HEIGHT-PANEL:HEIGHT;
}

static void slider(desk_view *v,int x,int y,int width,int pos,int color) {
    desk_rect(v,x,y,width,3,TRACK);
    if (pos) desk_rect(v,x,y,pos,3,color);
    desk_rect(v,x+pos-2,y-2,5,7,WHITE);
    desk_rect(v,x+pos-3,y-1,7,5,WHITE);
}

static void triangle(desk_view *v,int x,int y,int direction,int color) {
    for (int i=0;i<5;i++)
        desk_rect(v,x+direction*(2*i-4),y-5+i,2,11-2*i,color);
}

static void panel(desk_view *v) {
    int y=panel_y(),mid=y+28;
    int at=drag==TIMELINE?preview:player.frame;
    int duration=player.total/25,seconds=player.ended && !drag?duration:at/25;
    int pos=player.total>1?(int)(296.0*at/(player.total-1)):0;
    desk_rect(v,0,y,WIDTH,PANEL,NIGHT);
    slider(v,12,y+7,296,pos,DESK_ACCENT);

    /* Open, seek and play. The whole area around each glyph accepts clicks. */
    desk_rect(v,11,mid-6,7,3,DESK_ACCENT);
    desk_rect(v,11,mid-4,16,10,DESK_ACCENT);
    desk_rect(v,13,mid-2,12,2,NIGHT);
    desk_rect(v,37,mid-8,1,17,TRACK);
    triangle(v,56,mid,-1,WHITE);
    desk_rect(v,48,mid-5,2,11,WHITE);
    triangle(v,108,mid,1,WHITE);
    desk_rect(v,116,mid-5,2,11,WHITE);
    desk_rect(v,73,mid-12,20,25,DESK_ACCENT);
    desk_rect(v,71,mid-10,24,21,DESK_ACCENT);
    if (player.paused || !loaded) triangle(v,84,mid,1,NIGHT);
    else {
        desk_rect(v,78,mid-5,3,11,NIGHT);
        desk_rect(v,85,mid-5,3,11,NIGHT);
    }
    char text[32];
    snprintf(text,sizeof(text),"%d:%02d / %d:%02d",seconds/60,seconds%60,duration/60,duration%60);
    desk_label(v,128,mid-7,text,WHITE);
    if (player.audio) {
        int gain=player.muted?0:player.volume;
        desk_rect(v,211,mid-2,4,6,WHITE);
        for (int i=0;i<3;i++) desk_rect(v,215+i*2,mid-3-i,2,8+2*i,WHITE);
        if (gain) {
            desk_rect(v,223,mid-2,2,6,WHITE);
            desk_rect(v,227,mid-4,2,10,WHITE);
        } else desk_label(v,222,mid-7,"×",DESK_ACCENT);
        slider(v,236,mid-1,42,42*gain/100,GREEN);
    }
    if (available) {
        for (int dx=-1;dx<=1;dx+=2) for (int dy=-1;dy<=1;dy+=2) {
            int x=300+dx*(full?2:7),cy=mid+dy*(full?1:6);
            int sx=full?dx:-dx,sy=full?dy:-dy;
            desk_rect(v,x+(sx<0?-4:0),cy,6,2,WHITE);
            desk_rect(v,x,cy+(sy<0?-4:0),2,6,WHITE);
        }
    }
    if (!full) {
        desk_hint(v,0,y+16,37,24,"Открыть видео  Ctrl+O");
        desk_hint(v,37,y+16,31,24,"Назад на 5 секунд");
        desk_hint(v,68,y+16,31,24,"Воспроизведение / пауза");
        desk_hint(v,99,y+16,27,24,"Вперёд на 5 секунд");
        if (player.audio) desk_hint(v,206,y+16,26,24,"Включить / выключить звук  M");
        if (available) desk_hint(v,286,y+16,34,24,"Полный экран  F");
    }
}

static void toggle_screen(void) {
    if (!available || !loaded) return;
    if (drag==TIMELINE) player.paused=was_paused;
    drag=0;
    full=!full;
    revealed=d2_millis()-1600;
    click_time=0;
}

static int show_panel(void) {
    return !full || player.paused || drag || d2_millis()-revealed<1600;
}

/* The desktop consumes one message at a time. Never block audio while a
 * modal dialog is open. Keep only the newest complete frame waiting. */
static int flush(void) {
    if (!queued && !pending) return 0;
    unsigned now=d2_millis();
    if (pending && now-last_send<3) return 0;
    last_send=now;
    if (!pending) {
        memcpy(&packet,&canvas,offsetof(desk_canvas,data));
        memcpy(sending,pixels,sizeof(sending));
        pending=FRAME_BYTES;
        queued=0;
    }
    if (!packet.bytes) {
        packet.first=FRAME_BYTES-pending;
        packet.bytes=pending>DESK_PIXELS?DESK_PIXELS:pending;
        memcpy(packet.data,sending+packet.first,packet.bytes);
    }
    int rc=d2_post(0,&packet,offsetof(desk_canvas,data)+packet.bytes);
    if (rc==-16) return 0;
    if (rc<0) return rc;
    pending-=packet.bytes;
    packet.bytes=0;
    return 0;
}

int present(const uint8_t *frame) {
    desk_view *v=&canvas.view;
    char s[80];
    if (frame) {
        if (!loaded) desk_document(path);
        memcpy(pixels,frame,sizeof(pixels));
        loading=0;
        loaded=1;
    }
    strcpy(s,"Видео");
    if (loaded) snprintf(s,sizeof(s),"%s  -  Видео",pek_leaf(path));
    desk_begin(v,s,WIDTH,full?HEIGHT:HEIGHT+PANEL);
    v->features=DESK_TRACK|DESK_ILLUSTRATION|DESK_ON_CLOSE|DESK_ON_FOCUS;
    desk_accept(v,"MPG MPEG",1);
    if (full) v->features|=DESK_FULLSCREEN;
    if (!loaded) {
        desk_rect(v,0,0,WIDTH,HEIGHT,NIGHT);
        desk_label(v,loading?117:84,93,loading?"Загрузка...":"Откройте видео MPEG-1",WHITE);
    }
    visible=show_panel();
    if (visible) panel(v);
    if (!loaded) return desk_show(v);
    canvas.x=canvas.y=0;
    canvas.cols=canvas.w=WIDTH;
    canvas.rows=canvas.h=HEIGHT;
    v->content=DESK_BITMAP;
    queued=1;
    return flush();
}

static void toggle(void) {
    if (!loaded) opening=1;
    else {
        if (player.ended) seek_to(0);
        player.paused=!player.paused;
    }
}

static void action(int id) {
    int at=player.target<0?player.frame:player.target;
    if (id==OPEN) {
        click_time=0;
        was_paused=player.paused;
        player.paused=opening=1;
    } else if (id==PLAY) toggle();
    else if (id==SOUND) player.muted=!player.muted;
    else if (loaded && (id==BACK || id==FORWARD)) seek_to(at+(id==BACK?-125:125));
}

static void move(int x) {
    if (drag==TIMELINE) preview=(int)((player.total-1)*(double)clamp(x-12,296)/296+0.5);
    if (drag==VOLUME) volume((clamp(x-236,42)*100+21)/42);
}

static void press(desk_event e) {
    if (!visible || e.y<panel_y()) {
        if (!loaded) action(OPEN);
        else if (e.kind==DESK_DOUBLE && available) toggle_screen();
        else click_time=d2_millis();
        return;
    }
    int x=e.x;
    if (e.y<panel_y()+16) {
        if (loaded) {
            drag=TIMELINE;
            was_paused=player.paused;
            player.paused=1;
            move(x);
        }
    } else if (x<37) action(OPEN);
    else if (x<68) action(BACK);
    else if (x<99) action(PLAY);
    else if (x<126) action(FORWARD);
    else if (x>=286) toggle_screen();
    else if (player.audio && x>=232) {
        drag=VOLUME;
        move(x);
    } else if (player.audio && x>=206) action(SOUND);
}

static void input(desk_event e) {
    int k=e.value;
    if (e.kind==DESK_FOCUS) {
        available=(e.x&DESK_FULLSCREEN)!=0;
        if (!k) click_time=0;
    }
    if (e.kind==DESK_DROP) {
        strcpy(path,desk_drop_path());
        replace=player.stop=1;
    } else if (e.kind==DESK_CLOSE) player.stop=1;
    else if (e.kind==DESK_KEY && k==27) {
        if (full) toggle_screen();
        else player.stop=1;
    } else if (loading) return;
    else if (e.kind==DESK_RELEASE || (e.kind==DESK_FOCUS && !k)) {
        if (drag==TIMELINE) {
            seek_to(preview);
            player.paused=was_paused;
        }
        drag=0;
    } else if (e.kind==DESK_DRAG) move(e.x);
    else if (e.kind==DESK_CLICK || e.kind==DESK_DOUBLE) press(e);
    else if (!drag && e.kind==DESK_WHEEL) volume(player.volume+k*5);
    else if (!drag && e.kind==DESK_KEY) {
        click_time=0;
        if (k==32 || k==13) toggle();
        else if (k==15) action(OPEN);
        else if (k==D2_LEFT_ARROW || k==D2_RIGHT_ARROW) action(k==D2_LEFT_ARROW?BACK:FORWARD);
        else if (k==D2_UP_ARROW || k=='+') volume(player.volume+5);
        else if (k==D2_DOWN_ARROW || k=='-') volume(player.volume-5);
        else if (k==D2_HOME && loaded) seek_to(0);
        else if (k==D2_END && loaded) seek_to(player.total-1);
        else if (d2_command_key(k)=='m') action(SOUND);
        else if (d2_command_key(k)=='f') toggle_screen();
    }
}

void controls(void) {
    if (flush()<0) {
        player.stop=1;
        return;
    }
    if (opening) {
        char name[256];
        opening=0;
        if (desk_choose("Открыть видео",path,"MPG MPEG",name)==1 && *name) {
            strcpy(path,name);
            replace=player.stop=1;
        } else player.paused=was_paused;
        return;
    }
    /* Receiving a message yields the CPU to the kernel, even on an empty queue. */
    unsigned now=d2_millis();
    if (now-last_input<14) return;
    last_input=now;
    desk_event e;
    int n,dirty=0;
    while ((n=desk_poll(&e))>0) {
        if (e.kind==DESK_MOVE) { revealed=now; continue; }
        if (e.kind==DESK_WHEEL || e.kind==DESK_DRAG || e.kind==DESK_KEY) revealed=now;
        input(e);
        if (player.stop || opening) return;
        dirty=1;
    }
    /* Desk reports the second press as a double click within 425 ms. */
    if (click_time && d2_millis()-click_time>=425) {
        click_time=0;
        toggle();
        dirty=1;
    }
    if (visible!=show_panel()) dirty=1;
    if (n<0 || (dirty && player.target<0 && present(NULL)<0)) player.stop=1;
}

int main(void) {
    int given=pek_argument(path)>0;
    if (!given) strcpy(path,"C:/");
    for (;;) {
        full=click_time=loaded=drag=replace=pending=queued=0;
        player=(Player){.paused=1,.target=-1,.volume=player.volume,.muted=player.muted};
        FILE *file=given?fopen(path,"rb"):NULL;
        const char *error=given?"Не удалось открыть видео":NULL;
        if (file) {
            loading=1;
            if (present(NULL)<0) { fclose(file); return 1; }
            play(file);
            fclose(file);
            if (replace) { given=1; continue; }
            if (!video_error || player.stop) return 0;
            error=video_error;
        }
        player=(Player){.paused=1,.target=-1,.volume=player.volume,.muted=player.muted};
        full=loaded=loading=pending=queued=0;
        if (present(NULL)<0) return 1;
        if (error) desk_ask(DESK_ALERT,error,path,NULL);
        while (!player.stop) {
            controls();
            d2_sleep_ms(15);
        }
        if (!replace) return 0;
        given=1;
    }
}
