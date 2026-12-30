#ifndef VIDEO_PLAYER_H
#define VIDEO_PLAYER_H

#include <pek_app.h>
#include "mpeg.h"

typedef struct {
    int frame,total,target,paused,ended,stop,volume,muted,audio;
} Player;

extern Player player;
void play(FILE *file);
void volume(int level);
void seek_to(int frame);
void controls(void);
int present(const uint8_t *frame);

#endif
