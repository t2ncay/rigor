***

# Rigor

**Deterministic, strict IEEE-754 GPU compute in C.**

Rigor is a lightweight, zero-bloat Vulkan compute library designed for workloads that require **bit-exact reproducibility**. By leveraging strict IEEE-754 floating-point controls and embedded SPIR-V shaders, Rigor guarantees that your GPU results will match your CPU reference implementations perfectly, eliminating the non-determinism that plagues modern heavy ML frameworks.

## Features

- **Strict IEEE-754 Compliance:** Every kernel is compiled with the SPIR-V execution modes `RoundingModeRTE`, `DenormPreserve`, and `SignedZeroInfNanPreserve` for 32-bit floats, ensuring exact mathematical parity with CPU implementations — including denormals, rounding ties, signed zeros, infinities, and NaN propagation. Flush-to-zero is explicitly rejected.
- **Bit-Exact Guarantee:** Validated by a test suite that compares GPU results byte-for-byte against CPU reference loops. No tolerance windows, no floating-point drift.
- **Optional Fast Mode:** `RIGOR_FLAG_FAST` selects a separate kernel variant with no IEEE constraints, allowing denormal flush-to-zero and FMA contraction for maximum throughput. Fast mode is explicitly **not** bit-exact; the strict kernel remains the default.
- **Zero-Framework Overhead:** Built directly on raw Vulkan compute APIs. No CUDA, no PyTorch, no massive runtime dependencies.
- **Bump Arena Allocator:** Buffers are sub-allocated from host-visible/coherent slabs via `rigor_arena_alloc()`. The arena can be fixed-size or **growable** (`rigor_arena_create_growable`) and supports LIFO frame marks (`rigor_arena_mark` / `rigor_arena_rewind`), eliminating per-allocation overhead and memory fragmentation.
- **Header-Only, No Link Dependency:** The library ships as a small header set (`rigor.h` + `rigor_impl.h`) with a minimal Vulkan ABI (`rigor_vk_min.h`) and a **dynamic loader** (`rigor_vk_load.h`). It needs no Vulkan SDK headers at compile time and no `-lvulkan` at link time — the loader is opened at runtime.
- **Embedded Shaders:** GLSL compute shaders are compiled to SPIR-V and embedded directly into the C header at build time. No external `.spv` files to manage at runtime.

## Hardware Requirements

Every context needs a **Vulkan 1.2** device with a compute queue. How the device is chosen depends on the mode:

- **Default** (`RIGOR_FLAG_NONE`) and `RIGOR_FLAG_REQUIRE_STRICT_IEEE`: Rigor runs the strict kernels and therefore only selects a device that reports `shaderRoundingModeRTEFloat32`, `shaderDenormPreserveFloat32`, and `shaderSignedZeroInfNanPreserveFloat32`. If none qualify it returns `RIGOR_ERR_NO_STRICT_IEEE`.
- `RIGOR_FLAG_FAST`: no float-control requirement; Rigor prefers the highest-scoring device (e.g. a discrete GPU). Results are not bit-exact.
- Passing both flags returns `RIGOR_ERR_INVALID_FLAGS`.

## Supported Kernels

Currently, Rigor exposes these deterministic Float32 compute kernels:

1. `rigor_vec_add_f32` - Element-wise vector addition (`C = A + B`).
2. `rigor_elementwise_f32` - Add/sub/mul/scale/relu/fill via one op-coded kernel.
3. `rigor_reduce_sum_f32` - Sequential, CPU-order reduction into one element.
4. `rigor_copy_slice_f32` - Copy `src[offset .. offset+n)` into `dst`.
5. `rigor_matmul_f32` - Tiled matrix multiplication (`C = A × B`).

Each kernel is built in both a strict IEEE-754 variant and a fast variant
(`RIGOR_FLAG_FAST`), selected per context.

## Quick Start

### Prerequisites

