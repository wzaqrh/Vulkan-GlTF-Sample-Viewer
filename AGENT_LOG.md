## 2026-02-06

### Task
Reviewed GLTFSampleViewer, GLSL, and base code to align understanding

### Changes
- None

### Rationale
Prepared alignment for continuing GLTFShaderManager work and avoided misunderstandings of existing design

### Notes
- None

## 2026-02-06

### Task
Adjusted GLTFShaderManager load policy and path handling

### Changes
- When source is newest and compile fails, abort load instead of falling back to old SPV
- Use robust path joining for shader directory and filenames

### Rationale
Expose compile errors on source changes and avoid path issues across platforms

### Notes
- Build verification timed out

## 2026-02-06

### Task
Added macro-based shader variants to GLTFShaderManager

### Changes
- Added macro list type and macro-enabled load APIs
- Cache names include macro pairs with MD5 fallback
- Passed macros to shaderc compile options

### Rationale
Prepare for shader variants and readable cache names while keeping names short

### Notes
- Full build not verified

## 2026-02-06

### Task
Introduced ShaderMacros and ShaderVariantKey types and extracted constants

### Changes
- Added `GLTFShaderConstants.h` to share ConstantValue
- Added `GLTFShaderVariant.h/.cpp` for ShaderMacros and ShaderVariantKey
- GLTFShaderManager now uses ShaderMacros

### Rationale
Unify macro/constant variant handling before updating PipelineManager

### Notes
- Full build not verified
## 2026-02-06

### Task
Added a simple ShaderVariant wrapper for future expansion

### Changes
- Added ShaderVariant class with constants + macros accessors and key builder

### Rationale
Provide a minimal variant object now while leaving room for future fields (e.g., flags, stages)

### Notes
- Full build not verified
## 2026-02-06

### Task
Expanded ShaderVariant and introduced Shader / PipelineVariantKey

### Changes
- Added Shader class and upgraded ShaderVariant to own VkShaderModule and timestamps
- Added ShaderVariantKey (shader + macros) and PipelineVariantKey (constants + shader variant)
- GLTFShaderManager now manages ShaderVariant instances instead of raw records

### Rationale
Provide a minimal but extensible shader variant system before updating pipeline management

### Notes
- Full build not verified
## 2026-02-06

### Task
Simplified shader module assertions per coding preference

### Changes
- Removed device_ null assert and used assert(rec.module())

### Rationale
Align with preferred assertion style for always-initialized component members

### Notes
- Full build not verified
## 2026-02-06

### Task
Updated pipeline management to key by shader variants and macros

### Changes
- Pipeline cache keys now include vertex/fragment shader variants and macros
- GLTFPipelineManager load callbacks now accept ShaderMacros
- VulkanGLTFSampleViewer stores model/skybox macros and passes them through

### Rationale
Align pipeline caching with shader variant system while keeping ConstantValue on the pipeline side

### Notes
- Full build not verified
## 2026-02-06

### Task
Added shader variant manifest output

### Changes
- Append shader variant records to `cache/shaders/variants.txt` on load

### Rationale
Provide a readable mapping between SPV files and compile parameters

### Notes
- Full build not verified
## 2026-02-06

### Task
Add UI entry to edit global shader macros

### Changes
- Added macro input field and Apply button
- Parsed NAME=VALUE tokens and updated model/skybox macros

### Rationale
Provide a simple configuration entry point for shader macros before hot reload support

### Notes
- Full build not verified
## 2026-02-06

### Task
Fix ImGui text input by routing Windows keyboard events

### Changes
- Added OnHandleMessage override to pass WM_CHAR/WM_KEY* to ImGui

### Rationale
ImGui InputText requires keyboard events; the base handler did not forward them

### Notes
- Full build not verified
## 2026-02-06

### Task
Add validation layer feature toggles as runtime settings

### Changes
- Added validation feature flags to settings (GPU assisted, sync, best practices, debug printf)
- Wired VkValidationFeaturesEXT into instance creation when enabled

### Rationale
Match the reference project's debug layer/feature setup without compile-time macros and allow future UI toggles

