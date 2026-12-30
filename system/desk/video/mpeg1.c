/* Adapted from PL_MPEG by Dominic Szablewski, https://github.com/phoboslab/pl_mpeg
 * SPDX-License-Identifier: MIT. See LICENSE-PL_MPEG.txt. */

#include "mpeg.h"
#include "video_tables.h"

enum { INTRA=1, PREDICTED=2, BIDIRECTIONAL=3, COLS=WIDTH/16, ROWS=(HEIGHT+15)/16, BLOCKS=COLS*ROWS };

typedef struct {
    uint8_t y[BLOCKS*256],cb[BLOCKS*64],cr[BLOCKS*64];
    uint8_t changed[BLOCKS];
    unsigned id,base;
} Frame;

typedef struct {
    int x,y,shift,full,active;
} Motion;

static Frame frames[3],*older=&frames[0],*newer=&frames[1],*work=&frames[2];
static unsigned sequence,last_output;
static int type,scale,dc[3],ready,have_header;
static Motion forward,backward;
static uint8_t matrix[2][64];

void video_reset(void) {
    ready=have_header=0;
    sequence=last_output=0;
    memset(frames,0,sizeof(frames));
}

static int vlc(Bits *b,const VLC *table) {
    int pos=b->pos;
    if (pos>=b->end) {
        fail("Truncated MPEG code");
        return 0;
    }
    const uint8_t *p=b->data+(pos>>3);
    unsigned word=((unsigned)p[0]<<16|(unsigned)p[1]<<8|p[2])<<(pos&7);
    int index=0;
    for (;;) {
        VLC entry=table[index+((word>>23)&1)];
        pos++;
        if (entry.index<=0) {
            b->pos=pos;
            if (entry.index<0 || pos>b->end) {
                fail("Invalid MPEG code");
                return 0;
            }
            return entry.value;
        }
        word<<=1;
        index=entry.index;
    }
}

static void idct(int *block) {
    int
        b1, b3, b4, b6, b7, tmp1, tmp2, m0,
        x0, x1, x2, x3, x4, y3, y4, y5, y6, y7;

    // Transform columns
    for (int i = 0; i < 8; ++i) {
        if (!(block[i+8]|block[i+16]|block[i+24]|block[i+32]|block[i+40]|block[i+48]|block[i+56])) {
            if (block[i]) {
                block[i+8]=block[i+16]=block[i+24]=block[i+32]=block[i+40]=block[i+48]=block[i+56]=block[i];
            }
            continue;
        }
        b1 = block[4 * 8 + i];
        b3 = block[2 * 8 + i] + block[6 * 8 + i];
        b4 = block[5 * 8 + i] - block[3 * 8 + i];
        tmp1 = block[1 * 8 + i] + block[7 * 8 + i];
        tmp2 = block[3 * 8 + i] + block[5 * 8 + i];
        b6 = block[1 * 8 + i] - block[7 * 8 + i];
        b7 = tmp1 + tmp2;
        m0 = block[0 * 8 + i];
        x4 = ((b6 * 473 - b4 * 196 + 128) >> 8) - b7;
        x0 = x4 - (((tmp1 - tmp2) * 362 + 128) >> 8);
        x1 = m0 - b1;
        x2 = (((block[2 * 8 + i] - block[6 * 8 + i]) * 362 + 128) >> 8) - b3;
        x3 = m0 + b1;
        y3 = x1 + x2;
        y4 = x3 + b3;
        y5 = x1 - x2;
        y6 = x3 - b3;
        y7 = -x0 - ((b4 * 473 + b6 * 196 + 128) >> 8);
        block[0 * 8 + i] = b7 + y4;
        block[1 * 8 + i] = x4 + y3;
        block[2 * 8 + i] = y5 - x0;
        block[3 * 8 + i] = y6 - y7;
        block[4 * 8 + i] = y6 + y7;
        block[5 * 8 + i] = x0 + y5;
        block[6 * 8 + i] = y3 - x4;
        block[7 * 8 + i] = y4 - b7;
    }

    // Transform rows
    for (int i = 0; i < 64; i += 8) {
        b1 = block[4 + i];
        b3 = block[2 + i] + block[6 + i];
        b4 = block[5 + i] - block[3 + i];
        tmp1 = block[1 + i] + block[7 + i];
        tmp2 = block[3 + i] + block[5 + i];
        b6 = block[1 + i] - block[7 + i];
        b7 = tmp1 + tmp2;
        m0 = block[0 + i];
        x4 = ((b6 * 473 - b4 * 196 + 128) >> 8) - b7;
        x0 = x4 - (((tmp1 - tmp2) * 362 + 128) >> 8);
        x1 = m0 - b1;
        x2 = (((block[2 + i] - block[6 + i]) * 362 + 128) >> 8) - b3;
        x3 = m0 + b1;
        y3 = x1 + x2;
        y4 = x3 + b3;
        y5 = x1 - x2;
        y6 = x3 - b3;
        y7 = -x0 - ((b4 * 473 + b6 * 196 + 128) >> 8);
        block[0 + i] = (b7 + y4 + 128) >> 8;
        block[1 + i] = (x4 + y3 + 128) >> 8;
        block[2 + i] = (y5 - x0 + 128) >> 8;
        block[3 + i] = (y6 - y7 + 128) >> 8;
        block[4 + i] = (y6 + y7 + 128) >> 8;
        block[5 + i] = (x0 + y5 + 128) >> 8;
        block[6 + i] = (y3 - x4 + 128) >> 8;
        block[7 + i] = (y4 - b7 + 128) >> 8;
    }
}

