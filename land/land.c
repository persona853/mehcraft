/* SPDX-License-Identifier: MIT. Copyright (c) 2026 persona853 */
/* land.c: Mehcraft's own renderer. Draws nearly everything in a Minecraft world on the processor (SSE2, one core).
 *
 * How to read this file. Minecraft thinks it is talking to OpenGL. The patched game (fast/src) offers every drawing call
 * to the functions called Java_meh_Fast_*. Each of them returns 0 when it sees something it doesn't know exactly:
 * then OpenGL (Mesa) draws it the normal way. So a wrong guess costs time, never a wrong picture.
 *
 *   _clear  empties the picture         _land   blocks and water           _shape  everything else (mobs, hand, sky, text)
 *   _show   puts it on the screen, 2x   _sync   OpenGL needs our picture   _touched / _wrote   a texture / land memory changed
 *
 * The parts, in order: OpenGL functions we use, copies of textures, the picture and its depth, the painter for any flat
 * shape, the older land code (now for water), the quick land, reading the game's shaders, _land, _shape, _show.
 *
 * Words: Ct = the OpenGL texture our picture stands for, Cv = our copy is valid, Cd = our copy is newer than OpenGL's.
 * W, H = size of the picture (half the window). A "face" is one side of a block.
 * More: docs/renderer.md. Extra builds: -DTIMES prints how long each part takes, -DTRACE lists what OpenGL still draws. */
#define _GNU_SOURCE
#ifdef _WIN32
#include <windows.h>
#undef near      /* words from 1985 that Windows still keeps for itself */
#undef far
#endif
#include <GL/gl.h>
#include <GL/glcorearb.h>
#include <jni.h>
#include <stdio.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <time.h>
#include <emmintrin.h>
#ifdef _WIN32       /* Windows has the same things under other names. malloc there always gives addresses that fit SSE2 (64-bit) */
static int posix_memalign(void **p, size_t a, size_t n) { *p = malloc(n); return *p == 0; }
static void clock_get(struct timespec *t) { static LARGE_INTEGER f; LARGE_INTEGER c; if (!f.QuadPart) QueryPerformanceFrequency(&f); QueryPerformanceCounter(&c); t->tv_sec = c.QuadPart / f.QuadPart; t->tv_nsec = (long) (c.QuadPart % f.QuadPart * 1000000000LL / f.QuadPart); }
#define clock_gettime(k, t) clock_get(t)
#else
#include <dlfcn.h>
#endif

#ifdef TIMES
#include <time.h>
static double ck(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1e3 + t.tv_nsec / 1e6; }
static double tsum[16]; static int tcnt[16]; typedef struct { int k; double t; } Tm; static void tend(Tm *t) { tsum[t->k] += ck() - t->t; tcnt[t->k]++; }
static void tprint(void) { static double last; static const char *nm[] = {"land","shape","clear","show","tex","begin","scene","no","flush","ubo+att","water","","putw","again"}; int i; if (ck() - last < 10000) return; last = ck(); fprintf(stderr, "@@"); for (i = 0; i < 14; i++) { fprintf(stderr, " %s %.2f/%d", nm[i], tcnt[3] ? tsum[i] / tcnt[3] : 0, tcnt[3] ? tcnt[i] / tcnt[3] : 0); } fprintf(stderr, " pics %d\n", tcnt[3]); memset(tsum, 0, sizeof tsum); memset(tcnt, 0, sizeof tcnt); }
#define TIMER(K) Tm tm_ __attribute__((cleanup(tend))) = { K, ck() };
#else
#define TIMER(K)
#define tprint()
#endif
typedef unsigned char u8; typedef unsigned short u16; typedef unsigned int u32;
#define FN(X) \
 X(void,glGetIntegerv,(int,int*)) X(void,glGetActiveUniform,(int,int,int,int*,int*,int*,char*)) X(void,glGetProgramiv,(int,int,int*)) \
 X(void,glGetIntegeri_v,(int,int,int*)) X(void,glGetInteger64i_v,(int,int,long long*)) X(int,glGetUniformLocation,(int,const char*)) X(void,glGetUniformiv,(int,int,int*)) \
 X(void,glGetNamedBufferSubData,(int,ptrdiff_t,ptrdiff_t,void*)) X(int,glIsEnabled,(int)) X(void,glGetTextureLevelParameteriv,(int,int,int,int*)) X(void,glActiveTexture,(int)) \
 X(void,glGetNamedFramebufferAttachmentParameteriv,(int,int,int,int*)) X(void*,glMapNamedBufferRange,(int,ptrdiff_t,ptrdiff_t,int)) X(void,glUnmapNamedBuffer,(int)) \
 X(void,glGetTextureImage,(int,int,int,int,int,void*)) X(void,glTextureSubImage2D,(int,int,int,int,int,int,int,int,const void*)) X(void,glBindBuffer,(int,int)) \
 X(void,glPixelStorei,(int,int)) X(int,glGetError,(void)) X(void,glGetAttachedShaders,(int,int,int*,int*)) X(void,glGetShaderSource,(int,int,int*,char*)) X(void,glGetVertexAttribiv,(int,int,int*)) X(void,glGetFloatv,(int,float*)) X(void,glGetSamplerParameteriv,(int,int,int*)) X(void,glClear,(int)) X(void,glGetNamedBufferParameteriv,(int,int,int*))
#define D(r,n,a) static r (*p_##n) a;
FN(D)
/* finds the OpenGL functions, once. 0: not possible here, then this whole file stays out of the way */
static int start(void) {
    static int ok = -1; if (ok >= 0) return ok;
#ifdef _WIN32
    HMODULE l = GetModuleHandleA("opengl32.dll"); PROC (WINAPI *w)(LPCSTR) = l ? (PROC (WINAPI*)(LPCSTR)) GetProcAddress(l, "wglGetProcAddress") : 0; ok = w != 0; void *q;
#define g(n) (q = (void*) w(n), (size_t) q + 1 < 5 ? (void*) GetProcAddress(l, n) : q)    /* the oldest functions only exist in the file itself */
#else
    void *l = dlopen("libGL.so.1", RTLD_NOW); void *(*g)(const char*) = l ? (void*(*)(const char*)) dlsym(l, "glXGetProcAddress") : 0; ok = g != 0;
#endif
#define L(r,n,a) if (ok && !(p_##n = (r(*)a) g(#n))) ok = 0;
    FN(L)
#undef g
    return ok;
}


static int I1(int k) { int v = 0; p_glGetIntegerv(k, &v); return v; }
static int TX(int t, int k) { int v = 0; p_glGetTextureLevelParameteriv(t, 0, k, &v); return v; }

/* ---- pictures: our own copies of the textures ---- */
typedef struct { int id, w, h, shift, stale; u32 *px; double at; } Tex;
static Tex tx[48]; static int ntx, evict; static double clock_ms(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1e3 + t.tv_nsec / 1e6; }
static double now;
static struct { int pk, un, v[8], in; } px; static const int PS[8] = { GL_PACK_ROW_LENGTH, GL_PACK_SKIP_ROWS, GL_PACK_SKIP_PIXELS, GL_PACK_ALIGNMENT, GL_UNPACK_ROW_LENGTH, GL_UNPACK_SKIP_ROWS, GL_UNPACK_SKIP_PIXELS, GL_UNPACK_ALIGNMENT };
static void pixIn(void) { int j; if (px.in++) return; px.pk = I1(GL_PIXEL_PACK_BUFFER_BINDING); px.un = I1(GL_PIXEL_UNPACK_BUFFER_BINDING); if (px.pk) p_glBindBuffer(GL_PIXEL_PACK_BUFFER, 0); if (px.un) p_glBindBuffer(GL_PIXEL_UNPACK_BUFFER, 0); for (j = 0; j < 8; j++) { px.v[j] = I1(PS[j]); p_glPixelStorei(PS[j], (j & 3) == 3 ? 4 : 0); } }
static void pixOut(void) { int j; if (--px.in) return; for (j = 0; j < 8; j++) p_glPixelStorei(PS[j], px.v[j]); if (px.pk) p_glBindBuffer(GL_PIXEL_PACK_BUFFER, px.pk); if (px.un) p_glBindBuffer(GL_PIXEL_UNPACK_BUFFER, px.un); }
/* our copy of a texture, read again when the game changed it */
static Tex *tex(int id) {
    int i; Tex *t = 0; if (!id) return 0; for (i = 0; i < ntx; i++) if (tx[i].id == id) { t = tx + i; break; }
    if (t && (!t->stale || (t->w * t->h > 65536 && now - t->at < 1000))) return t;                  /* moving water and lava: a new look once a second is enough */
    int w = TX(id, GL_TEXTURE_WIDTH), h = TX(id, GL_TEXTURE_HEIGHT); if (w < 1 || h < 1 || w > 4096 || h > 4096) return 0;
    if (!t) { t = ntx < 48 ? tx + ntx++ : tx + (evict = (evict + 1) % 48); t->id = id; }
    if (t->w != w || t->h != h || !t->px) { free(t->px); t->px = malloc(w * h * 4); if (!t->px) { t->id = 0; return 0; } t->w = w; t->h = h; for (t->shift = 0; 1 << t->shift < w; t->shift++); if (1 << t->shift != w) t->shift = -1; }
    { TIMER(4) pixIn(); p_glGetTextureImage(id, 0, GL_RGBA, GL_UNSIGNED_BYTE, w * h * 4, t->px); pixOut(); } t->stale = 0; t->at = now; return t;
}
static void touch(int id) { int i; for (i = 0; i < ntx; i++) if (tx[i].id == id) tx[i].stale = 1; }

/* ---- the picture being painted. Ct: which OpenGL texture it stands for, Cv: ours is good, Cd: ours is newer ---- */
static u32 *col; static float *dep; static int W, H, Ct, Cv, Cd;
static struct { int t, v, d; float *b; } Z[2]; static int zi;
/* how many land layers are in the picture since the depth was emptied, and nothing else that has depth. -1: something else came in between */
static int seq = -1, solid;   /* solid: how many layers of land are known in this picture */
/* OpenGL gets our newer picture (flushC) or depth (flushZ). Slow: the goal is zero of these per picture */
static void flushC(void) { if (Cv && Cd) { pixIn(); p_glTextureSubImage2D(Ct, 0, 0, 0, W, H, GL_RGBA, GL_UNSIGNED_BYTE, col); pixOut(); } Cd = 0; }
static void flushZ(int i) { if (Z[i].v && Z[i].d) { pixIn(); p_glTextureSubImage2D(Z[i].t, 0, 0, 0, W, H, GL_DEPTH_COMPONENT, GL_FLOAT, Z[i].b); pixOut(); } Z[i].d = 0; }
static void flushAll(void) { flushC(); flushZ(0); flushZ(1); }
static const char *why = "?"; static void forget(void) { TIMER(8) seq = -1;
#ifdef TIMES
 { static int n; if (Cv && n++ % 200 < 4) fprintf(stderr, "@F %s cd %d zd %d %d\n", why, Cd, Z[0].d, Z[1].d); why = "?"; }
#endif
  flushAll(); Cv = Z[0].v = Z[1].v = 0; }
static void att(int fb, int *c, int *d) { *c = *d = 0; if (!fb) return; p_glGetNamedFramebufferAttachmentParameteriv(fb, GL_COLOR_ATTACHMENT0, GL_FRAMEBUFFER_ATTACHMENT_OBJECT_NAME, c); p_glGetNamedFramebufferAttachmentParameteriv(fb, GL_DEPTH_ATTACHMENT, GL_FRAMEBUFFER_ATTACHMENT_OBJECT_NAME, d); }
static int isMain(int c, int d) { static int lc, ld, lw, lh, ok, fmt; if (c != lc || d != ld || TX(c, GL_TEXTURE_WIDTH) != lw || TX(c, GL_TEXTURE_HEIGHT) != lh) { lc = c; ld = d; lw = TX(c, GL_TEXTURE_WIDTH); lh = TX(c, GL_TEXTURE_HEIGHT); fmt = TX(c, GL_TEXTURE_INTERNAL_FORMAT); ok = fmt == GL_RGBA8 && !(lw & 3) && lw >= 128 && lw <= 1280 && lh >= 64 && lh <= 800 && (!d || (TX(d, GL_TEXTURE_WIDTH) == lw && TX(d, GL_TEXTURE_HEIGHT) == lh)); } return ok; }
static int mainTex;                                                                                     /* the picture that has land in it: only that one is ours */
/* get ready to paint into this picture and depth. If OpenGL painted last, its version is read back first */
static int begin(int c, int d) { TIMER(5) 
    int w, h, i; if (c != mainTex || !isMain(c, d)) return 0; w = TX(c, GL_TEXTURE_WIDTH); h = TX(c, GL_TEXTURE_HEIGHT);
    if (w != W || h != H || !col) { Cv = Z[0].v = Z[1].v = Cd = Z[0].d = Z[1].d = 0; free(col); free(Z[0].b); free(Z[1].b); col = 0; if (posix_memalign((void**) &col, 16, w*h*4) || posix_memalign((void**) &Z[0].b, 16, w*h*4) || posix_memalign((void**) &Z[1].b, 16, w*h*4)) { col = 0; return 0; } W = w; H = h; }
    if (!Cv || Ct != c) { flushC(); Ct = c; pixIn(); p_glGetTextureImage(c, 0, GL_RGBA, GL_UNSIGNED_BYTE, W*H*4, col); pixOut(); Cv = 1; }
    if (d) { for (i = 0; i < 2 && Z[i].t != d; i++); if (i == 2) { i = !zi; flushZ(i); Z[i].t = d; Z[i].v = 0; } if (!Z[i].v) { pixIn(); p_glGetTextureImage(d, 0, GL_DEPTH_COMPONENT, GL_FLOAT, W*H*4, Z[i].b); pixOut(); Z[i].v = 1; } zi = i; dep = Z[i].b; }
    return 1;
}
/* OpenGL is going to draw something itself: hand the picture over if it needs it */
static int no(void) { TIMER(7)  int c, d, i, act; att(I1(GL_DRAW_FRAMEBUFFER_BINDING), &c, &d); why = "gl draw"; if (c == mainTex || (d && (d == Z[0].t || d == Z[1].t))) forget(); else { touch(c); if (Cd || Z[0].d || Z[1].d) { act = I1(GL_ACTIVE_TEXTURE); for (i = 0; i < 6; i++) { int b; p_glActiveTexture(GL_TEXTURE0 + i); b = I1(GL_TEXTURE_BINDING_2D); if (b && (b == Ct || b == Z[0].t || b == Z[1].t)) { flushAll(); break; } } p_glActiveTexture(act); } } return 0; }
/* no() is every "I don't know this" exit. sync: the game is about to read the picture. touched: a texture has new contents */
JNIEXPORT void JNICALL Java_meh_Fast_sync(JNIEnv *e, jclass k) { why = "sync"; if (start()) forget(); }
JNIEXPORT void JNICALL Java_meh_Fast_touched(JNIEnv *e, jclass k, jint id) { touch(id); if (id == Ct) { Cv = Cd = 0; seq = -1; } }
static int scissorAll(void) { int s[4]; p_glGetIntegerv(GL_SCISSOR_BOX, s); return s[0] <= 0 && s[1] <= 0 && s[0] + s[2] >= W && s[1] + s[3] >= H; }
JNIEXPORT jint JNICALL Java_meh_Fast_clear(JNIEnv *e, jclass k, jint mask) { TIMER(2) 
    int c, d, i, j, n = W * H, whole = 1; if (!start()) return 0; att(I1(GL_DRAW_FRAMEBUFFER_BINDING), &c, &d); if (!(mask & GL_COLOR_BUFFER_BIT)) c = 0; if (!(mask & GL_DEPTH_BUFFER_BIT)) d = 0;
    if ((c && c != mainTex) || (d && d != Z[0].t && d != Z[1].t) || (!c && !d) || !col || (p_glIsEnabled(GL_SCISSOR_TEST) && !(whole = scissorAll())) || (c && (TX(c, GL_TEXTURE_WIDTH) != W || TX(c, GL_TEXTURE_HEIGHT) != H)) || (d && (TX(d, GL_TEXTURE_WIDTH) != W || TX(d, GL_TEXTURE_HEIGHT) != H)) || (mask & ~(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT))) { if (c == mainTex || (d && (d == Z[0].t || d == Z[1].t))) { why = "clear";
#ifdef TIMES
 { static int n; if (n++ % 300 < 3) fprintf(stderr, "@C mask %x c %d main %d d %d z %d %d W %d %d dw %d %d scissor %d\n", mask, c, mainTex, d, Z[0].t, Z[1].t, W, H, d ? TX(d, GL_TEXTURE_WIDTH) : 0, d ? TX(d, GL_TEXTURE_HEIGHT) : 0, p_glIsEnabled(GL_SCISSOR_TEST)); }
#endif
 forget(); } touch(c); return 0; }
    if (c) { float f[4]; u32 v = 0; p_glGetFloatv(GL_COLOR_CLEAR_VALUE, f); for (i = 3; i >= 0; i--) v = v << 8 | (u32) (f[i] < 0 ? 0 : f[i] > 1 ? 255 : f[i] * 255 + 0.5f); __m128i x = _mm_set1_epi32(v | 0xFF000000); for (i = 0; i < n; i += 4) _mm_store_si128((__m128i*) (col + i), x); Ct = c; Cv = Cd = 1; }
    if (d) { float f = 0; p_glGetFloatv(GL_DEPTH_CLEAR_VALUE, &f); __m128 x = _mm_set1_ps(f); j = d == Z[1].t; for (i = 0; i < n; i += 4) _mm_store_ps(Z[j].b + i, x); Z[j].v = Z[j].d = 1; seq = solid = 0; }
    return 1;
}