### Notes
- Full build not verified
## 2026-02-06

### Task
Expose validation settings in the UI

### Changes
- Added a "Validation" section with toggles for validation features

### Rationale
Allow configuring validation features at runtime (effective after restart)

### Notes
- Full build not verified
## 2026-02-06

### Task
Add ImGuiIO helper and persist validation settings

### Changes
- Added ImGuiIOHelper for ini read/write via ImGuiIO
- Validation UI now loads and saves settings to ini

### Rationale
Provide a reusable property persistence helper for future UI settings

### Notes
- Full build not verified
## 2026-02-06

### Task
Load validation settings during viewer construction

### Changes
- Added loadSettingsFromIni and invoked it in VulkanGLTFSampleViewer constructor
- Moved ini load logic out of UI update

### Rationale
Ensure settings are available before UI update and prepare for future persisted properties

### Notes
- Full build not verified
## 2026-02-06

### Task
Move validation and last model file settings to a separate ini

### Changes
- Added app-level ini accessors in ImGuiIOHelper
- Validation and LastModelFile now read/write gltfsampleviewer.ini

### Rationale
Keep app settings separate from ImGui layout ini for clearer persistence

### Notes
- Full build not verified
## 2026-02-06

### Task
将 GLTFSampleViewer 的 RenderGraph 源文件加入构建

### Changes
- 在 examples/CMakeLists.txt 中为 GLTFSampleViewer 递归收集 RenderGraph 与 RunnablePasses 源文件
- 为 RenderGraph 源文件设置单独的 source_group 方便 VS 浏览

### Rationale
RenderGraph 分布在子目录下，默认的非递归收集会漏编译，需要显式加入以便引入渲染图基础设施。

### Notes
- 无
## 2026-02-06

### Task
调整 RenderGraph 的 VS 分组层级

### Changes
- 使用 source_group(TREE ...) 让 RunnablePasses 作为 RenderGraph 的子分组显示

### Rationale
保持工程视图与目录结构一致，便于定位具体 pass。

### Notes
- 无
## 2026-02-06

### Task
细分 RenderGraph 的 VS 分组为 RunnablePasses 子分组

### Changes
- RenderGraph 与 RunnablePasses 分别单独收集并设置 source_group
- RunnablePasses 显示为 RenderGraph\RunnablePasses

### Rationale
按你的要求显式将 RunnablePasses 目录归入 RenderGraph 子分组，避免 TREE 分组不明确的问题。

### Notes
- 无
## 2026-02-06

### Task
为 GLTFSampleViewer 添加全局包含路径

### Changes
- 在 CMakeLists.txt 中加入 examples/GLTFSampleViewer 的 include_directories

### Rationale
便于在工程内直接包含 GLTFSampleViewer 相关头文件，减少相对路径负担。

### Notes
- 无
## 2026-02-06

### Task
补充 RenderGraph 文档并调整编译选项

### Changes
- 新增 examples/GLTFSampleViewer/RenderGraph/RenderGraph.md 架构说明
- examples/CMakeLists.txt 中设置示例为 C++20，GLTFSampleViewer 启用 CRG_BUILD_STATIC

### Rationale
文档沉淀 RenderGraph 结构，便于后续接入；RenderGraph 以静态方式编译并使用更高标准以满足依赖。

### Notes
- 无
## 2026-02-06

### Task
接入 GLTFSampleViewer 最小 RenderGraph 渲染路径并修复链接错误

### Changes
- 在 VulkanGLTFSampleViewer 中加入 RenderGraph 生命周期与最小清屏 pass 执行路径
- 修正 `crg::GraphContext` 前向声明为 `struct`，解决 `FrameGraph::createPass` 的 LNK2019

### Rationale
先用最小路径验证 RenderGraph 提交链路，再通过类型声明一致性消除 MSVC 符号修饰不匹配导致的链接失败。

### Notes
- 已执行 `cmake --build build --target GLTFSampleViewer --config Debug`，构建通过
## 2026-02-06

