/* SOMA_1101_RED_SIN_ESPERAS: un cable con distancia para probar SOMA en QEMU: un TAP de Linux con retardo, ancho de banda y perdidas.
 *   cc -O2 tools/banco_web/lazo.c -o /tmp/lazo && /tmp/lazo tapsoma 30 100 0        (nombre, ms de ida, Mbit/s, perdidas por millon; hace falta ser root)
 *   ip addr add 10.0.2.2/24 dev tapsoma; ip link set tapsoma up; un servidor en 10.0.2.2 y un DNS en 10.0.2.3
 *   python3 tools/soma_viva.py arranca --netdev "dgram,local.type=unix,local.path=/tmp/lazo_b,remote.type=unix,remote.path=/tmp/lazo_a"
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include <poll.h>
#include <time.h>
#include <stdint.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <net/if.h>
#include <linux/if_tun.h>
static uint64_t us(void){struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return t.tv_sec*1000000ull+t.tv_nsec/1000;}
struct q{uint64_t t;int n;uint8_t b[1700];};static struct q *Q[2];static unsigned h[2],e[2];static uint64_t libre[2];
int main(int c,char**v){uint64_t ow=atoi(v[2])*1000ull;double mb=atof(v[3]);int pp=atoi(v[4]);
 int f=open("/dev/net/tun",O_RDWR);struct ifreq r;memset(&r,0,sizeof r);r.ifr_flags=IFF_TAP|IFF_NO_PI;strcpy(r.ifr_name,v[1]);if(ioctl(f,TUNSETIFF,&r)){perror("tap");return 1;}
 int s=socket(AF_UNIX,SOCK_DGRAM,0);struct sockaddr_un a={AF_UNIX,"/tmp/lazo_a"},b={AF_UNIX,"/tmp/lazo_b"};unlink(a.sun_path);if(bind(s,(void*)&a,sizeof a)){perror("bind");return 1;}
 for(int i=0;i<2;i++)Q[i]=malloc(sizeof(struct q)*8192);
 fprintf(stderr,"listo\n");
 for(;;){struct pollfd p[2]={{f,POLLIN,0},{s,POLLIN,0}};int w=1;poll(p,2,w);
  for(int i=0;i<2;i++)if(p[i].revents&POLLIN){for(int k=0;k<1;k++){uint8_t t[1700];int n=i?recv(s,t,1700,0):read(f,t,1700);if(n<=0)break;if(rand()%1000000<pp)break;if(e[i]-h[i]>=2000)break;struct q*x=&Q[i][e[i]++%8192];uint64_t y=us();libre[i]=(libre[i]>y?libre[i]:y)+(uint64_t)(n*8/mb);x->t=libre[i]+ow;x->n=n;memcpy(x->b,t,n);}}
  for(int i=0;i<2;i++)while(h[i]!=e[i]&&Q[i][h[i]%8192].t<=us()){struct q*x=&Q[i][h[i]++%8192];if(i)(void)!write(f,x->b,x->n);else sendto(s,x->b,x->n,0,(void*)&b,sizeof b);}
 }}
