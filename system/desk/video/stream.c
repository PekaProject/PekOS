#include "mpeg.h"

/* Keep the two elementary streams independent of packet and disk read boundaries. */
typedef struct {
    uint8_t *data;
    int start,end,capacity,skip,bytes;
    unsigned pts;
    int timed;
} Stream;

/* File checkpoints map the two elementary byte offsets back to a packet.
 * A start code or an MP2 header can straddle packet boundaries. */
typedef struct { int offset,picture,sound; } Checkpoint;
typedef struct { int number,offset; } Mark;
enum { LIMIT=4096 };
static Checkpoint checkpoints[LIMIT];
static Mark pictures[LIMIT],sounds[LIMIT];
static int points,groups,blocks,total,frequency,delay,base;
static FILE *input;
static uint8_t packet[65536+8],picture[512*1024+4],sound[128*1024+4];
static Stream video,audio;
static int start,end,done,has_audio,muted;
const char *video_error;

int fail(const char *message) {
    if (!video_error) video_error=message;
    return -1;
}

static void reset(int offset) {
    base=offset;
    start=end=done=0;
    video=(Stream){.data=picture,.capacity=sizeof(picture)-4};
    audio=(Stream){.data=sound,.capacity=sizeof(sound)-4};
}

void stream_open(FILE *file,int enable_audio) {
    input=file;
    muted=!enable_audio;
    video_error=NULL;
    has_audio=total=frequency=delay=0;
    reset(0);
}

int stream_has_audio(void) {
    return has_audio && !muted;
}

/* Subtract before dividing to handle a timestamp wrapping near the start. */
static int stream_offset(void) {
    if (!audio.timed || !video.timed) return 0;
    return (int)(audio.pts-video.pts)/90;
}

static int read_packet(int size) {
    if (end-start>=size) return 1;
    if (start) {
        base+=start;
        end-=start;
        memmove(packet,packet+start,end);
        start=0;
    }
    while (end<size) {
        int n=fread(packet+end,1,sizeof(packet)-end,input);
        if (!n) {
            done=1;
            if (ferror(input)) return fail("Read failed");
            return end?fail("Truncated MPEG packet"):0;
        }
        end+=n;
    }
    return 1;
}

static int append(Stream *s,const uint8_t *p,int n) {
    if (s->skip) {
        int cut=n<s->skip?n:s->skip;
        s->skip-=cut;
        p+=cut;
        n-=cut;
    }
    s->bytes+=n;
    if (s->end+n>s->capacity) {
        s->end-=s->start;
        if (s->end+n>s->capacity) return fail("MPEG streams too far apart");
        memmove(s->data,s->data+s->start,s->end);
        s->start=0;
    }
    memcpy(s->data+s->end,p,n);
    s->end+=n;
    return 1;
}

static int payload(Stream *s,const uint8_t *p,int n) {
    const uint8_t *last=p+n;
    while (p<last && *p==0xff) p++;
    if (last-p>=2 && (*p&0xc0)==0x40) p+=2;
    if (p==last) return fail("Empty MPEG packet");
    int type=*p>>4;
    if (type==2 || type==3) {
        int skip=type==2?5:10;
        if (last-p<skip) return fail("Truncated timestamp");
        if (!s->timed) {
            s->pts=((unsigned)(p[0]>>1&7)<<30)|(p[1]<<22)|((p[2]&254)<<14)|(p[3]<<7)|(p[4]>>1);
            s->timed=1;
        }
        p+=skip;
    } else if (*p==15) {
        p++;
    } else {
        return fail("Expected an MPEG-1 program stream");
    }
    return append(s,p,(int)(last-p));
}

static int demux(void) {
    if (done || read_packet(4)<=0) return 0;
    const uint8_t *p=packet+start;
    if (p[0] || p[1] || p[2]!=1) return fail("Expected an MPEG-1 program stream");
    int id=p[3];
    if (id==0xb9) {
        done=1;
        return 0;
    }
    if (id==0xba) {
        if (read_packet(12)<=0) return 0;
        if ((packet[start+4]&0xf0)!=0x20) return fail("Expected an MPEG-1 pack");
        start+=12;
        return 1;
    }
    if (read_packet(6)<=0) return 0;
    int n=(packet[start+4]<<8)|packet[start+5];
    if (read_packet(n+6)<=0) return 0;
    p=packet+start+6;
    start+=n+6;
    if (id==0xe0) return payload(&video,p,n);
    if (id==0xc0 && !muted) {
        has_audio=1;
        return payload(&audio,p,n);
    }
    if (id==0xbb) {
        for (int i=6;i+2<n;i+=3) if (p[i]==0xc0) has_audio=1;
    }
    return 1;
}

