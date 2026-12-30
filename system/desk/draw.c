/* Clip even external windows in guest pixel coordinates. */
#define DESK_DRAW
#include "ui.h"
#include "../os/pekfont.h"
#include "themes.h"

/* Reuse the process's buffer during mode changes to stay within the memory budget. */
#ifdef PEK_INSTALLER
static d2_u8 pixels[640*400];
#else
static d2_u8 pixels[MAX_W*MAX_H];
#endif
static int left,top,right,bottom;
int theme;

int flip(void) { return d2_present_frame(W,H,D2_INDEX8,pixels,palette); }

#ifndef PEK_INSTALLER
/* Desk uses a pitch of at least 640. Pack the visible rows for the native mode. */
int flip_fullscreen(void) {
    for (int y=1;y<200;y++) __builtin_memcpy(pixels+y*320,pixels+y*W,320);
    return d2_present_frame(320,200,D2_INDEX8,pixels,palette);
}
#endif

void clip(int x,int y,int w,int h) {
    left=max(x,0);
    top=max(y,0);
    right=min(W,x+w);
    bottom=min(H,y+h);
}

void rect(int x,int y,int w,int h,int color) {
    int x1=min(right,x+w),y1=min(bottom,y+h);
    x=max(x,left);
    y=max(y,top);
    if (x>=x1 || y>=y1) return;
    if (x==0 && x1==W) {
        __builtin_memset(pixels+y*W,color,(y1-y)*W);
        return;
    }
    for (int j=y;j<y1;j++) __builtin_memset(pixels+j*W+x,color,x1-x);
}

static inline void dot(int x,int y,int color) {
    if (x>=left && x<right && y>=top && y<bottom) pixels[y*W+x]=color;
}

void box(int x,int y,int w,int h,int color,int edge) {
    rect(x,y,w,h,edge);
    rect(x+1,y+1,w-2,h-2,color);
}

static void letter(int x,int y,int index,int color) {
    const unsigned char *data=font[index];
    if (x>=left && x+8<=right && y>=top && y+16<=bottom) {
        /* One bounds check per glyph is enough inside the window. */
        for (int r=0;r<16;r++) {
            unsigned bits=data[r];
            if (!bits) continue;
            d2_u8 *p=pixels+(y+r)*W+x;
            if (bits&128) p[0]=color;
            if (bits&64) p[1]=color;
            if (bits&32) p[2]=color;
            if (bits&16) p[3]=color;
            if (bits&8) p[4]=color;
            if (bits&4) p[5]=color;
            if (bits&2) p[6]=color;
            if (bits&1) p[7]=color;
        }
        return;
    }
    for (int r=0;r<16;r++)
        for (int i=0,bits=data[r];bits;i++,bits=(bits<<1)&255)
            if (bits&128) dot(x+i,y+r,color);
}

static void glyph(int x,int y,const unsigned char *data,int stride,int color,int cols,int scale) {
    for (int j=0;j<16;j++) {
        unsigned mask=(data[0]<<8)|(cols==2?data[1]:0);
        data+=stride;
        for (int i=0;mask;i++,mask=(mask<<1)&65535) if (mask&32768) {
            if (scale==1) dot(x+i,y+j,color);
            else rect(x+i*2,y+j*2,2,2,color);
        }
    }
}

static int advance(unsigned ch) {
    int index=local_glyph(ch);
    return index<0?8*cell_width(ch):metrics[index]&15;
}

int text_width(const char *s) {
    int w=0;
    while (*s && *s!='\n') w+=advance(utf8_get(&s));
    return w;
}
/* Keep the extension visible when shortening a name. It identifies the file type. */
void short_name(char *dst,const char *name,int width) {
    if (text_width(name)<=width) { strcpy(dst,name); return; }
    int dots=text_width("...");
    if (width<dots) { *dst=0; return; }
    const char *suffix=strrchr(name,'.');
    if (!suffix || suffix==name || strlen(suffix)>5 || text_width(suffix+1)+dots+16>width)
        suffix="";
    else suffix++;
    int room=width-dots-text_width(suffix);
    int limit=FS_NAMES-4-strlen(suffix);
    const char *s=name;
    while (*s) {
        const char *next=s;
        room-=advance(utf8_get(&next));
        if (room<0 || next-name>limit) break;
        s=next;
    }
    memcpy(dst,name,s-name);
    strcpy(dst+(s-name),"...");
    strcat(dst,suffix);
}


