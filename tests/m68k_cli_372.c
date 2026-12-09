#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "md_m68k.h"
static uint8_t *M;
static uint8_t l8(void*x,uint32_t a){(void)x;return M[a&0xFFFFFF];}
static uint16_t l16(void*x,uint32_t a){(void)x;a&=0xFFFFFF;return (uint16_t)(M[a]<<8|M[(a+1)&0xFFFFFF]);}
static void e8(void*x,uint32_t a,uint8_t v){(void)x;M[a&0xFFFFFF]=v;}
static void e16(void*x,uint32_t a,uint16_t v){(void)x;a&=0xFFFFFF;M[a]=(uint8_t)(v>>8);M[(a+1)&0xFFFFFF]=(uint8_t)v;}
struct st{uint32_t d[8],a[7],usp,ssp,sr,pc,pf[2];int nram;uint32_t ram[400][2];};
static int lee_st(FILE*f,struct st*s){if(fscanf(f,"%u %u %u %u %u %u %u %u",&s->d[0],&s->d[1],&s->d[2],&s->d[3],&s->d[4],&s->d[5],&s->d[6],&s->d[7])!=8)return 0;
 for(int i=0;i<7;i++)if(fscanf(f,"%u",&s->a[i])!=1)return 0; if(fscanf(f,"%u %u %u %u %u %u %d",&s->usp,&s->ssp,&s->sr,&s->pc,&s->pf[0],&s->pf[1],&s->nram)!=7)return 0;
 for(int i=0;i<s->nram;i++)if(fscanf(f,"%u %u",&s->ram[i][0],&s->ram[i][1])!=2)return 0; return 1;}
int main(int argc,char**argv){
 M=calloc(1<<24,1); char nombre[200]; int tot=0,ok=0,saltados=0,ciclos_ok=0, mostrar=argc>1?atoi(argv[1]):3;
 static struct st I,F; int len;
 while(scanf(" %199[^\n]",nombre)==1){ if(!lee_st(stdin,&I)||!lee_st(stdin,&F)||scanf("%d",&len)!=1)break;
  for(int i=0;i<I.nram;i++)M[I.ram[i][0]&0xFFFFFF]=(uint8_t)I.ram[i][1];
  e16(0,I.pc,(uint16_t)I.pf[0]); e16(0,I.pc+2,(uint16_t)I.pf[1]);
  struct m68k c; memset(&c,0,sizeof c); c.lee8=l8;c.lee16=l16;c.esc8=e8;c.esc16=e16;
  for(int i=0;i<8;i++)c.d[i]=I.d[i]; for(int i=0;i<7;i++)c.a[i]=I.a[i];
  c.sr=(uint16_t)I.sr; if(I.sr&0x2000){c.a[7]=I.ssp;c.osp=I.usp;}else{c.a[7]=I.usp;c.osp=I.ssp;} c.pc=I.pc;
  int cy=m68k_paso(&c);
  if(c.error_dir){saltados++; for(int i=0;i<F.nram;i++)M[F.ram[i][0]&0xFFFFFF]=0; for(int i=0;i<I.nram;i++)M[I.ram[i][0]&0xFFFFFF]=0; continue;}
  tot++;
  uint32_t usp=(c.sr&0x2000)?c.osp:c.a[7], ssp=(c.sr&0x2000)?c.a[7]:c.osp;
  int bien=1; char why[300]=""; 
  for(int i=0;i<8;i++)if(c.d[i]!=F.d[i]){bien=0;snprintf(why+strlen(why),sizeof why-strlen(why),"d%d=%08x(%08x) ",i,c.d[i],F.d[i]);}
  for(int i=0;i<7;i++)if(c.a[i]!=F.a[i]){bien=0;snprintf(why+strlen(why),sizeof why-strlen(why),"a%d=%08x(%08x) ",i,c.a[i],F.a[i]);}
  if(usp!=F.usp){bien=0;snprintf(why+strlen(why),sizeof why-strlen(why),"usp=%08x(%08x) ",usp,F.usp);}
  if(ssp!=F.ssp){bien=0;snprintf(why+strlen(why),sizeof why-strlen(why),"ssp=%08x(%08x) ",ssp,F.ssp);}
  if(c.sr!=F.sr){bien=0;snprintf(why+strlen(why),sizeof why-strlen(why),"sr=%04x(%04x) ",c.sr,F.sr);}
  if((c.pc&0xFFFFFF)!=(F.pc&0xFFFFFF)){bien=0;snprintf(why+strlen(why),sizeof why-strlen(why),"pc=%06x(%06x) ",c.pc,F.pc);}
  for(int i=0;i<F.nram;i++)if(M[F.ram[i][0]&0xFFFFFF]!=F.ram[i][1]){bien=0;snprintf(why+strlen(why)>250?why+250:why+strlen(why),50,"m[%06x]=%02x(%02x) ",F.ram[i][0],M[F.ram[i][0]&0xFFFFFF],F.ram[i][1]);break;}
  if(bien){ok++; if(cy==len)ciclos_ok++; else if(mostrar>0 && getenv("CIC")){mostrar--;printf("  ciclos %s: %d (%d)\n",nombre,cy,len);}}
  else if(mostrar>0){mostrar--;printf("  FALLO %s: %s\n",nombre,why);}
  for(int i=0;i<F.nram;i++)M[F.ram[i][0]&0xFFFFFF]=0; for(int i=0;i<I.nram;i++)M[I.ram[i][0]&0xFFFFFF]=0;
  M[I.pc&0xFFFFFF]=M[(I.pc+1)&0xFFFFFF]=M[(I.pc+2)&0xFFFFFF]=M[(I.pc+3)&0xFFFFFF]=0;
  /* limpiar la pila (excepciones) */
  for(uint32_t k=0;k<16;k++){M[(F.ssp+k)&0xFFFFFF]=0;M[(F.ssp-k-1)&0xFFFFFF]=0;}
 }
 printf("RES %d %d %d %d\n",tot,ok,saltados,ciclos_ok); return 0;}
