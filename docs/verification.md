# Initial verification — 2026-12-07

Local source verification in the hosted Linux build environment:

| Check | Result |
|---|---|
| Compiler | GCC 14.2.0 |
| SDL source | 3.2.24, a8589a84226a6202831a3d49ff4edda4acab9acd |
| Shader compiler | glslang 15.1.0, source-built |
| Core tests | PASS (11 checks; CTest 1/1) |
| Vertex and fragment HLSL → SPIR-V compilation | PASS |
| Embedded shader generation | PASS |
| Native Linux Release executable link | PASS |
| CMake install and --help | PASS |
| Vulkan rendering smoke test | BLOCKED: no usable Vulkan GPU in this offscreen environment |
| Native Windows build, .scr invocation, RTX 5070 measurements | NOT VERIFIED |
| GitHub Actions | NOT RUN |

The build used SDL's console/offscreen configuration because the hosted environment lacks
desktop development headers. This is not a proof that a window opens on a real
display or that visual output is correct. The repository CI is configured to
attempt Linux X11/software Vulkan and Windows compilation.

The local shader compiler was built without SPIRV-Tools; CI independently runs
spirv-val. The artifact is original source code, with no third-party visual assets.

No registry/system changes or GPU benchmark claims.
