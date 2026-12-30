#include "player.h"

/* Indexed Desk frames leave more room to absorb cold decoder and window startup. */
enum { QUEUE=30, PCM=32768, FRAME_MS=40 };
static uint8_t frames[QUEUE][FRAME_BYTES];
static int16_t samples[PCM*2],chunk[SAMPLES*2];
Player player={.volume=100};
static unsigned decoded,next;
static int16_t scaled[4096*2];
static unsigned produced,sent,played,start,origin,last_poll,last_feed;
static int started,finished,rate,audio_end,skip,first,owned,gain;

void volume(int level) {
    player.volume=level<0?0:level>100?100:level;
    player.muted=0;
}

void seek_to(int frame) {
    player.target=frame<0?0:frame;
    player.ended=0;
}

static int decode_frame(void) {
    uint8_t *pixels=frames[decoded%QUEUE];
    const uint8_t *prev=decoded?frames[(decoded-1)%QUEUE]:NULL;
    int result=video_decode(pixels,prev);
    if (result==0) finished=1;
    if (result>0) decoded++;
    return result;
}

static void enqueue(const int16_t *src,unsigned n) {
    unsigned i=produced%PCM,first=PCM-i;
    if (first>n) first=n;
    memcpy(samples+i*2,src,first*4);
    if (n>first) memcpy(samples,src+first*2,(n-first)*4);
    produced+=n;
}

static void decode_sound(void) {
    int hz=audio_decode(chunk);
    if (hz<=0) {
        audio_end=1;
        return;
    }
    if (!rate) player.audio=rate=hz;
    int cut=skip>SAMPLES?SAMPLES:skip;
    skip-=cut;
    enqueue(chunk+cut*2,SAMPLES-cut);
}

static int need_sound(void) {
    return stream_has_audio() && !audio_end && (!rate || produced-played<(unsigned)rate*2/5);
}

/* Retain samples until the device consumes them so a pause can restore its queue. */
static void feed(unsigned now) {
    last_feed=now;
    int pending=d2_pcm_pending();
    if (pending<0) {
        fail("PCM device disconnected");
        return;
    }
    played=sent-pending;
    if (pending>0 && started) {
        int drift=(int)(now-origin)-(int)(played*1000.0/rate);
        /* Audio callbacks consume a batch at a time. Ignore one frame of jitter. */
        if (drift>FRAME_MS) origin++;
        if (drift< -FRAME_MS) origin--;
    }
    int space=rate/4-pending;
    unsigned end=produced;
    if (finished && end>decoded*(rate/25)) end=decoded*(rate/25);
    while (sent<end && space>0) {
        int pos=sent%PCM,n=PCM-pos;
        if ((unsigned)n>end-sent) n=end-sent;
        if (n>space) n=space;
        if (n>4096) n=4096;
        const int16_t *src=samples+pos*2;
        if (gain!=100) {
            for (int i=0;i<2*n;i++) scaled[i]=src[i]*gain/100;
            src=scaled;
        }
        int wrote=d2_pcm_write(rate,src,n);
        if (wrote<0) {
            fail("PCM output failed");
            return;
        }
        if (!wrote) break;
        sent+=wrote;
        space-=wrote;
    }
}

static void drain_sound(void) {
    /* Finish the last device batch without extending playback past the movie. */
    unsigned end=decoded*(rate/25);
    unsigned limit=d2_millis()+200;
    while ((int)(limit-d2_millis())>0) {
        int pending=d2_pcm_pending();
        if (pending<=0 || sent-pending>=end) break;
        d2_sleep_ms(2);
    }
}

static void silence(void) {
    if (owned && rate) {
        int pending=d2_pcm_pending();
        if (pending>0) sent-=pending;
        played=sent;
        d2_pcm_close();
    }
    if (owned) d2_audio_release();
    owned=0;
}

static void resume(void) {
    gain=player.muted?0:player.volume;
    if (rate) {
        int caps=d2_audio_acquire();
        if (caps<0 || !(caps&D2_AUDIO_STREAM)) {
            if (caps>=0) d2_audio_release();
            fail("PCM device unavailable");
            return;
        }
        owned=1;
        feed(d2_millis());
    }
    unsigned now=d2_millis();
    origin+=now-start;
    start=last_feed=now;
    last_poll=now-1;
    started=1;
}

