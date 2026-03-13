Vulkan glTF Sample Renderer
============================

[![](screenshots/bistro.jpg)](https://github.khronos.org/glTF-Sample-Viewer-Release/)

This project is a Vulkan-native glTF sample viewer inspired by [Khronos glTF-Sample-Viewer](https://github.com/KhronosGroup/glTF-Sample-Viewer), and integrated with [DragonJoker/RenderGraph](https://github.com/DragonJoker/RenderGraph).

Table of Contents
-----------------

- [Version](#version)
- [Project Status](#project-status)
- [Features](#features)
- [Build](#build)
- [Credits](#credits)

Version
-------

Active development (Vulkan + RenderGraph path).

Project Status
--------------

The project already includes:

- Render architecture upgrades:
  - RenderGraph integration from minimal path to pure-CRG main rendering flow.
  - Multi-frame flight resources and safer frame-lifetime destruction.
  - Scene/resource ownership refactor (`SceneResourceManager`, UUID-based handles).
- Shadow system evolution:
  - CSM pipeline with debug channels and split controls.
  - PCF/VSM support, cascade stabilization/pancaking tuning.
  - Opaque/cutout shadow path split and later merged into stable queue flow.
  - Node-level visibility collection for shadow camera fitting.
- Culling and GPU-driven rendering:
  - GPU-driven indirect draw path (main + shadow queues).
  - Frustum compute culling and split indirect buffers.
  - Node-level BVH integration (`madmann bvh v2`) for CPU build/culling paths.
- Material picking and editing workflow:
  - `Alt + LMB` picking with `BVH -> AABB -> triangle` precision path.
  - Right-side Current Material editor panel.
  - Core PBR parameter editing with GPU sync and GDR static-dirty handling.
  - Texture slot editing, UV transform editing, texture-name display and browse loading.
- Environment / IBL pipeline:
  - Dynamic environment source resolver (built-in + `cache/ibl`).
  - In-app panorama bake workflow (`Open Panorama` + `Bake & Use`) with cache reuse.
  - Embedded IBL sampler integration and shader compile diagnostics hardening.
  - Settings persistence and fallback handling for missing/corrupted cached environments.
- Usability and debugging:
  - Save/Load full viewer settings via INI + file dialog.
  - Expanded debug channels (shadow map cascades, shadow result, SMAA-related diagnostics).
  - Profiling markers and scene build batch performance improvements.

Features
--------

- [x] glTF 2.0
- [x] [KHR_lights_punctual](https://github.com/KhronosGroup/glTF/tree/main/extensions/2.0/Khronos/KHR_lights_punctual)
- [x] [KHR_materials_clearcoat](https://github.com/KhronosGroup/glTF/tree/main/extensions/2.0/Khronos/KHR_materials_clearcoat)
- [x] [KHR_materials_emissive_strength](https://github.com/KhronosGroup/glTF/tree/main/extensions/2.0/Khronos/KHR_materials_emissive_strength)
- [x] [KHR_materials_ior](https://github.com/KhronosGroup/glTF/tree/main/extensions/2.0/Khronos/KHR_materials_ior)
- [x] [KHR_materials_sheen](https://github.com/KhronosGroup/glTF/tree/main/extensions/2.0/Khronos/KHR_materials_sheen)
- [x] [KHR_materials_specular](https://github.com/KhronosGroup/glTF/tree/main/extensions/2.0/Khronos/KHR_materials_specular)
- [x] [KHR_materials_transmission](https://github.com/KhronosGroup/glTF/tree/main/extensions/2.0/Khronos/KHR_materials_transmission)
- [x] [KHR_materials_volume](https://github.com/KhronosGroup/glTF/tree/main/extensions/2.0/Khronos/KHR_materials_volume)
- [x] [KHR_materials_iridescence](https://github.com/KhronosGroup/glTF/tree/main/extensions/2.0/Khronos/KHR_materials_iridescence)
- [x] [KHR_materials_anisotropy](https://github.com/KhronosGroup/glTF/tree/main/extensions/2.0/Khronos/KHR_materials_anisotropy)
- [x] [KHR_materials_dispersion](https://github.com/KhronosGroup/glTF/tree/main/extensions/2.0/Khronos/KHR_materials_dispersion)
- [x] [KHR_texture_transform](https://github.com/KhronosGroup/glTF/tree/main/extensions/2.0/Khronos/KHR_texture_transform)

Build
-----

See [BUILD.md](BUILD.md) for platform-specific details. Typical workflow:

```bash
python configure.py
cmake -S . -B build
cmake --build build --config Release --target GLTFSampleViewer
```

Credits
-------

- Inspired by [Khronos glTF-Sample-Viewer](https://github.com/KhronosGroup/glTF-Sample-Viewer)
- RenderGraph integration based on [DragonJoker/RenderGraph](https://github.com/DragonJoker/RenderGraph)