/* ---- painting one flat shape ---- */
typedef struct { float x, y, z, w, u, v; } V;
static float M[16], cam[3], fogC[4], fogP[6]; static int camB[3], bx0, bx1, by0, by1;
static const Tex *T; static u8 lightmap[1024];
static u16 shade[8] __attribute__((aligned(16))), plus[8] __attribute__((aligned(16)));                /* pixel = texture * shade + plus */
enum { HOLES = 1, BLEND = 2, ADD = 4, INVERT = 8, NOZ = 16, KEEPZ = 32, CULL = 64, AFTER = 128, WRAP = 256 }; static int thr;
/* The painter for any flat shape, four pixels at a time. For each row it finds the left and right edge, then walks along it.
 * F says what is needed (holes, see-through, no depth...). It is a constant in each FILL below, so the compiler makes a
 * separate version without the questions. noinline matters: together in one function gcc runs out of registers, 2-3x slower */
static inline __attribute__((always_inline)) void fillX(const V *p, int n, float u0, float u1, float v0, float v1, const int F) {
    float X[8], Y[8], I[8], D[8], U[8], Q[8], lo = 1e9f, hi = -1e9f; int i, y;
    for (i = 0; i < n; i++) { float w = 1.0f / p[i].w; I[i] = w; X[i] = (p[i].x * w * 0.5f + 0.5f) * W; Y[i] = (p[i].y * w * 0.5f + 0.5f) * H; if (fabsf(X[i]) < 30000 && fabsf(Y[i]) < 30000) { X[i] = _mm_cvtss_si32(_mm_set_ss(X[i] * 32)) / 32.0f; Y[i] = _mm_cvtss_si32(_mm_set_ss(Y[i] * 32)) / 32.0f; } D[i] = p[i].z * w; U[i] = p[i].u * w; Q[i] = p[i].v * w; if (Y[i] < lo) lo = Y[i]; if (Y[i] > hi) hi = Y[i]; }
    int ya = lo <= by0 + 0.5f ? by0 : lo >= by1 ? by1 : (int) ceilf(lo - 0.5f), yb = hi >= by1 + 0.5f ? by1 : hi <= by0 ? by0 : (int) ceilf(hi - 0.5f); if (ya >= yb) return;
    int b = 1; float best = 0; for (i = 1; i + 1 < n; i++) { float a = (X[i]-X[0])*(Y[i+1]-Y[0]) - (X[i+1]-X[0])*(Y[i]-Y[0]); if (fabsf(a) > fabsf(best)) { best = a; b = i; } }
    if (best < 1e-4f && ((F & CULL) || best > -1e-4f)) return;
    float r = 1.0f / best, ax = X[b]-X[0], ay = Y[b]-Y[0], bx = X[b+1]-X[0], by = Y[b+1]-Y[0];
#define SLOPE(A) float A##a = A[b]-A[0], A##b = A[b+1]-A[0], A##x = (A##a*by - A##b*ay)*r, A##y = (A##b*ax - A##a*bx)*r, A##0 = A[0] - A##x*X[0] - A##y*Y[0] + 0.5f*(A##x + A##y);
    SLOPE(I) SLOPE(D) SLOPE(U) SLOPE(Q)
    const __m128 step = _mm_set_ps(3, 2, 1, 0); const __m128i zero = _mm_setzero_si128(), opaque = _mm_set1_epi32(0xFF000000), sh = _mm_load_si128((__m128i*) shade), fo = _mm_load_si128((__m128i*) plus);
    const __m128 umin = _mm_set1_ps(u0), umax = _mm_set1_ps(u1), vmin = _mm_set1_ps(v0), vmax = _mm_set1_ps(v1), two = _mm_set1_ps(2);
    const __m128 Ix4 = _mm_set1_ps(Ix), Dx4 = _mm_set1_ps(Dx), Ux4 = _mm_set1_ps(Ux), Qx4 = _mm_set1_ps(Qx), Is = _mm_mul_ps(step, Ix4), Ds = _mm_mul_ps(step, Dx4), Us = _mm_mul_ps(step, Ux4), Qs = _mm_mul_ps(step, Qx4);
    const u32 *at = T->px; const int tsh = T->shift, tw = T->w;
    float ea[8], eb[8], ex[8], es[8]; int ne = 0;
    for (i = 0; i < n; i++) { int j = i + 1 == n ? 0 : i + 1, a = i, c = j; if (Y[a] > Y[c]) { a = j; c = i; } if (Y[c] - Y[a] < 1e-6f || ceilf(Y[a] - 0.5f) >= ceilf(Y[c] - 0.5f)) continue; ea[ne] = Y[a]; eb[ne] = Y[c]; es[ne] = (X[c] - X[a]) / (Y[c] - Y[a]); ex[ne++] = X[a]; }
    for (y = ya; y < yb; y++) {
        float yc = y + 0.5f, l = 1e9f, h = -1e9f;
        for (i = 0; i < ne; i++) if (ea[i] <= yc && yc < eb[i]) { float x = ex[i] + (yc - ea[i]) * es[i]; if (x < l) l = x; if (x > h) h = x; }
        if (l > h) continue;
        int xa = l <= bx0 + 0.5f ? bx0 : l >= bx1 ? bx1 : (int) ceilf(l - 0.5f), xb = h >= bx1 + 0.5f ? bx1 : h <= bx0 ? bx0 : (int) ceilf(h - 0.5f); if (xa >= xb) continue;
        int x = xa & ~3; float *zr = dep + y * W; u32 *cr = col + y * W; float Iy0 = I0 + Iy * y, Dy0 = D0 + Dy * y, Uy0 = U0 + Uy * y, Qy0 = Q0 + Qy * y;
        for (; x < xb; x += 4) {
            __m128 fx = _mm_set1_ps(x), z = _mm_setzero_ps(), old = z; __m128i xi = _mm_add_epi32(_mm_set1_epi32(x), _mm_set_epi32(3, 2, 1, 0)), m = _mm_and_si128(_mm_cmpgt_epi32(xi, _mm_set1_epi32(xa - 1)), _mm_cmplt_epi32(xi, _mm_set1_epi32(xb)));
            if (!(F & NOZ)) { z = _mm_add_ps(_mm_add_ps(_mm_set1_ps(Dy0), _mm_mul_ps(fx, Dx4)), Ds); old = _mm_load_ps(zr + x); m = _mm_and_si128(m, _mm_castps_si128(_mm_cmpge_ps(z, old))); if (!_mm_movemask_epi8(m)) continue; }
            __m128 q = _mm_add_ps(_mm_add_ps(_mm_set1_ps(Iy0), _mm_mul_ps(fx, Ix4)), Is), rc = _mm_rcp_ps(q); rc = _mm_mul_ps(rc, _mm_sub_ps(two, _mm_mul_ps(q, rc)));
            __m128 uu = _mm_mul_ps(_mm_add_ps(_mm_add_ps(_mm_set1_ps(Uy0), _mm_mul_ps(fx, Ux4)), Us), rc), vv = _mm_mul_ps(_mm_add_ps(_mm_add_ps(_mm_set1_ps(Qy0), _mm_mul_ps(fx, Qx4)), Qs), rc);
            if (F & WRAP) { uu = _mm_cvtepi32_ps(_mm_and_si128(_mm_cvttps_epi32(_mm_add_ps(uu, _mm_set1_ps(tw * 256))), _mm_set1_epi32(tw - 1))); vv = _mm_cvtepi32_ps(_mm_and_si128(_mm_cvttps_epi32(_mm_add_ps(vv, _mm_set1_ps(T->h * 256))), _mm_set1_epi32(T->h - 1))); }   /* rain and the End sky repeat their picture */
            else { uu = _mm_min_ps(_mm_max_ps(uu, umin), umax); vv = _mm_min_ps(_mm_max_ps(vv, vmin), vmax); }
            int t[4] __attribute__((aligned(16)));
            if (tsh >= 0) _mm_store_si128((__m128i*) t, _mm_add_epi32(_mm_slli_epi32(_mm_cvttps_epi32(vv), tsh), _mm_cvttps_epi32(uu)));
            else { int a[4] __attribute__((aligned(16))), c[4] __attribute__((aligned(16))); _mm_store_si128((__m128i*) a, _mm_cvttps_epi32(uu)); _mm_store_si128((__m128i*) c, _mm_cvttps_epi32(vv)); for (i = 0; i < 4; i++) t[i] = c[i] * tw + a[i]; }
            __m128i txl = _mm_set_epi32(at[t[3]], at[t[2]], at[t[1]], at[t[0]]);
            if ((F & HOLES) && !(F & AFTER)) { m = _mm_and_si128(m, _mm_cmpgt_epi32(_mm_srli_epi32(txl, 24), _mm_set1_epi32(thr))); if (!_mm_movemask_epi8(m)) continue; }
            __m128i lo4 = _mm_add_epi16(_mm_mulhi_epu16(_mm_unpacklo_epi8(zero, txl), sh), fo), hi4 = _mm_add_epi16(_mm_mulhi_epu16(_mm_unpackhi_epi8(zero, txl), sh), fo);
            __m128i c = _mm_packus_epi16(lo4, hi4), d;
            if (F & AFTER) { m = _mm_and_si128(m, _mm_cmpgt_epi32(_mm_srli_epi32(c, 24), _mm_set1_epi32(thr))); if (!_mm_movemask_epi8(m)) continue; }
            d = _mm_load_si128((__m128i*) (cr + x));
            if (F & (BLEND | ADD | INVERT)) {
                __m128i dl = _mm_unpacklo_epi8(d, zero), dh = _mm_unpackhi_epi8(d, zero), k = _mm_set1_epi16(256);
                lo4 = _mm_unpacklo_epi8(c, zero); hi4 = _mm_unpackhi_epi8(c, zero);
                if (F & INVERT) { __m128i f = _mm_set1_epi16(255); lo4 = _mm_srli_epi16(_mm_add_epi16(_mm_mullo_epi16(lo4, _mm_sub_epi16(f, dl)), _mm_mullo_epi16(dl, _mm_sub_epi16(f, lo4))), 8); hi4 = _mm_srli_epi16(_mm_add_epi16(_mm_mullo_epi16(hi4, _mm_sub_epi16(f, dh)), _mm_mullo_epi16(dh, _mm_sub_epi16(f, hi4))), 8); }
                else { __m128i al = _mm_shufflehi_epi16(_mm_shufflelo_epi16(lo4, 0xFF), 0xFF), ah = _mm_shufflehi_epi16(_mm_shufflelo_epi16(hi4, 0xFF), 0xFF); al = _mm_add_epi16(al, _mm_srli_epi16(al, 7)); ah = _mm_add_epi16(ah, _mm_srli_epi16(ah, 7));
                    if (F & ADD) { lo4 = _mm_adds_epu16(dl, _mm_srli_epi16(_mm_mullo_epi16(lo4, al), 8)); hi4 = _mm_adds_epu16(dh, _mm_srli_epi16(_mm_mullo_epi16(hi4, ah), 8)); }
                    else { lo4 = _mm_srli_epi16(_mm_add_epi16(_mm_mullo_epi16(lo4, al), _mm_mullo_epi16(dl, _mm_sub_epi16(k, al))), 8); hi4 = _mm_srli_epi16(_mm_add_epi16(_mm_mullo_epi16(hi4, ah), _mm_mullo_epi16(dh, _mm_sub_epi16(k, ah))), 8); } }
                c = _mm_packus_epi16(lo4, hi4);
            }
            c = _mm_or_si128(c, opaque); _mm_store_si128((__m128i*) (cr + x), _mm_or_si128(_mm_and_si128(m, c), _mm_andnot_si128(m, d)));
            if (!(F & (NOZ | KEEPZ))) _mm_store_ps(zr + x, _mm_or_ps(_mm_and_ps(_mm_castsi128_ps(m), z), _mm_andnot_ps(_mm_castsi128_ps(m), old)));
        }
    }
}
#define FILL(N, F) static __attribute__((noinline)) void N(const V *p, int n, float a, float b, float c, float d) { fillX(p, n, a, b, c, d, F); }
static int kind;
/* one plain colour, nothing to look up: the sky */
static __attribute__((noinline)) void fPlain(const V *p, int n, float a, float b, float c, float d) {
    float X[10], Y[10], area = 0; int i, y, lo = by1, hi = by0; static float L[804], R[804]; if (n > 10) return;
    for (i = 0; i < n; i++) { float w = 1 / p[i].w; X[i] = (p[i].x * w * 0.5f + 0.5f) * W; Y[i] = (p[i].y * w * 0.5f + 0.5f) * H; if (fabsf(X[i]) < 30000 && fabsf(Y[i]) < 30000) { X[i] = _mm_cvtss_si32(_mm_set_ss(X[i] * 32)) / 32.0f; Y[i] = _mm_cvtss_si32(_mm_set_ss(Y[i] * 32)) / 32.0f; } }
    for (i = 0; i < n; i++) { int j = i + 1 == n ? 0 : i + 1; area += X[i] * Y[j] - X[j] * Y[i]; } if (fabsf(area) < 1e-3f || ((kind & CULL) && area < 0)) return;
    for (y = by0; y < by1; y++) { L[y] = 1e9f; R[y] = -1e9f; }
    for (i = 0; i < n; i++) { int j = i + 1 == n ? 0 : i + 1, q, e; float y0 = Y[i], y1 = Y[j], x0 = X[i], x1 = X[j], k; if (y0 == y1) continue; if (y1 < y0) { k = y0; y0 = y1; y1 = k; k = x0; x0 = x1; x1 = k; }
        q = y0 <= by0 + 0.5f ? by0 : y0 >= by1 ? by1 : (int) ceilf(y0 - 0.5f); e = y1 >= by1 + 0.5f ? by1 : y1 <= by0 + 0.5f ? by0 : (int) ceilf(y1 - 0.5f); if (q >= e) continue; if (q < lo) lo = q; if (e > hi) hi = e; k = (x1 - x0) / (y1 - y0); x0 += (q + 0.5f - y0) * k; for (; q < e; q++, x0 += k) { if (x0 < L[q]) L[q] = x0; if (x0 > R[q]) R[q] = x0; } }
    u32 c0 = 0xFF000000; for (i = 0; i < 3; i++) { int v = ((255 * shade[i]) >> 8) + plus[i]; c0 |= (u32) (v > 255 ? 255 : v) << (8 * i); } const __m128i C = _mm_set1_epi32(c0);
    for (y = lo; y < hi; y++) { float l = L[y], h = R[y]; if (l > h) continue; int x = l <= bx0 + 0.5f ? bx0 : l >= bx1 ? bx1 : (int) ceilf(l - 0.5f), e = h >= bx1 + 0.5f ? bx1 : h <= bx0 + 0.5f ? bx0 : (int) ceilf(h - 0.5f); u32 *o = col + y * W; for (; x < e && (x & 3); x++) o[x] = c0; for (; x + 4 <= e; x += 4) _mm_store_si128((__m128i*) (o + x), C); for (; x < e; x++) o[x] = c0; }
}
FILL(fSolid, 0) FILL(fHoles, HOLES) FILL(fWater, BLEND | KEEPZ) FILL(fWaterZ, BLEND) FILL(fGui, BLEND | NOZ)
static __attribute__((noinline)) void fAny(const V *p, int n, float a, float b, float c, float d) { fillX(p, n, a, b, c, d, kind); }
static void (*paint)(const V*, int, float, float, float, float);

