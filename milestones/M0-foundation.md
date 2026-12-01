# M0 — Vendoring foundation

**Goal.** Make Rigor consumable as a self-contained header by Vyne's generated C:
dynamically load the Vulkan loader, embed SPIR-V, and expose a growable arena
with frame marks so inside a `@device` region the runtime can allocate and rewind.

**Exit criterion.** A standalone C harness includes the amalgam, dynamically
loads Vulkan, allocates across two slabs, runs a kernel, rewinds to a mark, and
reports used bytes — with CPU fallback when the loader is absent.

**Status: implemented.** Delivered as `include/rigor.h` (public API) +
`include/rigor_impl.h` (implementation, pulled in with `RIGOR_IMPLEMENTATION`),
`include/rigor_vk_min.h` (minimal Vulkan ABI) and `include/rigor_vk_load.h`
(dynamic loader). Covered by `test_amalgam`, `test_arena_mark` and
`test_loader_fallback`. The staged header set is produced with
`xmake lua scripts/amalgamate.lua` and compiles standalone with no Vulkan SDK
headers and no `-lvulkan`.

## Work items

### Amalgamation
- [x] Move the implementation into `include/rigor_impl.h`, guarded by
      `RIGOR_IMPLEMENTATION` (stb-style). `include/rigor.h` includes it at the
      end when the macro is defined.
- [x] Ship the generated `rigor_shaders_spv.h` (SPIR-V arrays) in the staged
      header set so consumers do not need `glslc`.
- [x] Provide an amalgamation script (`xmake lua scripts/amalgamate.lua`).
- [x] Add SPDX MIT headers to every amalgamated file.

### Dynamic Vulkan loader
- [x] `include/rigor_vk_min.h`: minimal typedefs/enums/structs for the Vulkan
      subset Rigor uses (no `#include <vulkan/vulkan.h>`).
- [x] `include/rigor_vk_load.h`: resolve `vulkan-1.dll` / `libvulkan.so.1` /
      MoltenVK via `LoadLibrary`/`dlopen`, then bind functions through
      `vkGetInstanceProcAddr`.
- [x] Route all `vk*` calls through the loaded table.
- [x] Drop the `vulkan-1` link and the Vulkan SDK include path.

### Arena: growable, multi-slab, frame marks
- [x] Replace the single `VkBuffer` with a slab chain
      (`RigorSlab { VkBuffer, VkDeviceMemory, mapped, capacity, used, next }`).
- [x] `rigor_arena_create_growable(ctx, slab_bytes, &arena)`; allocations spill
      to a new slab when the current one is full.
- [x] `size_t rigor_arena_mark(const RigorArena*)` — cumulative bump-byte mark.
- [x] `void rigor_arena_rewind(RigorArena*, size_t mark)` — LIFO rewind: trim the
      slab at the mark and free newer slabs.
- [x] `size_t rigor_arena_used(const RigorArena*)` for diagnostics.

### Cross-slab dispatch
- [x] `rigor_arena_resolve(arena, ptr, size, &buffer, &offset)` — locate the
      slab that owns a host pointer.
- [x] `dispatch_3buf` binds each of A/B/C with its own `VkBuffer`/offset instead
      of assuming `arena->buffer`.
- [x] Reject pointers that do not belong to the arena (`RIGOR_ERR_INVALID_ARG`).

### Availability / lifecycle
- [x] `RigorStatus rigor_probe(RigorFlags)` / `bool rigor_is_available(...)`
      that never exit and report whether a usable device exists.
- [x] Lazy, idempotent loader initialization.
- [x] CPU fallback contract: callers can detect unavailability and continue.

## Deliverables
- `include/rigor.h`, `include/rigor_impl.h`, `include/rigor_shaders_spv.h`
- `include/rigor_vk_min.h`, `include/rigor_vk_load.h`
- `src/rigor.c` refactored to use the arena chain + resolver
- `tests/test_amalgam.c`, `tests/test_arena_mark.c`, `tests/test_loader_fallback.c`
- `xmake.lua`: `dynamic` option, `amalgamate` task

## Acceptance criteria
- `test_amalgam` compiles with `-DRIGOR_IMPLEMENTATION` and produces a working
  context with **no** `-lvulkan` and **no** Vulkan headers on the include path.
- `test_arena_mark` allocates in slab 1 and slab 2, runs `rigor_vec_add_f32`
  with operands in different slabs, rewinds, and asserts `used == mark`.
- `test_loader_fallback` runs on a machine with the loader hidden and reports
  unavailable without crashing.
- The dynamic build passes with `VK_LAYER_KHRONOS_validation` enabled.

## Risks
- **Minimal Vulkan ABI drift**: pin the shim to a known Vulkan header version and
  validate with the validation layers in CI.
- **Slab waste**: switching slabs can waste tail bytes; track requested bytes in
  the caller (Vyne already does) and expose slab usage for diagnostics.
- **macOS**: MoltenVK library names differ; treat as best-effort and fall back.
