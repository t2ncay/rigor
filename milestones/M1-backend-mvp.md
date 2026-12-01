# M1 — Backend MVP (elementwise + matmul)

**Goal.** Make `@device<vulkan>` a real backend end-to-end for the simple
device programs: `device_alloc`, `device_upload`/`download`, the elementwise
family, reductions/copies, and matmul.

**Exit criterion.** `examples/device/gpu_elementwise.vy` and
`examples/device/gpu_matmul.vy` pass with a `@device<vulkan>` variant;
`device_backend()` returns `"vulkan"`; a forced no-loader run warns and falls
back to CPU.

## Work items

### Rigor kernels (Float32)
- [ ] Generic elementwise shader (op-code push constant): add/sub/mul/scale/relu/fill.
- [ ] `reduce_sum` (deterministic fixed tree; documented as not CPU-bit-identical).
- [ ] `copy_slice` (memcpy on host-coherent memory for MVP).
- [ ] Reuse existing `matmul_f32`.
- [ ] Strict + `-DRIGOR_FAST` variants via the existing build hook and
      execution-mode validation.

### Rigor C API
- [ ] `rigor_elementwise_f32(ctx, arena, op, a, b, c, count)` plus thin
      wrappers (`rigor_add_f32`, …).
- [ ] `rigor_reduce_sum_f32`, `rigor_copy_slice_f32`.
- [ ] Dispatch through the growable arena/resolver from M0.

### Vyne runtime
- [ ] Add backend id `2` and a frame mark in `vdevice.h` (see
      [diff appendix](appendix-vdevice-diff.md)).
- [ ] `vdevice_vulkan.h`: dynamic init, `vyne_vulkan_alloc`, arena mark/rewind,
      sync, and wrappers for the M1 kernels.
- [ ] Vulkan falls into the CPU loop for anything not yet accelerated — correct
      by construction because memory is host-mapped.
- [ ] `device_backend()` reports `"vulkan"`; `device_available()` reflects the
      active backend.

### Vyne compiler
- [ ] Emit `#define VYNE_DEVICE_VULKAN 1` when a `@device<vulkan>` region exists
      (single line in `compileDeviceRegion`).
- [ ] Update the unknown-backend/known-backends diagnostic to include `vulkan`.

### Build & examples
- [ ] `xmake.lua`: install `vendor/rigor`.
- [ ] Add Vulkan variants/fixtures for `gpu_elementwise` and `gpu_matmul`.

## Deliverables
- `shaders/elementwise_f32.comp`, `shaders/reduce_sum_f32.comp`, `shaders/copy_slice_f32.comp`
- `src/rigor.c` + `include/rigor.h` op wrappers
- `vyne/runtime/modules/vdevice_vulkan.h`, `vdevice.h` changes (Vyne repo)
- `examples/device/*_vulkan.vy` (or parameterized backend)
- CI job: Vulkan present, and a no-loader fallback job

## Acceptance criteria
- Both examples pass under `@device<vulkan>`; loss/`max error` within the
  example's existing tolerance.
- `device_backend() == "vulkan"`; `device_bytes() == 0` after the region.
- Nested Vulkan frames rewind independently (add an example/test).
- Generated compile command contains no `-lvulkan` and no Vulkan includes.
- No-loader job prints the fallback warning and runs the CPU path.

## Risks
- Descriptor/offset correctness across slabs — covered by M0's cross-slab test.
- `device_sum` order differs from the CPU loop; examples already use tolerances.