/* cuts off what is behind the camera, then paints. The texture never leaks over the edge of the shape's own piece */
static __attribute__((noinline)) void shape4(const V *v, int n, int nearOne) {
    V c[10]; int i, m = n; const V *p = v; float u0 = v[0].u, u1 = u0, v0 = v[0].v, v1 = v0; for (i = 1; i < n; i++) { if (v[i].u < u0) u0 = v[i].u; if (v[i].u > u1) u1 = v[i].u; if (v[i].v < v0) v0 = v[i].v; if (v[i].v > v1) v1 = v[i].v; }
    if (nearOne) { m = 0; for (i = 0; i < n; i++) { const V *s = v + i, *e = v + (i + 1 == n ? 0 : i + 1); int si = s->w >= 0.05f, ei = e->w >= 0.05f; if (si) c[m++] = *s;
        if (si != ei) { float t = (0.05f - s->w) / (e->w - s->w); V *q = c + m++; q->x = s->x + t*(e->x-s->x); q->y = s->y + t*(e->y-s->y); q->z = s->z + t*(e->z-s->z); q->w = 0.05f; q->u = s->u + t*(e->u-s->u); q->v = s->v + t*(e->v-s->v); } } p = c; if (m < 3) return; }
    if ((u0 < -0.5f || v0 < -0.5f || u1 > T->w + 0.5f || v1 > T->h + 0.5f) && T->shift >= 0 && !(T->h & (T->h - 1)) && paint == fAny) { kind |= WRAP; paint(p, m, 0, 0, 0, 0); kind &= ~WRAP; return; }
    u0 = floorf(u0 + 0.01f); u1 = ceilf(u1 - 0.01f); v0 = floorf(v0 + 0.01f); v1 = ceilf(v1 - 0.01f); if (u1 <= u0) u1 = u0 + 1; if (v1 <= v0) v1 = v0 + 1; if (u0 < 0) u0 = 0; if (v0 < 0) v0 = 0; if (u1 > T->w) u1 = T->w; if (v1 > T->h) v1 = T->h; if (u0 > T->w - 1) u0 = T->w - 1; if (v0 > T->h - 1) v0 = T->h - 1; if (u1 <= u0) u1 = u0 + 1; if (v1 <= v0) v1 = v0 + 1;
    paint(p, m, u0 + 0.01f, u1 - 0.01f, v0 + 0.01f, v1 - 0.01f);
}
static inline int clipOut(const V *q) { return (q->x > q->w) | (q->x < -q->w) << 1 | (q->y > q->w) << 2 | (q->y < -q->w) << 3 | (q->w < 0.05f) << 4; }
/* how much fog at this place, 0 to 1: the thick kind (Nether, water) and the end of the view */
static float fogAt(float x, float y, float z) { float h = x*x + z*z, d = sqrtf(h), s = sqrtf(h + y*y), a, b; if (fabsf(y) > d) d = fabsf(y); a = s <= fogP[0] ? 0 : s >= fogP[1] ? 1 : (s - fogP[0]) / (fogP[1] - fogP[0]); b = d <= fogP[2] ? 0 : d >= fogP[3] ? 1 : (d - fogP[2]) / (fogP[3] - fogP[2]); return (a > b ? a : b) * fogC[3]; }
static inline u16 U16(float f) { return f <= 0 ? 0 : f >= 65535 ? 65535 : (u16) f; }

static struct { const float *bk; u32 gen; float a, b, c, d; const float *mk; double mat; int mid; u16 mean[4]; } way[2048]; static u32 gen; static int twoSided;
/* Water. Most of it is far away, a few pixels per face: those get the average colour of the face, like the original's smaller textures.
 * -1: not visible at all, 1: painted here, 0: big, the normal painter has to do it */
static int watery; static float *hiz; static int hw, hh; static void rough(void); static inline int hidden(float x0, float x1, float y0, float y1, float z, int most);
static __attribute__((noinline)) int water(const V *v, const float *bk, int h) {
    float X[4], Y[4], Z4[4], nx = 1e9f, mx = -1e9f, ny = 1e9f, my = -1e9f, mz = -1e9f; int i, j, y;
    for (i = 0; i < 4; i++) { float w = 1 / v[i].w; X[i] = (v[i].x * w * 0.5f + 0.5f) * W; Y[i] = (v[i].y * w * 0.5f + 0.5f) * H; if (fabsf(X[i]) > 30000 || fabsf(Y[i]) > 30000) return 0; X[i] = _mm_cvtss_si32(_mm_set_ss(X[i] * 32)) / 32.0f; Y[i] = _mm_cvtss_si32(_mm_set_ss(Y[i] * 32)) / 32.0f; Z4[i] = v[i].z * w;
        if (X[i] < nx) nx = X[i]; if (X[i] > mx) mx = X[i]; if (Y[i] < ny) ny = Y[i]; if (Y[i] > my) my = Y[i]; if (Z4[i] > mz) mz = Z4[i]; }
    if (nx < bx0) nx = bx0; if (ny < by0) ny = by0; if (mx > bx1) mx = bx1; if (my > by1) my = by1; if (nx >= mx || ny >= my) return -1;
    int ya = (int) (ny + 0.4999f), yb = (int) (my + 0.4999f), xa = (int) (nx + 0.4999f), xb = (int) (mx + 0.4999f); if (ya >= yb || xa >= xb) return -1;
    if (hidden(nx, mx, ny, my, mz, 64)) return -1;
    if ((mx - nx) * (my - ny) > 48) return 0;
    int b = 1; float best = 0; for (i = 1; i < 3; i++) { float a = (X[i]-X[0])*(Y[i+1]-Y[0]) - (X[i+1]-X[0])*(Y[i]-Y[0]); if (fabsf(a) > fabsf(best)) { best = a; b = i; } } if (fabsf(best) < 1e-4f) return -1;
    float r = 1 / best, ax = X[b]-X[0], ay = Y[b]-Y[0], bx = X[b+1]-X[0], by = Y[b+1]-Y[0], da = Z4[b]-Z4[0], db = Z4[b+1]-Z4[0], dx = (da*by - db*ay)*r, dy = (db*ax - da*bx)*r, d0 = Z4[0] - dx*X[0] - dy*Y[0] + 0.5f*(dx + dy);
    if (way[h].mk != bk || way[h].mat != T->at || way[h].mid != T->id) { u32 t[4] = { 0, 0, 0, 0 }; float ul = bk[3], uh = ul, vl = bk[4], vh = vl; for (i = 1; i < 4; i++) { float u = bk[i*8+3], w = bk[i*8+4]; if (u < ul) ul = u; if (u > uh) uh = u; if (w < vl) vl = w; if (w > vh) vh = w; }
        for (i = 0; i < 16; i++) { int tx = (int) ((ul + (uh - ul) * ((i & 3) + 0.5f) * 0.25f) * T->w), ty = (int) ((vl + (vh - vl) * ((i >> 2) + 0.5f) * 0.25f) * T->h); if (tx < 0) tx = 0; if (ty < 0) ty = 0; if (tx >= T->w) tx = T->w - 1; if (ty >= T->h) ty = T->h - 1; u32 p = T->px[ty * T->w + tx]; for (j = 0; j < 4; j++) t[j] += (p >> (8 * j)) & 255; }
        for (j = 0; j < 4; j++) way[h].mean[j] = t[j] >> 4; way[h].mk = bk; way[h].mat = T->at; way[h].mid = T->id; }
    int al = (way[h].mean[3] * shade[3]) >> 8, c[3]; al += al >> 7; for (j = 0; j < 3; j++) { c[j] = ((way[h].mean[j] * shade[j]) >> 8) + plus[j]; if (c[j] > 255) c[j] = 255; c[j] *= al; }
    const __m128i C = _mm_set_epi16(255 * 256 - 1, c[2], c[1], c[0], 255 * 256 - 1, c[2], c[1], c[0]), K = _mm_set_epi16(0, 256 - al, 256 - al, 256 - al, 0, 256 - al, 256 - al, 256 - al), zero = _mm_setzero_si128();
    float ea[4], eb[4], ex[4], es[4]; int ne = 0; for (i = 0; i < 4; i++) { j = (i + 1) & 3; int p = i, q = j; if (Y[p] > Y[q]) { p = j; q = i; } if (Y[q] - Y[p] < 1e-6f) continue; ea[ne] = Y[p]; eb[ne] = Y[q]; es[ne] = (X[q] - X[p]) / (Y[q] - Y[p]); ex[ne++] = X[p]; }
    for (y = ya; y < yb; y++) { float yc = y + 0.5f, l = 1e9f, g = -1e9f; for (i = 0; i < ne; i++) if (ea[i] <= yc && yc < eb[i]) { float x = ex[i] + (yc - ea[i]) * es[i]; if (x < l) l = x; if (x > g) g = x; } if (l > g) continue;
        int x = l <= bx0 + 0.5f ? bx0 : (int) (l + 0.4999f), e = g >= bx1 + 0.5f ? bx1 : (int) (g + 0.4999f); u32 *o = col + y * W; float *zr = dep + y * W, z = d0 + dy * y + dx * x;
        for (; x < e; x++, z += dx) if (z >= zr[x]) { __m128i d = _mm_unpacklo_epi8(_mm_cvtsi32_si128(o[x]), zero); d = _mm_srli_epi16(_mm_add_epi16(_mm_mullo_epi16(d, K), C), 8); o[x] = _mm_cvtsi128_si32(_mm_packus_epi16(d, d)) | 0xFF000000; if (watery == 2) zr[x] = z; } }
    return 1;
}
/* one block face for the older land code: skip if turned away, light it, fog it, paint it */
static __attribute__((noinline)) void face(const u32 *f, const float *bk, const float *o) {
    float P3[4][3]; int i, j; const u32 ps = f[0]; const float px = ((int)(ps & 255) - 7) / 15.0f + o[0], py = ((int)((ps >> 8) & 255) - 7) / 15.0f + o[1], pz = ((int)((ps >> 16) & 255) - 7) / 15.0f + o[2];
    int h = ((size_t) bk >> 7) & 2047; if (way[h].bk != bk || way[h].gen != gen) {
        float a0 = bk[16]-bk[0], a1 = bk[17]-bk[1], a2 = bk[18]-bk[2], b0 = bk[24]-bk[8], b1 = bk[25]-bk[9], b2 = bk[26]-bk[10];
        way[h].bk = bk; way[h].gen = gen; way[h].a = a1*b2-a2*b1; way[h].b = a2*b0-a0*b2; way[h].c = a0*b1-a1*b0; way[h].d = way[h].a*bk[0] + way[h].b*bk[1] + way[h].c*bk[2]; }
    if (!twoSided && way[h].a*px + way[h].b*py + way[h].c*pz + way[h].d >= 0) return;   /* turned away from us */
    for (i = 0; i < 4; i++) { P3[i][0] = bk[i*8] + px; P3[i][1] = bk[i*8+1] + py; P3[i][2] = bk[i*8+2] + pz; }
    V v[4]; int out = 63, nearOne = 0;
    for (i = 0; i < 4; i++) { const float x = P3[i][0], y = P3[i][1], z = P3[i][2]; V *q = v + i;
        q->x = M[0]*x + M[4]*y + M[8]*z + M[12]; q->y = M[1]*x + M[5]*y + M[9]*z + M[13]; q->z = M[2]*x + M[6]*y + M[10]*z + M[14]; q->w = M[3]*x + M[7]*y + M[11]*z + M[15];
        q->u = bk[i*8+3] * T->w; q->v = bk[i*8+4] * T->h; out &= clipOut(q); nearOne |= q->w < 0.05f; }
    if (out) return;
    int bright = 0, sk = 0, bl = 0; for (i = 0; i < 4; i++) { u32 l = ((i & 2) ? f[4] : f[3]) >> ((i & 1) * 16); bright += (f[2] >> (i * 8)) & 255; bl += l & 255; sk += (l >> 8) & 255; }
    bl = (int) (bl * (4.0f / 255) + 0.5f); sk = (int) (sk * (4.0f / 255) + 0.5f); if (bl > 15) bl = 15; if (sk > 15) sk = 15; const u8 *lm = lightmap + (sk * 16 + bl) * 4;
    float g = fogAt((P3[0][0]+P3[2][0])*0.5f, (P3[0][1]+P3[2][1])*0.5f, (P3[0][2]+P3[2][2])*0.5f), k = bright * (256.0f / (255.0f * 4 * 255 * 255)) * (1 - g);
    for (j = 0; j < 3; j++) { shade[j] = shade[j+4] = (u16) (((f[1] >> (8 + 8*j)) & 255) * k * lm[j]); plus[j] = plus[j+4] = (u16) (fogC[j] * g * 255); } shade[3] = shade[7] = 256; plus[3] = plus[7] = 0;
    if (watery && !nearOne && water(v, bk, h)) return;
    shape4(v, 4, nearOne);
}
struct in { int p[3]; float vis; int at[2]; };
static __attribute__((noinline)) void scene(const u8 *land, int ls, const u8 *cmd, const struct in *ins, int count, int stride, const u8 *ix, int is4) { TIMER(10) 
    int i, j; gen++; watery = ix && hiz && hw == W >> 3 && hh == (H + 7) >> 3 && !(W & 7) ? (paint == fWaterZ ? 2 : paint == fWater ? 1 : 0) : 0; if (watery) rough();
    for (i = 0; i < count; i++) {
        const u32 *c = (u32*) (cmd + i * stride); const struct in *in = ins + i; float o[3]; if (!c[1]) continue; for (j = 0; j < 3; j++) o[j] = in->p[j] - camB[j] + cam[j];
        const u32 *f0 = (u32*) land + in->at[0] * 4, *f = f0 + (c[2] / 6 + (int) c[3] / 4) * 8, *e = f + c[0] / 6 * 8; const float *bk = (float*) land + in->at[1] * 4; const u8 *end = land + ls;
        if (ix) for (j = 0; j < (int) c[0] / 6; j++) { u32 k = c[2] + j * 6, n = ((is4 ? ((u32*) ix)[k] : ((u16*) ix)[k]) + c[3]) >> 2; f = f0 + n * 8; if ((u8*) f < land || (u8*) (f + 8) > end) break; const float *q = bk + f[5] * 32; if ((u8*) (q + 32) > end || (u8*) q < land) break; face(f, q, o); }   /* water: in the order the game sorted it */
        else for (; f < e; f += 8) { const float *q = bk + f[5] * 32; if ((u8*) (f + 8) > end || (u8*) (q + 32) > end || (u8*) q < land) break; _mm_prefetch((char*) (f + 16), _MM_HINT_T0); face(f, q, o); }
    }
}

/* ==== quick land ====
 * The first time a piece of land (a "section") is seen, its faces are sorted: by area (8 parts of 8x8x8 blocks), then by the side they point to.
 * After that, whole areas outside the view or behind something are skipped, and so are all faces pointing away. Every different face shape is
 * turned into screen space only once per picture; a face then just adds its own place. */
/* Shape: one kind of face (size, place in its block, texture), the same for thousands of faces, so prepared once.
 * Face: where one face is, its colour and its light. Sec: one cube of land, its faces sorted by direction and by 8 boxes */