### Task
修复最小 RenderGraph 模板下 swapchain 图像布局校验错误

### Changes
- 将 acquire 信号等待阶段从 `eColorAttachmentOutput` 改为 `eTransfer`
- 清屏前图像布局转换 oldLayout 改为 `VK_IMAGE_LAYOUT_UNDEFINED`

### Rationale
该模板首个访问是 Transfer，等待阶段必须覆盖 Transfer；同时首帧/回收帧布局不可假设为 PRESENT，使用 UNDEFINED 可避免布局不匹配。

### Notes
- 已执行 `cmake --build build --target GLTFSampleViewer --config Debug`，构建通过
## 2026-02-06

### Task
增强最小 RenderGraph 模板在窗口重建时的稳定性

### Changes
- 在 `windowResized()` 中增加 `destroyRenderGraph()`，重建后延迟重新初始化

### Rationale
交换链重建后旧命令缓存可能引用失效资源，先销毁再按需重建可避免潜在运行时错误。

### Notes
- 已执行 `cmake --build build --target GLTFSampleViewer --config Debug`，构建通过
## 2026-02-09

### Task
完整梳理 GLTFSampleViewer 内 RenderGraph 库代码并沉淀上手学习路径

### Changes
- 通读 `examples/GLTFSampleViewer/RenderGraph` 核心模块：`FrameGraph/GraphBuilder/RunnableGraph/RunnablePass/RecordContext/ResourceHandler/GraphContext`
- 补充梳理 `RunnablePasses` 族与 `PipelineHolder/RenderPassHolder` 的职责边界、生命周期与命令录制分工

### Rationale
先建立“构建期依赖图 + 运行期状态机 + 资源所有权”三层心智模型，再推进 GLTFSampleViewer 的 RenderGraph 演进，可减少布局/同步类问题反复试错。

### Notes
- 本次为调研与知识对齐，无额外代码行为变更
## 2026-02-09

### Task
修复最小 RenderGraph 模板中 `findEndPoints` 为空导致 pass 未执行的问题

### Changes
- 在 `initRenderGraph()` 中为 `ClearSwapchain` pass 增加 dummy buffer/view 资源
- 为 `ClearSwapchain` 声明 `addOutputTransferBuffer(...)`，确保 pass 被 GraphBuilder 识别并纳入可执行图

### Rationale
该 pass 仅在回调中直接录制 Vulkan 命令，未声明 attachment，导致 RenderGraph 无法从资源依赖推导出端点，最终图为空。最小增加一个输出 attachment 即可让调度链路生效。

### Notes
- Debug 构建受本机正在占用的 `build/bin/Debug/GLTFSampleViewer.exe` 影响（LNK1104）
- Release 构建已通过：`cmake --build build --target GLTFSampleViewer --config Release`
## 2026-02-09

### Task
Fix `vkAcquireNextImageKHR` semaphore reuse validation issue in the GLTF_USE_RENDERGRAPH path and document RG present sync semantics

### Changes
- Added `rgRunnable_->getFence().wait(UINT64_MAX)` before `prepareFrame()` in the RG path of `myRrenderFrame()`
- Moved RG initialization before `prepareFrame()` to avoid early-return after acquire when `rgRunnable_` is unavailable
- Added a note in `renderWithRenderGraph()` that `semaphores.renderComplete` is idle in RG mode and present waits on `rgComplete`

### Rationale
`presentComplete` is a binary semaphore; before reuse on the next acquire, the previous submitted wait operation must be completed. Waiting RG internal fence before `prepareFrame()` guarantees that condition and removes the pending-operation validation error.

### Notes
- Ran `cmake --build build --target GLTFSampleViewer --config Debug` successfully
## 2026-02-09

### Task
Migrate RenderGraph path from ClearSwapchain template pass to main RenderPass scene pass

### Changes
- Added `recordScenePasses(cmd, currentBuffer)` and reused it in both non-RG `drawScene()` and RG callback
- Replaced RG pass name `ClearSwapchain` with `MainRenderPass` and switched pipeline stage state to `eColorAttachmentOutput`
- Replaced RG callback function with `recordRenderGraphScene(...)` and removed manual clear/barrier path
- Updated RG acquire wait stage to `eColorAttachmentOutput`