static void suspend(void) {
    if (!started) return;
    start=d2_millis();
    started=0;
    silence();
}

static int interrupted(void) {
    return player.stop || video_error || player.paused || player.target>=0;
}

/* The decoder polls between slices. Only the outer loop may reset its state. */
void playback_poll(void) {
    if (!started || interrupted()) return;
    unsigned now=d2_millis();
    if (now==last_poll) return;
    last_poll=now;
    controls();
    if (interrupted()) return;
    if (gain!=(player.muted?0:player.volume)) {
        suspend();
        resume();
        now=d2_millis();
    }
    if (rate && now-last_feed>=10) feed(now);
    int late=(int)(now-origin-next*FRAME_MS);
    if (late<0 || next==decoded) return;
    while (late>=FRAME_MS && next+1<decoded) {
        next++;
        late-=FRAME_MS;
    }
    player.frame=first+next;
    if (present(frames[next%QUEUE])<0) fail("Video output failed");
    next++;
}

static int cancelled(void) {
    controls();
    return player.stop;
}

static void prepare(int target) {
    unsigned preload=player.total?6:QUEUE;
    skip=rate=audio_end=finished=0;
    next=decoded=produced=sent=played=0;
    player.total=stream_index(cancelled);
    if (player.total<1) return;
    if (target>=player.total) target=player.total-1;
    int anchor=stream_seek(target,&skip);
    if (anchor<0) return;
    video_reset();
    audio_reset();
    first=player.frame=target;
    player.target=-1;
    if (skip<0) {
        memset(samples,0,sizeof(samples));
        produced=-skip;
        skip=0;
    }
    for (int i=anchor;i<target;i++) {
        if (i>anchor && !((i-anchor)%12) && (cancelled() || player.target>=0)) return;
        if (video_decode(NULL,NULL)<=0) {
            fail("Missing video frame");
            return;
        }
        /* Discard audio at the same pace even for a long open GOP. */
        while (stream_has_audio() && !audio_end && (!rate || produced<(unsigned)(rate/25))) {
            decode_sound();
            if (video_error) return;
        }
        if (rate) {
            int n=produced>(unsigned)(rate/25)?produced-rate/25:0;
            memmove(samples,samples+2*(rate/25),n*4);
            produced=n;
        }
    }
    while (!video_error && !finished && decoded<preload) {
        if (decode_frame()<0) return;
        if (decoded && !(decoded%8) && (cancelled() || player.target>=0)) return;
    }
    if (!decoded) {
        fail("No video found");
        return;
    }
    while (!video_error && need_sound()) decode_sound();
    if (video_error) return;
    start=origin=d2_millis();
    if (player.paused && present(frames[0])<0) fail("Video output failed");
}

void play(FILE *file) {
    int caps=d2_audio_caps();
    stream_open(file,caps>=0 && (caps&D2_AUDIO_STREAM));
    player=(Player){.volume=player.volume,.muted=player.muted,.target=-1};
    prepare(0);
    while (!player.stop && !video_error) {
        if (player.target>=0) {
            suspend();
            prepare(player.target);
            continue;
        }
        if (player.paused) {
            suspend();
            controls();
            if (player.paused && player.target<0) d2_sleep_ms(10);
            continue;
        }
        if (!started) resume();
        playback_poll();
        if (interrupted()) continue;
        if (finished && next==decoded && d2_millis()-origin>=next*FRAME_MS) {
            if (rate) drain_sound();
            suspend();
            player.ended=player.paused=1;
            if (present(frames[(next-1)%QUEUE])<0) fail("Video output failed");
            continue;
        }
        if (need_sound()) decode_sound();
        else if (!finished && decoded-next<QUEUE) {
            if (decode_frame()<0) break;
        } else {
            int wait=(int)(origin+next*FRAME_MS-d2_millis());
            d2_sleep_ms(wait<1?1:wait>8?8:wait);
        }
    }
    suspend();
}
