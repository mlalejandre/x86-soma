#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "md_z80.h"
static uint8_t M[65536]; static int np; static uint16_t pa[16]; static uint8_t pv[16]; static char pd[16];
static uint8_t l(void*x,uint16_t a){(void)x;return M[a];}
static void e(void*x,uint16_t a,uint8_t v){(void)x;M[a]=v;}
static uint8_t in(void*x,uint16_t p){(void)x;for(int i=0;i<np;i++)if(pd[i]=='r'&&pa[i]==p)return pv[i];return 0xFF;}
static void out(void*x,uint16_t p,uint8_t v){(void)x;(void)p;(void)v;}
/* formato: nombre / 26 valores iniciales / nram pares / nport (dir val tipo) / 26 finales / nram pares / ciclos */
static const char *K[]={"pc","sp","a","b","c","d","e","f","h","l","i","r","ei","wz","ix","iy","af_","bc_","de_","hl_","im","p","q","iff1","iff2"};
int main(int argc,char**argv){
 int mostrar=argc>1?atoi(argv[1]):3; char nombre[100]; int tot=0,ok=0,cok=0;
 while(scanf(" %99[^\n]",nombre)==1){
  unsigned I[25],F[25]; int nr; unsigned ram[64][2];
  for(int i=0;i<25;i++)scanf("%u",&I[i]); scanf("%d",&nr); for(int i=0;i<nr;i++){scanf("%u %u",&ram[i][0],&ram[i][1]);M[ram[i][0]]=(uint8_t)ram[i][1];}
  scanf("%d",&np); for(int i=0;i<np;i++){unsigned a,v;scanf("%u %u %c",&a,&v,&pd[i]);pa[i]=(uint16_t)a;pv[i]=(uint8_t)v;}
  for(int i=0;i<25;i++)scanf("%u",&F[i]); int nf; unsigned fr[64][2]; scanf("%d",&nf); for(int i=0;i<nf;i++)scanf("%u %u",&fr[i][0],&fr[i][1]); int ciclos; scanf("%d",&ciclos);
  struct z80 z; memset(&z,0,sizeof z); z.lee=l;z.esc=e;z.ent=in;z.sal=out;
  z.pc=I[0];z.sp=I[1];z.a=I[2];z.b=I[3];z.c=I[4];z.d=I[5];z.e=I[6];z.f=I[7];z.h=I[8];z.l=I[9];z.i=I[10];z.r=I[11];z.ei=0;z.wz=I[13];z.ix=I[14];z.iy=I[15];
  z.af2=I[16];z.bc2=I[17];z.de2=I[18];z.hl2=I[19];z.im=I[20];z.q=I[22];z.iff1=I[23];z.iff2=I[24];
  int cy=z80_paso(&z);
  unsigned G[25]={z.pc,z.sp,z.a,z.b,z.c,z.d,z.e,z.f,z.h,z.l,z.i,z.r,z.ei,z.wz,z.ix,z.iy,z.af2,z.bc2,z.de2,z.hl2,z.im,F[21],z.q,z.iff1,z.iff2};
  int bien=1; char why[400]="";
  for(int i=0;i<25;i++){ if(i==12||i==21)continue; if(G[i]!=F[i]){bien=0;snprintf(why+strlen(why),sizeof why-strlen(why),"%s=%x(%x) ",K[i],G[i],F[i]);} }
  for(int i=0;i<nf;i++)if(M[fr[i][0]]!=fr[i][1]){bien=0;snprintf(why+strlen(why),sizeof why-strlen(why),"m[%x]=%x(%x) ",fr[i][0],M[fr[i][0]],fr[i][1]);break;}
  tot++; if(bien){ok++; if(cy==ciclos)cok++; else if(mostrar>0&&getenv("CIC")){mostrar--;printf("  ciclos %s %d (%d)\n",nombre,cy,ciclos);}}
  else if(mostrar>0){mostrar--;printf("  FALLO %s: %s\n",nombre,why);}
  for(int i=0;i<nf;i++)M[fr[i][0]]=0; for(int i=0;i<nr;i++)M[ram[i][0]]=0;
 }
 printf("RES %d %d %d\n",tot,ok,cok); return 0;}
