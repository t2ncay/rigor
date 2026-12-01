# Vyne `@device<vulkan>` integration (M1)

This directory holds the reference glue for wiring Rigor into
[`t2ncay/vyne`](https://github.com/t2ncay/vyne) as the `@device<vulkan>`
backend. It is not built by this repository; copy it into a Vyne checkout.

## 1. Vendor the Rigor header set

```sh
xmake build
xmake lua scripts/amalgamate.lua
```

Copy `build/amalgam/rigor/` to `vyne/runtime/modules/rigor/`:

```
vyne/runtime/modules/rigor/
  rigor.h
  rigor_impl.h
  rigor_shaders_spv.h
  rigor_vk_min.h
  rigor_vk_load.h
  LICENSE.md
```

`vyne/runtime/(**)` is already included by Vyne's install rule, so these ship
automatically.

## 2. Add the glue header

Copy `vdevice_vulkan.h` to `vyne/runtime/modules/vdevice_vulkan.h`. It includes
`rigor/rigor.h` + `rigor/rigor_impl.h`, initializes Rigor lazily, and maps the
M1 kernels onto the `vyne_device_*` contract. Handles are host-mapped pointers,
so Vyne's existing CPU loops remain valid for anything not yet accelerated
(including Float64).

Environment controls:

- `VYNE_VULKAN_MODE=strict` → `RIGOR_FLAG_REQUIRE_STRICT_IEEE` (bit-exact).
  Default is fast (FLTZ + FMA permitted).
- `VYNE_VULKAN_SLAB_MB=<n>` → initial arena slab size (default 64 MiB; grows).

## 3. Patch `vdevice.h`

Apply the backend-id/frame-mark diff in
[`milestones/appendix-vdevice-diff.md`](../../milestones/appendix-vdevice-diff.md).
Summary:

- add `VYNE_DEV_VULKAN 2`, a `vulkan_mark` field to `VyneDeviceFrame`, and the
  guarded `#include "vdevice_vulkan.h"`;
- handle `"vulkan"` in `vyne_device_enter` (fallback to CPU with a warning when
  unavailable) and set `vulkan_mark = vyne_vulkan_arena_mark()`;
- in `vyne_device_leave`, rewind the arena for Vulkan frames and skip per-pointer
  frees;
- allocate Vulkan handles with `vyne_vulkan_alloc`;
- report `"vulkan"` from `device_backend()` and reflect the active backend in
  `device_available()`;
- add `else if (backend == VYNE_DEV_VULKAN && es == 4)` acceleration branches in
  the op bodies (the CPU `else` branch is the fallback).

## 4. Compiler define

Emit `#define VYNE_DEVICE_VULKAN 1` when a `@device<vulkan>` region is present
(one line in `compileDeviceRegion`, `vyne/compiler/codegen/regions.cpp`) so the
Rigor amalgam is only compiled for programs that use the backend.

## 5. Covered in M1

`device_add`, `device_sub`, `device_mul`, `device_scale`, `device_relu`,
`device_fill`, `device_sum`, `device_copy_slice`, `device_matmul`,
`device_alloc`/`upload`/`download`/`bytes`/`peak_bytes`/`backend`/`available`/
`sync`.

Training ops (conv2d + backward, mse, sgd, adamw, relu_grad, pixel_shuffle) run
on the CPU loop today and move to Rigor kernels in M2.
