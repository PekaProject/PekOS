#include "ui.h"

/* Stable composition in all four display modes. The last 16 palette entries
   hold the cold ramp, the tree shadows and the reflected light. */
static unsigned seed;

static int pick(int n) {
    seed=1664525*seed+1013904223;
    return (seed>>8)%n;
}

static int scale(int n) { return n*W/640; }

static void pine(int x,int y,int h,int color) {
    int w=h/6;
    rect(x-1,y-h,3,h,color);
    for (int i=1;i<9;i++) {
        int base=y-h+i*h/10;
        int span=w*i/9;
        for (int j=0;j<h/4;j+=2) {
            int r=span*j*4/h;
            rect(x-r-pick(3),base-h/5+j,r*2+2+pick(4),2,color);
        }
    }
}

static void forest(int ground) {
    for (int y=0;y<ground;y++) {
        int depth=6*y/ground;
        rect(0,y,W,1,48+depth/2);
        for (int i=0;i<5;i++) {
            int r=scale(300-53*i+pick(6))-(ground-y)/2;
            if (r>0) rect(W*2/5-r,y,2*r,1,49+(depth+i)/2);
        }
    }
    for (int i=0;i<2;i++) {
        for (int x=0;x<W;x+=scale(12+pick(21))) {
            int h=scale(40+pick(90))+abs(x-W*2/5)/6;
            pine(x,ground+pick(12),h,52-i+pick(2));
        }
    }
    /* Leave a clearing behind the tree. */
    static const int trunks[][3]={
        {15,22,17},{85,-26,13},{118,-5,6},{182,16,5},{295,10,9},
        {328,-18,6},{391,-8,17},{421,7,5},{568,-25,11},{631,8,24}
    };
    for (int i=0;i<(int)(sizeof(trunks)/sizeof(trunks[0]));i++) {
        int x=scale(trunks[i][0]),tilt=scale(trunks[i][1]),w=scale(trunks[i][2]);
        int color=w<scale(8)?50:48;
        int base=ground+pick(scale(13));
        for (int y=0;y<base;y++) {
            int u=x+tilt*(base-y)/base;
            int r=w/2+w*y/(4*base);
            rect(u-r,y,r*2,1,color);
            rect(u+r-2,y,2+pick(2),1,color+1);
            if (y<base*3/4 && !pick(15)) {
                int dx=(pick(2)?1:-1)*scale(16+pick(46));
                int end=y-scale(16+pick(30));
                for (int j=0;j<3;j++) line(u,y+j,u+dx,end,color);
                line(u+dx/2,(y+end)/2,u+dx*2/3,end-12,color);
                for (int j=0;j<7;j++) {
                    int t=3+pick(8);
                    tile(u+dx*t/10-6,y+(end-y)*t/10-5,6+pick(14),3+pick(5),color,2);
                }
            }
        }
        rect(x-w,base,2*w,2,52);
    }
}

static void snow(int y,int cx,int base) {
    int edge=y;
    for (int x=0;x<W;x+=4) {
        edge=clamp(edge+pick(3)-1,y-5,y+5);
        rect(x,edge,4,BAR-edge,53);
        rect(x,edge+3,4,BAR-edge,54);
    }
    for (int t=y+6;t<BAR;t++) {
        int d=(t-y)*100/(BAR-y);
        int middle=W/2+(t-y)/2;
        rect(0,t,W,1,54-d/30);
        for (int i=0;i<4;i++) {
            int r=scale(386-i*85-d*d/50+pick(19)-d/4);
            if (r>0) rect(middle-r,t,2*r,1,54+i-d/40);
        }
        for (int i=0;i<9;i++) {
            int x=pick(W),shade=abs(x-middle)*8/W;
            int color=clamp(57-(shade+d/16)/2+pick(3)-1,51,58);
            rect(x,t,scale(1+pick(6+d/8)),1,color);
        }
    }
    for (int i=0;i<14;i++) {
        int t=y+scale(1+pick(12)),x=pick(W);
        rect(x,t,scale(10+pick(60)),1,53);
    }
    /* Broken bands of reflected light on the snow. */
    for (int i=-scale(9);i<=scale(9);i++) {
        int w=scale(91)-5*abs(i)+pick(12);
        rect(cx-w,base+i,2*w,1,abs(i)>scale(4)?55:52);
        if (abs(i)<scale(4)) rect(cx-w/2,base+i,w,1,60);
    }
    for (int i=0;i<95;i++) {
        int x=pick(180)-95,t=pick(11)-3;
        int color=abs(t)>5?56:abs(x)<26?60:pick(3)?61:63;
        rect(cx+scale(x),base+scale(t),scale(2+pick(22)),1,color);
    }
}