const uint8_t *audio_data(int size) {
    while (audio.end-audio.start<size) {
        if (demux()<=0) return NULL;
    }
    return audio.data+audio.start;
}

void audio_advance(int size) {
    audio.start+=size;
}

static int next_code(int i) {
    for (;;) {
        const uint8_t *p=video.data+video.start;
        int n=video.end-video.start;
        while (i+3<n) {
            if (p[i+2]>1) i+=3;
            else if (!p[i] && !p[i+1] && p[i+2]==1) return i;
            else i++;
        }
        if (demux()<=0) return n;
    }
}

/* A slice ends at the next start code. Leave the first non-slice unit for the next picture. */
int video_unit(Bits *b,int slices) {
    while (video.end-video.start<4) if (demux()<=0) return -1;
    int offset=next_code(0);
    video.start+=offset;
    if (video.end-video.start<4) return -1;
    int id=video.data[video.start+3];
    if (slices && (id<1 || id>0xaf)) return -1;
    int size=next_code(4);
    *b=(Bits){.data=video.data+video.start+4,.end=(size-4)*8};
    video.start+=size;
    return id;
}

/* Thin the index for long recordings instead of limiting their duration. */
static void mark(Mark *list,int *count,int number,int offset) {
    if (*count==LIMIT) {
        for (int i=1;i<LIMIT/2;i++) list[i]=list[2*i];
        *count=LIMIT/2;
    }
    list[(*count)++]=(Mark){number,offset};
}

int stream_index(int (*cancel)(void)) {
    if (total) return total;
    if (fseek(input,0,SEEK_SET)) return fail("Cannot seek");
    reset(0);
    int sequence=-1,units=0,frames=0;
    points=groups=blocks=0;
    while (!done && !video_error) {
        int offset=base+start;
        if (!points || offset-checkpoints[points-1].offset>=65536) {
            if (cancel && cancel()) return 0;
            if (points<LIMIT) checkpoints[points++]=(Checkpoint){offset,video.bytes,audio.bytes};
        }
        if (demux()<=0) break;
        const uint8_t *p=video.data;
        int i=video.start;
        while (i+5<video.end) {
            if (p[i+2]>1) i+=3;
            else if (!p[i] && !p[i+1] && p[i+2]==1) {
                if (p[i+3]==0xb3) sequence=video.bytes-video.end+i;
                if (!p[i+3]) {
                    /* A nonzero temporal reference may depend on the previous GOP. */
                    if (sequence>=0 && !p[i+4] && (p[i+5]&0xf8)==8 &&
                        (!groups || frames-pictures[groups-1].number>=10))
                        mark(pictures,&groups,frames,sequence);
                    sequence=-1;
                    frames++;
                }
                i+=4;
            } else i++;
        }
        video.start=i;
        while (audio.end-audio.start>=4) {
            int size=audio_size(audio.data+audio.start,&frequency);
            if (size<0) return -1;
            if (size>audio.end-audio.start) break;
            if (!(units%12)) mark(sounds,&blocks,units,audio.bytes-audio.end+audio.start);
            units++;
            audio.start+=size;
        }
    }
    if (video_error) return -1;
    if (!frames) return fail("No video found");
    delay=stream_offset();
    if (delay>400 || delay< -2000) return fail("Unsupported audio delay");
    total=frames;
    return total;
}

/* Seek to a closed reference picture. Keep one MP2 frame of synthesis history. */
int stream_seek(int frame,int *skip) {
    Mark v={0},a={0};
    for (int i=groups-1;i>=0;i--) {
        if (pictures[i].number<=frame) { v=pictures[i]; break; }
    }
    int sample=v.number*(frequency/25)-delay*frequency/1000;
    for (int i=blocks-1;i>=0;i--) {
        if (sounds[i].number*SAMPLES<=sample-SAMPLES) { a=sounds[i]; break; }
    }
    int i=points-1;
    while (i>0 && (checkpoints[i].picture>v.offset || checkpoints[i].sound>a.offset)) i--;
    Checkpoint c=checkpoints[i];
    if (fseek(input,c.offset,SEEK_SET)) return fail("Cannot seek");
    reset(c.offset);
    video.skip=v.offset-c.picture;
    audio.skip=a.offset-c.sound;
    *skip=sample-a.number*SAMPLES;
    return v.number;
}