typedef struct { float x[4], y[4], z[4], u[4], v[4], cx[4], cy[4], cz[4], cw[4], lim[4]; float a, b, c, d; int dir; u32 gen; float src[20]; int next; } __attribute__((aligned(16))) Shape;
typedef struct { float px, py, pz, plane; u16 rgb[3], shape; u16 light, pad; } Face;          /* 28 bytes */
typedef struct { int at0, at1, first, n, buf, ok, m, lo, hi, lo2, hi2; Face *f; int start[8][8]; float box[8][6]; } Sec;
#define NSHAPE 6000
#define NSEC 2048
static Shape *shp; static int nshp, shash[8192]; static Sec secs[NSEC]; static u32 sgen, dgen; static int shW, shH;
static void dropAll(void) { int i; dgen++; for (i = 0; i < NSEC; i++) secs[i].ok = 0; nshp = 0; memset(shash, -1, sizeof shash); }
/* the game writes new land into this part of the memory: forget what we knew about it */
static int lbuf[8], nlb; static void dirty(int buf, int lo, int n) { int i, hi = lo + n; for (i = 0; i < nlb && lbuf[i] != buf; i++); if (i == nlb) return; for (i = 0; i < NSEC; i++) if (secs[i].ok && secs[i].buf == buf && ((lo < secs[i].hi && hi > secs[i].lo) || (lo < secs[i].hi2 && hi > secs[i].lo2))) { secs[i].ok = 0; dgen++; } }
/* the number of this shape, from a hash table. A new shape is prepared here */
static int shapeOf(const float *bk) {
    float k[20]; int i, j; u32 h = 0; for (i = 0; i < 4; i++) for (j = 0; j < 5; j++) k[i*5+j] = bk[i*8+j] + 0.0f; for (i = 0; i < 20; i++) h = (h ^ ((u32*) k)[i]) * 16777619u, h ^= h >> 15; h &= 8191;
    for (i = shash[h]; i >= 0; i = shp[i].next) if (!memcmp(shp[i].src, k, 80)) return i;
    if (nshp == NSHAPE) return -1;
    Shape *s = shp + (i = nshp++); memcpy(s->src, k, 80); s->next = shash[h]; shash[h] = i; s->gen = 0;
    float u0 = 1e9f, u1 = -1e9f, v0 = 1e9f, v1 = -1e9f; for (j = 0; j < 4; j++) { s->x[j] = k[j*5]; s->y[j] = k[j*5+1]; s->z[j] = k[j*5+2]; s->u[j] = k[j*5+3] * T->w; s->v[j] = k[j*5+4] * T->h; if (s->u[j] < u0) u0 = s->u[j]; if (s->u[j] > u1) u1 = s->u[j]; if (s->v[j] < v0) v0 = s->v[j]; if (s->v[j] > v1) v1 = s->v[j]; }
    u0 = floorf(u0 + 0.01f); u1 = ceilf(u1 - 0.01f); v0 = floorf(v0 + 0.01f); v1 = ceilf(v1 - 0.01f); if (u0 < 0) u0 = 0; if (v0 < 0) v0 = 0; if (u1 > T->w) u1 = T->w; if (v1 > T->h) v1 = T->h; if (u1 <= u0) u1 = u0 + 1; if (v1 <= v0) v1 = v0 + 1;
    s->lim[0] = u0 + 0.01f; s->lim[1] = u1 - 0.01f; s->lim[2] = v0 + 0.01f; s->lim[3] = v1 - 0.01f;
    float a0 = s->x[2]-s->x[0], a1 = s->y[2]-s->y[0], a2 = s->z[2]-s->z[0], b0 = s->x[3]-s->x[1], b1 = s->y[3]-s->y[1], b2 = s->z[3]-s->z[1], l;
    s->a = a1*b2-a2*b1; s->b = a2*b0-a0*b2; s->c = a0*b1-a1*b0; l = sqrtf(s->a*s->a + s->b*s->b + s->c*s->c); if (l > 0) { s->a /= l; s->b /= l; s->c /= l; } s->d = s->a*s->x[0] + s->b*s->y[0] + s->c*s->z[0];
    s->dir = s->a > 0.99999f ? 0 : s->a < -0.99999f ? 1 : s->b > 0.99999f ? 2 : s->b < -0.99999f ? 3 : s->c > 0.99999f ? 4 : s->c < -0.99999f ? 5 : 6; return i;
}
/* the sorted faces of one cube of land. Work happens only when the game wrote new land there (see dirty) */
static Sec *sorted(const u8 *land, int ls, int buf, const struct in *in, int first, int n) {
    static Face *tmp; static u8 *key; static int room; int i, j, t, d; u32 h = ((u32) in->at[0] * 31 + first * 7 + n) * 2654435761u >> 21; Sec *s = secs + h;
    if (s->ok && s->at0 == in->at[0] && s->at1 == in->at[1] && s->first == first && s->n == n && s->buf == buf) return s;
    const u32 *f = (u32*) land + in->at[0] * 4 + first * 8; const float *bk = (float*) land + in->at[1] * 4; if ((u8*) (f + n * 8) > land + ls || (u8*) f < land) return 0;
    if (n > room) { room = n + 1000; tmp = realloc(tmp, room * sizeof(Face)); key = realloc(key, room); } if (n > s->m) { s->m = n + n / 8; s->f = realloc(s->f, s->m * sizeof(Face)); if (!s->f) { s->m = 0; return 0; } }
    s->ok = 0; int cnt[64] = { 0 }; u32 top = 0; for (i = 0; i < 8; i++) { s->box[i][0] = s->box[i][1] = s->box[i][2] = 1e9f; s->box[i][3] = s->box[i][4] = s->box[i][5] = -1e9f; }
    for (i = 0; i < n; i++, f += 8) {
        const float *q = bk + f[5] * 32; Face *o = tmp + i; if ((u8*) (q + 32) > land + ls || (u8*) q < land) return 0; if (f[5] > top) top = f[5]; if ((j = shapeOf(q)) < 0) { dropAll(); return 0; } const Shape *sh = shp + j; o->shape = j;
        o->px = ((int)(f[0] & 255) - 7) / 15.0f; o->py = ((int)((f[0] >> 8) & 255) - 7) / 15.0f; o->pz = ((int)((f[0] >> 16) & 255) - 7) / 15.0f;
        int bright = 0, sk = 0, bl = 0, k; for (k = 0; k < 4; k++) { u32 l = ((k & 2) ? f[4] : f[3]) >> ((k & 1) * 16); bright += (f[2] >> (k * 8)) & 255; bl += l & 255; sk += (l >> 8) & 255; }
        bl = (int) (bl * (4.0f / 255) + 0.5f); sk = (int) (sk * (4.0f / 255) + 0.5f); o->light = (sk > 15 ? 15 : sk) * 16 + (bl > 15 ? 15 : bl); for (k = 0; k < 3; k++) o->rgb[k] = (((f[1] >> (8 + 8*k)) & 255) * bright) >> 2; o->pad = 0;
        o->plane = sh->d + sh->a*o->px + sh->b*o->py + sh->c*o->pz; float mx = 0, my = 0, mz = 0; for (k = 0; k < 4; k++) { mx += sh->x[k]; my += sh->y[k]; mz += sh->z[k]; }
        t = (o->px + mx*0.25f - sh->a*0.01f >= 8) | (o->py + my*0.25f - sh->b*0.01f >= 8) << 1 | (o->pz + mz*0.25f - sh->c*0.01f >= 8) << 2; key[i] = t * 8 + sh->dir; cnt[key[i]]++;
        float *b = s->box[t]; for (k = 0; k < 4; k++) { float x = sh->x[k] + o->px, y = sh->y[k] + o->py, z = sh->z[k] + o->pz; if (x < b[0]) b[0] = x; if (y < b[1]) b[1] = y; if (z < b[2]) b[2] = z; if (x > b[3]) b[3] = x; if (y > b[4]) b[4] = y; if (z > b[5]) b[5] = z; }
    }
    for (t = j = 0; t < 8; t++) for (d = 0; d < 8; d++) { s->start[t][d] = j; if (d < 7) j += cnt[t * 8 + d]; }
    { int at[64]; for (t = 0; t < 64; t++) at[t] = s->start[t >> 3][t & 7]; for (i = 0; i < n; i++) s->f[at[key[i]]++] = tmp[i]; }
    s->at0 = in->at[0]; s->at1 = in->at[1]; s->first = first; s->n = n; s->buf = buf; s->lo = (in->at[0] * 4 + first * 8) * 4; s->hi = s->lo + n * 32; s->lo2 = in->at[1] * 16; s->hi2 = s->lo2 + (top + 1) * 128; s->ok = 1; return s;
}
/* the rough depth map: for every 8x8 pixels, how far away the farthest pixel is */
static __attribute__((noinline)) void rough(void) {
    int x, y, i; for (y = 0; y < hh; y++) for (x = 0; x < hw; x++) { const float *p = dep + y * 8 * W + x * 8; __m128 a = _mm_load_ps(p), b = _mm_load_ps(p + 4); int n = y * 8 + 8 > H ? H - y * 8 : 8; for (i = 1; i < n; i++) { p += W; a = _mm_min_ps(a, _mm_load_ps(p)); b = _mm_min_ps(b, _mm_load_ps(p + 4)); }
        a = _mm_min_ps(a, b); a = _mm_min_ps(a, _mm_movehl_ps(a, a)); a = _mm_min_ss(a, _mm_shuffle_ps(a, a, 1)); hiz[y * hw + x] = _mm_cvtss_f32(a); }
}
static inline int hidden(float x0, float x1, float y0, float y1, float z, int most) {
    int a = x0 <= 0 ? 0 : (int) x0 >> 3, b = x1 >= W ? hw - 1 : (int) x1 >> 3, c = y0 <= 0 ? 0 : (int) y0 >> 3, d = y1 >= H ? hh - 1 : (int) y1 >> 3, x, y; if (b >= hw) b = hw - 1; if (d >= hh) d = hh - 1; if ((b - a + 1) * (d - c + 1) > most) return 0;
    for (y = c; y <= d; y++) for (x = a; x <= b; x++) if (z >= hiz[y * hw + x]) return 0; return 1;
}
static inline __attribute__((always_inline)) __m128 hsplat(__m128 a, const int k) { return _mm_castsi128_ps(_mm_shuffle_epi32(_mm_castps_si128(a), k)); }
static const int edgeL[4][4] __attribute__((aligned(16))) = { { -1,-1,-1,-1 }, { 0,-1,-1,-1 }, { 0,0,-1,-1 }, { 0,0,0,-1 } }, edgeR[4][4] __attribute__((aligned(16))) = { { -1,0,0,0 }, { -1,-1,0,0 }, { -1,-1,-1,0 }, { -1,-1,-1,-1 } };
static inline int up(float x) { int i = (int) x; return i + (x > (float) i); }                       /* rounds up; x is never negative here */
/* paints a four-cornered face that is completely in front of us. A: 1/w, depth, u, v for each corner (u and v already divided by w unless flat) */
static inline __attribute__((always_inline)) void quadX(const float *X, const float *Y, const __m128 *A, int ya, int yb, const float *lim, const int holes, const int flat) {
    static float L[804], R[804]; int i, y;
    float a1 = (X[1]-X[0])*(Y[2]-Y[0]) - (X[2]-X[0])*(Y[1]-Y[0]), a2 = (X[2]-X[0])*(Y[3]-Y[0]) - (X[3]-X[0])*(Y[2]-Y[0]); int b = a1 >= a2 ? 1 : 2; float best = a1 >= a2 ? a1 : a2; if (best < 1e-4f) return;
    for (i = 0; i < 4; i++) { int j = (i + 1) & 3; float y0 = Y[i], y1 = Y[j], x0 = X[i], x1 = X[j], *o; if (y0 == y1) continue; if (y1 > y0) o = R; else { float t = y0; y0 = y1; y1 = t; t = x0; x0 = x1; x1 = t; o = L; }
        int p = y0 <= ya + 0.5f ? ya : up(y0 - 0.5f), q = y1 >= yb + 0.5f ? yb : y1 <= 0.5f ? 0 : up(y1 - 0.5f); if (p >= q) continue; float s = (x1 - x0) / (y1 - y0), x = x0 + (p + 0.5f - y0) * s; for (y = p; y < q; y++, x += s) o[y] = x; }
    float r = 1.0f / best, ax = X[b]-X[0], ay = Y[b]-Y[0], bx = X[b+1]-X[0], by = Y[b+1]-Y[0]; __m128 Aa = _mm_sub_ps(A[b], A[0]), Ab = _mm_sub_ps(A[b+1], A[0]);
    __m128 Dx = _mm_sub_ps(_mm_mul_ps(Aa, _mm_set1_ps(by * r)), _mm_mul_ps(Ab, _mm_set1_ps(ay * r))), Dy = _mm_sub_ps(_mm_mul_ps(Ab, _mm_set1_ps(ax * r)), _mm_mul_ps(Aa, _mm_set1_ps(bx * r)));
    __m128 A0 = _mm_add_ps(A[0], _mm_add_ps(_mm_mul_ps(Dx, _mm_set1_ps(0.5f - X[0])), _mm_mul_ps(Dy, _mm_set1_ps(0.5f - Y[0])))), D4 = _mm_mul_ps(Dx, _mm_set1_ps(4)); const __m128 step = _mm_set_ps(3, 2, 1, 0);
    const __m128 Is = _mm_mul_ps(step, hsplat(Dx, 0)), Zs = _mm_mul_ps(step, hsplat(Dx, 0x55)), Us = _mm_mul_ps(step, hsplat(Dx, 0xAA)), Vs = _mm_mul_ps(step, hsplat(Dx, 0xFF)), I4 = hsplat(D4, 0), Z4 = hsplat(D4, 0x55), U4 = hsplat(D4, 0xAA), V4 = hsplat(D4, 0xFF);
    const __m128 umin = _mm_set1_ps(lim[0]), umax = _mm_set1_ps(lim[1]), vmin = _mm_set1_ps(lim[2]), vmax = _mm_set1_ps(lim[3]), two = _mm_set1_ps(2); const __m128i zero = _mm_setzero_si128(), sh = _mm_load_si128((__m128i*) shade), fo = _mm_load_si128((__m128i*) plus), full = _mm_set1_epi32(0xFF000000);
    const u32 *at = T->px; const int tsh = T->shift;
    for (y = ya; y < yb; y++) {
        float l = L[y], h = R[y]; int xa = l <= 0.5f ? 0 : l >= W ? W : up(l - 0.5f), xb = h >= W ? W : h <= 0.5f ? 0 : up(h - 0.5f); if (xa >= xb) continue;
        int x = xa & ~3, last = (xb - 1) & ~3; __m128 S = _mm_add_ps(A0, _mm_add_ps(_mm_mul_ps(Dy, _mm_set1_ps(y)), _mm_mul_ps(Dx, _mm_set1_ps(x))));
        __m128 q = _mm_add_ps(hsplat(S, 0), Is), z = _mm_add_ps(hsplat(S, 0x55), Zs), u = _mm_add_ps(hsplat(S, 0xAA), Us), v = _mm_add_ps(hsplat(S, 0xFF), Vs); float *zr = dep + y * W; u32 *cr = col + y * W; __m128i m = _mm_load_si128((__m128i*) edgeL[xa & 3]);
        for (;; x += 4, m = _mm_set1_epi32(-1), z = _mm_add_ps(z, Z4), u = _mm_add_ps(u, U4), v = _mm_add_ps(v, V4)) {
            if (x == last) m = _mm_and_si128(m, _mm_load_si128((__m128i*) edgeR[(xb - 1) & 3]));
            const __m128 old = _mm_load_ps(zr + x); m = _mm_and_si128(m, _mm_castps_si128(_mm_cmpge_ps(z, old))); int bits = _mm_movemask_ps(_mm_castsi128_ps(m));
            if (bits) {
                __m128 uu = u, vv = v; if (!flat) { __m128 rc = _mm_rcp_ps(q); rc = _mm_mul_ps(rc, _mm_sub_ps(two, _mm_mul_ps(q, rc))); uu = _mm_mul_ps(u, rc); vv = _mm_mul_ps(v, rc); }
                __m128i ad = _mm_add_epi32(_mm_slli_epi32(_mm_cvttps_epi32(_mm_min_ps(_mm_max_ps(vv, vmin), vmax)), tsh), _mm_cvttps_epi32(_mm_min_ps(_mm_max_ps(uu, umin), umax)));
                __m128i t = _mm_unpacklo_epi64(_mm_unpacklo_epi32(_mm_cvtsi32_si128(at[_mm_cvtsi128_si32(ad)]), _mm_cvtsi32_si128(at[_mm_cvtsi128_si32(_mm_shuffle_epi32(ad, 0x55))])), _mm_unpacklo_epi32(_mm_cvtsi32_si128(at[_mm_cvtsi128_si32(_mm_shuffle_epi32(ad, 0xAA))]), _mm_cvtsi32_si128(at[_mm_cvtsi128_si32(_mm_shuffle_epi32(ad, 0xFF))])));
                if (holes) { m = _mm_and_si128(m, _mm_srai_epi32(t, 31)); bits = _mm_movemask_ps(_mm_castsi128_ps(m)); }
                if (bits) {
                    __m128i c = _mm_or_si128(full, _mm_packus_epi16(_mm_add_epi16(_mm_mulhi_epu16(_mm_unpacklo_epi8(zero, t), sh), fo), _mm_add_epi16(_mm_mulhi_epu16(_mm_unpackhi_epi8(zero, t), sh), fo)));
                    if (bits == 15) { _mm_store_si128((__m128i*) (cr + x), c); _mm_store_ps(zr + x, z); }
                    else { _mm_store_si128((__m128i*) (cr + x), _mm_or_si128(_mm_and_si128(m, c), _mm_andnot_si128(m, _mm_load_si128((__m128i*) (cr + x))))); _mm_store_ps(zr + x, _mm_or_ps(_mm_and_ps(_mm_castsi128_ps(m), z), _mm_andnot_ps(_mm_castsi128_ps(m), old))); }
                }
            }
            if (x == last) break; if (!flat) q = _mm_add_ps(q, I4);
        }
    }
}
#define QUAD(N, H, F) static __attribute__((noinline)) void N(const float *X, const float *Y, const __m128 *A, int ya, int yb, const float *lim) { quadX(X, Y, A, ya, yb, lim, H, F); }
QUAD(qSolid, 0, 0) QUAD(qSolidF, 0, 1) QUAD(qHoles, 1, 0) QUAD(qHolesF, 1, 1)

