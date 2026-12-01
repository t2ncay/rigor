# Rigor → Vyne `@device<vulkan>` milestones

These milestones track the work required to vendor Rigor into
[`t2ncay/vyne`](https://github.com/t2ncay/vyne) as the `@device<vulkan>`
accelerator backend.

Vyne's generated C reaches a device backend through
`vyne/runtime/modules/vdevice.h`, which already supplies a CUDA driver backend
and a CPU fallback. `@device<vulkan>` already parses in the compiler and is
forwarded to `vyne_device_enter("vulkan")`; today that name is unknown and falls
back to CPU. These milestones turn it into a real backend.

## Decisions locked in

- **Full Float32 training surface**: elementwise, reductions, matmul, conv2d and
  its gradients, MSE, SGD, AdamW, ReLU backward, pixel shuffle ± backward.
- **Fast kernels by default**; `VYNE_VULKAN_MODE=strict` opts into Rigor's
  bit-exact IEEE kernels (`RIGOR_FLAG_REQUIRE_STRICT_IEEE`).
- **Header-only delivery + dynamic Vulkan loader**: generated C links nothing
  (no `-lvulkan`) and needs no Vulkan SDK headers, mirroring the CUDA backend.

## Milestones

| ID | Milestone | Status | Exit criterion | Depends on |
|----|-----------|--------|----------------|------------|
| [M0](M0-foundation.md) | Vendoring foundation | ✅ done | Rigor amalgam runs via a dynamically loaded Vulkan loader with a growable, frame-marked arena; CPU fallback when no loader | — |
| [M1](M1-backend-mvp.md) | Backend MVP | 🟡 rigor side done | `gpu_elementwise.vy` and `gpu_matmul.vy` run on `@device<vulkan>`; `device_backend() == "vulkan"`; no link flags | M0 |
| [M2](M2-training-surface.md) | Full training surface | ⏳ | SRCNN/ESPCN device graphs pass on Vulkan (f32); all 20 intrinsics execute | M1 |
| [M3](M3-hardening.md) | Hardening | ⏳ | Determinism modes, perf table, f64 policy, docs, CI matrix | M2 |

## Dependency chain

```
M0 ──▶ M1 ──▶ M2 ──▶ M3
```

Every later phase depends on M0's amalgamation, dynamic loader, and arena
mark/rewind. Do not start M1 until the M0 harness is green.

## Integration touch points

- Vyne compiler: already forwards backend names. The only change is emitting
  `#define VYNE_DEVICE_VULKAN 1` when a Vulkan region is present (see
  [appendix](appendix-vdevice-diff.md)).
- Vyne runtime: `vdevice.h` gains backend id `2`, a frame mark, and Vulkan
  branches; `vdevice_vulkan.h` provides the Rigor glue.
- Rigor: becomes a vendorable amalgam with a dynamic Vulkan loader and a
  growable multi-slab arena (see [appendix](appendix-rigor-api.md)).

## Target layout after vendoring

```
vyne/
  vendor/rigor/
    LICENSE.md
    include/rigor.h
    include/rigor_impl.h          # implementation + embedded SPIR-V
    include/rigor_vk_min.h        # minimal Vulkan ABI (no SDK headers)
    README.md
  vyne/runtime/modules/
    vdevice.h                     # backend 0/1/2 wiring
    vdevice_vulkan.h              # Rigor glue + dynamic loader init
```

`vyne/runtime/(**)` is already copied by the install rule, so new runtime
headers ship automatically. `vendor/rigor` needs one `add_installfiles` entry in
`xmake.lua`.

## Conventions

- Rigor stays **MIT** (compatible with Vyne's MIT runtime); every amalgamated
  file carries an SPDX header.
- Generated C must contain no `-lvulkan`, no Vulkan link symbols, and no
  `#include <vulkan/...>`.
- Vulkan memory is host-visible/coherent in the MVP, so `upload`/`download` are
  `memcpy` and any not-yet-accelerated op runs its CPU loop directly on the
  mapped pointer. This keeps every milestone shippable and correct.

## Appendices

- [Rigor-side API sketch](appendix-rigor-api.md) — arena marks, multi-slab
  resolution, availability, amalgamation, dynamic loader.
- [`vdevice.h` diff sketch](appendix-vdevice-diff.md) — backend enum and frame
  marks.