/* A nine-bit prefix usually covers the run, magnitude and sign. Reserve zero
 * for long codes and escapes. Two denotes the two-bit end of a block. */
static unsigned prefix[512];
static int levels[2][32][16][64];
static uint8_t cached[2][32];
static uint8_t clip[65536];

static void init_codes(void) {
    for (int i=0;i<256;i++) clip[i]=i;
    memset(clip+256,255,32768-256);
    for (int i=0;i<512;i++) {
        int index=0;
        for (int bit=8;bit>0;bit--) {
            VLC v=DCT_COEFF[index+((i>>bit)&1)];
            if (v.index>0) {
                index=v.index;
                continue;
            }
            if (v.value<=0) break;
            if (v.value==1) {
                if (!(i&128)) {
                    prefix[i]=2;
                    break;
                }
                bit--;
            }
            int level=v.value&255;
            if (level>7) break;
            if (i&(1<<(bit-1))) level=-level;
            prefix[i]=(10-bit)|(v.value&0xff00)|((level&15)<<16);
            break;
        }
    }
}

static int dequantize(int level,int intra,int pos) {
    level*=2;
    if (!intra) level+=level<0?-1:1;
    level=(level*scale*matrix[intra][pos])>>4;
    if (!(level&1)) level+=level>0?-1:1;
    if (level>2047) level=2047;
    if (level< -2048) level=-2048;
    return level*PREMULTIPLIER_MATRIX[pos];
}

static void cache_levels(int intra) {
    for (int i=-7;i<=7;i++) {
        for (int j=0;j<64;j++) levels[intra][scale][i&15][j]=dequantize(i,intra,j);
    }
    cached[intra][scale]=1;
}

static int escape(Bits *b,int *level) {
    int code=vlc(b,DCT_COEFF);
    if (code<0) {
        int run=bits(b,6);
        int x=bits(b,8);
        if (!x) x=bits(b,8);
        else if (x==128) x=(int)bits(b,8)-256;
        else if (x>128) x-=256;
        *level=x;
        return run;
    }
    *level=code&255;
    if (bits(b,1)) *level=-*level;
    return code>>8;
}

static int coefficients(Bits *b,int intra,int *block) {
    int n=intra;
    int pos=b->pos;
    if (pos>=b->end) return fail("Truncated MPEG block");
    int (*values)[64]=levels[intra][scale];
    if (!cached[intra][scale]) cache_levels(intra);
    /* The first coefficient in a predicted block has no end-of-block prefix. */
    if (!intra) {
        const uint8_t *p=b->data+(pos>>3);
        int first=((p[0]<<8|p[1])>>(14-(pos&7)))&3;
        if (first&2) {
            block[0]=values[first==2?1:15][0];
            pos+=2;
            n++;
        }
    }
    for (;;) {
        if (pos>=b->end) return fail("Truncated MPEG block");
        const uint8_t *p=b->data+(pos>>3);
        unsigned code=prefix[((p[0]<<8|p[1])>>(7-(pos&7)))&511];
        if (code==2) {
            b->pos=pos+2;
            return n;
        }
        if (code) {
            pos+=code&255;
            n+=(code>>8)&255;
            if (n>=64) return fail("Invalid MPEG run");
            int i=ZIG_ZAG[n++];
            block[i]=values[code>>16][i];
        } else {
            int level;
            b->pos=pos;
            n+=escape(b,&level);
            if (n>=64) return fail("Invalid MPEG escape");
            int i=ZIG_ZAG[n++];
            block[i]=dequantize(level,intra,i);
            pos=b->pos;
        }
    }
}

