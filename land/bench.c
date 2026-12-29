/* SPDX-License-Identifier: MIT */
#include "land.c"
int main(int ac, char **av) { int k, r, n = ac > 1 ? atoi(av[1]) : 300; double sum = 0; _mm_setcsr(_mm_getcsr() | 0x8000);
 for (k = 0; k < 2; k++) { char nm[32]; sprintf(nm, "/tmp/sceneB%d", k); FILE *f = fopen(nm, "rb"); int hd[12]; if (!f) return 1; fread(hd, 4, 12, f); static Tex tt; W = hd[0]; H = hd[1]; tt.w = hd[2]; tt.h = hd[3]; tt.shift = hd[4]; int count = hd[5], stride = hd[6], ls = hd[7], cb = hd[9];
  fread(M, 4, 16, f); fread(cam, 4, 3, f); fread(camB, 4, 3, f); fread(fogC, 4, 4, f); fread(fogP, 4, 6, f); fread(lightmap, 1, 1024, f); tt.px = malloc(tt.w * tt.h * 4); fread(tt.px, 4, tt.w * tt.h, f); T = &tt; if (shp) dropAll(); bx0 = by0 = 0; bx1 = W; by1 = H; thr = 127; paint = hd[8] ? fHoles : fSolid;
  u32 *c0; float *d0; posix_memalign((void**) &c0, 16, W*H*4); posix_memalign((void**) &d0, 16, W*H*4); posix_memalign((void**) &col, 16, W*H*4); posix_memalign((void**) &dep, 16, W*H*4); fread(c0, 4, W*H, f); fread(d0, 4, W*H, f);
  u8 *cmd = malloc(cb); fread(cmd, 1, cb, f); struct in *ins = malloc(count * 24); fread(ins, 24, count, f); u8 *land; posix_memalign((void**) &land, 128, ls); fread(land, 1, ls, f); fclose(f); long faces = 0; for (r = 0; r < count; r++) faces += ((u32*) (cmd + r * stride))[0] / 6;
#ifdef PREP
  PREP
#endif
  double best = 1e9; for (r = 0; r < n; r++) { memcpy(col, c0, W*H*4); memcpy(dep, d0, W*H*4); struct timespec a, b; clock_gettime(CLOCK_MONOTONIC, &a); if (getenv("OLD")) scene(land, ls, cmd, ins, count, stride, 0, 0); else quickScene(land, ls, 1, cmd, ins, count, stride, hd[8]); clock_gettime(CLOCK_MONOTONIC, &b); double t = (b.tv_sec - a.tv_sec) * 1e3 + (b.tv_nsec - a.tv_nsec) / 1e6; if (t < best) best = t; }
  u32 h = 0; for (r = 0; r < W*H; r++) h = h * 31 + col[r]; printf("scene %d holes %d sections %d faces %ld: %.3f ms  hash %08x\n", k, hd[8], count, faces, best, h); sum += best;
  sprintf(nm, "/tmp/b%d.ppm", k); f = fopen(nm, "wb"); fprintf(f, "P6 %d %d 255\n", W, H); for (r = H - 1; r >= 0; r--) { int x; for (x = 0; x < W; x++) fwrite(col + r*W + x, 1, 3, f); } fclose(f); }
 printf("total %.3f ms\n", sum); return 0; }
