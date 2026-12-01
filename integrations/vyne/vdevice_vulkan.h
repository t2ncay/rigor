/*
 * SPDX-License-Identifier: MIT
 *
 * Vyne `@device<vulkan>` glue for Rigor (M1 backend MVP).
 *
 * Placement in the Vyne tree:
 *   vyne/runtime/modules/vdevice_vulkan.h     (this file)
 *   vyne/runtime/modules/rigor/               (staged Rigor header set:
 *       rigor.h, rigor_impl.h, rigor_shaders_spv.h,
 *       rigor_vk_min.h, rigor_vk_load.h, LICENSE.md)
 *
 * These helpers are consumed by vyne/runtime/modules/vdevice.h (backend id 2).
 * Handles are host-mapped pointers cast to int64_t, so the existing CPU loops
 * remain valid as the fallback for any op not accelerated here.
 */
#ifndef VYNE_DEVICE_VULKAN_H
#define VYNE_DEVICE_VULKAN_H

#include "rigor/rigor.h"
#include "rigor/rigor_impl.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

static RigorContext *g_vyne_vk_ctx = NULL;
static RigorArena *g_vyne_vk_arena = NULL;
static int g_vyne_vk_ready = 0;
static int g_vyne_vk_ok = 0;

/* Lazy init. Selects strict vs fast from VYNE_VULKAN_MODE; slab size from
 * VYNE_VULKAN_SLAB_MB. Returns 1 on success, 0 to trigger the CPU fallback. */
static int vyne_device_vulkan_init(void) {
  if (g_vyne_vk_ready)
    return g_vyne_vk_ok;
  g_vyne_vk_ready = 1;
  g_vyne_vk_ok = 0;

  RigorFlags flags = RIGOR_FLAG_FAST;
  const char *mode = getenv("VYNE_VULKAN_MODE");
  if (mode && strcmp(mode, "strict") == 0)
    flags = RIGOR_FLAG_REQUIRE_STRICT_IEEE;

  if (rigor_init(flags, &g_vyne_vk_ctx) != RIGOR_OK)
    return 0;

  size_t slab = (size_t)64 << 20;
  const char *mb = getenv("VYNE_VULKAN_SLAB_MB");
  if (mb) {
    long v = strtol(mb, NULL, 10);
    if (v > 0)
      slab = (size_t)v << 20;
  }

  if (rigor_arena_create_growable(g_vyne_vk_ctx, slab, &g_vyne_vk_arena) !=
      RIGOR_OK) {
    rigor_shutdown(g_vyne_vk_ctx);
    g_vyne_vk_ctx = NULL;
    return 0;
  }

  g_vyne_vk_ok = 1;
  return 1;
}

static void *vyne_vulkan_alloc(size_t bytes) {
  if (!g_vyne_vk_ok && !vyne_device_vulkan_init())
    return NULL;
  return rigor_arena_alloc(g_vyne_vk_arena, bytes, 32);
}

static size_t vyne_vulkan_arena_mark(void) {
  return g_vyne_vk_ok ? rigor_arena_mark(g_vyne_vk_arena) : 0;
}

static void vyne_vulkan_arena_rewind(size_t mark) {
  if (g_vyne_vk_ok)
    rigor_arena_rewind(g_vyne_vk_arena, mark);
}

static void vyne_vulkan_sync(void) {
  /* Rigor waits on its fence after every dispatch. */
}

/* --- Float32 kernels (n is element count) --------------------------------- */

static void vyne_vulkan_add(int64_t out, int64_t a, int64_t b, int64_t n) {
  rigor_elementwise_f32(g_vyne_vk_ctx, g_vyne_vk_arena, RIGOR_EW_ADD,
                        (const float *)(uintptr_t)a,
                        (const float *)(uintptr_t)b, (float *)(uintptr_t)out,
                        0.0f, (uint32_t)n);
}

static void vyne_vulkan_sub(int64_t out, int64_t a, int64_t b, int64_t n) {
  rigor_elementwise_f32(g_vyne_vk_ctx, g_vyne_vk_arena, RIGOR_EW_SUB,
                        (const float *)(uintptr_t)a,
                        (const float *)(uintptr_t)b, (float *)(uintptr_t)out,
                        0.0f, (uint32_t)n);
}

static void vyne_vulkan_mul(int64_t out, int64_t a, int64_t b, int64_t n) {
  rigor_elementwise_f32(g_vyne_vk_ctx, g_vyne_vk_arena, RIGOR_EW_MUL,
                        (const float *)(uintptr_t)a,
                        (const float *)(uintptr_t)b, (float *)(uintptr_t)out,
                        0.0f, (uint32_t)n);
}

static void vyne_vulkan_scale(int64_t out, int64_t a, double s, int64_t n) {
  rigor_elementwise_f32(g_vyne_vk_ctx, g_vyne_vk_arena, RIGOR_EW_SCALE,
                        (const float *)(uintptr_t)a,
                        (const float *)(uintptr_t)a, (float *)(uintptr_t)out,
                        (float)s, (uint32_t)n);
}

static void vyne_vulkan_relu(int64_t out, int64_t a, int64_t n) {
  rigor_elementwise_f32(g_vyne_vk_ctx, g_vyne_vk_arena, RIGOR_EW_RELU,
                        (const float *)(uintptr_t)a,
                        (const float *)(uintptr_t)a, (float *)(uintptr_t)out,
                        0.0f, (uint32_t)n);
}

static void vyne_vulkan_fill(int64_t out, double v, int64_t n) {
  rigor_elementwise_f32(g_vyne_vk_ctx, g_vyne_vk_arena, RIGOR_EW_FILL,
                        (const float *)(uintptr_t)out,
                        (const float *)(uintptr_t)out, (float *)(uintptr_t)out,
                        (float)v, (uint32_t)n);
}

static void vyne_vulkan_sum(int64_t out, int64_t in, int64_t n) {
  rigor_reduce_sum_f32(g_vyne_vk_ctx, g_vyne_vk_arena,
                       (const float *)(uintptr_t)in, (float *)(uintptr_t)out,
                       (uint32_t)n);
}

static void vyne_vulkan_copy_slice(int64_t dst, int64_t src, int64_t src_offset,
                                   int64_t n) {
  rigor_copy_slice_f32(g_vyne_vk_ctx, g_vyne_vk_arena, (float *)(uintptr_t)dst,
                       (const float *)(uintptr_t)src, (uint32_t)src_offset,
                       (uint32_t)n);
}

static void vyne_vulkan_matmul(int64_t out, int64_t a, int64_t b, int64_t m,
                               int64_t n, int64_t k) {
  rigor_matmul_f32(g_vyne_vk_ctx, g_vyne_vk_arena, (const float *)(uintptr_t)a,
                   (const float *)(uintptr_t)b, (float *)(uintptr_t)out,
                   (uint32_t)m, (uint32_t)n, (uint32_t)k);
}

#endif /* VYNE_DEVICE_VULKAN_H */
