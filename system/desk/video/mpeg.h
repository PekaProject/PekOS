#ifndef VIDEO_MPEG_H
#define VIDEO_MPEG_H

#include <stdint.h>
#include <stdio.h>
#include <string.h>

enum { WIDTH=320, HEIGHT=200, FRAME_BYTES=WIDTH*HEIGHT, SAMPLES=1152 };

typedef struct {
    const uint8_t *data;
    int pos,end;
} Bits;

static inline unsigned bits(Bits *b,int n) {
    int pos=b->pos;
    b->pos+=n;
    if (b->pos>b->end) return 0;
    const uint8_t *p=b->data+(pos>>3);
    unsigned word=(unsigned)p[0]<<16|(unsigned)p[1]<<8|p[2];
    return (word>>(24-n-(pos&7)))&((1u<<n)-1);
}

extern const char *video_error;
int fail(const char *message);
void stream_open(FILE *file,int audio);
int stream_has_audio(void);
int stream_index(int (*cancel)(void));
int stream_seek(int frame,int *skip);
void video_reset(void);
void audio_reset(void);
int audio_size(const uint8_t *head,int *hz);
int video_unit(Bits *b,int slices);
const uint8_t *audio_data(int size);
void audio_advance(int size);

int video_decode(uint8_t *pixels,const uint8_t *previous);
int audio_decode(int16_t *samples);
void playback_poll(void);

#endif