void draw_string(int x,int y,const char *s,int color,int width,int fixed,int scale) {
    int end=min(right,x+width),prev=x;
    while (*s && *s!='\n') {
        int ch=utf8_get(&s),index=local_glyph(ch);
        if (index<0) {
            int n;
            const d2_glyph *g=lookup_glyph(ch,&n);
            if (x+8*n*scale>end) break;
            glyph(n?x:prev,y,(const unsigned char *)g->mask,2,color,n?n:max(1,(x-prev)/(8*scale)),scale);
            if (!n) continue;
            prev=x;
            x+=n*8*scale;
        } else {
            int m=metrics[index],w=scale*(fixed?8:(m&15));
            if (x+w>end) break;
            if (index) {
                int start=x-(fixed?0:scale*(m>>4));
                if (scale==1) letter(start,y,index,color);
                else glyph(start,y,font[index],1,color,1,scale);
            }
            prev=x;
            x+=w;
        }
    }
}

void label(int x,int y,const char *s,int color,int width,int bold) {
    (void)bold;
    draw_string(x,y,s,color,width,0,1);
}

void mono(int x,int y,const char *s,int color,int width,int bold) {
    (void)bold;
    draw_string(x,y,s,color,width,1,1);
}

void middle(int cx,int y,const char *s,int color,int width) {
    label(cx-min(text_width(s),width)/2,y,s,color,width,0);
}

void tile(int x,int y,int w,int h,int color,int r) {
    if (w<=0 || h<=0) return;
    if (w<2*r || h<2*r) { rect(x,y,w,h,color); return; }
    rect(x,y+r,w,h-2*r,color);
    for (int j=0;j<r;j++) {
        rect(x+r-j,y+j,w-2*(r-j),1,color);
        rect(x+r-j,y+h-j-1,w-2*(r-j),1,color);
    }
}

void panel(int x,int y,int w,int h,int color) {
    tile(x+3,y+3,w,h,SHADOW,3);
    tile(x,y,w,h,BORDER,4);
    tile(x+1,y+1,w-2,h-2,color,3);
}

void sized_button(int x,int y,int w,int h,const char *s,int down) {
    tile(x,y,w,h,down?RIM:EDGE,2);
    tile(x+1,y+1,w-2,h-2,down?ACCENT:FACE,1);
    int ink=down?CAPTION:INK;
    if (h>=48 && 2*text_width(s)<=w-6)
        draw_string(x+w/2-text_width(s),y+(h-32)/2,s,ink,w-4,0,2);
    else middle(x+w/2,y+(h-16)/2,s,ink,w-4);
}

void button(int x,int y,int w,const char *s,int down) {
    sized_button(x,y,w,21,s,down);
}

/* The installer needs only the window surface, text and buttons. */
#ifndef PEK_INSTALLER
/* Prefer complete path components when only the tail fits. */
void path_label(int x,int y,int width,const char *path) {
    int size=text_width(path);
    if (size>width) {
        int dots=text_width("...");
        width-=dots;
        while (*path && size>width) size-=advance(utf8_get(&path));
        const char *slash=strchr(path,'/');
        if (slash && slash[1]) path=slash;
        label(x,y,"...",SLATE,dots,0);
        x+=dots;
    }
    label(x,y,path,INK,width,0);
}

Viewport fit_view(int width,int height,int w,int h) {
    int a=width,b=height;
    if (width*h>height*w) a=height*w/h;
    else b=width*h/w;
    a=max(a,w); b=max(b,h);
    return (Viewport){max(0,(width-a)/2),max(0,(height-b)/2),a,b};
}

int view_coord(int pos,int size,int scaled) {
    return pos<0?-1:pos*size/scaled;
}

/* Expand from the bottom right so unread pixels stay intact. */
void enlarge(int x,int y,int w,int h,Viewport area) {
    if (w==area.w && h==area.h) return;
    if (x<0 || y<0 || x+area.w>W || y+area.h>H) return;
    unsigned short src[MAX_W];
    for (int i=0;i<area.w;i++) src[i]=i*w/area.w;
    int last=-1;
    for (int j=area.h-1;j>=0;j--) {
        int row=j*h/area.h;
        d2_u8 *out=pixels+(y+j)*W+x;
        if (row==last) __builtin_memcpy(out,out+W,area.w);
        else {
            d2_u8 *in=pixels+(y+row)*W+x;
            for (int i=area.w-1;i>=0;i--) out[i]=in[src[i]];
            last=row;
        }
    }
}

/* Load only the requested size. The validated cache contains ready-to-draw spans. */
/* Two bytes per span leave room for PNG previews at 1024x640. */
typedef struct { unsigned char n,color; } Run;
static Run *landscape;
static int runs;

/* In the smallest mode the same buffer holds both wallpaper and shortcuts. */
static int cached_selection=-2,cached_count;

