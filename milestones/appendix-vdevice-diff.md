# Appendix — `vdevice.h` diff sketch (Vyne repo)

Proposed changes to `vyne/runtime/modules/vdevice.h` to add backend id `2`
(Vulkan) and frame marks. Line anchors refer to the file at the time of writing
(1793 lines). Not applied to Vyne by this repository; this is the contract the
Vulkan glue must satisfy.

## Preamble

Generated C emits `#define VYNE_DEVICE_VULKAN 1` when a `@device<vulkan>` region
is present (one line in `compileDeviceRegion`). Then, after the standard
includes:

```c
#if defined(VYNE_DEVICE_VULKAN)
#include "vdevice_vulkan.h"   /* vendored Rigor amalgam + dynamic loader */
#endif
```

## Backend ids and state

```diff
 // --- state ------------------------------------------------------------------
+#define VYNE_DEV_CPU     0
+#define VYNE_DEV_CUDA    1
+#define VYNE_DEV_VULKAN  2
+
 typedef struct {
-    int backend;   // 0 = CPU, 1 = CUDA
+    int backend;   // VYNE_DEV_CPU / VYNE_DEV_CUDA / VYNE_DEV_VULKAN
     void* ptr;
     size_t bytes;
     int64_t n;
     int elem_size;
 } VyneDeviceAlloc;

 typedef struct {
-    size_t mark;
+    size_t mark;          // allocation-list mark (CPU/CUDA)
+    size_t vulkan_mark;   // Rigor arena offset at region entry (Vulkan)
     int prev_backend;
 } VyneDeviceFrame;

-static int g_vyne_dev_backend = 0;
+static int g_vyne_dev_backend = VYNE_DEV_CPU;
```

`vyne_dev_track` is unchanged (`backend` is already an `int`).

## `vyne_device_enter`

```diff
     int prev = g_vyne_dev_backend;
-    int target = 0;
+    int target = VYNE_DEV_CPU;
     if (backend == NULL || strcmp(backend, "auto") == 0) {
-        target = vyne_device_cuda_init() ? 1 : 0;
+        if (vyne_device_cuda_init())            target = VYNE_DEV_CUDA;
+        else if (vyne_device_vulkan_init())     target = VYNE_DEV_VULKAN;
     } else if (strcmp(backend, "cuda") == 0) {
         if (vyne_device_cuda_init())
-            target = 1;
+            target = VYNE_DEV_CUDA;
         else {
             fprintf(stderr,
                     "vyne device: CUDA unavailable; falling back to CPU\n");
-            target = 0;
+            target = VYNE_DEV_CPU;
         }
+    } else if (strcmp(backend, "vulkan") == 0) {
+        if (vyne_device_vulkan_init())
+            target = VYNE_DEV_VULKAN;
+        else {
+            fprintf(stderr,
+                    "vyne device: Vulkan unavailable; falling back to CPU\n");
+            target = VYNE_DEV_CPU;
+        }
     } else if (strcmp(backend, "cpu") == 0) {
-        target = 0;
+        target = VYNE_DEV_CPU;
     } else {
         fprintf(stderr, "vyne device: unknown backend '%s'; using CPU\n",
                 backend);
-        target = 0;
+        target = VYNE_DEV_CPU;
     }
-    g_vyne_dev_frames[g_vyne_dev_depth].mark = g_vyne_dev_count;
-    g_vyne_dev_frames[g_vyne_dev_depth].prev_backend = prev;
+    VyneDeviceFrame* f = &g_vyne_dev_frames[g_vyne_dev_depth];
+    f->mark = g_vyne_dev_count;
+    f->vulkan_mark = (target == VYNE_DEV_VULKAN) ? vyne_vulkan_arena_mark() : 0;
+    f->prev_backend = prev;
     g_vyne_dev_depth++;
     g_vyne_dev_backend = target;
```

`auto` order stays CUDA → Vulkan → CPU, so existing behaviour is unchanged.

## `vyne_device_leave`