static inline uint8_t saturated(int value) {
    return clip[(uint16_t)value];
}

static void decode_block(Bits *b,int index,int intra,int mb) {
    int plane=index<4?0:index-3;
    int stride=plane?WIDTH/2:WIDTH;
    int x=(mb%COLS)*(plane?8:16),y=(mb/COLS)*(plane?8:16);
    uint8_t *dst=plane==1?work->cb:plane==2?work->cr:work->y;
    if (!plane) {
        x+=(index&1)*8;
        y+=(index>>1)*8;
    }
    dst+=y*stride+x;
    int block[64]={0};
    if (intra) {
        int count=vlc(b,DCT_SIZE[plane]);
        if (count) {
            int delta=bits(b,count);
            if (!(delta&(1<<(count-1)))) delta-=(1<<count)-1;
            dc[plane]+=delta;
        }
        block[0]=dc[plane]*256;
    }
    int n=coefficients(b,intra,block);
    if (n<0) return;
    if (n==1 && intra) {
        uint8_t value=saturated((block[0]+128)>>8);
        for (int i=0;i<8;i++) memset(dst+i*stride,value,8);
        return;
    }
    int add=(block[0]+128)>>8;
    if (n!=1) idct(block);
    for (int row=0;row<8;row++) {
        int *src=block+row*8;
        #pragma clang loop unroll(full)
        for (int i=0;i<8;i++) {
            int value=n==1?add:src[i];
            dst[i]=saturated(intra?value:value+dst[i]);
        }
        dst+=stride;
    }
}

static inline uint32_t load4(const uint8_t *p) {
    uint32_t x;
    __builtin_memcpy(&x,p,4);
    return x;
}

/* Round half-pixel predictions up, without a carry crossing a byte boundary. */
static inline uint32_t average(uint32_t a,uint32_t b) {
    return (a|b)-(((a^b)&0xfefefefeu)>>1);
}

static inline uint32_t bilinear(uint32_t a,uint32_t b,uint32_t c,uint32_t d) {
    const unsigned mask=0x03030303;
    unsigned low=(a&mask)+(b&mask)+(c&mask)+(d&mask)+0x02020202;
    return ((a&~mask)>>2)+((b&~mask)>>2)+((c&~mask)>>2)+((d&~mask)>>2)+((low>>2)&mask);
}

static void predict(uint8_t *dst,const uint8_t *src,int mb,int size,int dx,int dy,int blend) {
    int w=COLS*size,x=(mb%COLS)*size,y=(mb/COLS)*size;
    int sx=x+(dx>>1),sy=y+(dy>>1);
    if (sx<0 || sy<0 || sx+size+(dx&1)>w || sy+size+(dy&1)>ROWS*size) {
        fail("Invalid MPEG motion vector");
        return;
    }
    dst+=y*w+x;
    src+=sy*w+sx;
    int offset=(dy&1)?((dx&1)?-1:w):(dx&1);
    if (!blend && !offset) {
        if (size==16) {
            for (int i=0;i<16;i++) __builtin_memcpy(dst+i*w,src+i*w,16);
        } else {
            for (int i=0;i<8;i++) __builtin_memcpy(dst+i*w,src+i*w,8);
        }
        return;
    }
    for (int i=0;i<size;i++) {
        for (int j=0;j<size;j+=4) {
            const uint8_t *p=src+j;
            unsigned v=load4(p);
            if (offset<0) v=bilinear(v,load4(p+1),load4(p+w),load4(p+w+1));
            else if (offset) v=average(v,load4(p+offset));
            if (blend) v=average(v,load4(dst+j));
            __builtin_memcpy(dst+j,&v,4);
        }
        dst+=w;
        src+=w;
    }
}

static void compensate(int mb,Frame *src,const Motion *m,int blend) {
    int x=m->x*(1+m->full),y=m->y*(1+m->full);
    predict(work->y,src->y,mb,16,x,y,blend);
    predict(work->cb,src->cb,mb,8,x/2,y/2,blend);
    predict(work->cr,src->cr,mb,8,x/2,y/2,blend);
}