void invalidate_desktop(void) { cached_selection=-2; }

int draw_desktop(int selected) {
    int bytes=W*BAR;
    int fits=W*H+bytes<=(int)sizeof(pixels);
    if (fits && cached_selection==selected) {
        __builtin_memcpy(pixels,pixels+W*H,bytes);
        return cached_count;
    }
    draw_background();
    int n=shortcuts_draw(selected);
    if (fits) {
        __builtin_memcpy(pixels+W*H,pixels,bytes);
        cached_selection=selected;
        cached_count=n;
    }
    return n;
}

void apply_theme(int index) {
    theme=clamp(index,0,THEMES-1);
    for (int i=0;i<64;i++) {
        unsigned rgb=styles[theme][i];
        palette[i][0]=rgb>>16;
        palette[i][1]=rgb>>8;
        palette[i][2]=rgb;
    }
}

#ifndef PEK_INSTALLER
static void color_option(const char *key,const char *value) {
    static const char *names[]={"accent","caption","paper","face","ink","panel",
                                "light","selection","highlight","link","terminal","text"};
    static const int ids[]={ACCENT,CAPTION,CANVAS,FACE,INK,TRAY,LIGHT,SELECT,TINT,SEA,NIGHT,TERM_INK};
    if (*value=='#') value++;
    if (strlen(value)!=6) return;
    unsigned rgb=0;
    for (int i=0;i<6;i++) {
        int c=value[i]|32;
        if (c>='a' && c<='f') rgb=rgb*16+c-'a'+10;
        else if (c>='0' && c<='9') rgb=rgb*16+c-'0';
        else return;
    }
    for (int i=0;i<12;i++) if (!strcasecmp(key,names[i])) {
        palette[ids[i]][0]=rgb>>16;
        palette[ids[i]][1]=rgb>>8;
        palette[ids[i]][2]=rgb;
        return;
    }
}

void load_colors(void) {
    if (system_drive) ini_load("C:/home/themes/palette.ini",color_option);
}
#endif

static int decode(const unsigned char *data,unsigned bytes) {
    if (bytes<=32) return 0;
    Run *out=malloc((bytes-32+W*BAR/255)*sizeof(Run));
    if (!out) return 0;
    unsigned pixels=0,i=32;
    int count=0;
    while (i<bytes) {
        unsigned token=data[i++],color=data[token&31],n=token>>5;
        if (!n && i<bytes) n=data[i++];
        if (!n && i+2<=bytes) { n=data[i]+256u*data[i+1]; i+=2; }
        if (!n || color>63 || n>W*BAR-pixels) { free(out); return 0; }
        pixels+=n;
        while (n>255) {
            out[count++]=(Run){255,color};
            n-=255;
        }
        if (count && out[count-1].color==color && out[count-1].n+n<=255) out[count-1].n+=n;
        else out[count++]=(Run){n,color};
    }
    if (pixels!=(unsigned)(W*BAR)) { free(out); return 0; }
    landscape=realloc(out,count*sizeof(Run));
    if (!landscape) landscape=out;
    runs=count;
    return 1;
}

void load_coast(int mode) {
    free(landscape);
    landscape=NULL;
    runs=0;
    if (mode<0 || mode>3) return;
    if (theme==WINTER) {
        /* At 640x400 draw_desktop already caches the entire background. */
        if (W==640) return;
        clip(0,0,W,BAR);
        winter();
        /* Use the same span cache as the other themes, even at 1024x640. */
        int count=1;
        for (int i=1;i<W*BAR;i++) count+=pixels[i]!=pixels[i-1];
        landscape=malloc((count+W*BAR/255)*sizeof(Run));
        if (!landscape) return;
        for (int i=0;i<W*BAR;i++) {
            if (runs && landscape[runs-1].color==pixels[i] && landscape[runs-1].n<255)
                landscape[runs-1].n++;
            else landscape[runs++]=(Run){1,pixels[i]};
        }
        return;
    }
    FILE *f=fopen(system_drive?"C:/SYS/COAST.PWA":"A:/SYS/COAST.PWA","rb");
    if (!f) return;
    unsigned char head[28];
    if (fread(head,1,sizeof(head),f)==sizeof(head) && !memcmp(head,"PWA1",4)) {
        unsigned off=sizeof(head),size=0;
        for (int i=0;i<=theme*4+mode;i++) {
            off+=size;
            size=head[4+i*2]+256u*head[5+i*2];
        }
        if (size>32 && size<=16384 && !fseek(f,off,SEEK_SET)) {
            unsigned char *data=malloc(size);
            if (data && fread(data,1,size,f)==size) decode(data,size);
            free(data);
        }
    }
    fclose(f);
}