```diff
-    if (g_vyne_dev_backend == 1 && g_cuCtxSynchronize)
+    if (g_vyne_dev_backend == VYNE_DEV_CUDA && g_cuCtxSynchronize)
         g_cuCtxSynchronize();
+    if (g_vyne_dev_backend == VYNE_DEV_VULKAN)
+        vyne_vulkan_arena_rewind(f->vulkan_mark);
     while (g_vyne_dev_count > f->mark) {
         VyneDeviceAlloc* a = &g_vyne_dev_allocs[g_vyne_dev_count - 1];
-        if (a->backend == 1) {
+        if (a->backend == VYNE_DEV_CUDA) {
             if (g_cuCtxSynchronize)
                 g_cuCtxSynchronize();
             vyne_dev_check(g_cuMemFree_v2((CUdeviceptr)(uintptr_t)a->ptr),
                            "cuMemFree");
+        } else if (a->backend == VYNE_DEV_VULKAN) {
+            /* Reclaimed by the arena rewind above. */
         } else {
             free(a->ptr);
         }
         g_vyne_dev_live -= a->bytes;
         g_vyne_dev_count--;
     }
     g_vyne_dev_backend = f->prev_backend;
```

## `vyne_dev_alloc`

```diff
-    if (g_vyne_dev_backend == 1) {
+    if (g_vyne_dev_backend == VYNE_DEV_CUDA) {
         ...
         vyne_dev_check(g_cuMemAlloc_v2(&d, bytes), "cuMemAlloc");
         p = (void*)(uintptr_t)d;
+    } else if (g_vyne_dev_backend == VYNE_DEV_VULKAN) {
+        p = vyne_vulkan_alloc(bytes); /* rigor_arena_alloc(arena, bytes, 32) */
+        if (!p) {
+            fprintf(stderr, "vyne device: Vulkan allocation failed (%zu bytes)\n",
+                    bytes);
+            exit(1);
+        }
     } else {
         p = malloc(bytes);
         ...
```

Handle = mapped host pointer cast to `int64_t`; `vyne_dev_find` already compares
`(int64_t)(uintptr_t)ptr == handle`.

## `sync` / `backend` / `available`

```diff
 static inline void vyne_device_sync(void) {
-    if (g_vyne_dev_backend == 1 && g_cuCtxSynchronize)
+    if (g_vyne_dev_backend == VYNE_DEV_CUDA && g_cuCtxSynchronize)
         g_cuCtxSynchronize();
+    else if (g_vyne_dev_backend == VYNE_DEV_VULKAN)
+        vyne_vulkan_sync();
 }

 static inline VyneValue vyne_device_backend(void) {
-    return vyne_string_static(g_vyne_dev_backend == 1 ? "cuda" : "cpu");
+    const char* name =
+        g_vyne_dev_backend == VYNE_DEV_CUDA   ? "cuda" :
+        g_vyne_dev_backend == VYNE_DEV_VULKAN ? "vulkan" : "cpu";
+    return vyne_string_static(name);
 }

 static inline VyneValue vyne_device_available(void) {
-    return vyne_bool(vyne_device_cuda_init() ? 1 : 0);
+    int ok =
+        g_vyne_dev_backend == VYNE_DEV_VULKAN ? vyne_device_vulkan_init() :
+        g_vyne_dev_backend == VYNE_DEV_CUDA   ? vyne_device_cuda_init() : 1;
+    return vyne_bool(ok ? 1 : 0);
 }
```

## Op bodies — additive acceleration

Because Rigor's arena is host-visible/coherent, every op already works on Vulkan
with **no change**: backend `2` is not `1`, so it falls into the existing CPU
`else` branch, which operates directly on the mapped pointer. `upload`/`download`
already `memcpy` into/out of that memory.

GPU acceleration is a additive branch immediately before the CPU loop:

```diff
     if (g_vyne_dev_backend == 1) {
         ... existing CUDA ...
+    } else if (g_vyne_dev_backend == VYNE_DEV_VULKAN && es == 4) {
+        vyne_vulkan_add((int64_t)(uintptr_t)out,
+                        (int64_t)(uintptr_t)a,
+                        (int64_t)(uintptr_t)b, n);
     } else if (es == 4) {
         ... existing CPU Float32 loop ...
```

This lets M1 ship correctness immediately (CPU-loop on mapped memory) and promote
hot ops to Rigor kernels incrementally. Float64 and not-yet-accelerated ops stay
on the CPU loop by design.

## Functions `vdevice_vulkan.h` must provide

```c
static int    vyne_device_vulkan_init(void);
static void*  vyne_vulkan_alloc(size_t bytes);
static size_t vyne_vulkan_arena_mark(void);
static void   vyne_vulkan_arena_rewind(size_t mark);
static void   vyne_vulkan_sync(void);
static void   vyne_vulkan_add(int64_t out, int64_t a, int64_t b, int64_t n);
/* ... sub/mul/scale/relu/fill/sum/copy_slice/matmul/conv2d/... */
```
