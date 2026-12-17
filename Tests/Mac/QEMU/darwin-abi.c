/* QEMU-only Darwin ABI adapter. Production OCFs resolve libSystem on macOS;
   this test library maps BSD records and socket options to Linux AArch64. */
#define _GNU_SOURCE
#include <sys/socket.h>
#include <sys/syscall.h>
#include <sys/stat.h>
#include <netdb.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <stdint.h>
#include <stddef.h>
#include <unistd.h>
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <dlfcn.h>
struct d_sockaddr { uint8_t len, family; uint16_t port; uint32_t ip; uint8_t zero[8]; };
struct d_addrinfo { int flags,family,socktype,protocol; uint32_t addrlen,pad; char *canon; struct d_sockaddr *addr; struct d_addrinfo *next; };
struct d_attrlist { uint16_t count,reserved; uint32_t common,vol,dir,file,fork; };
_Static_assert(sizeof(struct d_sockaddr)==16 && sizeof(struct d_addrinfo)==48 && offsetof(struct d_addrinfo,addr)==32,"Darwin ABI");
_Static_assert(sizeof(struct d_attrlist)==24,"Darwin attrlist ABI");
static void tod(struct d_sockaddr *d,const struct sockaddr_in *l){memset(d,0,sizeof *d);d->len=16;d->family=2;d->port=l->sin_port;d->ip=l->sin_addr.s_addr;}
static void tol(struct sockaddr_in *l,const struct d_sockaddr *d){memset(l,0,sizeof *l);l->sin_family=AF_INET;l->sin_port=d->port;l->sin_addr.s_addr=d->ip;}
static _Thread_local int darwin_errno;
int *__error(void){switch(errno){case EAGAIN:darwin_errno=35;break;case EINPROGRESS:darwin_errno=36;break;case EALREADY:darwin_errno=37;break;default:darwin_errno=errno;}return &darwin_errno;}
int d_bind(int fd,struct d_sockaddr *a,int len) __asm__("bind");
int d_bind(int fd,struct d_sockaddr *a,int len){if(len!=16||a->family!=2||a->len!=16){errno=EINVAL;return -1;}struct sockaddr_in l;tol(&l,a);return syscall(SYS_bind,fd,&l,sizeof l);}
int d_connect(int fd,struct d_sockaddr *a,int len) __asm__("connect");
int d_connect(int fd,struct d_sockaddr *a,int len){if(len!=16||a->family!=2||a->len!=16){errno=EINVAL;return -1;}struct sockaddr_in l;tol(&l,a);return syscall(SYS_connect,fd,&l,sizeof l);}
int d_accept(int fd,struct d_sockaddr *a,int *len) __asm__("accept");
int d_accept(int fd,struct d_sockaddr *a,int *len){struct sockaddr_in l;socklen_t sz=sizeof l;if(*len<16){errno=EINVAL;return -1;}int r=syscall(SYS_accept,fd,&l,&sz);if(r>=0){tod(a,&l);*len=16;}return r;}
int d_set(int fd,int level,int opt,const void *val,int len) __asm__("setsockopt");
int d_set(int fd,int level,int opt,const void *val,int len){if(level!=65535){errno=EINVAL;return -1;}if(opt==0x1022)return 0;if(opt==4)return syscall(SYS_setsockopt,fd,SOL_SOCKET,SO_REUSEADDR,val,len);errno=EINVAL;return -1;}
int d_get(int fd,int level,int opt,void *val,int *len) __asm__("getsockopt");
int d_get(int fd,int level,int opt,void *val,int *len){if(level!=65535||opt!=0x1007){errno=EINVAL;return -1;}return syscall(SYS_getsockopt,fd,SOL_SOCKET,SO_ERROR,val,len);}
ssize_t d_send(int fd,const void *buf,size_t len,int flags) __asm__("send");
ssize_t d_send(int fd,const void *buf,size_t len,int flags){return syscall(SYS_sendto,fd,buf,len,flags|MSG_NOSIGNAL,NULL,0);}
void d_free(struct d_addrinfo *a) __asm__("freeaddrinfo");
void d_free(struct d_addrinfo *a){while(a){struct d_addrinfo *next=a->next;free(a->addr);free(a->canon);free(a);a=next;}}
int d_resolve(const char *node,const char *service,struct d_addrinfo *hint,struct d_addrinfo **result) __asm__("getaddrinfo");
int d_resolve(const char *node,const char *service,struct d_addrinfo *hint,struct d_addrinfo **result){
 int (*real)(const char*,const char*,const struct addrinfo*,struct addrinfo**)=dlsym(RTLD_NEXT,"getaddrinfo");
 void (*release)(struct addrinfo*)=dlsym(RTLD_NEXT,"freeaddrinfo");
 struct addrinfo h={.ai_family=hint->family,.ai_socktype=hint->socktype,.ai_protocol=hint->protocol,.ai_flags=hint->flags},*list=NULL;
 int r=real(node,service,&h,&list); *result=NULL; if(r)return r;
 struct d_addrinfo **tail=result;
 for(struct addrinfo *p=list;p;p=p->ai_next){if(p->ai_family!=AF_INET)continue;struct d_addrinfo *q=calloc(1,sizeof *q);if(!q)abort();q->addr=calloc(1,sizeof *q->addr);if(!q->addr)abort();tod(q->addr,(void*)p->ai_addr);q->addrlen=16;q->family=2;q->socktype=p->ai_socktype;q->protocol=p->ai_protocol;*tail=q;tail=&q->next;}
 release(list);return *result?0:-1;
}
int getattrlist(const char *path,struct d_attrlist *a,void *buf,size_t size,unsigned long opts){
 if(a->count!=5||a->common!=0x400||a->vol||a->dir||a->file||a->fork||size<20||opts){errno=EINVAL;return -1;}
 struct stat st;if(stat(path,&st))return -1;uint32_t count=20;int64_t sec=st.st_mtim.tv_sec,nsec=st.st_mtim.tv_nsec;
 memcpy(buf,&count,4);memcpy((char*)buf+4,&sec,8);memcpy((char*)buf+12,&nsec,8);return 0;
}
