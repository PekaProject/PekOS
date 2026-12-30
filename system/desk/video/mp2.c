/* Adapted from PL_MPEG by Dominic Szablewski, https://github.com/phoboslab/pl_mpeg
 * SPDX-License-Identifier: MIT. See LICENSE-PL_MPEG.txt. */

#include "mpeg.h"
#include "audio_tables.h"

static void idct36(int s[32][3], int ss, double *d, int dp) {
    double t01, t02, t03, t04, t05, t06, t07, t08, t09, t10, t11, t12,
        t13, t14, t15, t16, t17, t18, t19, t20, t21, t22, t23, t24,
        t25, t26, t27, t28, t29, t30, t31, t32, t33;

    t01 = (double)(s[0][ss] + s[31][ss]); t02 = (double)(s[0][ss] - s[31][ss]) * 0.500602998235f;
    t03 = (double)(s[1][ss] + s[30][ss]); t04 = (double)(s[1][ss] - s[30][ss]) * 0.505470959898f;
    t05 = (double)(s[2][ss] + s[29][ss]); t06 = (double)(s[2][ss] - s[29][ss]) * 0.515447309923f;
    t07 = (double)(s[3][ss] + s[28][ss]); t08 = (double)(s[3][ss] - s[28][ss]) * 0.53104259109f;
    t09 = (double)(s[4][ss] + s[27][ss]); t10 = (double)(s[4][ss] - s[27][ss]) * 0.553103896034f;
    t11 = (double)(s[5][ss] + s[26][ss]); t12 = (double)(s[5][ss] - s[26][ss]) * 0.582934968206f;
    t13 = (double)(s[6][ss] + s[25][ss]); t14 = (double)(s[6][ss] - s[25][ss]) * 0.622504123036f;
    t15 = (double)(s[7][ss] + s[24][ss]); t16 = (double)(s[7][ss] - s[24][ss]) * 0.674808341455f;
    t17 = (double)(s[8][ss] + s[23][ss]); t18 = (double)(s[8][ss] - s[23][ss]) * 0.744536271002f;
    t19 = (double)(s[9][ss] + s[22][ss]); t20 = (double)(s[9][ss] - s[22][ss]) * 0.839349645416f;
    t21 = (double)(s[10][ss] + s[21][ss]); t22 = (double)(s[10][ss] - s[21][ss]) * 0.972568237862f;
    t23 = (double)(s[11][ss] + s[20][ss]); t24 = (double)(s[11][ss] - s[20][ss]) * 1.16943993343f;
    t25 = (double)(s[12][ss] + s[19][ss]); t26 = (double)(s[12][ss] - s[19][ss]) * 1.48416461631f;
    t27 = (double)(s[13][ss] + s[18][ss]); t28 = (double)(s[13][ss] - s[18][ss]) * 2.05778100995f;
    t29 = (double)(s[14][ss] + s[17][ss]); t30 = (double)(s[14][ss] - s[17][ss]) * 3.40760841847f;
    t31 = (double)(s[15][ss] + s[16][ss]); t32 = (double)(s[15][ss] - s[16][ss]) * 10.1900081235f;

    t33 = t01 + t31; t31 = (t01 - t31) * 0.502419286188f;
    t01 = t03 + t29; t29 = (t03 - t29) * 0.52249861494f;
    t03 = t05 + t27; t27 = (t05 - t27) * 0.566944034816f;
    t05 = t07 + t25; t25 = (t07 - t25) * 0.64682178336f;
    t07 = t09 + t23; t23 = (t09 - t23) * 0.788154623451f;
    t09 = t11 + t21; t21 = (t11 - t21) * 1.06067768599f;
    t11 = t13 + t19; t19 = (t13 - t19) * 1.72244709824f;
    t13 = t15 + t17; t17 = (t15 - t17) * 5.10114861869f;
    t15 = t33 + t13; t13 = (t33 - t13) * 0.509795579104f;
    t33 = t01 + t11; t01 = (t01 - t11) * 0.601344886935f;
    t11 = t03 + t09; t09 = (t03 - t09) * 0.899976223136f;
    t03 = t05 + t07; t07 = (t05 - t07) * 2.56291544774f;
    t05 = t15 + t03; t15 = (t15 - t03) * 0.541196100146f;
    t03 = t33 + t11; t11 = (t33 - t11) * 1.30656296488f;
    t33 = t05 + t03; t05 = (t05 - t03) * 0.707106781187f;
    t03 = t15 + t11; t15 = (t15 - t11) * 0.707106781187f;
    t03 += t15;
    t11 = t13 + t07; t13 = (t13 - t07) * 0.541196100146f;
    t07 = t01 + t09; t09 = (t01 - t09) * 1.30656296488f;
    t01 = t11 + t07; t07 = (t11 - t07) * 0.707106781187f;
    t11 = t13 + t09; t13 = (t13 - t09) * 0.707106781187f;
    t11 += t13; t01 += t11;
    t11 += t07; t07 += t13;
    t09 = t31 + t17; t31 = (t31 - t17) * 0.509795579104f;
    t17 = t29 + t19; t29 = (t29 - t19) * 0.601344886935f;
    t19 = t27 + t21; t21 = (t27 - t21) * 0.899976223136f;
    t27 = t25 + t23; t23 = (t25 - t23) * 2.56291544774f;
    t25 = t09 + t27; t09 = (t09 - t27) * 0.541196100146f;
    t27 = t17 + t19; t19 = (t17 - t19) * 1.30656296488f;
    t17 = t25 + t27; t27 = (t25 - t27) * 0.707106781187f;
    t25 = t09 + t19; t19 = (t09 - t19) * 0.707106781187f;
    t25 += t19;
    t09 = t31 + t23; t31 = (t31 - t23) * 0.541196100146f;
    t23 = t29 + t21; t21 = (t29 - t21) * 1.30656296488f;
    t29 = t09 + t23; t23 = (t09 - t23) * 0.707106781187f;
    t09 = t31 + t21; t31 = (t31 - t21) * 0.707106781187f;
    t09 += t31;    t29 += t09;    t09 += t23;    t23 += t31;
    t17 += t29;    t29 += t25;    t25 += t09;    t09 += t27;
    t27 += t23;    t23 += t19; t19 += t31;
    t21 = t02 + t32; t02 = (t02 - t32) * 0.502419286188f;
    t32 = t04 + t30; t04 = (t04 - t30) * 0.52249861494f;
    t30 = t06 + t28; t28 = (t06 - t28) * 0.566944034816f;
    t06 = t08 + t26; t08 = (t08 - t26) * 0.64682178336f;
    t26 = t10 + t24; t10 = (t10 - t24) * 0.788154623451f;
    t24 = t12 + t22; t22 = (t12 - t22) * 1.06067768599f;
    t12 = t14 + t20; t20 = (t14 - t20) * 1.72244709824f;
    t14 = t16 + t18; t16 = (t16 - t18) * 5.10114861869f;
    t18 = t21 + t14; t14 = (t21 - t14) * 0.509795579104f;
    t21 = t32 + t12; t32 = (t32 - t12) * 0.601344886935f;
    t12 = t30 + t24; t24 = (t30 - t24) * 0.899976223136f;
    t30 = t06 + t26; t26 = (t06 - t26) * 2.56291544774f;
    t06 = t18 + t30; t18 = (t18 - t30) * 0.541196100146f;
    t30 = t21 + t12; t12 = (t21 - t12) * 1.30656296488f;
    t21 = t06 + t30; t30 = (t06 - t30) * 0.707106781187f;
    t06 = t18 + t12; t12 = (t18 - t12) * 0.707106781187f;
    t06 += t12;
    t18 = t14 + t26; t26 = (t14 - t26) * 0.541196100146f;
    t14 = t32 + t24; t24 = (t32 - t24) * 1.30656296488f;
    t32 = t18 + t14; t14 = (t18 - t14) * 0.707106781187f;
    t18 = t26 + t24; t24 = (t26 - t24) * 0.707106781187f;
    t18 += t24; t32 += t18;
    t18 += t14; t26 = t14 + t24;
    t14 = t02 + t16; t02 = (t02 - t16) * 0.509795579104f;
    t16 = t04 + t20; t04 = (t04 - t20) * 0.601344886935f;
    t20 = t28 + t22; t22 = (t28 - t22) * 0.899976223136f;
    t28 = t08 + t10; t10 = (t08 - t10) * 2.56291544774f;
    t08 = t14 + t28; t14 = (t14 - t28) * 0.541196100146f;
    t28 = t16 + t20; t20 = (t16 - t20) * 1.30656296488f;
    t16 = t08 + t28; t28 = (t08 - t28) * 0.707106781187f;
    t08 = t14 + t20; t20 = (t14 - t20) * 0.707106781187f;
    t08 += t20;
    t14 = t02 + t10; t02 = (t02 - t10) * 0.541196100146f;
    t10 = t04 + t22; t22 = (t04 - t22) * 1.30656296488f;
    t04 = t14 + t10; t10 = (t14 - t10) * 0.707106781187f;
    t14 = t02 + t22; t02 = (t02 - t22) * 0.707106781187f;
    t14 += t02;    t04 += t14;    t14 += t10;    t10 += t02;
    t16 += t04;    t04 += t08;    t08 += t14;    t14 += t28;
    t28 += t10;    t10 += t20;    t20 += t02;    t21 += t16;
    t16 += t32;    t32 += t04;    t04 += t06;    t06 += t08;
    t08 += t18;    t18 += t14;    t14 += t30;    t30 += t28;
    t28 += t26;    t26 += t10;    t10 += t12;    t12 += t20;
    t20 += t24;    t24 += t02;

    d[dp + 48] = -t33;
    d[dp + 49] = d[dp + 47] = -t21;
    d[dp + 50] = d[dp + 46] = -t17;
    d[dp + 51] = d[dp + 45] = -t16;
    d[dp + 52] = d[dp + 44] = -t01;
    d[dp + 53] = d[dp + 43] = -t32;
    d[dp + 54] = d[dp + 42] = -t29;
    d[dp + 55] = d[dp + 41] = -t04;
    d[dp + 56] = d[dp + 40] = -t03;
    d[dp + 57] = d[dp + 39] = -t06;
    d[dp + 58] = d[dp + 38] = -t25;
    d[dp + 59] = d[dp + 37] = -t08;
    d[dp + 60] = d[dp + 36] = -t11;
    d[dp + 61] = d[dp + 35] = -t18;
    d[dp + 62] = d[dp + 34] = -t09;
    d[dp + 63] = d[dp + 33] = -t14;
    d[dp + 32] = -t05;
    d[dp + 0] = t05; d[dp + 31] = -t30;
    d[dp + 1] = t30; d[dp + 30] = -t27;
    d[dp + 2] = t27; d[dp + 29] = -t28;
    d[dp + 3] = t28; d[dp + 28] = -t07;
    d[dp + 4] = t07; d[dp + 27] = -t26;
    d[dp + 5] = t26; d[dp + 26] = -t23;
    d[dp + 6] = t23; d[dp + 25] = -t10;
    d[dp + 7] = t10; d[dp + 24] = -t15;
    d[dp + 8] = t15; d[dp + 23] = -t12;
    d[dp + 9] = t12; d[dp + 22] = -t19;
    d[dp + 10] = t19; d[dp + 21] = -t20;
    d[dp + 11] = t20; d[dp + 20] = -t13;
    d[dp + 12] = t13; d[dp + 19] = -t24;
    d[dp + 13] = t24; d[dp + 18] = -t31;
    d[dp + 14] = t31; d[dp + 17] = -t02;
    d[dp + 15] = t02; d[dp + 16] = 0.0;
}