void coast(void) {
    if (!landscape && theme==WINTER) { winter(); return; }
    if (!landscape) { rect(0,0,W,BAR,48); return; }
    d2_u8 *p=pixels;
    for (int i=0;i<runs;i++) {
        int n=landscape[i].n;
        __builtin_memset(p,landscape[i].color,n);
        p+=n;
    }
}

void line(int x,int y,int x1,int y1,int color) {
    int dx=x1-x,dy=y1-y,n=max(abs(dx),abs(dy));
    if (!n) { dot(x,y,color); return; }
    for (int i=0;i<=n;i++) dot(x+dx*i/n,y+dy*i/n,color);
}

void bevel(int x,int y,int w,int h,int bg,int down) {
    int lo=down?LIGHT:SHADE,hi=down?SHADE:LIGHT;
    rect(x+1,y+1,w-2,h-2,bg);
    rect(x,y,w,1,hi);
    rect(x,y,1,h,hi);
    rect(x+1,y+h-1,w-1,1,lo);
    rect(x+w-1,y+1,1,h-1,lo);
}

void icon(int x,int y,int id,int small) {
#ifndef PEK_INSTALLER
    if (id>=FIRST_CUSTOM) { custom_icon(x,y,id,small); return; }
#endif
    if ((unsigned)id>=sizeof(icons)/sizeof(icons[0])) id=ICON_PROGRAM;
    const d2_u8 *p=small?mini[id]:icons[id];
    int size=small?16:32;
    int x0=max(x,left),x1=min(x+size,right),y0=max(y,top),y1=min(y+size,bottom);
    if (x0>=x1 || y0>=y1) return;
    for (int j=y0;j<y1;j++) {
        const d2_u8 *row=p+(j-y)*size+(x0-x);
        d2_u8 *dst=pixels+j*W+x0;
        for (int i=0;i<x1-x0;i++) if (row[i]) dst[i]=row[i];
    }
}

/* Leave every fourth pixel untouched so custom backgrounds show through. */
void drag_icon(int x,int y,int id,int small) {
    d2_u8 saved[16*16];
    int n=0,size=small?16:32;
    for (int j=0;j<size;j+=2) for (int i=(j&2)>>1;i<size;i+=2)
        if (inside(x+i,y+j,left,top,right-left,bottom-top)) saved[n++]=pixels[(y+j)*W+x+i];
    icon(x,y,id,small);
    n=0;
    for (int j=0;j<size;j+=2) for (int i=(j&2)>>1;i<size;i+=2)
        if (inside(x+i,y+j,left,top,right-left,bottom-top)) pixels[(y+j)*W+x+i]=saved[n++];
}

void bitmap(int x,int y,int w,int h,const unsigned char *data,int cols,int rows) {
    int x0=max(x,left),x1=min(x+w,right),y0=max(y,top),y1=min(y+h,bottom);
    if (x0>=x1 || y0>=y1) return;
    if (w==cols && h==rows) {
        for (int j=y0;j<y1;j++)
            __builtin_memcpy(pixels+j*W+x0,data+(j-y)*cols+(x0-x),x1-x0);
        return;
    }
    unsigned short src[MAX_W];
    for (int i=x0;i<x1;i++) src[i]=(i-x)*cols/w;
    int last=-1;
    for (int j=y0;j<y1;j++) {
        int row=(j-y)*rows/h;
        if (row==last) __builtin_memcpy(pixels+j*W+x0,pixels+(j-1)*W+x0,x1-x0);
        else {
            const unsigned char *line=data+cols*row;
            for (int i=x0;i<x1;i++) pixels[j*W+i]=line[src[i]];
            last=row;
        }
    }
}


/* Use spare palette entries for exact colors from the visible lines. */
static unsigned used_colors;
void terminal_palette(void) { used_colors=0; }

static int nearest(int r,int g,int b) {
    return 64+((r+25)/51)*30+((g+25)/51)*5+(b*4+127)/255;
}

static int ink(unsigned color) {
    if (color&D2_INDEX) return color&255;
    int r=color>>16&255,g=color>>8&255,b=color&255;
    int id=nearest(r,g,b);
    if (palette[id][0]==r && palette[id][1]==g && palette[id][2]==b) return id;
    for (unsigned i=244;i<244+used_colors;i++)
        if (palette[i][0]==r && palette[i][1]==g && palette[i][2]==b) return i;
    if (used_colors==12) return id;
    id=244+used_colors++;
    palette[id][0]=r;
    palette[id][1]=g;
    palette[id][2]=b;
    return id;
}

