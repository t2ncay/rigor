#include "rigor.h"
#include <float.h>
#include <math.h>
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
  RigorStatus st = rigor_init(RIGOR_FLAG_REQUIRE_STRICT_IEEE, &ctx);
  if (st == RIGOR_ERR_NO_STRICT_IEEE) {
    printf("SKIP: no device exposes strict IEEE-754 float controls\n");
    return 0;
  }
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

  /* 1b. Denormals must be preserved, not flushed to zero */
  {
    const uint32_t E = 256;
    float *da = rigor_arena_alloc(arena, E * sizeof(float), 256);
    float *db = rigor_arena_alloc(arena, E * sizeof(float), 256);
    float *dc_gpu = rigor_arena_alloc(arena, E * sizeof(float), 256);
    float dc_cpu[256];
    for (uint32_t i = 0; i < E; i++) {
      da[i] = FLT_MIN * 0.5f;  /* subnormal */
      db[i] = FLT_MIN * 0.25f; /* subnormal */
      dc_cpu[i] = da[i] + db[i];
    }
    rigor_vec_add_f32(ctx, arena, da, db, dc_gpu, E);
    printf("denormals   : %s\n", memcmp(dc_gpu, dc_cpu, sizeof(dc_cpu)) == 0
                                     ? "BIT-EXACT MATCH"
                                     : "MISMATCH");
  }

  /* 1c. Round-to-nearest-even tie: 1.0 + 1.5*2^-23 differs from round-toward-zero */
  {
    const uint32_t E = 256;
    float *ta = rigor_arena_alloc(arena, E * sizeof(float), 256);
    float *tb = rigor_arena_alloc(arena, E * sizeof(float), 256);
    float *tc_gpu = rigor_arena_alloc(arena, E * sizeof(float), 256);
    float tc_cpu[256];
    for (uint32_t i = 0; i < E; i++) {
      ta[i] = 1.0f;
      tb[i] = 0x1.8p-23f; /* exactly 1.5 ULP above 1.0 -> RTE tie */
      tc_cpu[i] = ta[i] + tb[i];
    }
    rigor_vec_add_f32(ctx, arena, ta, tb, tc_gpu, E);
    printf("rte_tie     : %s\n", memcmp(tc_gpu, tc_cpu, sizeof(tc_cpu)) == 0
                                     ? "BIT-EXACT MATCH"
                                     : "MISMATCH");
  }

  /* 1d. Signed zero: (-0.0) + (+0.0) == (+0.0) */
  {
    const uint32_t E = 256;
    float *za = rigor_arena_alloc(arena, E * sizeof(float), 256);
    float *zb = rigor_arena_alloc(arena, E * sizeof(float), 256);
    float *zc_gpu = rigor_arena_alloc(arena, E * sizeof(float), 256);
    float zc_cpu[256];
    for (uint32_t i = 0; i < E; i++) {
      za[i] = -0.0f;
      zb[i] = 0.0f;
      zc_cpu[i] = za[i] + zb[i];
    }
    rigor_vec_add_f32(ctx, arena, za, zb, zc_gpu, E);
    printf("signed_zero : %s\n", memcmp(zc_gpu, zc_cpu, sizeof(zc_cpu)) == 0
                                     ? "BIT-EXACT MATCH"
                                     : "MISMATCH");
  }

  /* 1e. Infinities and NaN must survive the operation */
  {
    float *ia = rigor_arena_alloc(arena, 3 * sizeof(float), 256);
    float *ib = rigor_arena_alloc(arena, 3 * sizeof(float), 256);
    float *ic_gpu = rigor_arena_alloc(arena, 3 * sizeof(float), 256);
    ia[0] = INFINITY;
    ib[0] = 0.0f;
    ia[1] = -INFINITY;
    ib[1] = 0.0f;
    ia[2] = NAN;
    ib[2] = 1.0f;
    rigor_vec_add_f32(ctx, arena, ia, ib, ic_gpu, 3);
    int ok = isinf(ic_gpu[0]) && ic_gpu[0] > 0.0f && isinf(ic_gpu[1]) &&
             ic_gpu[1] < 0.0f && isnan(ic_gpu[2]);
    printf("inf_nan     : %s\n", ok ? "PRESERVED" : "MISMATCH");
  }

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

  /* 3. Fast mode: no IEEE constraints (FLTZ + FMA permitted), NOT bit-exact */
  {
    RigorContext *fast_ctx = NULL;
    if (rigor_init(RIGOR_FLAG_FAST, &fast_ctx) == RIGOR_OK) {
      printf("fast_mode   : ENABLED on %s (is_fast=%d, strict=%d)\n",
             rigor_device_name(fast_ctx), rigor_is_fast(fast_ctx) ? 1 : 0,
             rigor_has_strict_ieee(fast_ctx) ? 1 : 0);
      RigorArena *fast_arena = NULL;
      rigor_arena_create(fast_ctx, 1024 * 1024, &fast_arena);
      const uint32_t FN = 1024;
      float *fa = rigor_arena_alloc(fast_arena, FN * sizeof(float), 256);
      float *fb = rigor_arena_alloc(fast_arena, FN * sizeof(float), 256);
      float *fc = rigor_arena_alloc(fast_arena, FN * sizeof(float), 256);
      float fref[1024];
      for (uint32_t i = 0; i < FN; i++) {
        fa[i] = (float)i * 0.5f + 1.0f;
        fb[i] = (float)(FN - i) * 0.25f - 2.0f;
        fref[i] = fa[i] + fb[i];
      }
      rigor_vec_add_f32(fast_ctx, fast_arena, fa, fb, fc, FN);
      printf("fast_vec_add: %s\n",
             memcmp(fc, fref, sizeof(fref)) == 0 ? "MATCH" : "MISMATCH");
      rigor_arena_destroy(fast_arena);
      rigor_shutdown(fast_ctx);
    } else {
      printf("fast_mode   : UNAVAILABLE\n");
    }
  }

  /* 4. FAST and REQUIRE_STRICT_IEEE are mutually exclusive */
  {
    RigorContext *bad = NULL;
    RigorStatus rst =
        rigor_init(RIGOR_FLAG_FAST | RIGOR_FLAG_REQUIRE_STRICT_IEEE, &bad);
    printf("fast+strict : %s\n",
           rst == RIGOR_ERR_INVALID_FLAGS ? "REJECTED" : "UNEXPECTED");
  }

  return 0;
}