static double window[1024],history[2][1024];
static int phase,rate;
static int samples[2][32][3];

typedef struct {
    const Quantizer *q;
    int selection,factor[3];
} Band;

static const Quantizer *allocation(Bits *b,int table,int band) {
    int code=QUANT_3[table][band];
    int index=QUANT_4[code&15][bits(b,code>>4)];
    return index?&QUANT_TAB[index-1]:NULL;
}

static int factor(Bits *b) {
    int index=bits(b,6);
    if (index==63) return 0;
    int shift=index/3;
    return (SCALEFACTOR_BASE[index%3]+((1<<shift)>>1))>>shift;
}

static void scale_factors(Bits *b,Band *band) {
    int *sf=band->factor;
    sf[0]=factor(b);
    sf[1]=band->selection==1 || band->selection==2?sf[0]:factor(b);
    sf[2]=band->selection>=2?sf[1]:factor(b);
}

static inline int rescale(int v,int sf) {
    return (v*(sf>>12)+((v*(sf&4095)+2048)>>12))>>12;
}

static void unpack(Bits *b,const Band *band,int part,int *out,const Band *right,int *other) {
    const Quantizer *q=band->q;
    if (!q) return;
    int levels=q->levels,step=65536/(levels+1);
    int mid=(levels+1)/2-1;
    int group=q->group?bits(b,q->bits):0;
    for (int i=0;i<3;i++) {
        int value;
        if (q->group) {
            value=group%levels;
            group/=levels;
        } else {
            value=bits(b,q->bits);
        }
        int v=(mid-value)*step;
        out[i]=rescale(v,band->factor[part]);
        if (right) other[i]=rescale(v,right->factor[part]);
    }
}

