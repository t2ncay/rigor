/*
 * Header-only intake test: define RIGOR_IMPLEMENTATION and include rigor.h.
 * This translation unit contains the entire library, so it does not rely on
 * librigor. It also proves the build needs no Vulkan SDK headers and no
 * -lvulkan link flag (the loader is opened at runtime).
 */
#define RIGOR_IMPLEMENTATION
#include "rigor.h"

#include <stdio.h>
#include <string.h>

int main(void) {
  RigorContext *ctx = NULL;
  if (rigor_init(RIGOR_FLAG_FAST, &ctx) != RIGOR_OK) {
    printf("amalgam: SKIP (no usable Vulkan device)\n");
    return 0;
  }

  RigorArena *arena = NULL;
  if (rigor_arena_create_growable(ctx, 64 * 1024, &arena) != RIGOR_OK) {
    printf("amalgam: FAIL (arena_create_growable)\n");
    rigor_shutdown(ctx);
    return 1;
  }

  const uint32_t n = 1024;
  float *a = rigor_arena_alloc(arena, n * sizeof(float), 64);
  float *b = rigor_arena_alloc(arena, n * sizeof(float), 64);
  float *c = rigor_arena_alloc(arena, n * sizeof(float), 64);
  float ref[1024];

  for (uint32_t i = 0; i < n; i++) {
    a[i] = (float)i * 0.5f + 1.0f;
    b[i] = (float)(n - i) * 0.25f - 2.0f;
    ref[i] = a[i] + b[i];
  }

  RigorStatus st = rigor_vec_add_f32(ctx, arena, a, b, c, n);
  int ok = (st == RIGOR_OK) && (memcmp(c, ref, sizeof(ref)) == 0);

  printf("amalgam   : %s (device=%s, used=%zu bytes)\n", ok ? "PASS" : "FAIL",
         rigor_device_name(ctx), rigor_arena_used(arena));

  rigor_arena_destroy(arena);
  rigor_shutdown(ctx);
  return ok ? 0 : 1;
}