- [xmake](https://xmake.io/)
- Vulkan SDK with `glslc` (build-time shader compilation only — consumers of the
  library need neither Vulkan SDK headers nor a `-lvulkan` link)
- C99 compatible compiler (GCC, Clang, or MSVC)

### Build

Rigor uses `xmake` for its build system. To build the static library and the test executable:

```bash
# Clone the repository
git clone https://github.com/yourusername/rigor.git
cd rigor

# Build the project
xmake build

# Run the bit-exactness test
xmake run test_hello_gpu

# Run the infrastructure + kernel tests
xmake run test_kernels
xmake run test_arena_mark
xmake run test_loader_fallback
xmake run test_amalgam

# Stage the vendorable header-only set (after a build)
xmake lua scripts/amalgamate.lua
```

*Note: The build process automatically locates `glslc`, compiles the GLSL shaders in `shaders/` with `--target-env=vulkan1.2`, verifies that the required float-control execution modes are present in the generated SPIR-V (failing the build otherwise), and embeds them into `rigor_shaders_spv.h` via the `before_build` hook in `xmake.lua`. The library itself has no Vulkan link dependency: `rigor_vk_load.h` opens the system loader at runtime.*

## Usage Example

Here is a minimal example of how to use Rigor to compute a 128x128 matrix multiplication and verify it against the CPU.

```c
#include "rigor.h"
#include <stdio.h>
#include <string.h>

int main(void) {
    RigorContext *ctx = NULL;
    RigorArena *arena = NULL;

    // 1. Initialize context (enforce strict IEEE-754)
    if (rigor_init(RIGOR_FLAG_REQUIRE_STRICT_IEEE, &ctx) != RIGOR_OK) {
        printf("Failed to init Vulkan or hardware lacks strict IEEE-754.\n");
        return 1;
    }
    
    printf("Device: %s\n", rigor_device_name(ctx));

    // 2. Create a 4 MB static arena
    rigor_arena_create(ctx, 4 * 1024 * 1024, &arena);

    // 3. Allocate buffers from the arena
    uint32_t M = 128, N = 128, K = 128;
    float *A = rigor_arena_alloc(arena, M * K * sizeof(float), 256);
    float *B = rigor_arena_alloc(arena, K * N * sizeof(float), 256);
    float *C_gpu = rigor_arena_alloc(arena, M * N * sizeof(float), 256);

    // ... Initialize A and B with data ...

    // 4. Dispatch compute kernel
    rigor_matmul_f32(ctx, arena, A, B, C_gpu, M, N, K);

    // 5. Cleanup
    rigor_arena_destroy(arena);
    rigor_shutdown(ctx);
    return 0;
}
```

## Architecture & Memory Model

Rigor bypasses the complex memory management of modern GPUs with a **bump-arena model**:

- `rigor_arena_create()` allocates one slab; `rigor_arena_create_growable()` appends slabs on demand. Slabs are `HOST_VISIBLE | HOST_COHERENT` `VkBuffer`s mapped directly to host memory.
- `rigor_arena_alloc()` bumps a pointer forward and returns a host pointer. Operands in different slabs are resolved to their own buffers at dispatch time.
- `rigor_arena_mark()` / `rigor_arena_rewind()` provide cheap LIFO frame marks, so scoped allocations can be released in one call.
- Because the memory is host-coherent, the CPU can read the GPU's output immediately without explicit staging buffer copies.

## Testing

The `test_hello_gpu.c` suite runs a rigorous validation:

1. Generates pseudo-random floating-point data plus targeted IEEE-754 edge cases (subnormals, rounding ties, signed zero, Inf/NaN) on the CPU.
2. Computes the result on the CPU using standard C loops.
3. Dispatches the Vulkan compute shader.
4. Uses `memcmp()` to assert that the GPU output is **byte-for-byte identical** (100% bit-exact) to the CPU output.

If every strict kernel prints `BIT-EXACT MATCH`, your hardware and Rigor are in perfect mathematical synchronization. The suite also initializes a `RIGOR_FLAG_FAST` context to confirm the fast kernel path works and that combining `RIGOR_FLAG_FAST` with `RIGOR_FLAG_REQUIRE_STRICT_IEEE` is rejected.