/* D2 uses double registers. Sum both halves of the polyphase window without
 * rounding every multiply to float or building a second sample buffer. */
static void synthesize(int ch,int part,int16_t *out) {
    double *v=history[ch];
    idct36(samples[ch],part,v,phase);
    const double *d=window+512-(phase>>1);
    int a=(phase&64)?32:0,b=96-a;
    for (int i=0;i<32;i++) {
        double sum=0;
        #pragma clang loop unroll(full)
        for (int j=0;j<8;j++) sum+=v[128*j+a+i]*d[64*j+i];
        #pragma clang loop unroll(full)
        for (int j=0;j<8;j++) sum+=v[128*j+b+i]*d[64*j+i+32];
        int sample=(int)(sum*(-32767.0/1090519040.0));
        if (sample>32767) sample=32767;
        if (sample< -32768) sample=-32768;
        out[2*i+ch]=(int16_t)sample;
    }
}

void audio_reset(void) {
    phase=rate=0;
    memset(history,0,sizeof(history));
}

int audio_size(const uint8_t *head,int *frequency) {
    if (head[0]!=255 || (head[1]&254)!=252) return fail("Expected MPEG-1 Layer II audio");
    int bitrate=(head[2]>>4)-1,hz=(head[2]>>2)&3;
    if (bitrate<0 || bitrate>=14 || hz==3) return fail("Invalid MP2 header");
    if (*frequency && *frequency!=SAMPLE_RATE[hz]) return fail("MP2 sample rate changed");
    *frequency=SAMPLE_RATE[hz];
    return 144000*BIT_RATE[bitrate]/SAMPLE_RATE[hz]+((head[2]>>1)&1);
}