### Rationale
This keeps one rendering implementation for both paths and removes the temporary clear-only template behavior, making RG path execute the same RenderPass workload as the normal path.

### Notes
- Ran `cmake --build build --target GLTFSampleViewer --config Debug` successfully
## 2026-02-09

### Task
Temporarily disable per-frame overlay update to avoid in-use buffer destruction during RenderGraph path

### Changes
- Commented out `updateOverlay()` call in `VulkanExampleBase::nextFrame()`
- Added in-code comment explaining this is a temporary workaround for RG/UI resource lifetime issue

### Rationale
Validation reports `vkDestroyBuffer` on a buffer still in use by `GLTFSampleViewer/Graph` command buffer when overlay resources are rebuilt each frame. Temporarily disabling overlay refresh avoids destroying resources with incomplete GPU usage.

### Notes
- This is a temporary workaround and must be reverted after proper RG/UI synchronization and lifetime handling is implemented
- Ran `cmake --build build --target GLTFSampleViewer --config Debug` successfully
## 2026-02-09

### Task
Relocate overlay update call from VulkanExampleBase frame loop to GLTFSampleViewer safe sync points

### Changes
- Removed per-frame `updateOverlay()` call from `VulkanExampleBase::nextFrame()`
- Changed `updateOverlay()` visibility to `protected` so derived examples can schedule it explicitly
- Added `updateOverlay()` in `VulkanGLTFSampleViewer::myRrenderFrame()` after safe waits:
  - RG path: after `rgRunnable_->getFence().wait(...)`
  - non-RG path: after `vkWaitForFences(...waitFences[currentBuffer]...)`

### Rationale
Overlay buffer rebuild may destroy buffers still referenced by submitted GPU work. Scheduling overlay update after explicit completion wait keeps buffer destruction outside in-use window while preserving normal overlay behavior.

### Notes
- Ran `cmake --build build --target GLTFSampleViewer --config Debug` successfully
## 2026-02-09

### Task
Remove dummy buffer endpoint in `initRenderGraph()` and keep RenderGraph endpoint discovery working

### Changes
- Replaced `RGDummyBuffer/RGDummyBufferView` + `addOutputTransferBuffer(...)` with an explicit RG color image/view endpoint (`RGGraphOutput`)
- Switched pass endpoint declaration to `pass.addOutputColourTarget(rgOutputView)` for `MainRenderPass`

### Rationale
`findEndPoints()` derives graph roots from pass attachments. Without an output attachment, the pass can be excluded. Using an explicit color output attachment keeps endpoint discovery valid while removing the dummy transfer buffer hack.

### Notes
- Ran `cmake --build build --target GLTFSampleViewer --config Debug` successfully
## 2026-02-09

### Task
Add multi-model groundwork and debug-label helper integration for GLTFSampleViewer

### Changes
- Added root-transform aware drawable queue APIs in `AnimatedModel`
- Added `GLTFDebugLabelHelper` for object naming and command buffer begin/end labels
- Switched scene update/load/draw path to aggregate over `sceneModels_`
- Added debug labels for swapchain/MSAA/opaque framebuffer resources and model textures/buffers

### Rationale
Shadow debugging requires rendering more than one model (e.g., main model + floor) and needs stable GPU labels to reduce RenderDoc/validation diagnosis cost.

### Notes
- Verified with `cmake -S . -B build` and `cmake --build build --target GLTFSampleViewer --config Debug`
## 2026-02-09

### Task
Add debug names for uniform buffers and shader modules

### Changes
- Named camera/light/environment uniform buffers in `applyDebugLabelsToSceneResources()`
- Named material uniform buffers for skybox and all scene models
- Named shader modules in `GLTFShaderManager` right after module creation

### Rationale
Improves RenderDoc and validation readability by making UBO and shader-module ownership visible in captures.

### Notes
- Verified with `cmake --build build --target GLTFSampleViewer --config Debug`
