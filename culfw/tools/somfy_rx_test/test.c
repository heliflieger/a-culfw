/* PC test: gcc -O2 -I../../clib -o test test.c ../../clib/somfy_rx.c && ./test
 * All frames are random, no real remote is used. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "somfy_rx.h"
static somfy_rx_t rx; static uint32_t t; static int lv; static int J; static double scale; static int glitch;
static int got; static uint8_t out[7];
static void edge(int l){ if(l==lv) return; lv=l; somfy_rx_edge(&rx,l,t);
  if(rx.ready){uint8_t d[7]; if(somfy_rx_decode(rx.frame,d)){got++;memcpy(out,d,7);} rx.ready=0;} }
static int rnd(int a){return a? rand()%(2*a+1)-a:0;}
static void hold(int l,int us){ edge(l); int d=us*scale+rnd(J); 
  if(glitch&&rand()%glitch==0&&d>400){int a=130+rand()%(d-300); int g=10+rand()%80; t+=a*72; edge(!l); t+=g*72; edge(l); t+=(d-a-g)*72;}
  else t+=d*72; }
static void bitsend(int b,int h){ hold(b?0:1,h); hold(b?1:0,h);} 
static void frame(uint8_t*f,int hw,int sw,int h,int gap){ for(int i=0;i<hw;i++){hold(1,h*4);hold(0,h*4);} hold(1,sw);hold(0,h);
  for(int i=0;i<56;i++) bitsend((f[i/8]>>(7-i%8))&1,h); hold(0,gap);}
static void noise(int n){ while(n--){ edge(!lv); t+=(20+rand()%900)*72; } }
int main(void){
  int bad=0; long tot=0,ok=0;
  struct{const char*n;int sw,h,gap,J;double s;int gl;}c[]={
   {"a-culfw sender",4860,620,620,0,1,0},{"real remote",4550,640,30415,0,1,0},{"Jitter 80us",4550,640,30415,80,1,0},
   {"-10% clock",4550,640,30415,40,.9,0},{"+10% clock",4550,640,30415,40,1.1,0},{"glitches 1/40",4550,640,30415,40,1,40}};
  for(unsigned k=0;k<6;k++){ J=c[k].J;scale=c[k].s;glitch=c[k].gl; int hit=0,wrong=0; 
   for(int n=0;n<3000;n++){ uint8_t p[7],f[7]; for(int i=0;i<7;i++)p[i]=rand(); p[0]=0xA0|(rand()&15); p[1]&=0xF0; uint8_t s=0; for(int i=0;i<7;i++)s^=p[i]^(p[i]>>4); p[1]|=s&15;
    f[0]=p[0];for(int i=1;i<7;i++)f[i]=p[i]^f[i-1];
    noise(200); got=0; hold(1,9415);hold(0,89565); for(int r=0;r<3;r++)frame(f,r?7:2,c[k].sw,c[k].h,c[k].gap); noise(5);
    if(got&&!memcmp(out,p,7))hit++; else if(got)wrong++; }
   printf("%-20s decoded %d/3000 wrong %d\n",c[k].n,hit,wrong); if(hit<2970||wrong)bad=1; }
  J=0;scale=1;glitch=0; got=0; noise(20000000); printf("noise only, 20M edges: %d false alarms\n",got); if(got)bad=1;
  printf("%s\n",bad?"FAILED":"ALL OK"); return bad; }
