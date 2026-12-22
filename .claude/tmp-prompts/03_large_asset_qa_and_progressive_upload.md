# Task 03 (TEMP): Large-Asset Visual QA & Progressive Texture Upload

## Why This Was Deferred
Visual QA and performance profiling require real-world large multi-texture glTF/HDR/FBX assets that are not present in the repository. Memory telemetry and frame-time hooks are already implemented (`SceneStats::estimatedCpuMemoryBytes`, `Renderer::estimatedGpuMemoryBytes()`, `Renderer::lastFrameMs()`).

## Steps
1. Obtain 2–3 large real-world assets (e.g., high-poly glTF with 2K/4K PBR textures, rigged FBX with animation, 4K `.hdr` environment).
2. Load each in `PrismView.exe` and visually inspect:
   - Directional 3×3 PCF shadow quality (bias/acne/peter-panning) and soft ground shadow.
   - Normal mapping quality using precomputed vertex tangents vs. fallback.
   - FBX baked keyframe animation playback.
3. Record load time, `estimatedCpuMemoryBytes`, `estimatedGpuMemoryBytes()`, and `lastFrameMs()`.
4. If main-thread stalls occur during texture upload, implement chunked/progressive texture upload in `Renderer` (uploading 1–2 textures per frame with a 1×1 fallback texture until ready).
5. Check off "Large-asset visual QA and progressive texture upload" in `.claude/docs/ROADMAP.md` and update `.claude/memory/conventions-and-limits.md`.