/* paints a row of sorted faces of one direction. All four corners at once in SSE registers, because each shape is ready-made */
static __attribute__((noinline)) void quick(const Face *f, const Face *e, const float *o, const float *base, int dir, int holes) {
    const __m128 near4 = _mm_set1_ps(0.05f), hw4 = _mm_set1_ps(W * 0.5f), hh4 = _mm_set1_ps(H * 0.5f), sgn = _mm_set1_ps(-0.0f); const __m128 M0 = _mm_loadu_ps(M), M1 = _mm_loadu_ps(M + 4), M2 = _mm_loadu_ps(M + 8), B = _mm_loadu_ps(base);
    const float eye = dir < 2 ? -o[0] : dir < 4 ? -o[1] : -o[2];
    for (; f < e; f++) {
        Shape *s = shp + f->shape; if (dir < 6) { if (dir & 1 ? -f->plane <= eye : f->plane >= eye) continue; } else if (f->plane + s->a*o[0] + s->b*o[1] + s->c*o[2] >= 0) continue;
        if (s->gen != sgen) { int i; __m128 x = _mm_load_ps(s->x), y = _mm_load_ps(s->y), z = _mm_load_ps(s->z); s->gen = sgen; for (i = 0; i < 4; i++) _mm_store_ps(i == 0 ? s->cx : i == 1 ? s->cy : i == 2 ? s->cz : s->cw, _mm_add_ps(_mm_add_ps(_mm_mul_ps(x, _mm_set1_ps(M[i])), _mm_mul_ps(y, _mm_set1_ps(M[4+i]))), _mm_mul_ps(z, _mm_set1_ps(M[8+i])))); }
        __m128 P = _mm_add_ps(B, _mm_add_ps(_mm_add_ps(_mm_mul_ps(M0, _mm_set1_ps(f->px)), _mm_mul_ps(M1, _mm_set1_ps(f->py))), _mm_mul_ps(M2, _mm_set1_ps(f->pz))));
        __m128 cx = _mm_add_ps(_mm_load_ps(s->cx), hsplat(P, 0)), cy = _mm_add_ps(_mm_load_ps(s->cy), hsplat(P, 0x55)), cz = _mm_add_ps(_mm_load_ps(s->cz), hsplat(P, 0xAA)), cw = _mm_add_ps(_mm_load_ps(s->cw), hsplat(P, 0xFF)), nw = _mm_xor_ps(cw, sgn);
        if (_mm_movemask_ps(_mm_cmpgt_ps(cx, cw)) == 15 || _mm_movemask_ps(_mm_cmplt_ps(cx, nw)) == 15 || _mm_movemask_ps(_mm_cmpgt_ps(cy, cw)) == 15 || _mm_movemask_ps(_mm_cmplt_ps(cy, nw)) == 15) continue;
        int nr = _mm_movemask_ps(_mm_cmplt_ps(cw, near4)); if (nr == 15) continue;
        float X[4] __attribute__((aligned(16))), Y[4] __attribute__((aligned(16))), Q[4] __attribute__((aligned(16))); __m128 iw, sx, sy, sz, lo, hi; int ya = 0, yb = H, flat = 0;
        if (!nr) {
            iw = _mm_div_ps(_mm_set1_ps(1), cw); sx = _mm_mul_ps(_mm_add_ps(_mm_mul_ps(cx, iw), _mm_set1_ps(1)), hw4); sy = _mm_mul_ps(_mm_add_ps(_mm_mul_ps(cy, iw), _mm_set1_ps(1)), hh4); sx = _mm_mul_ps(_mm_cvtepi32_ps(_mm_cvtps_epi32(_mm_mul_ps(sx, _mm_set1_ps(32)))), _mm_set1_ps(1 / 32.0f)); sy = _mm_mul_ps(_mm_cvtepi32_ps(_mm_cvtps_epi32(_mm_mul_ps(sy, _mm_set1_ps(32)))), _mm_set1_ps(1 / 32.0f)); sz = _mm_mul_ps(cz, iw);
            /* smallest and biggest of x, y, depth, 1/w in one go */
            __m128 r0 = sx, r1 = sy, r2 = sz, r3 = iw; _MM_TRANSPOSE4_PS(r0, r1, r2, r3); lo = _mm_min_ps(_mm_min_ps(r0, r1), _mm_min_ps(r2, r3)); hi = _mm_max_ps(_mm_max_ps(r0, r1), _mm_max_ps(r2, r3)); float l[4] __attribute__((aligned(16))), h[4] __attribute__((aligned(16))); _mm_store_ps(l, lo); _mm_store_ps(h, hi);
            ya = l[1] <= 0.5f ? 0 : up(l[1] - 0.5f); yb = h[1] >= H ? H : h[1] <= 0.5f ? 0 : up(h[1] - 0.5f); if (ya >= yb) continue; { int xa = l[0] <= 0.5f ? 0 : up(l[0] - 0.5f), xb = h[0] >= W ? W : h[0] <= 0.5f ? 0 : up(h[0] - 0.5f); if (xa >= xb) continue; }
            if (hidden(l[0], h[0], l[1], h[1], h[2], 16)) continue; flat = h[3] < l[3] * 1.04f;
        }
        { const u8 *lm = lightmap + f->light * 4; float x = o[0] + f->px + (s->x[0] + s->x[2]) * 0.5f, y = o[1] + f->py + (s->y[0] + s->y[2]) * 0.5f, z = o[2] + f->pz + (s->z[0] + s->z[2]) * 0.5f, g = fogAt(x, y, z), k = (256.0f / (255.0f * 255 * 255)) * (1 - g); int j; for (j = 0; j < 3; j++) { shade[j] = shade[j+4] = (u16) (f->rgb[j] * k * lm[j]); plus[j] = plus[j+4] = (u16) (fogC[j] * g * 255); } shade[3] = shade[7] = 256; plus[3] = plus[7] = 0; }
        if (nr) { V v[4]; int i; float a[4], b[4], c[4], d[4]; _mm_storeu_ps(a, cx); _mm_storeu_ps(b, cy); _mm_storeu_ps(c, cz); _mm_storeu_ps(d, cw); for (i = 0; i < 4; i++) { v[i].x = a[i]; v[i].y = b[i]; v[i].z = c[i]; v[i].w = d[i]; v[i].u = s->u[i]; v[i].v = s->v[i]; } shape4(v, 4, 1); continue; }
        _mm_store_ps(X, sx); _mm_store_ps(Y, sy); (void) Q; __m128 A[4]; A[0] = iw; A[1] = sz; A[2] = _mm_load_ps(s->u); A[3] = _mm_load_ps(s->v); if (!flat) { A[2] = _mm_mul_ps(A[2], iw); A[3] = _mm_mul_ps(A[3], iw); } _MM_TRANSPOSE4_PS(A[0], A[1], A[2], A[3]);
        (holes ? flat ? qHolesF : qHoles : flat ? qSolidF : qSolid)(X, Y, A, ya, yb, s->lim);
    }
}
static int cellOut(const float *b, const float *base) {       /* 1: outside the view or behind something */
    float mx = -1e9f, my = -1e9f, mz = -1e9f, nx = 1e9f, ny = 1e9f; int i, out = 31, nr = 0; const __m128 M0 = _mm_loadu_ps(M), M1 = _mm_loadu_ps(M + 4), M2 = _mm_loadu_ps(M + 8), B = _mm_loadu_ps(base), xl = _mm_add_ps(B, _mm_mul_ps(M0, _mm_set1_ps(b[0]))), xh = _mm_add_ps(B, _mm_mul_ps(M0, _mm_set1_ps(b[3]))), yl = _mm_mul_ps(M1, _mm_set1_ps(b[1])), yh = _mm_mul_ps(M1, _mm_set1_ps(b[4])), zl = _mm_mul_ps(M2, _mm_set1_ps(b[2])), zh = _mm_mul_ps(M2, _mm_set1_ps(b[5]));
    for (i = 0; i < 8; i++) { V q; _mm_storeu_ps(&q.x, _mm_add_ps(_mm_add_ps(i & 1 ? xh : xl, i & 2 ? yh : yl), i & 4 ? zh : zl)); out &= clipOut(&q); if (q.w < 0.05f) { nr = 1; continue; } float w = 1 / q.w, x = (q.x * w + 1) * W * 0.5f, y = (q.y * w + 1) * H * 0.5f, z = q.z * w; if (x < nx) nx = x; if (x > mx) mx = x; if (y < ny) ny = y; if (y > my) my = y; if (z > mz) mz = z; }
    return out || (!nr && hidden(nx, mx, ny, my, mz, 200));
}
/* all solid land, near to far, so that what is behind can be skipped with the rough depth map. Window width must be a multiple of 16 */
static __attribute__((noinline)) int quickScene(const u8 *land, int ls, int buf, const u8 *cmd, const struct in *ins, int count, int stride, int holes) { TIMER(6)
    int i, j, t, d; if (!shp) { if (posix_memalign((void**) &shp, 16, NSHAPE * sizeof(Shape))) { shp = 0; return 0; } dropAll(); }
    if (shW != T->w || shH != T->h) { dropAll(); shW = T->w; shH = T->h; } if (T->shift < 0) return 0; if (hw != W >> 3 || hh != (H + 7) >> 3 || !hiz) { free(hiz); hw = W >> 3; hh = (H + 7) >> 3; hiz = malloc(hw * hh * 4 + 16); } if (W & 7) return 0;
    for (i = 0; i < nlb && lbuf[i] != buf; i++); if (i == nlb) { if (nlb == 8) { nlb = 0; dropAll(); } lbuf[nlb++] = buf; }
    if (++sgen == 0) sgen = 1; rough();
    for (i = 0; i < count; i++) {
        const u32 *c = (u32*) (cmd + i * stride); const struct in *in = ins + i; float o[3], base[4]; if (!c[1] || c[0] < 6) continue; Sec *s = sorted(land, ls, buf, in, c[2] / 6 + (int) c[3] / 4, c[0] / 6); if (!s && !(s = sorted(land, ls, buf, in, c[2] / 6 + (int) c[3] / 4, c[0] / 6))) continue;
        for (j = 0; j < 3; j++) o[j] = in->p[j] - camB[j] + cam[j]; for (j = 0; j < 4; j++) base[j] = M[j]*o[0] + M[4+j]*o[1] + M[8+j]*o[2] + M[12+j];
        int near = (-o[0] >= 8) | (-o[1] >= 8) << 1 | (-o[2] >= 8) << 2, drew = 0;
        for (t = 0; t < 8; t++) { int k = t ^ near; const int *st = s->start[k]; const float *b = s->box[k]; if (st[0] == st[7] || cellOut(b, base)) continue; drew = 1;
            for (d = 0; d < 7; d++) { if (st[d] == st[d+1]) continue; if (d < 6) { int ax = d >> 1; if (d & 1 ? b[3 + ax] <= -o[ax] : b[ax] >= -o[ax]) continue; } quick(s->f + st[d], s->f + st[d+1], o, base, d, holes); } }
        if (drew && (i % 3) == 2) rough();
    }
    return 1;
}
JNIEXPORT void JNICALL Java_meh_Fast_wrote(JNIEnv *e, jclass k, jint buf, jint at, jint n) { dirty(buf, at, n); }

/* ---- what each of the game's little drawing programs does, read from its text ---- */
enum { SKIP = 1, LAND, SHAPE }; typedef struct { int prog, type, land, light, atlas, over, holes, thr, after, fog, twoFace, lit, bProj, bMat, bFog, bLight, uv, colr, norm, ov, li; } Prog;
static Prog P[96]; static int np; static char vs[60000], fs[60000];
static int count(const char *s, const char *w) { int n = 0; for (; (s = strstr(s, w)); s += strlen(w)) n++; return n; }
static int block(const char *member) { const char *a = strstr(vs, member), *s = vs, *b = 0, *k; if (!a) { a = strstr(fs, member); s = fs; } if (!a) return -1; for (k = strstr(s, "uniform _uniform_00_"); k && k < a; k = strstr(k + 1, "uniform _uniform_00_")) b = k; return b ? atoi(b + 20) : -1; }
/* Which shader is this? We read its text once and look for known words: fog, light map, holes... Unknown = OpenGL draws it */
static Prog *program(int prog) {
    int i, j, n = 0, l, sh[4], ns = 0; Prog *p; for (i = 0; i < np; i++) if (P[i].prog == prog) return P + i; if (np == 96) return 0;
    p = P + np++; memset(p, 0, sizeof *p); p->prog = prog; p->land = p->light = p->atlas = p->over = -1; p->uv = p->colr = p->norm = p->ov = p->li = -1; vs[0] = fs[0] = 0; p_glGetAttachedShaders(prog, 4, &ns, sh);
    for (j = 0; j < ns && j < 4; j++) { static char t[60000]; l = 0; t[0] = 0; p_glGetShaderSource(sh[j], sizeof t, &l, t); if (l <= 0 || l >= (int) sizeof t - 1) return p; strcpy(strstr(t, "gl_Position") ? vs : fs, t); }
    if (!vs[0] || !fs[0]) return p; if (strstr(fs, "OcclusionStartAngle")) { p->type = SKIP; return p; }
    int act = I1(GL_ACTIVE_TEXTURE), others = 0; p_glGetProgramiv(prog, GL_ACTIVE_UNIFORMS, &n);
    for (j = 0; j < n; j++) { char nm[128], w[160]; int sz, t, u = 0; p_glGetActiveUniform(prog, j, 128, &l, &sz, &t, nm); int lo = p_glGetUniformLocation(prog, nm); if (lo < 0) continue; p_glGetUniformiv(prog, lo, &u);
        if (t == GL_UNSIGNED_INT_SAMPLER_BUFFER) p->land = u; else if (t == GL_SAMPLER_2D) { sprintf(w, "texelFetch(%s,", nm); if (strstr(vs, w)) p->over = u; else { sprintf(w, "sample_lightmap(%s,", nm); if (strstr(vs, w)) p->light = u; else p->atlas = p->atlas < 0 ? u : (others = 1, u); } } else others = 1; }
    p_glActiveTexture(act); p->holes = strstr(fs, "discard") != 0; if (others || count(fs, "discard") > 1) return p;
    if (p->land >= 0) { if (p->light >= 0 && p->atlas >= 0 && p->over < 0) p->type = LAND; return p; }
    if (strstr(fs, "gl_FragCoord") || strstr(fs, "GameTime") || strstr(fs, "smoothstep") || strstr(fs, "textureLod(") || strstr(fs, "textureSize") || strstr(fs, "dFdx") || strstr(fs, "fwidth") || strstr(fs, "gl_FragDepth") || count(fs, "sampler2D _uniform") > 1 || count(fs, " = texture(") + count(fs, "(texture(") > 1) return p;
    if (!strstr(vs, "* vec4(_vert_input_00, 1.0);") || !strstr(vs, "ModelViewMat) * vec4") || count(vs, "TextureMat") > 1 || count(vs, "ModelOffset") > 1 || strstr(vs, "gl_VertexID") || strstr(vs, "gl_InstanceID") || !strstr(fs, "ColorModulator")) return p;
    if (count(fs, "ColorModulator") != 2) return p;
    for (j = 1; j < 8; j++) { char a[64]; const char *k; int kv = 0; sprintf(a, " _vert_input_0%d;", j); k = strstr(vs, a); if (!k) continue; while (k > vs && k[-1] != ' ') k--;
        if (!strncmp(k, "vec4", 4)) { if (p->colr >= 0) return p; p->colr = j; kv = 1; } else if (!strncmp(k, "vec3", 4)) { p->norm = j; kv = 1; } else if (!strncmp(k, "vec2", 4)) { if (p->uv >= 0) return p; p->uv = j; kv = 1; sprintf(a, "= _vert_input_0%d;", j); if (!strstr(vs, a)) return p; }
        else if (!strncmp(k, "ivec2", 5)) { sprintf(a, "_vert_input_0%d, 0)", j); if (strstr(vs, a)) p->ov = j; else p->li = j; kv = 1; } if (!kv) return p; }
    if ((p->uv >= 0) != (p->atlas >= 0) || (p->ov >= 0) != (p->over >= 0) || (p->li >= 0) != (p->light >= 0)) return p;
    p->bProj = block("ProjMat;"); p->bMat = block("ModelViewMat;"); p->bFog = block("FogColor;"); p->bLight = block("Light0_Direction;"); if (p->bProj < 0 || p->bMat < 0) return p;
    p->lit = p->norm >= 0 && p->bLight >= 0; p->twoFace = strstr(fs, "gl_FrontFacing") != 0; if (p->norm >= 0 && !p->lit) return p;
    if (strstr(fs, "apply_fog(")) { p->fog = strstr(fs, "_param_3 = 0.0") || count(fs, "FogSkyEnd") > 1 ? 2 : 1; if (count(fs, "FogCloudsEnd") > 1) return p; if (p->bFog < 0) return p; }
    if (p->holes) { const char *k = strstr(fs, "discard"), *a = k; while (a > fs && strncmp(a, "if (", 4)) a--; if (strstr(a, "== 0.0") && strstr(a, "== 0.0") < k) p->thr = 0; else if (strstr(a, "< 0.1") && strstr(a, "< 0.1") < k) p->thr = 25; else return p; const char *cm = strstr(strstr(fs, "void main"), "ColorModulator"); p->after = cm && cm < k; }
    p->type = SHAPE; return p;
}
/* reads the numbers the game gives to its shaders (camera, fog) */
static void ubo(int bind, void *to, int n) { int b = 0, s = 0, z = 0; memset(to, 0, n); p_glGetIntegeri_v(GL_UNIFORM_BUFFER_BINDING, bind, &b); p_glGetIntegeri_v(GL_UNIFORM_BUFFER_START, bind, &s); if (!b) return; p_glGetNamedBufferParameteriv(b, GL_BUFFER_SIZE, &z); if (s + n > z) n = z - s; if (n > 0) p_glGetNamedBufferSubData(b, s, n, to); }
static void mulM(const float *pr, const float *mv) { int i, j; for (i = 0; i < 4; i++) for (j = 0; j < 4; j++) M[i*4+j] = pr[j]*mv[i*4] + pr[4+j]*mv[i*4+1] + pr[8+j]*mv[i*4+2] + pr[12+j]*mv[i*4+3]; }
static int bound(int unit) { int t; if (unit < 0) return 0; p_glActiveTexture(GL_TEXTURE0 + unit); t = I1(GL_TEXTURE_BINDING_2D); return t; }
static int box(void) { int v[4], s[4]; p_glGetIntegerv(GL_VIEWPORT, v); if (v[0] || v[1] || v[2] != W || v[3] != H) return 0; bx0 = by0 = 0; bx1 = W; by1 = H; if (p_glIsEnabled(GL_SCISSOR_TEST)) { p_glGetIntegerv(GL_SCISSOR_BOX, s); if (s[0] > 0) bx0 = s[0]; if (s[1] > 0) by0 = s[1]; if (s[0] + s[2] < W) bx1 = s[0] + s[2]; if (s[1] + s[3] < H) by1 = s[1] + s[3]; } return 1; }
/* the ways of mixing we know. -1: something else */
static int mixing(void) { if (!p_glIsEnabled(GL_BLEND)) return 0; int s = I1(GL_BLEND_SRC_RGB), d = I1(GL_BLEND_DST_RGB); if (I1(GL_BLEND_EQUATION_RGB) != GL_FUNC_ADD) return -1; return s == GL_SRC_ALPHA && d == GL_ONE_MINUS_SRC_ALPHA ? BLEND : s == GL_SRC_ALPHA && d == GL_ONE ? ADD : s == GL_ONE_MINUS_DST_COLOR && d == GL_ONE_MINUS_SRC_COLOR ? INVERT : -1; }
static void pick(int f) { kind = f; paint = f == (NOZ | BLEND) ? fGui : fAny; }