static void predict_block(int mb) {
    if (type==PREDICTED) {
        compensate(mb,newer,&forward,0);
    } else {
        if (forward.active) compensate(mb,older,&forward,0);
        if (!forward.active || backward.active) compensate(mb,newer,&backward,forward.active);
    }
}

static int motion_vector(Bits *b,int shift,int value) {
    int delta=vlc(b,MOTION);
    if (shift && delta) {
        int n=(((delta<0?-delta:delta)-1)<<shift)+(int)bits(b,shift)+1;
        delta=delta<0?-n:n;
    }
    int range=16<<shift;
    return ((value+delta+range)&(2*range-1))-range;
}

static void vector(Bits *b,Motion *m) {
    m->x=motion_vector(b,m->shift,m->x);
    m->y=motion_vector(b,m->shift,m->y);
}

static void reset_dc(void) {
    dc[0]=dc[1]=dc[2]=128;
}

static int slice(Bits *b,int row) {
    if (row>=ROWS) return fail("Invalid MPEG slice");
    int mb=row*COLS-1,first=1;
    forward.x=forward.y=backward.x=backward.y=0;
    reset_dc();
    scale=bits(b,5);
    while (bits(b,1)) b->pos+=8;
    do {
        int step=0;
        int code=vlc(b,MACROBLOCK_ADDRESS_INCREMENT);
        while (code==34) code=vlc(b,MACROBLOCK_ADDRESS_INCREMENT);
        while (code==35) {
            step+=33;
            code=vlc(b,MACROBLOCK_ADDRESS_INCREMENT);
        }
        step+=code;
        if (code<=0 || mb+step>=BLOCKS) return fail("Invalid MPEG macroblock address");
        if (!first && step>1) {
            reset_dc();
            if (type==PREDICTED) forward.x=forward.y=0;
            while (step>1) {
                predict_block(++mb);
                work->changed[mb]=0;
                step--;
            }
        }
        first=0;
        mb+=step;
        int flags=vlc(b,MACROBLOCK_TYPE[type]);
        int intra=flags&1;
        forward.active=(flags&8)!=0;
        backward.active=(flags&4)!=0;
        if (flags&16) scale=bits(b,5);
        if (intra) {
            forward.x=forward.y=backward.x=backward.y=0;
        } else {
            reset_dc();
            if (forward.active) vector(b,&forward);
            else if (type==PREDICTED) forward.x=forward.y=0;
            if (backward.active) vector(b,&backward);
            predict_block(mb);
        }
        int pattern=(flags&2)?vlc(b,CODE_BLOCK_PATTERN):(intra?63:0);
        if (!pattern && !forward.x && !forward.y) work->changed[mb]=0;
        for (int i=0;i<6;i++) {
            if (pattern&(32>>i)) decode_block(b,i,intra,mb);
            if (video_error) return -1;
        }
        if (b->pos>b->end) return fail("Truncated MPEG slice");
        if (b->end-b->pos<8) {
            int left=b->end-b->pos;
            if (!left || !(b->data[b->pos>>3]&((1<<left)-1))) break;
        }
    } while (mb<BLOCKS-1);
    return 0;
}

static int header(Bits *b) {
    if (bits(b,12)!=WIDTH || bits(b,12)!=HEIGHT) return fail("Expected 320x200 video");
    b->pos+=4;
    if (bits(b,4)!=3) return fail("Expected 25 fps video");
    b->pos+=30;
    for (int i=1;i>=0;i--) {
        uint8_t values[64];
        if (bits(b,1)) {
            for (int j=0;j<64;j++) values[ZIG_ZAG[j]]=bits(b,8);
        } else {
            memcpy(values,i?INTRA_QUANT_MATRIX:NON_INTRA_QUANT_MATRIX,64);
        }
        if (memcmp(matrix[i],values,64)) {
            memcpy(matrix[i],values,64);
            memset(cached[i],0,sizeof(cached[i]));
        }
    }
    if (b->pos>b->end) return fail("Truncated MPEG sequence");
    if (!have_header) init_codes();
    have_header=1;
    return 0;
}

static int motion_header(Bits *b,Motion *m) {
    m->full=bits(b,1);
    m->shift=(int)bits(b,3)-1;
    return m->shift>=0;
}

