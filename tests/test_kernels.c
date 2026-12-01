/*
 * M1 kernel coverage: elementwise family, sequential reduction, copy_slice.
 * Uses the fast variant (normal-valued inputs) and compares against CPU loops.
 */
#include "rigor.h"

#include <stdio.h>
#include <string.h>

static int failures = 0;

static void check(const char *name, int ok) {
  printf("  %-14s %s\n", name, ok ? "PASS" : "FAIL");
  if (!ok)
    failures++;
}

int main(void) {
  RigorContext *ctx = NULL;
  if (rigor_init(RIGOR_FLAG_FAST, &ctx) != RIGOR_OK) {
    printf("kernels: SKIP (no usable Vulkan device)\n");
    return 0;
  }
  printf("kernels on %s\n", rigor_device_name(ctx));

  RigorArena *arena = NULL;
  rigor_arena_create_growable(ctx, 256 * 1024, &arena);

  const uint32_t n = 256;
  float *a = rigor_arena_alloc(arena, n * sizeof(float), 64);
  float *b = rigor_arena_alloc(arena, n * sizeof(float), 64);
  float *c = rigor_arena_alloc(arena, n * sizeof(float), 64);
  float ref[256];

  for (uint32_t i = 0; i < n; i++) {
    a[i] = (float)((int)(i % 11) - 5) * 0.5f;
    b[i] = (float)((int)(i % 7) - 3) * 0.25f;
    ref[i] = 0.0f;
  }

  /* add */
  for (uint32_t i = 0; i < n; i++)
    ref[i] = a[i] + b[i];
  check("add", rigor_elementwise_f32(ctx, arena, RIGOR_EW_ADD, a, b, c, 0.0f,
                                     n) == RIGOR_OK &&
                   memcmp(c, ref, sizeof(ref)) == 0);

  /* sub */
  for (uint32_t i = 0; i < n; i++)
    ref[i] = a[i] - b[i];
  check("sub", rigor_elementwise_f32(ctx, arena, RIGOR_EW_SUB, a, b, c, 0.0f,
                                     n) == RIGOR_OK &&
                   memcmp(c, ref, sizeof(ref)) == 0);

  /* mul */
  for (uint32_t i = 0; i < n; i++)
    ref[i] = a[i] * b[i];
  check("mul", rigor_elementwise_f32(ctx, arena, RIGOR_EW_MUL, a, b, c, 0.0f,
                                     n) == RIGOR_OK &&
                   memcmp(c, ref, sizeof(ref)) == 0);

  /* scale */
  const float s = 1.5f;
  for (uint32_t i = 0; i < n; i++)
    ref[i] = a[i] * s;
  check("scale", rigor_elementwise_f32(ctx, arena, RIGOR_EW_SCALE, a, a, c, s,
                                       n) == RIGOR_OK &&
                     memcmp(c, ref, sizeof(ref)) == 0);

  /* relu */
  for (uint32_t i = 0; i < n; i++)
    ref[i] = a[i] > 0.0f ? a[i] : 0.0f;
  check("relu", rigor_elementwise_f32(ctx, arena, RIGOR_EW_RELU, a, a, c, 0.0f,
                                      n) == RIGOR_OK &&
                    memcmp(c, ref, sizeof(ref)) == 0);

  /* fill */
  const float fv = 7.25f;
  for (uint32_t i = 0; i < n; i++)
    ref[i] = fv;
  check("fill", rigor_elementwise_f32(ctx, arena, RIGOR_EW_FILL, c, c, c, fv,
                                      n) == RIGOR_OK &&
                    memcmp(c, ref, sizeof(ref)) == 0);

  /* reduce_sum (CPU sequential order) */
  float *sum = rigor_arena_alloc(arena, sizeof(float), 16);
  float cpu_sum = 0.0f;
  for (uint32_t i = 0; i < n; i++)
    cpu_sum += a[i];
  check("reduce_sum", rigor_reduce_sum_f32(ctx, arena, a, sum, n) == RIGOR_OK &&
                          memcmp(sum, &cpu_sum, sizeof(float)) == 0);

  /* copy_slice */
  const uint32_t off = 7, cnt = 100;
  float *dst = rigor_arena_alloc(arena, cnt * sizeof(float), 64);
  check("copy_slice", rigor_copy_slice_f32(ctx, arena, dst, a, off, cnt) ==
                              RIGOR_OK &&
                          memcmp(dst, a + off, cnt * sizeof(float)) == 0);

  rigor_arena_destroy(arena);
  rigor_shutdown(ctx);

  printf("kernels: %s\n", failures == 0 ? "ALL PASS" : "FAILURES");
  return failures == 0 ? 0 : 1;
}
