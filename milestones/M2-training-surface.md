# M2 — Full training surface (Float32)

**Goal.** Cover every `device_*` intrinsic Vyne uses so the SRCNN/ESPCN device
graphs run on Vulkan: conv2d and its gradients, MSE, SGD, AdamW, ReLU backward,
and pixel shuffle ± backward.

**Exit criterion.** All 20 intrinsics execute under `@device<vulkan>` for
Float32 with no errors; the SRCNN/ESPCN device tests pass within their documented
tolerances.

## Work items

### Rigor kernels (Float32)
- [ ] `conv2d` forward (HWC input, OIHW weights, square kernel, zero padding,
      optional bias).
- [ ] `conv2d_backward_input` (gather over output contributions).
- [ ] `conv2d_backward_weight` (gather over spatial positions).
- [ ] `conv2d_backward_bias` (reduce over spatial).
- [ ] `mse_grad` (gradient + per-element mean-loss contributions).
- [ ] `sgd_step` (in place).
- [ ] `adamw_step` (in place; `sqrt`/`pow` documented as tolerance-based).
- [ ] `relu_grad` (uses saved preactivations).
- [ ] `pixel_shuffle` and `pixel_shuffle_backward` (index remap).

### Determinism rules
- [ ] Use **gather-style** loops (one thread per output element) so no float
      atomics are needed; accumulation order is fixed and run-to-run stable.
- [ ] Never use atomic float adds. If a future kernel needs them, gate it behind
      fast mode and document the non-determinism.
- [ ] `device_sum` and `adamw` (`sqrt`/`pow`) are deterministic run-to-run but
      not CPU-bit-identical; strict mode documents this scope.

### Vyne wiring
- [ ] Add `else if (backend == VULKAN && es == 4)` acceleration branches for each
      hot op, leaving the CPU loop as the fallback.
- [ ] Keep Float64 on the CPU loop (host-mapped memory makes this correct).
- [ ] Ensure `vyne_dev_find` bounds checks still guard every op.

### Examples / validation
- [ ] Run `examples/projects/srcnn` GPU path on `@device<vulkan>`.
- [ ] Run `examples/projects/espcn` inference/training on `@device<vulkan>`.
- [ ] Add per-op correctness tests comparing Vulkan vs CPU within tolerance.

## Deliverables
- `shaders/conv2d_f32.comp`, `conv2d_bwd_{input,weight,bias}_f32.comp`,
  `mse_grad_f32.comp`, `sgd_step_f32.comp`, `adamw_step_f32.comp`,
  `relu_grad_f32.comp`, `pixel_shuffle{,_backward}_f32.comp`
- Rigor op wrappers in `include/rigor.h` / `src/rigor.c`
- Vyne acceleration branches in `vdevice.h` / `vdevice_vulkan.h`
- `tests/test_ops_vulkan.c` (per-op vs CPU reference)

## Acceptance criteria
- Every intrinsic listed in `docs/src/language/device.md` runs on
  `@device<vulkan>` f32 without error.
- A diagnostic counter (debug build) reports GPU vs CPU-loop fallback per op; all
  hot ops report GPU.
- SRCNN/ESPCN checks pass on Vulkan within their documented tolerances.
- No atomic float operations in any Vulkan kernel.
- Validation-layer clean run of the training graphs.

## Risks
- **Performance of naive conv kernels** may be poor; correctness first, then
  tiling if needed (M3).
- **Large tensor memory**: chained slabs must scale; verify peak usage against a
  realistic training step.
- **`pow`/`sqrt` differences** are inherent; keep tolerance-based expectations.
