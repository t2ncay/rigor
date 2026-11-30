#include "rigor.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void cpu_matmul_f32(const float *a, const float *b, float *c, uint32_t M,
                           uint32_t N, uint32_t K) {
  for (uint32_t r = 0; r < M; r++) {
    for (uint32_t col = 0; col < N; col++) {
      float acc = 0.0f;
      for (uint32_t k = 0; k < K; k++) {
        acc += a[r * K + k] * b[k * N + col];
      }
      c[r * N + col] = acc;
    }
  }
}

int main(void) {
  RigorContext *ctx = NULL;
  RigorStatus st = rigor_init(RIGOR_FLAG_NONE, &ctx);
  if (st != RIGOR_OK) {
    printf("rigor_init failed: %d\n", st);
    return 1;
  }

  printf("Device      : %s\n", rigor_device_name(ctx));

  /* Allocate 4 MB static arena */
  RigorArena *arena = NULL;
  rigor_arena_create(ctx, 4 * 1024 * 1024, &arena);

  /* 1. Test vec_add_f32 */
  const uint32_t N = 4096;
  float *va = rigor_arena_alloc(arena, N * sizeof(float), 256);
  float *vb = rigor_arena_alloc(arena, N * sizeof(float), 256);
  float *vc_gpu = rigor_arena_alloc(arena, N * sizeof(float), 256);
  float vc_cpu[4096];

  for (uint32_t i = 0; i < N; i++) {
    va[i] = (float)i * 0.1337f + 1.0f;
    vb[i] = (float)(N - i) * 0.4242f - 0.5f;
    vc_cpu[i] = va[i] + vb[i];
  }

  rigor_vec_add_f32(ctx, arena, va, vb, vc_gpu, N);
  printf("vec_add_f32 : %s\n", memcmp(vc_gpu, vc_cpu, sizeof(vc_cpu)) == 0
                                   ? "BIT-EXACT MATCH"
                                   : "MISMATCH");

  /* 2. Test tiled matmul_f32 (128x128) */
  rigor_arena_reset(arena);
  const uint32_t M = 128, MAT_N = 128, K = 128;
  float *ma = rigor_arena_alloc(arena, M * K * sizeof(float), 256);
  float *mb = rigor_arena_alloc(arena, K * MAT_N * sizeof(float), 256);
  float *mc_gpu = rigor_arena_alloc(arena, M * MAT_N * sizeof(float), 256);
  float *mc_cpu = malloc(M * MAT_N * sizeof(float));

  for (uint32_t i = 0; i < M * K; i++)
    ma[i] = ((float)(i % 31) - 15.0f) * 0.03125f;
  for (uint32_t i = 0; i < K * MAT_N; i++)
    mb[i] = ((float)(i % 29) - 14.0f) * 0.0625f;

  rigor_matmul_f32(ctx, arena, ma, mb, mc_gpu, M, MAT_N, K);
  cpu_matmul_f32(ma, mb, mc_cpu, M, MAT_N, K);

  printf("matmul_f32  : %s\n",
         memcmp(mc_gpu, mc_cpu, M * MAT_N * sizeof(float)) == 0
             ? "BIT-EXACT MATCH"
             : "MISMATCH");

  free(mc_cpu);
  rigor_arena_destroy(arena);
  rigor_shutdown(ctx);
  return 0;
}
