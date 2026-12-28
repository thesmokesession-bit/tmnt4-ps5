#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <stdbool.h>
#include "snes.h"
#include "wideplay.h"

static uint8_t* read_file(const char* path, int* outLen) {
  FILE* f = fopen(path, "rb");
  if(!f) return NULL;
  fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
  uint8_t* b = malloc((size_t)n);
  if(!b) { fclose(f); return NULL; }
  if(fread(b, 1, (size_t)n, f) != (size_t)n) { free(b); fclose(f); return NULL; }
  fclose(f); *outLen = (int)n; return b;
}

static void set_cpu_gate(Snes* s, uint16_t objX, int cam) {
  Cpu* c = s->cpu;
  /* Synthetic object base 0x1000: $08,X = $1008. */
  s->ram[0x1008] = (uint8_t)(objX & 0xFF);
  s->ram[0x1009] = (uint8_t)(objX >> 8);
  s->ram[0x17A4] = (uint8_t)(cam & 0xFF);
  s->ram[0x17A5] = (uint8_t)((cam >> 8) & 0xFF);
  s->ram[0x00] = 0x34; s->ram[0x01] = 0x12; /* sentinel for DP scratch */
  c->pc = 0x8893; c->k = 2; c->db = 0; c->dp = 0;
  c->x = 0x1000; c->y = 0; c->a = 0; c->sp = 0x1FFF;
  c->c = c->z = c->v = c->n = c->i = c->d = false;
  c->xf = false; c->mf = false; c->e = false;
  c->waiting = c->stopped = c->irqWanted = c->nmiWanted = c->intWanted = c->resetWanted = false;
}

/* Returns 1=accepted, 0=rejected, -1=unexpected terminal state. */
static int run_gate(Snes* s, uint16_t objX, int cam, unsigned* stepsOut, int* zeroOK, int* stackOK) {
  set_cpu_gate(s, objX, cam);
  Cpu* c = s->cpu;
  unsigned steps = 0;
  while(steps < 200 && !(c->k == 2 && (c->pc == 0x889A || c->pc == 0x88F0))) {
    cpu_runOpcode(c); steps++;
  }
  *stepsOut = steps;
  *zeroOK = (s->ram[0x00] == 0x34 && s->ram[0x01] == 0x12);
  *stackOK = (c->sp == 0x1FFF);
  if(c->k == 2 && c->pc == 0x889A) return 1;
  if(c->k == 2 && c->pc == 0x88F0) return 0;
  return -1;
}

static int g_fail = 0;
static void check(Snes* s, const char* tag, uint16_t x, int cam, int expect) {
  unsigned steps = 0; int zeroOK = 0, stackOK = 0;
  int got = run_gate(s, x, cam, &steps, &zeroOK, &stackOK);
  if(got != expect || !zeroOK || !stackOK) {
    printf("FAIL %-22s X=%d cam=%d expected=%s got=%d steps=%u dp00=%s sp=%s\n",
           tag, (int16_t)x, cam, expect ? "accept" : "reject", got, steps, zeroOK ? "ok" : "CLOBBERED", stackOK ? "ok" : "CLOBBERED");
    g_fail++;
  } else {
    printf("ok   %-22s X=%d cam=%d -> %s\n", tag, (int16_t)x, cam, got ? "accept" : "reject");
  }
}

int main(int argc, char** argv) {
  if(argc != 2) { fprintf(stderr, "usage: %s <usa.sfc>\n", argv[0]); return 2; }
  int len = 0; uint8_t* raw = read_file(argv[1], &len);
  if(!raw) { fprintf(stderr, "read failed\n"); return 2; }
  if(len != 0x100000) { fprintf(stderr, "unexpected ROM size %d\n", len); return 2; }

  Snes* s = snes_init();
  if(!snes_loadRom(s, raw, len)) { fprintf(stderr, "load raw failed\n"); return 2; }

  printf("== original gate (expected normal range 0..255 only) ==\n");
  int origX[] = {-100,-1,0,1,42,255,256,257,297,298,327,400};
  for(size_t i=0;i<sizeof(origX)/sizeof(origX[0]);i++) {
    int expect = (origX[i] >= 0 && origX[i] < 256);
    check(s, "original", (uint16_t)origX[i], 0, expect);
  }
  snes_free(s);

  for(int N = 42; N <= 71; N += 29) {
    uint8_t* rom = malloc((size_t)len);
    memcpy(rom, raw, (size_t)len);
    if(!tmnt_wideplay_apply(rom, len, N)) { fprintf(stderr, "wideplay apply N=%d failed\n", N); return 2; }
    s = snes_init();
    if(!snes_loadRom(s, rom, len)) { fprintf(stderr, "load patched N=%d failed\n", N); return 2; }
    int max = 256 + N;
    int cams[] = {0, 10, N, 1000};
    printf("== patched gate N=%d (max exclusive %d) ==\n", N, max);
    for(size_t ci=0;ci<sizeof(cams)/sizeof(cams[0]);ci++) {
      int cam = cams[ci];
      int lo = cam < N ? -cam : -N;
      int vals[] = {lo-1, lo, lo+1, -1, 0, 1, 255, 256, max-1, max, max+1};
      char tag[64];
      for(size_t vi=0;vi<sizeof(vals)/sizeof(vals[0]);vi++) {
        int x = vals[vi];
        int expect = (x >= lo && x < max);
        snprintf(tag, sizeof tag, "N%d cam%d", N, cam);
        check(s, tag, (uint16_t)x, cam, expect);
      }
    }
    snes_free(s);
    free(rom);
  }
  free(raw);
  printf("RESULT: %s (%d failures)\n", g_fail ? "FAIL" : "PASS", g_fail);
  return g_fail ? 1 : 0;
}