/* Each bough bows under the snow and curls up at its end. */
static void bough(int x,int y,int side,int span,int drop,int light) {
    int depth=scale(6)+span/10;
    for (int i=0;i<span;i++) {
        int u=x+side*i;
        int t=y+drop*i*(3*span-2*i)/(span*span);
        int d=depth*(span-i)/span+scale(2);
        rect(u,t-d,1,2*d+pick(scale(7)),48);
        if (i%3==0) {
            int length=d+pick(scale(6));
            line(u,t,u+side*length,t+length,49);
            line(u,t-d,u+side*length,t-d-length/2,51);
        }
        if (light && i>span/7) {
            int cap=d/2+pick(4);
            rect(u,t-d,1,cap+3,53);
            rect(u,t-d,1,cap,56);
            if (i%6<4) rect(u,t-d-1,1,2,58);
        }
    }
}

static void lamp(int x,int y,int bright) {
    int r=scale(bright?5:3);
    for (int j=0;j<r*10;j++) {
        int u=pick(4*r)-2*r,v=pick(4*r)-2*r;
        if (u*u+v*v<4*r*r) rect(x+u,y+v,2,1,j%3?60:61);
    }
    tile(x-r,y-r,2*r+1,2*r+1,60,r-1);
    tile(x-r+1,y-r+1,2*r-1,2*r-1,62,r-1);
    if (bright) {
        rect(x-r-2,y,2*r+5,1,17);
        rect(x,y-r-2,1,2*r+5,17);
    }
    tile(x-r/2,y-r/2,r+1,r+1,18,r/2);
    rect(x-r+1,y,r*2-1,1,18);
    rect(x,y-r+1,1,r*2-1,18);
    rect(x-1,y-1,3,3,20);
    rect(x,y,1,1,21);
}

static void tree(int x,int base) {
    int top=BAR/7,h=base-top;
    rect(x-scale(5),top,scale(10),h,60);
    for (int j=12;j>=1;j--) {
        int y=top+(j-1)*h/14;
        int r=h*(j+2)/39;
        for (int k=0;k<3;k++) {
            for (int side=-1;side<=1;side+=2) {
                int span=r*(92-k*26+pick(14))/100;
                bough(x-side*scale(3),y+scale(6*k+pick(8)),side,span,scale(9+j+pick(12)),k!=1);
            }
        }
        int direction=pick(2)?1:-1;
        bough(x-direction*r/5,y+scale(10),direction,r/2,scale(15+pick(8)+j/2),1);
    }
    for (int j=1;j<=12;j++) {
        int y=top+(j-1)*h/14;
        int r=h*(j+1)/40;
        int bulbs=j/3+2;
        for (int k=0;k<bulbs;k++) {
            int u=(2*k+1)*r/bulbs-r+pick(scale(11))-scale(5);
            int t=y+scale(14+j+pick(12))-abs(u)/10;
            lamp(x+u,t,!pick(4));
        }
    }
    static const int star[][2]={{0,-13},{3,-4},{13,-4},{5,2},{8,12},{0,6},{-8,12},{-5,2},{-13,-4},{-3,-4},{0,-13}};
    for (int i=0;i<10;i++) {
        int u=x+scale(star[i][0]),v=top+scale(star[i][1]);
        int a=x+scale(star[i+1][0]),b=top+scale(star[i+1][1]);
        line(u,v+1,a,b+1,17);
        line(u,v,a,b,20);
        line(u,v-1,a,b-1,18);
    }
    lamp(x,top,1);
}

void winter(void) {
    seed=12;
    int ground=BAR*63/100,cx=W*3/4,base=BAR*87/100;
    forest(ground);
    snow(ground,cx,base);
    tree(cx,base);
    for (int i=0;i<scale(1050);i++) {
        int x=pick(W),y=pick(BAR),r=pick(20);
        int size=r<13?1:r<19?scale(2):scale(3);
        if (size<=2) rect(x,y,size,size,r<15?54+pick(4):58);
        else tile(x,y,size,size,r<19?58:59,1);
    }
}