int audio_decode(int16_t *out) {
    const uint8_t *head=audio_data(4);
    if (!head) return video_error?-1:0;
    int first=!rate,length=audio_size(head,&rate);
    if (length<0) return -1;
    int bitrate=(head[2]>>4)-1,hz=(head[2]>>2)&3;
    if (first) {
        memcpy(window,SYNTHESIS_WINDOW,sizeof(SYNTHESIS_WINDOW));
        memcpy(window+512,SYNTHESIS_WINDOW,sizeof(SYNTHESIS_WINDOW));
    }
    int mode=head[3]>>6,channels=mode==3?1:2;
    int joint=mode==1?4+((head[3]>>4)&3)*4:32;
    int table=QUANT_2[QUANT_1[channels-1][bitrate]][hz];
    int count=table&63;
    int pos=(head[1]&1)?32:48;
    Bits b={audio_data(length),pos,length*8};
    if (!b.data) return fail("Truncated MP2 frame");

    Band bands[2][32];
    for (int i=0;i<count;i++) {
        const Quantizer *q=allocation(&b,table>>6,i);
        bands[0][i].q=q;
        if (channels==2) bands[1][i].q=i<joint?allocation(&b,table>>6,i):q;
    }
    for (int i=0;i<count;i++) {
        for (int ch=0;ch<channels;ch++) {
            if (bands[ch][i].q) bands[ch][i].selection=bits(&b,2);
        }
    }
    for (int i=0;i<count;i++) {
        for (int ch=0;ch<channels;ch++) {
            if (bands[ch][i].q) scale_factors(&b,&bands[ch][i]);
        }
    }
    memset(samples,0,sizeof(samples));
    for (int part=0;part<3;part++) {
        for (int granule=0;granule<4;granule++) {
            for (int i=0;i<count;i++) {
                if (i<joint) {
                    for (int ch=0;ch<channels;ch++) unpack(&b,&bands[ch][i],part,samples[ch][i],NULL,NULL);
                } else {
                    unpack(&b,&bands[0][i],part,samples[0][i],&bands[1][i],samples[1][i]);
                }
            }
            if (b.pos>b.end) return fail("Invalid MP2 allocation");
            for (int p=0;p<3;p++) {
                phase=(phase-64)&1023;
                synthesize(0,p,out);
                if (channels==2) synthesize(1,p,out);
                else for (int i=0;i<32;i++) out[2*i+1]=out[2*i];
                out+=64;
            }
        }
        playback_poll();
    }
    audio_advance(length);
    return rate;
}