static int picture(Bits *b) {
    b->pos=10;
    type=bits(b,3);
    b->pos+=16;
    if (!have_header || type<INTRA || type>BIDIRECTIONAL) return fail("Invalid MPEG picture");
    if (type!=INTRA && !motion_header(b,&forward)) return fail("Invalid forward motion");
    if (type==BIDIRECTIONAL && !motion_header(b,&backward)) return fail("Invalid backward motion");
    if (b->pos>b->end) return fail("Truncated MPEG picture");

    work->id=++sequence;
    work->base=type==PREDICTED?newer->id:0;
    memset(work->changed,1,sizeof(work->changed));
    int id,count=0;
    while ((id=video_unit(b,1))>=0) {
        if (slice(b,id-1)<0) return -1;
        count++;
        playback_poll();
    }
    if (!count) return fail("Missing MPEG slices");
    return 0;
}
/* Each chroma pair selects three rows. Four pixels then share these lookups. */
static uint8_t rgb[518][256];
static const uint8_t *red[256],*blue[256];

/* Ordered dithering uses the Desk color cube without changing its palette. */
static uint8_t palette_r[4][256],palette_g[4][256],palette_b[4][256];

static void init_color(void) {
    for (int i=0;i<256;i++) {
        for (int j=0;j<4;j++) {
            int offset=32+64*j;
            palette_r[j][i]=64+((5*i+offset)/256)*30;
            palette_g[j][i]=((5*i+offset)/256)*5;
            palette_b[j][i]=(4*i+offset)/256;
        }
        int y=((i-16)*76309)>>16;
        for (int j=0;j<518;j++) rgb[j][i]=saturated(y+j-260);
        red[i]=rgb[260+(((i-128)*104597)>>16)];
        blue[i]=rgb[260+(((i-128)*132201)>>16)];
    }
}

static inline void pixel(uint8_t *dst,int y,const uint8_t *r,const uint8_t *g,const uint8_t *b,int phase) {
    *dst=palette_r[phase][r[y]]+palette_g[phase][g[y]]+palette_b[phase][b[y]];
}

static void convert(const Frame *f,uint8_t *pixels,const uint8_t *previous) {
    if (!red[0]) init_color();
    /* A B picture between two reference frames invalidates the RGB reuse. */
    int reuse=previous && f->base && f->base==last_output;
    last_output=f->id;
    if (reuse && previous!=pixels) memcpy(pixels,previous,FRAME_BYTES);
    for (int my=0;my<ROWS;my++) {
        for (int mx=0;mx<COLS;mx++) {
            if (reuse && !f->changed[my*COLS+mx]) continue;
            int pos=my*16*WIDTH+mx*16;
            int cpos=my*8*(WIDTH/2)+mx*8;
            const uint8_t *y=f->y+pos,*u=f->cb+cpos,*v=f->cr+cpos;
            uint8_t *out=pixels+pos;
            int h=my==ROWS-1?4:8;
            for (int row=0;row<h;row++) {
                for (int i=0;i<8;i++) {
                    int cr=v[i],cb=u[i];
                    const uint8_t *r=red[cr],*b=blue[cb];
                    const uint8_t *g=rgb[260-(((cb-128)*25674+(cr-128)*53278)>>16)];
                    pixel(out,y[0],r,g,b,0);
                    pixel(out+1,y[1],r,g,b,2);
                    pixel(out+WIDTH,y[WIDTH],r,g,b,3);
                    pixel(out+WIDTH+1,y[WIDTH+1],r,g,b,1);
                    out+=2;
                    y+=2;
                }
                out+=WIDTH*2-16;
                y+=WIDTH*2-16;
                u+=WIDTH/2;
                v+=WIDTH/2;
            }
        }
        playback_poll();
    }
}

int video_decode(uint8_t *pixels,const uint8_t *previous) {
    Bits b;
    while (!video_error) {
        int code=video_unit(&b,0);
        if (code<0) {
            if (video_error) return -1;
            if (!ready) return 0;
            ready=0;
            if (pixels) convert(newer,pixels,previous);
            return 1;
        }
        if (code==0xb3 && header(&b)<0) return -1;
        if (code==0xb5) return fail("Expected MPEG-1 video");
        if (code!=0) continue;
        if (picture(&b)<0) return -1;
        if (type==BIDIRECTIONAL) {
            if (pixels) convert(work,pixels,previous);
            return 1;
        }
        /* Display reference pictures one reference late, after any B pictures. */
        Frame *free_frame=older;
        older=newer;
        newer=work;
        work=free_frame;
        if (ready) {
            if (pixels) convert(older,pixels,previous);
            return 1;
        }
        ready=1;
    }
    return -1;
}
