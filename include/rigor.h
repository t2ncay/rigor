#ifndef RIGOR_H
#define RIGOR_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
  RIGOR_OK = 0,
  RIGOR_ERR_NO_VULKAN = -1,
  RIGOR_ERR_NO_COMPUTE_QUEUE = -2,
  RIGOR_ERR_NO_STRICT_IEEE = -3,
  RIGOR_ERR_OOM = -4,
  RIGOR_ERR_PIPELINE = -5,
  RIGOR_ERR_SUBMIT = -6,
  RIGOR_ERR_INVALID_FLAGS = -7,
  RIGOR_ERR_INVALID_ARG = -8
} RigorStatus;

typedef enum {
  RIGOR_FLAG_NONE = 0,
  /* Pick only devices that guarantee RTE + denorm-preserve + signed-zero/NaN
   * preserve; kernels are bit-exact against the CPU. */
  RIGOR_FLAG_REQUIRE_STRICT_IEEE = 1 << 0,
  /* Use kernels with no IEEE constraints: the driver may flush denormals to
   * zero and contract multiply-adds (FMA). Faster, but NOT bit-exact.
   * Mutually exclusive with RIGOR_FLAG_REQUIRE_STRICT_IEEE. */
  RIGOR_FLAG_FAST = 1 << 1
} RigorFlags;

typedef struct RigorContext RigorContext;
typedef struct RigorArena RigorArena;

/* Context lifecycle & hardware determinism capabilities */
RigorStatus rigor_init(RigorFlags flags, RigorContext **out_ctx);
void rigor_shutdown(RigorContext *ctx);
const char *rigor_device_name(const RigorContext *ctx);
bool rigor_has_strict_ieee(const RigorContext *ctx);
bool rigor_is_fast(const RigorContext *ctx);

/* Non-fatal availability probe (init + shutdown internally). */
RigorStatus rigor_probe(RigorFlags flags);
bool rigor_is_available(RigorFlags flags);

/* Bump arena (HOST_VISIBLE | HOST_COHERENT). The fixed variant never grows;
 * the growable variant appends slabs on demand. Frame marks are cumulative
 * bump-byte totals and must be rewound in LIFO order. */
RigorStatus rigor_arena_create(RigorContext *ctx, size_t capacity_bytes,
                               RigorArena **out_arena);
RigorStatus rigor_arena_create_growable(RigorContext *ctx, size_t slab_bytes,
                                        RigorArena **out_arena);
void *rigor_arena_alloc(RigorArena *arena, size_t bytes, size_t alignment);
size_t rigor_arena_mark(const RigorArena *arena);
void rigor_arena_rewind(RigorArena *arena, size_t mark);
size_t rigor_arena_used(const RigorArena *arena);
void rigor_arena_reset(RigorArena *arena);
void rigor_arena_destroy(RigorArena *arena);

/* Deterministic compute kernels (strict IEEE-754, zero contraction) */
typedef enum {
  RIGOR_EW_ADD = 0,
  RIGOR_EW_SUB = 1,
  RIGOR_EW_MUL = 2,
  RIGOR_EW_SCALE = 3,
  RIGOR_EW_RELU = 4,
  RIGOR_EW_FILL = 5
} RigorElementwiseOp;

RigorStatus rigor_vec_add_f32(RigorContext *ctx, RigorArena *arena,
                              const float *a, const float *b, float *c,
                              uint32_t count);

/* Generic elementwise kernel. `scalar` is used by SCALE and FILL. Unused
 * operands may alias one another (e.g. pass `c` for `a` and `b` on FILL). */
RigorStatus rigor_elementwise_f32(RigorContext *ctx, RigorArena *arena,
                                  RigorElementwiseOp op, const float *a,
                                  const float *b, float *c, float scalar,
                                  uint32_t count);

/* Sequential reduction into a single-element output (CPU-order, deterministic). */
RigorStatus rigor_reduce_sum_f32(RigorContext *ctx, RigorArena *arena,
                                 const float *in, float *out, uint32_t count);

/* dst[i] = src[src_offset + i] for i in [0, count). */
RigorStatus rigor_copy_slice_f32(RigorContext *ctx, RigorArena *arena,
                                 float *dst, const float *src,
                                 uint32_t src_offset, uint32_t count);

RigorStatus rigor_matmul_f32(RigorContext *ctx, RigorArena *arena,
                             const float *a, const float *b, float *c,
                             uint32_t M, uint32_t N, uint32_t K);

#ifdef __cplusplus
}
#endif

#endif /* RIGOR_H */

#ifdef RIGOR_IMPLEMENTATION
#include "rigor_impl.h"
#endif
