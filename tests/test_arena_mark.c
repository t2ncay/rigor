/*
 * Growable multi-slab arena + frame marks + cross-slab dispatch.
 *
 * A tiny slab size forces A, B and C onto separate VkBuffers, exercising the
 * per-operand pointer resolver. Then a mark/rewind must restore the arena to
 * the exact byte watermark.
 */
#include "rigor.h"

#include <stdio.h>
#include <string.h>

int main(void) {
  RigorContext *ctx = NULL;
  if (rigor_init(RIGOR_FLAG_FAST, &ctx) != RIGOR_OK) {
    printf("arena_mark: SKIP (no usable Vulkan device)\n");
    return 0;
  }

  const size_t slab = 4096;
  RigorArena *arena = NULL;
  if (rigor_arena_create_growable(ctx, slab, &arena) != RIGOR_OK) {
    printf("arena_mark: FAIL (create_growable)\n");
    rigor_shutdown(ctx);
    return 1;
  }

  const uint32_t n = 1024; /* exactly one 4096-byte slab per array */
  float *a = rigor_arena_alloc(arena, n * sizeof(float), 256);
  float *b = rigor_arena_alloc(arena, n * sizeof(float), 256);
  float *c = rigor_arena_alloc(arena, n * sizeof(float), 256);
  if (!a || !b || !c) {
    printf("arena_mark: FAIL (growable alloc returned NULL)\n");
    rigor_arena_destroy(arena);
    rigor_shutdown(ctx);
    return 1;
  }

  float ref[1024];
  for (uint32_t i = 0; i < n; i++) {
    a[i] = (float)i;
    b[i] = (float)(2 * i);
    ref[i] = a[i] + b[i];
  }

  RigorStatus st = rigor_vec_add_f32(ctx, arena, a, b, c, n);
  int cross_slab_ok = (st == RIGOR_OK) && (memcmp(c, ref, sizeof(ref)) == 0);

  size_t mark = rigor_arena_mark(arena);
  float *extra = rigor_arena_alloc(arena, slab, 256);
  size_t used_after = rigor_arena_used(arena);
  rigor_arena_rewind(arena, mark);
  size_t used_rewound = rigor_arena_used(arena);

  int mark_ok = (extra != NULL) && (used_after > mark) &&
                (used_rewound == mark);

  /* Fixed arena must refuse to grow. */
  RigorArena *fixed = NULL;
  int fixed_ok = 0;
  if (rigor_arena_create(ctx, 1024, &fixed) == RIGOR_OK) {
    void *overflow = rigor_arena_alloc(fixed, 4096, 16);
    fixed_ok = (overflow == NULL);
    rigor_arena_destroy(fixed);
  }

  int ok = cross_slab_ok && mark_ok && fixed_ok;
  printf("arena_mark: %s (cross_slab=%d mark=%d fixed_cap=%d)\n",
         ok ? "PASS" : "FAIL", cross_slab_ok, mark_ok, fixed_ok);

  rigor_arena_destroy(arena);
  rigor_shutdown(ctx);
  return ok ? 0 : 1;
}