/* ---- remembering the land ----
 * Standing still, mining, in a menu: the land is the same as in the last picture. "key" is everything it depends on (camera, fog, light,
 * list of cubes, version of textures and land). Same key twice: remember which pixels the land painted. From then on only put them back.
 * Two layers: solid blocks, then those with holes. Everything else (sky, mobs, hand) is still painted new every time */
#define KEYCAM (11 * 4 + 8)
static struct { u8 *key; int n, room, ok; u32 ver; int (*run)[2]; int runs, cap; u32 *c; float *z; } keep[3]; static u8 *kb; static int kr, kn; static float *zb; static u32 *cb0; static int zbn;
static void put(const void *p, int n) { if (kn + n > kr) { kr = (kn + n) * 2; kb = realloc(kb, kr); } memcpy(kb + kn, p, n); kn += n; }
static int still;   /* the camera has not moved, only something else changed, like the light: worth remembering right away */
static int same(int k) { if (keep[k].n == kn && !memcmp(keep[k].key, kb, kn)) return 1; still = keep[k].n == kn && !memcmp(keep[k].key + KEYCAM, kb + KEYCAM, 88); if (kn > keep[k].room) { keep[k].key = realloc(keep[k].key, kn * 2); keep[k].room = kn * 2; } memcpy(keep[k].key, kb, kn); keep[k].n = kn; keep[k].ok = 0; keep[k].ver++; return 0; }
static void remember(int k) {
    int i = 0, j, n = W * H, m = 0, t = 0;
    if (n > keep[k].cap) { free(keep[k].run); free(keep[k].c); free(keep[k].z); keep[k].run = malloc((n / 2 + 1) * 8); keep[k].c = malloc(n * 4); keep[k].z = malloc(n * 4); keep[k].cap = n; if (!keep[k].run || !keep[k].c || !keep[k].z) { keep[k].cap = 0; return; } }
    const int *a = (int*) zb, *b = (int*) dep;   /* the colour counts too: the green edge of a grass block is exactly as far away as the dirt behind it */
    while (i < n) { if (a[i] == b[i] && cb0[i] == col[i]) { i++; continue; } for (j = i; j < n && (a[j] != b[j] || cb0[j] != col[j]); j++) { keep[k].c[t] = col[j]; keep[k].z[t++] = dep[j]; } keep[k].run[m][0] = i; keep[k].run[m++][1] = j - i; i = j; }
    keep[k].runs = m; keep[k].ok = 1;
}
static __attribute__((noinline)) void putBack(int k) {
    int m, i; const u32 *c = keep[k].c; const float *z = keep[k].z;
    for (m = 0; m < keep[k].runs; m++) { int n = keep[k].run[m][1]; u32 *o = col + keep[k].run[m][0]; float *d = dep + keep[k].run[m][0];
        for (i = 0; i + 4 <= n; i += 4) { _mm_storeu_si128((__m128i*) (o + i), _mm_loadu_si128((__m128i*) (c + i))); _mm_storeu_ps(d + i, _mm_loadu_ps(z + i)); } for (; i < n; i++) { o[i] = c[i]; d[i] = z[i]; } c += n; z += n; }
}
/* Water is see-through, so its pixels cannot simply be put back: fish and boats move behind it. But every water pixel is "a part of what is
 * behind + a colour". Painting the water once on black and once on white gives both numbers, however many layers there are */
static struct { u32 *black, *white; float *z, *far; int n, ok, (*run)[2], runs; } wk;
static void rememberWater(const u8 *land, int ls, const u8 *cmd, const struct in *ins, int count, int stride, const u8 *ix, int is4) {
    int i, j, n = W * H; u32 *c0 = col; float *d0 = dep; void (*p0)(const V*, int, float, float, float, float) = paint;
    if (n > wk.n) { free(wk.black); free(wk.white); free(wk.z); free(wk.far); free(wk.run); wk.n = n; wk.black = wk.white = 0; wk.z = wk.far = 0; if (posix_memalign((void**) &wk.black, 16, n * 4) | posix_memalign((void**) &wk.white, 16, n * 4) | posix_memalign((void**) &wk.z, 16, n * 4) | posix_memalign((void**) &wk.far, 16, n * 4) | !(wk.run = malloc((n / 2 + 1) * 8))) { wk.n = 0; return; } }
    memset(wk.far, 0, n * 4); col = wk.black; dep = wk.far; putBack(0); putBack(1);   /* only the depth of the land matters here */
    paint = fWaterZ; memcpy(wk.z, wk.far, n * 4); dep = wk.z; memset(wk.white, 255, n * 4); col = wk.white; scene(land, ls, cmd, ins, count, stride, ix, is4);
    memcpy(wk.z, wk.far, n * 4); for (i = 0; i < n; i++) wk.black[i] = 0xFF000000; col = wk.black; scene(land, ls, cmd, ins, count, stride, ix, is4);
    col = c0; dep = d0; paint = p0; wk.runs = 0; const int *a = (int*) wk.z, *b = (int*) wk.far;
    for (i = 0; i < n; ) { if (a[i] == b[i]) { i++; continue; } for (j = i; j < n && a[j] != b[j]; j++) { u32 w = wk.white[j], k = wk.black[j]; int q; u32 r = 0; for (q = 0; q < 24; q += 8) { int f = (int) ((w >> q) & 255) - (int) ((k >> q) & 255); r |= (u32) (f < 0 ? 0 : f) << q; } wk.white[j] = r; } wk.run[wk.runs][0] = i; wk.run[wk.runs++][1] = j; i = j; }
    wk.ok = 1;
}
static __attribute__((noinline)) void putWater(int wz) {
    int m, x; const __m128i zero = _mm_setzero_si128();
    for (m = 0; m < wk.runs; m++) { int a = wk.run[m][0], e = wk.run[m][1];
        for (x = a & ~3; x < e; x += 4) { __m128 z = _mm_load_ps(wk.z + x), old = _mm_load_ps(dep + x); __m128i in = _mm_castps_si128(_mm_cmpge_ps(z, old)); if (x < a || x + 4 > e) { __m128i at = _mm_add_epi32(_mm_set1_epi32(x), _mm_set_epi32(3, 2, 1, 0)); in = _mm_and_si128(in, _mm_and_si128(_mm_cmpgt_epi32(at, _mm_set1_epi32(a - 1)), _mm_cmplt_epi32(at, _mm_set1_epi32(e)))); } if (!_mm_movemask_epi8(in)) continue;
            __m128i d = _mm_load_si128((__m128i*) (col + x)), k = _mm_load_si128((__m128i*) (wk.white + x)), kl = _mm_unpacklo_epi8(k, zero), kh = _mm_unpackhi_epi8(k, zero); kl = _mm_add_epi16(kl, _mm_srli_epi16(kl, 7)); kh = _mm_add_epi16(kh, _mm_srli_epi16(kh, 7));
            __m128i c = _mm_adds_epu8(_mm_load_si128((__m128i*) (wk.black + x)), _mm_packus_epi16(_mm_srli_epi16(_mm_mullo_epi16(_mm_unpacklo_epi8(d, zero), kl), 8), _mm_srli_epi16(_mm_mullo_epi16(_mm_unpackhi_epi8(d, zero), kh), 8)));
            _mm_store_si128((__m128i*) (col + x), _mm_or_si128(_mm_and_si128(in, c), _mm_andnot_si128(in, d))); if (wz) _mm_store_ps(dep + x, _mm_or_ps(_mm_and_ps(_mm_castsi128_ps(in), z), _mm_andnot_ps(_mm_castsi128_ps(in), old))); } }
}
/* land and water. off: where the list of cubes to draw is, count: how many, stride: bytes per entry */
JNIEXPORT jint JNICALL Java_meh_Fast_land(JNIEnv *env, jclass cls, jint type, jlong off, jint count, jint stride) { TIMER(0) 
    int i, c, d, st = 0, vb = 0, ls = 0, tl, tm, ta, mix; long long bo = 0; if (!start() || count > 4096) return 0; now = clock_ms();
    Prog *p = program(I1(GL_CURRENT_PROGRAM)); if (!p || p->type != LAND || !p_glIsEnabled(GL_DEPTH_TEST) || I1(GL_DEPTH_FUNC) != GL_GEQUAL || I1(GL_CLIP_DEPTH_MODE) != GL_ZERO_TO_ONE || I1(GL_FRONT_FACE) != GL_CCW || (mix = mixing()) < 0 || mix > BLEND) return no();
    att(I1(GL_DRAW_FRAMEBUFFER_BINDING), &c, &d); if (!d) return no(); if (c != mainTex) { if (!isMain(c, d)) return no(); forget(); mainTex = c; } if (!begin(c, d) || !box()) return no();
    int act = I1(GL_ACTIVE_TEXTURE); p_glActiveTexture(GL_TEXTURE0 + p->land); tl = I1(GL_TEXTURE_BINDING_BUFFER); tm = bound(p->light); ta = bound(p->atlas); p_glActiveTexture(act);
    int lb = TX(tl, GL_TEXTURE_BUFFER_DATA_STORE_BINDING), ib = I1(GL_DRAW_INDIRECT_BUFFER_BINDING); if (!lb || !ib || TX(tl, 0x919D)) return no(); p_glGetNamedBufferParameteriv(lb, GL_BUFFER_SIZE, &ls);
    p_glGetIntegeri_v(GL_VERTEX_BINDING_BUFFER, 0, &vb); p_glGetIntegeri_v(GL_VERTEX_BINDING_STRIDE, 0, &st); p_glGetInteger64i_v(GL_VERTEX_BINDING_OFFSET, 0, &bo); if (st != 24 || !vb) return no();
    Tex *l = tex(tm); if (!l || l->w != 16 || l->h != 16) return no(); memcpy(lightmap, l->px, 1024); if (!(T = tex(ta))) return no();
    float g[12], pr[16], mv[20], fo[10]; ubo(0, g, 48); ubo(1, pr, 64); ubo(2, mv, 80); ubo(3, fo, 40); mulM(pr, mv); memcpy(camB, g, 12); memcpy(cam, g + 4, 12); memcpy(fogC, fo, 16); memcpy(fogP, fo + 4, 24);
    if (!stride) stride = 20; int cb = (count - 1) * stride + 20; static u8 *cmd, *ixs; static int cr, ir, xr; static struct in *ins; if (cb > cr) { cmd = realloc(cmd, cb); cr = cb; } p_glGetNamedBufferSubData(ib, off, cb, cmd); if (count > ir) { ins = realloc(ins, count * 24); ir = count; }
    for (i = 0; i < count; i++) p_glGetNamedBufferSubData(vb, bo + ((u32*) (cmd + i * stride))[4] * 24, 24, ins + i);
    const u8 *ix = 0; int xsz = type == GL_UNSIGNED_INT ? 4 : 2;
    if (mix) { int eb = I1(GL_ELEMENT_ARRAY_BUFFER_BINDING), ez = 0; u32 lo = ~0u, hi = 0; for (i = 0; i < count; i++) { u32 *q = (u32*) (cmd + i * stride); if (!q[0]) continue; if (q[2] < lo) lo = q[2]; if (q[2] + q[0] > hi) hi = q[2] + q[0]; } if (hi <= lo) return 1; p_glGetNamedBufferParameteriv(eb, GL_BUFFER_SIZE, &ez); if (!eb || hi * xsz > (u32) ez) return no();
        int need = (hi - lo) * xsz; if (need > xr) { ixs = realloc(ixs, need); xr = need; } p_glGetNamedBufferSubData(eb, lo * xsz, need, ixs); ix = ixs - lo * xsz; }
    int wz = 1; { u8 dm = 1; int q = I1(GL_DEPTH_WRITEMASK); dm = q != 0; wz = dm; } twoSided = !p_glIsEnabled(GL_CULL_FACE); thr = 127; paint = mix ? (wz ? fWaterZ : fWater) : p->holes ? fHoles : fSolid; if (twoSided && !mix) { kind = p->holes ? HOLES : 0; paint = fAny; }
    int layer = -1, save = 0;
    if (!mix && !twoSided && wz && seq >= 0 && seq < 2 && !bx0 && !by0 && bx1 == W && by1 == H) {
        int q[] = { W, H, p->holes, count, stride, lb, T->id, T->w, T->h, dgen, seq ? keep[0].ver : 0 }; layer = seq; kn = 0; put(q, sizeof q); put(&T->at, 8);   /* KEYCAM is right behind these */
         put(M, 64); put(cam, 12); put(camB, 12); put(fogC, 16); put(fogP, 24); put(lightmap, 1024); put(cmd, cb); put(ins, count * 24);
        still = 0; int known = same(layer); if (known && keep[layer].ok) { TIMER(13) putBack(layer); solid = ++seq; Cd = 1; Z[zi].d = 1; return 1; }
        if (known || still) {
            if (W * H > zbn) { free(zb); free(cb0); zb = malloc(W * H * 4); cb0 = malloc(W * H * 4); zbn = zb && cb0 ? W * H : 0; } if (zbn) { memcpy(zb, dep, W * H * 4); memcpy(cb0, col, W * H * 4); save = 1; } }
    } else if (mix && !twoSided && solid == 2 && keep[0].ok && keep[1].ok && !(W & 7) && !bx0 && !by0 && bx1 == W && by1 == H) {
        int q[] = { W, H, 2 + wz, count, stride, lb, T->id, T->w, T->h, dgen, keep[0].ver * 65536 + keep[1].ver }; kn = 0; put(q, sizeof q); put(&T->at, 8);
        put(M, 64); put(cam, 12); put(camB, 12); put(fogC, 16); put(fogP, 24); put(lightmap, 1024); put(cmd, cb); put(ins, count * 24);
        int known = same(2); if (!known) wk.ok = 0; if (known && wk.ok) { TIMER(12) putWater(wz); Cd = 1; if (wz) Z[zi].d = 1; return 1; } if (known || still) layer = 2;
    } else if (wz) seq = -1;
    const u8 *land = p_glMapNamedBufferRange(lb, 0, ls, GL_MAP_READ_BIT); if (!land) return no();
    unsigned csr = _mm_getcsr(); _mm_setcsr(csr | 0x8000);
#ifdef TIMES
    { static int dn; int k = p->holes ? 1 : 0; dn++; if (!mix && dn > 900 && dn < 903) { char nm[64]; sprintf(nm, "/tmp/sceneB%d", dn - 901); FILE *fp = fopen(nm, "wb"); int hd[12] = { W, H, T->w, T->h, T->shift, count, stride, ls, k, cb }; fwrite(hd, 4, 12, fp); fwrite(M, 4, 16, fp); fwrite(cam, 4, 3, fp); fwrite(camB, 4, 3, fp); fwrite(fogC, 4, 4, fp); fwrite(fogP, 4, 6, fp); fwrite(lightmap, 1, 1024, fp); fwrite(T->px, 4, T->w * T->h, fp); fwrite(col, 4, W * H, fp); fwrite(dep, 4, W * H, fp); fwrite(cmd, 1, cb, fp); fwrite(ins, 24, count, fp); fwrite(land, 1, ls, fp); fclose(fp); } }
#endif
    if (layer == 2) { rememberWater(land, ls, cmd, ins, count, stride, ix, xsz == 4); if (wk.ok) { putWater(wz); _mm_setcsr(csr); p_glUnmapNamedBuffer(lb); Cd = 1; if (wz) Z[zi].d = 1; return 1; } layer = -1; }
    if (mix || twoSided || bx0 || by0 || bx1 != W || by1 != H || !quickScene(land, ls, lb, cmd, ins, count, stride, p->holes)) { scene(land, ls, cmd, ins, count, stride, ix, xsz == 4); layer = -1; if (wz) seq = -1; } if (layer >= 0) { if (save) remember(layer); solid = ++seq; } _mm_setcsr(csr); p_glUnmapNamedBuffer(lb); Cd = 1; if (wz) Z[zi].d = 1;
    return 1;
}

/* one corner of anything: where it is and what it looks like */
typedef struct { int buf, stride, off, type; } At;
static int attr(int i, At *a, int size, int t1, int t2, int t3) { int en = 0, sz = 0, b = 0, ro = 0, dv = 0; long long o = 0; p_glGetVertexAttribiv(i, GL_VERTEX_ATTRIB_ARRAY_ENABLED, &en); p_glGetVertexAttribiv(i, GL_VERTEX_ATTRIB_ARRAY_SIZE, &sz); p_glGetVertexAttribiv(i, GL_VERTEX_ATTRIB_ARRAY_TYPE, &a->type); p_glGetVertexAttribiv(i, GL_VERTEX_ATTRIB_BINDING, &b); p_glGetVertexAttribiv(i, GL_VERTEX_ATTRIB_RELATIVE_OFFSET, &ro);
    p_glGetIntegeri_v(GL_VERTEX_BINDING_BUFFER, b, &a->buf); p_glGetIntegeri_v(GL_VERTEX_BINDING_STRIDE, b, &a->stride); p_glGetIntegeri_v(GL_VERTEX_BINDING_DIVISOR, b, &dv); p_glGetInteger64i_v(GL_VERTEX_BINDING_OFFSET, b, &o); a->off = (int) o + ro; return en && sz >= size && !dv && a->buf && (a->type == t1 || a->type == t2 || a->type == t3); }
