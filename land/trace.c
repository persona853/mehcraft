/* SPDX-License-Identifier: MIT */
/* included at the end of land.c with -DTRACE: prints every remaining GL draw of a few pictures, with its time */
#include <time.h>
static double nw(void){struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return t.tv_sec*1e3+t.tv_nsec/1e6;}
static int tn, tprog, tcount, tinst; static double tt0; static void (*fin)(void); static int seen[4096];
JNIEXPORT jint JNICALL Java_meh_Fast_shape(JNIEnv*e,jclass c,jint mode,jint count,jint type,jlong first,jint inst,jint base,jint bi){
 if(!start())return 0; if(!fin){void*l=dlopen("libGL.so.1",RTLD_NOW);fin=dlsym(l,"glFinish");} fin(); int i,p=I1(GL_CURRENT_PROGRAM); tprog=p;tcount=count;tinst=inst; tn++;
 if(p<4096&&!seen[p]){seen[p]=1; int sh[4],n=0,j,l; static char src[200000]; p_glGetAttachedShaders(p,4,&n,sh); for(j=0;j<n;j++){l=0;p_glGetShaderSource(sh[j],sizeof src,&l,src);char nm[64];sprintf(nm,"/tmp/sh/%d_%d.glsl",p,j);FILE*f=fopen(nm,"w");if(f){fwrite(src,1,l,f);fclose(f);}}
  fprintf(stderr,"@S prog %d mode %x type %x inst %d blend %d depth %d func %x cull %d scissor %d |",p,mode,type,inst,p_glIsEnabled(GL_BLEND),p_glIsEnabled(GL_DEPTH_TEST),I1(GL_DEPTH_FUNC),p_glIsEnabled(GL_CULL_FACE),p_glIsEnabled(GL_SCISSOR_TEST)); fprintf(stderr," src %x dst %x sa %x da %x\n",I1(GL_BLEND_SRC_RGB),I1(GL_BLEND_DST_RGB),I1(GL_BLEND_SRC_ALPHA),I1(GL_BLEND_DST_ALPHA));}
 tt0=nw(); return 0;}
JNIEXPORT void JNICALL Java_meh_Fast_after(JNIEnv*e,jclass c){ fin(); double t=nw()-tt0; static double sum[4096]; static int cnt[4096]; static long vs[4096]; static double last; if(tprog<4096){sum[tprog]+=t;cnt[tprog]++;vs[tprog]+=tcount*(tinst?tinst:1);} if(nw()-last>10000){int i,fb=I1(GL_DRAW_FRAMEBUFFER_BINDING);last=nw(); fprintf(stderr,"@T ----\n"); for(i=0;i<4096;i++)if(cnt[i]){fprintf(stderr,"@T prog %d draws %d verts %ld ms %.1f\n",i,cnt[i],vs[i],sum[i]);sum[i]=cnt[i]=vs[i]=0;}} }
