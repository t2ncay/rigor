# Appendix — Rigor-side API sketch (Vulkan backend)

Illustrative sketches for the Rigor changes required by M0–M2. Not applied code;
treat this as the design contract for the vendored build.

## 1. Public API additions (`include/rigor.h`)

```c
/* Availability / lifecycle (never exits) */
RigorStatus rigor_probe(RigorFlags flags);
bool rigor_is_available(RigorFlags flags);

/* Growable, frame-markable arena */
RigorStatus rigor_arena_create_growable(RigorContext *ctx, size_t slab_bytes,
                                        RigorArena **out_arena);
size_t rigor_arena_mark(const RigorArena *arena);
void rigor_arena_rewind(RigorArena *arena, size_t mark);
size_t rigor_arena_used(const RigorArena *arena);

/* Elementwise family (Float32) */
typedef enum {
  RIGOR_EW_ADD, RIGOR_EW_SUB, RIGOR_EW_MUL,
  RIGOR_EW_SCALE, RIGOR_EW_RELU, RIGOR_EW_FILL
} RigorElementwiseOp;

RigorStatus rigor_elementwise_f32(RigorContext *ctx, RigorArena *arena,
                                  RigorElementwiseOp op, const float *a,
                                  const float *b, float *c, uint32_t count);
RigorStatus rigor_reduce_sum_f32(RigorContext *ctx, RigorArena *arena,
                                 const float *in, float *out, uint32_t count);
RigorStatus rigor_copy_slice_f32(RigorContext *ctx, RigorArena *arena,
                                 float *dst, const float *src,
                                 uint32_t src_offset, uint32_t count);

/* Training kernels (M2) */
RigorStatus rigor_conv2d_f32(/* out,x,w,b, in_h,in_w,in_c, out_h,out_w,out_c,
                                k,stride,pad,has_bias */);
RigorStatus rigor_conv2d_backward_input_f32(/* ... */);
RigorStatus rigor_conv2d_backward_weight_f32(/* ... */);
RigorStatus rigor_conv2d_backward_bias_f32(/* ... */);
RigorStatus rigor_mse_grad_f32(/* grad, partial, pred, target, count */);
RigorStatus rigor_sgd_step_f32(/* param, grad, lr, count */);
RigorStatus rigor_adamw_step_f32(/* ... */);
RigorStatus rigor_relu_grad_f32(/* out, grad, pre, count */);
RigorStatus rigor_pixel_shuffle_f32(/* out, in, h, w, c, r */);
RigorStatus rigor_pixel_shuffle_backward_f32(/* ... */);
```

## 2. Growable multi-slab arena

```c
typedef struct RigorSlab {
  VkBuffer buffer;
  VkDeviceMemory memory;
  uint8_t *mapped;
  size_t capacity;
  size_t used;
  struct RigorSlab *next;
} RigorSlab;

struct RigorArena {
  RigorContext *ctx;
  RigorSlab *head;
  RigorSlab *cur;
  size_t slab_bytes;   /* default slab capacity (growable mode) */
  size_t total_used;   /* sum of used across slabs (bump bytes) */
  size_t total_peak;   /* high-water of total_used, diagnostics */
  bool growable;
};
```

Marks are the cumulative bump-byte total, which makes rewind cheap and LIFO:

```c
size_t rigor_arena_mark(const RigorArena *a) { return a->total_used; }

void rigor_arena_rewind(RigorArena *a, size_t mark) {
  size_t remaining = mark;
  RigorSlab *s = a->head;
  while (s) {
    if (remaining >= s->capacity) {
      remaining -= s->capacity;
      s = s->next;
      continue;
    }
    /* Trim this slab to `remaining` bytes, free everything after it. */
    s->used = remaining;
    RigorSlab *extra = s->next;
    s->next = NULL;
    a->cur = s;
    while (extra) {
      RigorSlab *n = extra->next;
      slab_destroy(a->ctx, extra);   /* unmap, free memory, destroy buffer */
      extra = n;
    }
    a->total_used = mark;
    return;
  }
  a->total_used = mark; /* mark == total capacity edge case */
}
```

Allocation bumps the current slab; spilling creates a new one:

```c
void *rigor_arena_alloc(RigorArena *a, size_t bytes, size_t alignment) {
  if (alignment == 0 || (alignment & (alignment - 1)) != 0)
    return NULL;                         /* require power-of-two */

  size_t aligned = (a->cur->used + (alignment - 1)) & ~(alignment - 1);
  if (aligned + bytes > a->cur->capacity) {
    if (!a->growable)
      return NULL;                       /* fixed arena: hard cap */
    size_t cap = a->slab_bytes;
    if (cap < bytes + alignment)
      cap = bytes + alignment;
    if (!slab_create(a->ctx, cap, &a->cur->next))
      return NULL;
    a->cur = a->cur->next;
    aligned = 0;
  }
  void *p = a->cur->mapped + aligned;
  a->cur->used = aligned + bytes;
  a->total_used += aligned + bytes - (a->total_used - mark_of_last(a));
  /* implementation tracks per-slab deltas; total_peak updated here */
  if (a->total_used > a->total_peak) a->total_peak = a->total_used;
  return p;
}
```