static int white; static Tex whiteTex = { -1, 1, 1, 0, 0, 0, 0 };

/* everything that is not land: mobs, the hand, sky, clouds, particles, menus, text */
JNIEXPORT jint JNICALL Java_meh_Fast_shape(JNIEnv *env, jclass cls, jint mode, jint count, jint type, jlong first, jint inst, jint base, jint bi) { TIMER(1) 
    int c, d, i, j, mix; if (!start()) return 0; if (!mainTex) return 0; now = clock_ms(); att(I1(GL_DRAW_FRAMEBUFFER_BINDING), &c, &d); if (c != mainTex) return no();
    Prog *p = program(I1(GL_CURRENT_PROGRAM)); if (!p) return no(); if (p->type == SKIP) return 1; if (p->type != SHAPE || inst != 1 || count < 3 || count > 60000 || (mode != GL_TRIANGLES && mode != GL_TRIANGLE_FAN && mode != GL_TRIANGLE_STRIP) || (mix = mixing()) < 0 || p_glIsEnabled(GL_POLYGON_OFFSET_FILL) || p_glIsEnabled(GL_STENCIL_TEST)) return no();
    int zt = p_glIsEnabled(GL_DEPTH_TEST) && d, wz = zt && I1(GL_DEPTH_WRITEMASK); if (zt && (I1(GL_DEPTH_FUNC) != GL_GEQUAL || I1(GL_CLIP_DEPTH_MODE) != GL_ZERO_TO_ONE)) return no(); { u8 q[16]; int cm[4]; p_glGetIntegerv(GL_COLOR_WRITEMASK, cm); if (!cm[0] || !cm[1] || !cm[2]) return no(); (void) q; }
    int act = I1(GL_ACTIVE_TEXTURE), smp = 0, ta = 0, tm = bound(p->light), to = bound(p->over); if (p->atlas >= 0) { ta = bound(p->atlas); smp = I1(GL_SAMPLER_BINDING); if (smp) { int f = 0; p_glGetSamplerParameteriv(smp, GL_TEXTURE_MAG_FILTER, &f); if (f != GL_NEAREST) { p_glActiveTexture(act); return no(); } } } p_glActiveTexture(act); if (ta && (ta == Ct || ta == Z[0].t || ta == Z[1].t)) return no();
    Tex *l = 0, *o = 0; if (p->light >= 0 && (!(l = tex(tm)) || l->w != 16 || l->h != 16)) return no(); if (p->over >= 0 && (!(o = tex(to)) || o->w != 16 || o->h != 16)) return no();
    if (!white) { white = 1; whiteTex.px = malloc(4); whiteTex.px[0] = ~0u; } const Tex *tt = p->atlas >= 0 ? tex(ta) : &whiteTex; if (!tt) return no();
    At a[6]; const int wantI[6] = { 0, p->colr, p->uv, p->norm, p->ov, p->li }, size[6] = { 3, 4, 2, 3, 2, 2 }, ty[6][3] = { { GL_FLOAT, GL_FLOAT, GL_FLOAT }, { GL_UNSIGNED_BYTE, GL_UNSIGNED_BYTE, GL_UNSIGNED_BYTE }, { GL_FLOAT, GL_FLOAT, GL_FLOAT }, { GL_BYTE, GL_BYTE, GL_BYTE }, { GL_SHORT, GL_UNSIGNED_SHORT, GL_SHORT }, { GL_SHORT, GL_UNSIGNED_SHORT, GL_SHORT } };
    for (i = 0; i < 6; i++) if (wantI[i] >= 0) { if (!attr(wantI[i], a + i, size[i], ty[i][0], ty[i][1], ty[i][2]) || a[i].buf != a[0].buf || a[i].stride != a[0].stride) return no(); }
    /* the corners it uses */
    static u32 *id; static int idr; static u8 *vx; static int vr; if (count > idr) { id = realloc(id, count * 4); idr = count; }
    if (type) { int xsz = type == GL_UNSIGNED_INT ? 4 : type == GL_UNSIGNED_SHORT ? 2 : 0, eb = I1(GL_ELEMENT_ARRAY_BUFFER_BINDING), ez = 0; if (!xsz || !eb) return no(); p_glGetNamedBufferParameteriv(eb, GL_BUFFER_SIZE, &ez); if (first + count * xsz > ez) return no(); if (xsz == 4) p_glGetNamedBufferSubData(eb, first, count * 4, id); else { u16 *q = (u16*) id + count; p_glGetNamedBufferSubData(eb, first, count * 2, q); for (i = 0; i < count; i++) id[i] = q[i]; } for (i = 0; i < count; i++) id[i] += base; }
    else for (i = 0; i < count; i++) id[i] = (u32) first + i;
    u32 lo = ~0u, hi = 0; for (i = 0; i < count; i++) { if (id[i] < lo) lo = id[i]; if (id[i] > hi) hi = id[i]; } int sd = a[0].stride, vo = 1 << 30, vz = 0; if (sd < 12 || hi - lo > 200000) return no(); for (i = 0; i < 6; i++) if (wantI[i] >= 0 && a[i].off < vo) vo = a[i].off; int need = (hi - lo + 1) * sd; p_glGetNamedBufferParameteriv(a[0].buf, GL_BUFFER_SIZE, &vz); if (vo + (long) hi * sd + 12 > vz) return no(); if (vo + (int) lo * sd + need > vz) need = vz - vo - lo * sd;
    if (need > vr) { free(vx); vx = calloc(1, need + 64); vr = need; } p_glGetNamedBufferSubData(a[0].buf, vo + lo * sd, need, vx); if (p_glGetError()) return no();
    if (!begin(c, d) || !box()) return no();
    float pr[16], mv[40], fo[10] = { 0 }, li[8] = { 0 }; ubo(p->bProj, pr, 64); ubo(p->bMat, mv, 160); mulM(pr, mv); const float *cm = mv + 32; if (p->fog) { ubo(p->bFog, fo, 40); memcpy(fogC, fo, 16); memcpy(fogP, fo + 4, 24); if (p->fog == 2) { fogP[0] = 0; fogP[1] = fo[8]; fogP[2] = fogP[3] = fo[8]; } } if (p->lit) ubo(p->bLight, li, 32);
    T = tt; thr = p->thr; int cull = p_glIsEnabled(GL_CULL_FACE); pick(mix | (p->holes ? (p->after ? HOLES | AFTER : HOLES) : 0) | (zt ? 0 : NOZ) | (wz ? 0 : KEEPZ) | (cull ? CULL : 0)); if ((kind & ~(HOLES | AFTER | KEEPZ | CULL)) == (NOZ | BLEND) && cull && !p->thr) { kind = NOZ | BLEND | CULL | KEEPZ; paint = fAny; }
    if (tt == &whiteTex && !mix && !zt && !p->holes) paint = fPlain;
    if (wz) seq = -1;
    unsigned csr = _mm_getcsr(); _mm_setcsr(csr | 0x8000);
#define VP(k, w) (vx + (k - lo) * sd + a[w].off - vo)
    for (i = 0; i + 2 < count; ) {
        u32 q[4]; int n = 3; if (mode == GL_TRIANGLES) { q[0] = id[i]; q[1] = id[i+1]; q[2] = id[i+2]; if (i + 5 < count && id[i+3] == q[2] && id[i+5] == q[0]) { q[3] = id[i+4]; n = 4; } i += n == 4 ? 6 : 3; } else if (mode == GL_TRIANGLE_FAN) { q[0] = id[0]; q[1] = id[i+1]; q[2] = id[i+2]; i++; } else { q[0] = id[i]; q[1] = id[i + 1 + (i & 1)]; q[2] = id[i + 2 - (i & 1)]; i++; }
        V v[4]; int out = 63, nearOne = 0, back; float mx = 0, my = 0, mz = 0; for (j = 0; j < n; j++) { const float *s = (float*) VP(q[j], 0); const float x = s[0], y = s[1], z = s[2]; V *o4 = v + j; mx += x; my += y; mz += z;
            o4->x = M[0]*x + M[4]*y + M[8]*z + M[12]; o4->y = M[1]*x + M[5]*y + M[9]*z + M[13]; o4->z = M[2]*x + M[6]*y + M[10]*z + M[14]; o4->w = M[3]*x + M[7]*y + M[11]*z + M[15]; if (p->uv >= 0) { const float *t = (float*) VP(q[j], 2); o4->u = t[0] * T->w; o4->v = t[1] * T->h; } else o4->u = o4->v = 0.5f; out &= clipOut(o4); nearOne |= o4->w < 0.05f; }
        if (out) continue; back = v[0].x*(v[1].y*v[2].w - v[2].y*v[1].w) - v[0].y*(v[1].x*v[2].w - v[2].x*v[1].w) + v[0].w*(v[1].x*v[2].y - v[2].x*v[1].y) < 0; if (back && cull) continue;
        float k[4] = { 1, 1, 1, 1 }, ad[3] = { 0, 0, 0 }; if (p->colr >= 0) { float s = 1.0f / (255 * n); k[0] = k[1] = k[2] = k[3] = 0; for (j = 0; j < n; j++) { const u8 *r = VP(q[j], 1); k[0] += r[0]*s; k[1] += r[1]*s; k[2] += r[2]*s; k[3] += r[3]*s; } }
        if (p->lit) { const signed char *r = (signed char*) VP(q[0], 3); float x = r[0] / 127.0f, y = r[1] / 127.0f, z = r[2] / 127.0f, l0 = li[0]*x + li[1]*y + li[2]*z, l1 = li[4]*x + li[5]*y + li[6]*z; if (p->twoFace && back) { l0 = -l0; l1 = -l1; } l0 = ((l0 > 0 ? l0 : 0) + (l1 > 0 ? l1 : 0)) * 0.6f + 0.4f; if (l0 > 1) l0 = 1; k[0] *= l0; k[1] *= l0; k[2] *= l0; }
        for (j = 0; j < 4; j++) k[j] *= cm[j];
        if (o) { const short *r = (short*) VP(q[0], 4); const u8 *e = (u8*) &o->px[(r[1] & 15) * 16 + (r[0] & 15)]; float al = e[3] / 255.0f; for (j = 0; j < 3; j++) { ad[j] = e[j] / 255.0f * (1 - al); k[j] *= al; } }
        if (l) { const short *r = (short*) VP(q[0], 5); int x = (int) ((r[0] & 255) / 16.0f + 0.5f), y = (int) ((r[1] & 255) / 16.0f + 0.5f); const u8 *e = (u8*) &l->px[(y > 15 ? 15 : y) * 16 + (x > 15 ? 15 : x)]; for (j = 0; j < 3; j++) { k[j] *= e[j] / 255.0f; ad[j] *= e[j] / 255.0f; } }
        if (p->fog) { float g = fogAt(mx / n, my / n, mz / n); for (j = 0; j < 3; j++) { k[j] *= 1 - g; ad[j] = ad[j] * (1 - g) + fogC[j] * g; } }
        for (j = 0; j < 4; j++) { shade[j] = shade[j+4] = U16(k[j] * 257); plus[j] = plus[j+4] = j < 3 ? U16(ad[j] * 255) : 0; } shape4(v, n, nearOne);
    }
    _mm_setcsr(csr); Cd = 1; if (wz) Z[zi].d = 1; return 1;
}
static int done, again;   /* see late() */
/* ---- showing the picture: every pixel twice as big, straight to the window ---- */
#ifdef _WIN32
/* Windows: a second thread stretches and shows. Windows takes longer to accept a picture than we need to make one, and a PC has more than one
 * core. Three pictures go round: one being made, one waiting, one being shown. If a newer one is finished first, the waiting one is never shown,
 * which is also what Windows itself does with everything above the speed of the screen */
typedef struct { u32 *pic, *world; int cap, w, h, soft, ws; HWND win; } Job; static Job jobs[3]; static int making, waiting = 1, showing = 2;
static int full, renum, dead; static HWND win; static CRITICAL_SECTION lock; static CONDITION_VARIABLE wake;
static DWORD WINAPI shower(void *);
static void renumber(void) { EnterCriticalSection(&lock); renum = 1; LeaveCriticalSection(&lock); WakeConditionVariable(&wake); }
static int submit(const u32 *pic, int w, int h, int soft, HWND wi);
#else
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/extensions/XShm.h>
#include <sys/ipc.h>
#include <sys/shm.h>
#define XN(X) X(Bool,XShmQueryExtension,(Display*)) X(XImage*,XShmCreateImage,(Display*,Visual*,unsigned,int,char*,XShmSegmentInfo*,unsigned,unsigned)) X(Bool,XShmAttach,(Display*,XShmSegmentInfo*)) X(Bool,XShmDetach,(Display*,XShmSegmentInfo*)) \
 X(Bool,XShmPutImage,(Display*,Drawable,GC,XImage*,int,int,int,int,unsigned,unsigned,Bool)) X(int,XSync,(Display*,Bool)) X(int,XFlush,(Display*)) X(int,XFillRectangle,(Display*,Drawable,GC,int,int,unsigned,unsigned)) X(GC,XCreateGC,(Display*,Drawable,unsigned long,XGCValues*)) X(int,XFreeGC,(Display*,GC)) X(Status,XGetWindowAttributes,(Display*,Window,XWindowAttributes*)) \
 X(Display*,glXGetCurrentDisplay,(void)) X(unsigned long,glXGetCurrentDrawable,(void)) X(XErrorHandler,XSetErrorHandler,(XErrorHandler))
XN(D)
static XShmSegmentInfo segs[2]; static XImage *imgs[2]; static int turn;   /* two pictures in turn: while the screen copies one, we fill the other */
#define seg segs[turn]
#define img imgs[turn]
static GC gc; static Display *dpy; static Window win; static int iw, ih, dead, oops;
static int onError(Display *d, XErrorEvent *e) { oops = 1; return 0; }
/* two pictures in memory that the screen can read directly (XShm), made again when the window changes size */
static int window(Display *d, Window w, int ww, int wh) {
    done = 0;
    static int got; if (!got) { got = 1; void *x = dlopen("libX11.so.6", RTLD_NOW), *e = dlopen("libXext.so.6", RTLD_NOW); (void) x; (void) e; }
    XWindowAttributes a; if (!p_XGetWindowAttributes(d, w, &a) || (a.depth != 24 && a.depth != 32) || a.visual->red_mask != 0xff0000 || a.visual->blue_mask != 0xff || !p_XShmQueryExtension(d)) return 0;
    for (turn = 0; turn < 2; turn++) if (img) { p_XShmDetach(dpy, &seg); p_XSync(dpy, False); shmdt(seg.shmaddr); img->data = 0; img->f.destroy_image(img); img = 0; } turn = 0; if (gc) { p_XFreeGC(dpy, gc); gc = 0; }
    for (turn = 0; turn < 2; turn++) {
    img = p_XShmCreateImage(d, a.visual, a.depth, ZPixmap, 0, &seg, ww, wh); if (!img || img->bits_per_pixel != 32 || img->byte_order != LSBFirst) return 0;
    seg.shmid = shmget(IPC_PRIVATE, img->bytes_per_line * wh, IPC_CREAT | 0600); if (seg.shmid < 0) return 0; seg.shmaddr = img->data = shmat(seg.shmid, 0, 0); seg.readOnly = False;
    if (seg.shmaddr == (char*) -1) return 0; oops = 0; XErrorHandler old = p_XSetErrorHandler(onError); p_XShmAttach(d, &seg); p_XSync(d, False); p_XSetErrorHandler(old); shmctl(seg.shmid, IPC_RMID, 0); if (oops) return 0;
    } turn = 0;
    gc = p_XCreateGC(d, w, 0, 0); p_XFillRectangle(d, w, gc, 0, 0, 4000, 4000); /* no strips of the old picture at the edge */ dpy = d; win = w; iw = ww; ih = wh; return 1;
}
#endif
/* Smooth stretching. Just before the hotbar and menus are drawn we keep a copy of the world alone. Later every pixel that is
 * still the same is world and gets mixed with its neighbours (3/4 own, 1/4 next). The others are text or menus and stay sharp.
 * The copy has 4 spare pixels on each side, so that the edges have neighbours too */
static u32 *wc; static int wcr, have, WS;
/* Layers: every pixel that something changed in the picture, kept to put it on the next pictures. One for the hand, one for hotbar, hearts
 * and crosshair. limit: more pixels than this is no layer but the whole view (under water, on fire) */
