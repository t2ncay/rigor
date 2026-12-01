# M3 — Hardening, determinism, performance, docs

**Goal.** Turn a working backend into a trustworthy one: explicit determinism
modes, honest performance numbers, a Float64 policy, and CI that exercises every
path.

**Exit criterion.** Documented performance table, a strict-mode test suite that
passes on capable hardware, and a green CI matrix (Windows/Linux × Vulkan /
no-Vulkan / CPU-only).

## Work items

### Determinism modes
- [ ] `VYNE_VULKAN_MODE=fast` (default) selects `RIGOR_FLAG_FAST`.
- [ ] `VYNE_VULKAN_MODE=strict` selects `RIGOR_FLAG_REQUIRE_STRICT_IEEE`.
- [ ] Strict mode selects only devices reporting RTE + denorm-preserve +
      signed-zero/NaN preserve; document which consumer GPUs qualify.
- [ ] Strict test suite: denormals, RTE ties, signed zero, Inf/NaN for
      elementwise/matmul/conv.
- [ ] Document the determinism boundary: finite ordered kernels are bit-exact;
      reductions and transcendentals are run-to-run deterministic but
      tolerance-based against CPU.

### Performance
- [ ] Benchmark Vulkan vs CUDA vs CPU for elementwise and matmul at 128/512/1024.
- [ ] Publish a table in `docs/src/language/device.md` (mirroring the CUDA
      table), clearly stating host-coherent-memory trade-offs.
- [ ] Investigate device-local + staging as an optional fast path; keep
      host-coherent as the correctness default.
- [ ] Optional: tile the conv/matmul kernels if the naive versions are too slow.

### Float64 policy
- [ ] Document that `device_alloc_f64` works on Vulkan via the CPU loop on
      host-mapped memory (correct, not accelerated).
- [ ] Optionally add f64 GPU kernels behind a flag; otherwise state explicitly
      that f64 is CPU-on-Vulkan.

### Packaging & docs
- [ ] `vendor/rigor/README.md`: how to regenerate SPIR-V, version pin.
- [ ] Update `docs/src/language/device.md`, `docs/device.md`, root `README.md`,
      `CHANGELOG.md`, and the `@device` backend list.
- [ ] Document `VYNE_VULKAN_MODE`, fallback behaviour, and limitations.

### CI
- [ ] Windows + Linux jobs with a Vulkan device (validation layers on).
- [ ] No-loader job asserting CPU fallback with a warning.
- [ ] CPU-only job (no device) asserting CPU fallback.
- [ ] Assert generated C compile has no `-lvulkan` and no `vulkan` link symbols.

## Deliverables
- Mode selection in `vdevice_vulkan.h`
- `tests/` strict-determinism suite
- `docs/` performance + mode documentation
- `.github/workflows/` Vulkan matrix

## Acceptance criteria
- Strict suite passes on at least one qualifying device in CI (or is skipped with
  a clear message when none is available).
- Fast mode is the default and matches example tolerances.
- Performance table published and reproducible.
- All CI jobs green; generated C artifact inspected for zero Vulkan link deps.