> Implementation note: track `total_used` incrementally as
> `aligned + bytes - previous_used_of_current_slab` so it stays exact. The
> snippet above shows the intent, not the final arithmetic.

## 3. Cross-slab pointer resolution

```c
static bool rigor_arena_resolve(const RigorArena *a, const void *ptr,
                                VkBuffer *out_buf, VkDeviceSize *out_off) {
  const uint8_t *p = (const uint8_t *)ptr;
  for (const RigorSlab *s = a->head; s; s = s->next) {
    if (p >= s->mapped && p < s->mapped + s->capacity) {
      *out_buf = s->buffer;
      *out_off = (VkDeviceSize)(p - s->mapped);
      return true;
    }
  }
  return false;
}
```

`dispatch_3buf` then binds each operand independently:

```c
VkBuffer buf_a, buf_b, buf_c;
VkDeviceSize off_a, off_b, off_c;
if (!rigor_arena_resolve(arena, a, &buf_a, &off_a) ||
    !rigor_arena_resolve(arena, b, &buf_b, &off_b) ||
    !rigor_arena_resolve(arena, c, &buf_c, &off_c))
  return RIGOR_ERR_INVALID_ARG;

VkDescriptorBufferInfo infos[3] = {
  {.buffer = buf_a, .offset = off_a, .range = size_a},
  {.buffer = buf_b, .offset = off_b, .range = size_b},
  {.buffer = buf_c, .offset = off_c, .range = size_c},
};
```

This removes the current `a - arena->mapped` single-buffer assumption.

## 4. Availability probe / fallback

```c
RigorStatus rigor_probe(RigorFlags flags) {
  RigorContext *ctx = NULL;
  RigorStatus st = rigor_init(flags, &ctx);
  if (st == RIGOR_OK)
    rigor_shutdown(ctx);
  return st;
}

bool rigor_is_available(RigorFlags flags) {
  return rigor_probe(flags) == RIGOR_OK;
}
```

`vdevice_vulkan.h` calls this once, caches a `static int g_vk_ok`, and reports
unavailable to `vyne_device_enter`, which warns and falls back to CPU.

## 5. Amalgamation layout

`include/rigor.h` (public API) ends with:

```c
#ifdef RIGOR_IMPLEMENTATION
#include "rigor_impl.h"
#endif
```

`include/rigor_impl.h`:

```c
#ifndef RIGOR_IMPL_H
#define RIGOR_IMPL_H
#include "rigor.h"                 /* idempotent via guard */
#include "rigor_shaders_spv.h"     /* committed SPIR-V arrays */
#include "rigor_vk_min.h"          /* minimal Vulkan ABI */
#include "rigor_vk_load.h"         /* dynamic loader table */

/* ... contents of src/rigor.c, all static, using the vk loader table ... */
#endif
```

`xmake amalgamate` concatenates `src/rigor.c` + `rigor_shaders_spv.h` into
`rigor_impl.h` and regenerates the SPIR-V arrays, so the vendored copy is always
reproducible.

## 6. Dynamic loader sketch

```c
/* rigor_vk_load.h */
typedef struct RigorVk {
  PFN_vkGetInstanceProcAddr GetInstanceProcAddr;
  PFN_vkGetDeviceProcAddr   GetDeviceProcAddr;
  PFN_vkCreateInstance CreateInstance;
  /* ... one field per Vulkan function Rigor uses ... */
} RigorVk;

static RigorVk g_vk;   /* zero-initialized */

static int rigor_vk_load(void) {
#if defined(_WIN32)
  HMODULE lib = LoadLibraryA("vulkan-1.dll");
  if (!lib) return 0;
  g_vk.GetInstanceProcAddr =
      (PFN_vkGetInstanceProcAddr)GetProcAddress(lib, "vkGetInstanceProcAddr");
#else
  void *lib = dlopen("libvulkan.so.1", RTLD_NOW | RTLD_LOCAL);
  if (!lib) lib = dlopen("libvulkan.1.dylib", RTLD_NOW | RTLD_LOCAL);
  if (!lib) return 0;
  g_vk.GetInstanceProcAddr =
      (PFN_vkGetInstanceProcAddr)dlsym(lib, "vkGetInstanceProcAddr");
#endif
  return g_vk.GetInstanceProcAddr != NULL;
}
```

Instance-level functions resolve from `vkGetInstanceProcAddr`; device-level
functions from `vkGetDeviceProcAddr` once the device exists.

## 7. Kernel authoring rule

Every shader is compiled twice by the existing `xmake.lua` hook:

- default → strict execution modes + `precise` (bit-exact, `RIGOR_FLAG_NONE`/
  `REQUIRE_STRICT_IEEE`);
- `-DRIGOR_FAST` → no float-control modes, no `precise` (FLTZ + FMA allowed).

The build already asserts strict shaders carry all three modes and fast shaders
carry none. New kernels inherit this automatically by using `RIGOR_PRECISE` and
the guarded `spirv_execution_mode` block.