typedef struct { int (*run)[2]; int runs, cap, w, h; u32 *c; } Layer; static Layer hud, hand; static int hudKeep; static u32 *hb; static int hbn, hbOk;
static void layerTake(Layer *l, const u32 *was, int stride, int limit) {
    int y, x, z, m = 0, t = 0; l->w = 0;
    if (W * H > l->cap) { free(l->run); free(l->c); l->run = malloc((W * H / 2 + H + 1) * 8); l->c = malloc(W * H * 4); l->cap = l->run && l->c ? W * H : 0; if (!l->cap) return; }
    for (y = 0; y < H; y++) { const u32 *p = col + y * W, *q = was + y * stride; for (x = 0; x < W; ) {
        if (!(x & 3) && x + 4 <= W && _mm_movemask_epi8(_mm_cmpeq_epi32(_mm_load_si128((__m128i*) (p + x)), _mm_load_si128((__m128i*) (q + x)))) == 0xFFFF) { x += 4; continue; }
        if (p[x] == q[x]) { x++; continue; } for (z = x; z < W && p[z] != q[z]; z++) l->c[t++] = p[z]; l->run[m][0] = y * W + x; l->run[m++][1] = z - x; x = z; } if (t > limit) return; }
    l->runs = m; l->w = W; l->h = H;
}
static void layerPut(const Layer *l) { int m, i; const u32 *c = l->c; for (m = 0; m < l->runs; m++) { u32 *o = col + l->run[m][0]; for (i = 0; i < l->run[m][1]; i++) o[i] = *c++; } }
/* the hand comes next and will be kept: remember the picture without it */
JNIEXPORT void JNICALL Java_meh_Fast_hand(JNIEnv *e, jclass k) { hbOk = 0; if (!Cv || !col) return; if (W * H > hbn) { free(hb); hb = 0; hbn = posix_memalign((void**) &hb, 16, W * H * 4) ? 0 : W * H; if (!hbn) return; } memcpy(hb, col, W * H * 4); hbOk = W; }
/* how: 0 the world as it is, 1 see below, 2 put the kept hotbar layer on top, 3 the layer is drawn new now, keep it.
 * +16 (with 1) and put the kept hotbar layer on top: nothing has changed at all. +4 put the kept hand first, +8 the hand was drawn new, keep it. Returns 1, +2 if there is a hand to keep.
 * 1 = a menu is open and the game did not draw the world this time. Our copy becomes the background. 0: there is no copy that fits */
static int wcW, wcH;
/* Nothing has changed since the last picture (17, see below): the finished, stretched picture is still in memory and only has to be shown again.
 * done: that picture is complete and has this size. again: show it again. If that is not possible after all, late() brings our picture back first */
static void late(void) { int y; if (!again) return; again = 0; for (y = 0; y < H; y++) memcpy(col + y * W, wc + (y + 1) * WS + 4, W * 4); Cd = 1; have = 1; if (hud.w == W && hud.h == H) layerPut(&hud); }
JNIEXPORT jint JNICALL Java_meh_Fast_world(JNIEnv *e, jclass k, jint how) {
    int y, h = (how >> 2) & 3, top = how & 16, got = 1; how &= 3; again = 0; hudKeep = 0; if (!Cv || !col) return 0;
    if (h & 1 && hand.w == W && hand.h == H) { layerPut(&hand); Cd = 1; }
    if (h & 2) { hand.w = 0; if (hbOk == W) layerTake(&hand, hb, W, W * H / 3); hbOk = 0; if (hand.w) got = 3; }
    if (how == 1) { if (!wc || wcW != W || wcH != H || Ct != mainTex) return 0; if (top && done == W * 4096 + H) { again = 1; return 1; } for (y = 0; y < H; y++) memcpy(col + y * W, wc + (y + 1) * WS + 4, W * 4); Cd = 1; have = 1; if (top && hud.w == W && hud.h == H) layerPut(&hud); return 1; }
    if (have) return got; hudKeep = how == 3; WS = W + 8; wcW = 0;
    if (WS * (H + 2) > wcr) { free(wc); wcr = 0; if (posix_memalign((void**) &wc, 16, WS * (H + 2) * 4)) { wc = 0; return 0; } wcr = WS * (H + 2); }
    for (y = 0; y < H; y++) { u32 *o = wc + (y + 1) * WS + 4; memcpy(o, col + y * W, W * 4); o[-1] = o[0]; o[W] = o[W - 1]; }
    memcpy(wc, wc + WS, WS * 4); memcpy(wc + (H + 1) * WS, wc + H * WS, WS * 4); have = 1; wcW = W; wcH = H; if (how == 2 && hud.w == W && hud.h == H) { layerPut(&hud); Cd = 1; } return got;
}
/* _mm_stream: writes go to memory without reading the old contents first and without pushing everything else out of the small cache */
static __attribute__((noinline)) void smooth(const u32 *pic, char *to, int bpl, int w, int h, const u32 *world, int ws) {
    const __m128i gm = _mm_set1_epi32(0x0000ff00), bm = _mm_set1_epi32(0xff); int x, y, k;
#define SWAP(p) _mm_or_si128(_mm_and_si128(p, gm), _mm_or_si128(_mm_slli_epi32(_mm_and_si128(p, bm), 16), _mm_and_si128(_mm_srli_epi32(p, 16), bm)))
#define Q(a, b) _mm_avg_epu8(a, _mm_avg_epu8(a, b))
    for (y = 0; y < h; y++) {
        int r = h - 1 - y; const u32 *p = pic + r * w, *m = world + (r + 1) * ws + 4;
        for (k = 0; k < 2; k++) {
            const u32 *n = k ? m - ws : m + ws; __m128i *t = (__m128i*) (to + (y * 2 + k) * bpl);
            __m128i last = _mm_loadu_si128((__m128i*) (m - 4)); last = Q(last, _mm_loadu_si128((__m128i*) (n - 4)));
            __m128i a = _mm_load_si128((__m128i*) m); a = Q(a, _mm_load_si128((__m128i*) n));
            for (x = 0; x < w; x += 4, t += 2) {
                __m128i c = Q(_mm_load_si128((__m128i*) (m + x + 4)), _mm_load_si128((__m128i*) (n + x + 4)));
                __m128i L = _mm_or_si128(_mm_slli_si128(a, 4), _mm_srli_si128(last, 12)), R = _mm_or_si128(_mm_srli_si128(a, 4), _mm_slli_si128(c, 12));
                __m128i v = _mm_loadu_si128((__m128i*) (p + x)), eq = _mm_cmpeq_epi32(v, _mm_load_si128((__m128i*) (m + x)));
                __m128i l = _mm_or_si128(_mm_and_si128(eq, Q(a, L)), _mm_andnot_si128(eq, v)), q = _mm_or_si128(_mm_and_si128(eq, Q(a, R)), _mm_andnot_si128(eq, v));
                l = SWAP(l); q = SWAP(q); _mm_stream_si128(t, _mm_unpacklo_epi32(l, q)); _mm_stream_si128(t + 1, _mm_unpackhi_epi32(l, q)); last = a; a = c;
            }
        }
    }
}
/* the same without mixing: every pixel becomes four */
static void plain(const u32 *from, char *to, int bpl, int w, int h) {
    const __m128i g = _mm_set1_epi32(0x0000ff00), b = _mm_set1_epi32(0xff); int x, y;
    for (y = 0; y < h; y++) { const __m128i *s = (__m128i*) (from + (h - 1 - y) * w); char *o = to + y * 2 * bpl; __m128i *t = (__m128i*) o;
        for (x = 0; x < w; x += 4, t += 2) { __m128i p = _mm_loadu_si128(s++); p = _mm_or_si128(_mm_and_si128(p, g), _mm_or_si128(_mm_slli_epi32(_mm_and_si128(p, b), 16), _mm_and_si128(_mm_srli_epi32(p, 16), b))); _mm_storeu_si128(t, _mm_unpacklo_epi32(p, p)); _mm_storeu_si128(t + 1, _mm_unpackhi_epi32(p, p)); }
        memcpy(o + bpl, o, w * 8); }
}
/* the small FPS number in the corner: 3x5 dots per digit, one digit is 15 bits */
static volatile int fpsNow = -1;
/* one more finished picture. 1: there is a new number */
static int countOne(void) { static double t0; static int n; double t = clock_ms(); n++; if (!t0) t0 = t; if (t - t0 < 1000) return 0; fpsNow = (int) (n * 1000 / (t - t0) + 0.5); n = 0; t0 = t; return 1; }
static void counter(char *to, int bpl, int w, int h, int old) {
    static const u16 font[10] = { 0x7B6F, 0x2C97, 0x73E7, 0x73CF, 0x5BC9, 0x79CF, 0x79EF, 0x7249, 0x7BEF, 0x7BCF };
    static int off = -1, was = -1; const int fps = fpsNow; static u32 under[24][96]; int i, x, y, k = 3, d[7], c = 0;
    if (off < 0) { const char *e = getenv("FPS"); off = e && *e == '0'; } if (off || w < 104 || h < 30) return;
    if (old && fps == was) return; was = fps;   /* the same picture and the same number: it is already there */
    for (y = 0; y < 24; y++) { u32 *o = (u32*) (to + (y + 3) * bpl) + 3; if (old) memcpy(o, under[y], 93 * 4); else memcpy(under[y], o, 93 * 4); } if (fps < 0) return;
    i = fps > 9999999 ? 9999999 : fps; do { d[c++] = i % 10; i /= 10; } while (i);
    for (y = 3; y < 3 + 7 * k; y++) { u32 *o = (u32*) (to + y * bpl); for (x = 3; x < 3 + (c * 4 + 1) * k; x++) o[x] = (o[x] >> 2) & 0x3F3F3F; }
    for (i = 0; i < c; i++) for (y = 0; y < 5 * k; y++) { u32 *o = (u32*) (to + (y + 3 + k) * bpl) + 3 + k + i * 4 * k; for (x = 0; x < 3 * k; x++) if (font[d[c - 1 - i]] >> (14 - (y / k * 3 + x / k)) & 1) o[x] = fps >= 20 ? 0x55FF55 : fps >= 10 ? 0xFFFF55 : 0xFF5555; }
}
#ifdef _WIN32
static int submit(const u32 *pic, int w, int h, int soft, HWND wi) {
    static int ready; if (!ready) { InitializeCriticalSection(&lock); InitializeConditionVariable(&wake); HANDLE t = CreateThread(0, 0, shower, 0, 0, 0); if (!t) return 0; CloseHandle(t); ready = 1; }
    Job *j = jobs + making; int n = (w + 8) * (h + 2); if (n > j->cap) { free(j->pic); free(j->world); j->pic = malloc(n * 4); j->world = malloc(n * 4); j->cap = j->pic && j->world ? n : 0; if (!j->cap) return 0; }
    memcpy(j->pic, pic, w * h * 4); if (soft) memcpy(j->world, wc, WS * (h + 2) * 4); j->w = w; j->h = h; j->soft = soft; j->ws = WS; j->win = wi;
    EnterCriticalSection(&lock); int k = making; making = waiting; waiting = k; full = 1; LeaveCriticalSection(&lock); WakeConditionVariable(&wake); return 1;
}
static DWORD WINAPI shower(void *x) {
    HDC mem = 0, d = 0; HBITMAP map = 0; char *data = 0; int iw = 0, ih = 0, n = 0; HWND w = 0; double t0 = clock_ms();
    for (;;) { int isNew; EnterCriticalSection(&lock); while (!full && !(renum && iw)) SleepConditionVariableCS(&wake, &lock, INFINITE); isNew = full; if (full) { int k = showing; showing = waiting; waiting = k; full = 0; } renum = 0; LeaveCriticalSection(&lock);
        Job *j = jobs + showing;
        if (isNew) { if (j->win != w) { w = j->win; d = GetDC(w); iw = 0; }
            if (iw != j->w * 2 || ih != j->h * 2) { BITMAPINFO bi; memset(&bi, 0, sizeof bi); iw = j->w * 2; ih = j->h * 2; bi.bmiHeader.biSize = sizeof bi.bmiHeader; bi.bmiHeader.biWidth = iw; bi.bmiHeader.biHeight = -ih; bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32;
                if (mem) DeleteDC(mem); if (map) DeleteObject(map); map = CreateDIBSection(d, &bi, DIB_RGB_COLORS, (void**) &data, 0, 0); mem = CreateCompatibleDC(d); if (!map || !mem || !data) { iw = 0; fprintf(stderr, "[mehfast] cannot draw straight to the window\n"); continue; } SelectObject(mem, map);
                RECT r; if (GetClientRect(w, &r)) FillRect(d, &r, (HBRUSH) GetStockObject(BLACK_BRUSH)); }
            if (j->soft) smooth(j->pic, data, iw * 4, j->w, j->h, j->world, j->ws); else plain(j->pic, data, iw * 4, j->w, j->h); _mm_sfence(); }
        counter(data, iw * 4, iw, ih, !isNew); BitBlt(d, 0, 0, iw, ih, mem, 0, 0, SRCCOPY); GdiFlush(); n++;
        double t = clock_ms(); if (t - t0 >= 10000) { fprintf(stderr, "[mehfast] sent to Windows: %.0f a second\n", n * 1000 / (t - t0)); n = 0; t0 = t; }
    } return 0;
}
#endif
JNIEXPORT jint JNICALL Java_meh_Fast_show(JNIEnv *env, jclass cls, jint tex, jint w, jint h) { TIMER(3) tprint(); 
    int j, x, y; if (dead || !start() || w & 3) return 0;
#ifdef _WIN32
    static HDC (WINAPI *cur)(void); if (!cur) { cur = (HDC (WINAPI*)(void)) GetProcAddress(GetModuleHandleA("opengl32.dll"), "wglGetCurrentDC"); if (!cur) { dead = 1; return 0; } }
    HDC d = cur(); HWND wi = d ? WindowFromDC(d) : 0; if (!wi) return 0; if (wi != win) { win = wi; done = 0; }
#else
    static int xo; if (!xo) { xo = 1; void *a = dlopen("libX11.so.6", RTLD_NOW), *b = dlopen("libXext.so.6", RTLD_NOW), *g = dlopen("libGL.so.1", RTLD_NOW);
#define LX(r,n,args) if (!(p_##n = (r(*)args) dlsym(a, #n)) && !(p_##n = (r(*)args) dlsym(b, #n)) && !(p_##n = (r(*)args) dlsym(g, #n))) { dead = 1; fprintf(stderr, "[mehfast] no " #n "\n"); return 0; }
        if (!a || !b || !g) { dead = 1; return 0; } XN(LX) }
    Display *d = p_glXGetCurrentDisplay(); Window wi = p_glXGetCurrentDrawable(); if (!d || !wi) return 0;
    if ((d != dpy || wi != win || iw != w * 2 || ih != h * 2) && !window(d, wi, w * 2, h * 2)) { dead = 1; fprintf(stderr, "[mehfast] cannot draw straight to the window\n"); return 0; }
#endif
    if (again && (!done || tex != Ct || w != W || h != H)) late();
    int fresh = countOne(); (void) fresh;
    if (again) { again = 0; have = 0; hudKeep = 0;   /* the last picture once more */
#ifdef _WIN32
        if (fresh) renumber(); return 1; }
#else
        turn = !turn; counter(img->data, img->bytes_per_line, w * 2, h * 2, 1); p_XSync(d, False); p_XShmPutImage(d, wi, gc, img, 0, 0, 0, 0, w * 2, h * 2, False); p_XFlush(d); turn = !turn; return 1; }
#endif
    done = 0;
    static u32 *pic; static int pr; if (w * h > pr) { free(pic); if (posix_memalign((void**) &pic, 16, w * h * 4)) return 0; pr = w * h; }
    int pk = I1(GL_PIXEL_PACK_BUFFER_BINDING), rl = I1(GL_PACK_ROW_LENGTH); if (pk) p_glBindBuffer(GL_PIXEL_PACK_BUFFER, 0); if (rl) p_glPixelStorei(GL_PACK_ROW_LENGTH, 0);
    const u32 *from = pic; if (Cv && tex == Ct && w == W && h == H) from = col; else p_glGetTextureImage(tex, 0, GL_RGBA, GL_UNSIGNED_BYTE, w * h * 4, pic); if (pk) p_glBindBuffer(GL_PIXEL_PACK_BUFFER, pk); if (rl) p_glPixelStorei(GL_PACK_ROW_LENGTH, rl);
    int soft = have && from == col, kept = 0; have = 0; if (soft && hudKeep) { layerTake(&hud, wc + WS + 4, WS, W * H); kept = hud.w ? 2 : 0; } hudKeep = 0;
#ifdef _WIN32
    if (!submit(from, w, h, soft, wi)) { dead = 1; return 0; } if (soft) done = w * 4096 + h; return 1 | kept;
#else
    if (soft) smooth(from, img->data, img->bytes_per_line, w, h, wc, WS);
    else plain(from, img->data, img->bytes_per_line, w, h);
    counter(img->data, img->bytes_per_line, w * 2, h * 2, 0); if (soft) done = w * 4096 + h;
    _mm_sfence(); p_XSync(d, False); p_XShmPutImage(d, wi, gc, img, 0, 0, 0, 0, w * 2, h * 2, False); p_XFlush(d); turn = !turn; return 1 | kept;
#endif
}
/* Nothing has changed: count the last picture once more without asking the game to draw at all. On Linux it is sent again, on Windows it is already
 * there (see shower) and only a new number has to be. 0: not possible, draw normally */
JNIEXPORT jint JNICALL Java_meh_Fast_same(JNIEnv *env, jclass cls) {
    if (dead || !done || !win) return 0;
#ifdef _WIN32
    if (countOne()) renumber();
#else
    if (!dpy || !img) return 0; countOne(); turn = !turn; counter(img->data, img->bytes_per_line, iw, ih, 1); p_XSync(dpy, False); p_XShmPutImage(dpy, win, gc, img, 0, 0, 0, 0, iw, ih, False); p_XFlush(dpy); turn = !turn;
#endif
    return 1;
}