void draw_cells(int x,int y,const d2_cell *cells,int width) {
    for (int i=0;i<width;i++,x+=8) {
        const d2_cell *c=cells+i;
        unsigned s=c->symbol,style=c->fg;
        if (!s) continue;
        int bg=ink(c->bg);
        if (bg!=NIGHT) rect(x,y,8,16,bg);
        if (s==D2_LOCAL && !(style&(D2_UNDERLINE|D2_STRIKE)) && !c->mark) continue;
        int fg=ink(style),local=s&D2_LOCAL,id=s&0x1fffff,half=(s&D2_TRAIL)!=0;
        if (style&D2_DIM) {
            const unsigned char *a=palette[fg],*b=palette[bg];
            fg=nearest((a[0]+b[0])/2,(a[1]+b[1])/2,(a[2]+b[2])/2);
        }
        if (local && !c->mark && !(style&(D2_UNDERLINE|D2_STRIKE|D2_BOLD|D2_ITALIC))) {
            letter(x,y,id,fg);
            continue;
        }
        d2_glyph base;
        if (!local) base=*lookup_glyph(id,NULL);
        const d2_glyph *mark=c->mark?lookup_glyph(c->mark,NULL):NULL;
        for (int j=0;j<16;j++) {
            int mask=local?font[id][j]:base.mask[j][half];
            if (mark) mask|=mark->mask[j][half];
            if (style&D2_BOLD) mask|=mask>>1;
            if ((style&D2_ITALIC) && j<6) mask>>=1;
            if (((style&D2_UNDERLINE) && j==14) || ((style&D2_STRIKE) && j==8)) mask=255;
            for (int k=0;mask;k++,mask=(mask<<1)&255)
                if (mask&128) dot(x+k,y+j,fg);
        }
    }
}
void frame(Window *v,int active) {
    int x=v->x,y=v->y,w=v->w,h=v->h;
    panel(x,y,w,h,v->type==ABOUT?CANVAS:FACE);
    if (v->type==ABOUT) { heading(x,y,w,v->title); return; }
    int ink=title_bar(x,y,w,active,3,v->hot,v->maximized);
    icon(x+8,y+5,v->icon,1);
    label(x+31,y+5,v->title,ink,w-100-(v->busy?60:0),0);
    if (v->busy) label(x+w-125,y+5,"Занято",ink,56,0);
}

int byte_at(const char *s,int col) {
    return cell_offset(s,col);
}

void input_set(Field *f,const char *value) {
    snprintf(f->value,LINE,"%s",value);
    f->at=strlen(f->value);
    f->selected=1;
}

int input_key(Field *f,int k) {
    char *s=f->value;
    int n=strlen(s),at=f->at;
    if (k==1) { f->selected=1; f->at=n; return 1; }
    if (f->selected && (k==8 || k==D2_DELETE || (k>=32 && k<=0x10ffff))) {
        s[0]=0;
        f->at=n=at=0;
    }
    f->selected=0;
    if (k==D2_HOME) f->at=0;
    else if (k==D2_END) f->at=n;
    else if ((k==D2_LEFT_ARROW || k==8) && at>0) {
        do { f->at--; } while (f->at && (s[f->at]&192)==128);
        if (k==8) memmove(s+f->at,s+at,n-at+1);
    } else if ((k==D2_RIGHT_ARROW || k==D2_DELETE) && at<n) {
        int end=at;
        do { end++; } while (end<n && (s[end]&192)==128);
        if (k==D2_DELETE) memmove(s+at,s+end,n-end+1);
        else f->at=end;
    } else if (k>=32 && k<=0x10ffff) {
        char bytes[4];
        int len=utf8_put(bytes,k);
        if (n+len>=LINE) return 0;
        memmove(s+at+len,s+at,n-at+1);
        memcpy(s+at,bytes,len);
        f->at+=len;
    }
    return 1;
}

void input_draw(Field *f,int x,int y,int w,int fg,int bg) {
    char save=f->value[f->at];
    f->value[f->at]=0;
    int pos=cells_in(f->value),first=max(0,pos-w/8+1);
    f->value[f->at]=save;
    const char *s=f->value+byte_at(f->value,first);
    if (first) {
        const char *q=f->value;
        int n=0;
        while (q<s) n+=cell_width(utf8_get(&q));
        if (n<first) { n+=cell_width(utf8_get(&s)); first=n; }
    }
    rect(x,y,w,16,bg);
    if (f->selected) rect(x,y,min(w,cells_in(s)*8),16,SELECT);
    mono(x,y,s,f->selected?LIGHT:fg,w,0);
    if (!f->selected || !*s) rect(x+(pos-first)*8,y+1,1,14,fg);
}
#endif
