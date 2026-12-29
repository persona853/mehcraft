/* Lists every big memory block outside Java and who asked for it. gcc -m32 -shared -fPIC -o hook.so big-blocks.c -ldl, then LD_PRELOAD=hook.so. Writes /tmp/hook.log */
#define _GNU_SOURCE
#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/mman.h>
#include <execinfo.h>
static int fd=-1; static __thread int in;
static void lg(const char*k,size_t n,void*p){ if(in||n<400000)return; in=1; if(fd<0)fd=open("/tmp/hook.log",O_CREAT|O_WRONLY|O_APPEND,0644); void*b[14];int i,c=backtrace(b,14);char s[2000];int l=sprintf(s,"%s %zu %p",k,n,p);
 for(i=2;i<c;i++){Dl_info d;if(dladdr(b[i],&d)&&d.dli_fname){const char*f=strrchr(d.dli_fname,'/');l+=snprintf(s+l,sizeof s-l," %s:%s",f?f+1:d.dli_fname,d.dli_sname?d.dli_sname:"?");}} s[l++]='\n';write(fd,s,l);in=0;}
void*malloc(size_t n){static void*(*r)(size_t);if(!r)r=dlsym(RTLD_NEXT,"malloc");void*p=r(n);lg("M",n,p);return p;}
int posix_memalign(void**q,size_t a,size_t n){static int(*r)(void**,size_t,size_t);if(!r)r=dlsym(RTLD_NEXT,"posix_memalign");int e=r(q,a,n);lg("M",n,*q);return e;}
void*realloc(void*o,size_t n){static void*(*r)(void*,size_t);if(!r)r=dlsym(RTLD_NEXT,"realloc");if(!in&&o&&fd>=0){char s[50];int l=0;(void)l;(void)s;}void*p=r(o,n);if(n>=400000&&p!=o&&fd>=0){dprintf(fd,"F 0 %p\n",o);}lg("M",n,p);return p;}
void free(void*p){static void(*r)(void*);if(!r)r=dlsym(RTLD_NEXT,"free");if(p&&fd>=0&&!in&&((unsigned long)p&0xfff)<=64)dprintf(fd,"F 0 %p\n",p);r(p);}
void*mmap(void*a,size_t n,int pr,int f,int d,off_t o){static void*(*r)(void*,size_t,int,int,int,off_t);if(!r)r=dlsym(RTLD_NEXT,"mmap");void*p=r(a,n,pr,f,d,o);if(d<0)lg("P",n,p);return p;}
void*mmap64(void*a,size_t n,int pr,int f,int d,off64_t o){static void*(*r)(void*,size_t,int,int,int,off64_t);if(!r)r=dlsym(RTLD_NEXT,"mmap64");void*p=r(a,n,pr,f,d,o);if(d<0)lg("P",n,p);return p;}
int munmap(void*a,size_t n){static int(*r)(void*,size_t);if(!r)r=dlsym(RTLD_NEXT,"munmap");if(fd>=0&&n>=400000)dprintf(fd,"F 0 %p\n",a);return r(a,n);}
