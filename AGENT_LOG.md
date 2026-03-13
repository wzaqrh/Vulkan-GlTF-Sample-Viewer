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
? GLTFSampleViewer ? RenderGraph ???????

### Changes
- ? examples/CMakeLists.txt ?? GLTFSampleViewer ???? RenderGraph ? RunnablePasses ???
- ? RenderGraph ???????? source_group ?? VS ??

### Rationale
RenderGraph ???????????????????????????????????????

### Notes
- ?
## 2026-02-06

### Task
?? RenderGraph ? VS ????

### Changes
- ?? source_group(TREE ...) ? RunnablePasses ?? RenderGraph ??????

### Rationale
???????????????????? pass?

### Notes
- ?
## 2026-02-06

### Task
?? RenderGraph ? VS ??? RunnablePasses ???

### Changes
- RenderGraph ? RunnablePasses ????????? source_group
- RunnablePasses ??? RenderGraph\RunnablePasses

## 2026-03-09

### Task
为 vks 纹理上传链路引入异步命令抽象，并替换每次上传都阻塞等待的 flush 用法。

### Changes
- 在 `base/VulkanDevice.h` 与 `base/VulkanDevice.cpp` 新增 `CommandTask`、`submitCommandTask`、`waitCommandTask`、`collectCommandTasks`，支持命令提交后的完成回调。
- 保持 `flushCommandBuffer` 兼容：内部改为复用新命令抽象并等待指定任务完成。
- 在 `base/VulkanTexture.cpp` 将 `Texture2D`、`Texture2DArray`、`TextureCubeMap` 的 staging 上传路径改为 `submitCommandTask`，并用完成回调释放 `stagingBuffer/stagingMemory`。
- 在纹理加载入口与帧开始阶段调用 `collectCommandTasks(false)`，及时执行已完成任务的回调释放。

### Rationale
原实现每次纹理上传都 fence 等待，CPU 串行阻塞明显；改为异步提交后，GPU 仍按队列顺序执行拷贝与布局转换，staging 资源通过 fence 完成回调释放，减少同步开销并保证资源生命周期正确。

### Notes
- `cmake --build build --target GLTFSampleViewer --config Debug` 已通过；存在工程内既有的编码/PDB 警告，本次未处理。

### Rationale
???????? RunnablePasses ???? RenderGraph ?????? TREE ?????????

### Notes
- ?
## 2026-02-06

### Task
? GLTFSampleViewer ????????

### Changes
- ? CMakeLists.txt ??? examples/GLTFSampleViewer ? include_directories

### Rationale
?????????? GLTFSampleViewer ???????????????

### Notes
- ?
## 2026-02-06

### Task
?? RenderGraph ?????????

### Changes
- ?? examples/GLTFSampleViewer/RenderGraph/RenderGraph.md ????
- examples/CMakeLists.txt ?????? C++20?GLTFSampleViewer ?? CRG_BUILD_STATIC

### Rationale
???? RenderGraph ??????????RenderGraph ????????????????????

### Notes
- ?
## 2026-02-06

### Task
?? GLTFSampleViewer ?? RenderGraph ???????????

### Changes
- ? VulkanGLTFSampleViewer ??? RenderGraph ????????? pass ????
- ?? `crg::GraphContext` ????? `struct`??? `FrameGraph::createPass` ? LNK2019

### Rationale
???????? RenderGraph ????????????????? MSVC ???????????????

### Notes
- ??? `cmake --build build --target GLTFSampleViewer --config Debug`?????
## 2026-02-06

### Task
???? RenderGraph ??? swapchain ????????

### Changes
- ? acquire ??????? `eColorAttachmentOutput` ?? `eTransfer`
- ????????? oldLayout ?? `VK_IMAGE_LAYOUT_UNDEFINED`

### Rationale
???????? Transfer????????? Transfer?????/?????????? PRESENT??? UNDEFINED ?????????

### Notes
- ??? `cmake --build build --target GLTFSampleViewer --config Debug`?????
## 2026-02-06

### Task
???? RenderGraph ????????????

### Changes
- ? `windowResized()` ??? `destroyRenderGraph()`???????????

### Rationale
???????????????????????????????????????

### Notes
- ??? `cmake --build build --target GLTFSampleViewer --config Debug`?????
## 2026-02-09

### Task
???? GLTFSampleViewer ? RenderGraph ????????????

### Changes
- ?? `examples/GLTFSampleViewer/RenderGraph` ?????`FrameGraph/GraphBuilder/RunnableGraph/RunnablePass/RecordContext/ResourceHandler/GraphContext`
- ???? `RunnablePasses` ?? `PipelineHolder/RenderPassHolder` ?????????????????

### Rationale
?????????? + ?????? + ???????????????? GLTFSampleViewer ? RenderGraph ????????/??????????

### Notes
- ????????????????????
## 2026-02-09

### Task
???? RenderGraph ??? `findEndPoints` ???? pass ??????

### Changes
- ? `initRenderGraph()` ?? `ClearSwapchain` pass ?? dummy buffer/view ??
- ? `ClearSwapchain` ?? `addOutputTransferBuffer(...)`??? pass ? GraphBuilder ?????????

### Rationale
? pass ????????? Vulkan ?????? attachment??? RenderGraph ??????????????????????????? attachment ??????????

### Notes
- Debug ?????????? `build/bin/Debug/GLTFSampleViewer.exe` ???LNK1104?
- Release ??????`cmake --build build --target GLTFSampleViewer --config Release`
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
## 2026-02-09

### Task
修复 `AnimatedModel` 在空材质或材质索引越界时的崩溃，并抽取可预设的材质属性结构

### Changes
- 在 `Material` 中新增 `MaterialProperties`，统一承载 `params/textureIndexs/doubleSided`，并提供 `createPreset("matte/metal/fabric/velvet")`
- 在 `AnimatedModel::loadMaterials` 中为空材质模型自动创建默认材质，在 `loadNode/getDrawableQueueGroupByNode` 中将非法 `materialIndex` 归一化到默认材质
- 新增 `MaterialFactory::createDefaultMaterial(...)`，用于无 glTF 材质场景下的硬件资源创建与上传

### Rationale
glTF 允许 primitive 不绑定材质（`material = -1`），也可能出现索引越界数据。先保证运行稳定，再把材质参数收敛到结构体，便于后续做数据驱动和材质预设扩展。

### Notes
- 已执行 `cmake --build build --target GLTFSampleViewer --config Debug`，编译通过
## 2026-02-10

### Task
对齐默认材质实现到参考项目 `data/ResData_Material.cpp` 的默认与预设参数

### Changes
- 将 `MaterialProperties::createDefault()` 改为参考项目默认（偏塑料/皮革中性）参数组合
- 修正 `matte/metal/velvet` 预设参数，并新增 `silk(含 fabric 别名)/leather/shiny/wall` 预设
- 空材质回退从 `createDefaultMaterial("matte")` 改为 `createDefaultMaterial()`，并补充默认材质命名 `p3dmtl_<type>`

### Rationale
之前默认分支直接使用 glTF 原始初始化值（白色+金属1+粗糙1），与参考项目的“可用默认材质”策略不一致，导致空材质模型视觉偏差明显。

### Notes
- 已执行 `cmake --build build --target GLTFSampleViewer --config Debug`，编译通过
## 2026-02-09

### Task
将地板对齐逻辑改为“严格贴合主加载模型 AABB 底部”

### Changes
- `initScene()` 与 `reloadModel()` 中地板对齐目标从“所有非地板模型合并 AABB”改为“`sceneModels_[1]` 主模型 AABB”
- 将 `floorYOffset_` 默认值从 `-0.005f` 调整为 `0.0f`，保证默认情况下地板上表面正好位于模型底部

### Rationale
“加载模型下方”语义应绑定主模型本体，避免额外模型影响地板高度与范围；默认零偏移可减少调试干扰，确保几何关系可预期。

### Notes
- 已执行 `cmake --build build --target GLTFSampleViewer --config Debug`，编译通过
## 2026-02-09

### Task
Pre-add plane floor model and support XZ scaling for large test objects

### Changes
- Added `AnimatedModel::makeGroundTransformForTargetBBox(...)` to build floor transform from target bbox
- Always load `assets/models/plane.gltf` as `sceneModels_[0]` in `initScene()` and `reloadModel()`
- Moved main model to `sceneModels_[1]` and used non-floor scene bbox to drive floor transform
- Added `floorScaleXZ_` and `floorYOffset_` in viewer settings for floor stretching and Y offset

### Rationale
The floor should automatically fit object size while keeping manual XZ stretch control for large assets. Keeping floor at index 0 stabilizes later shadow/debug indexing assumptions.

### Notes
- Verified with `cmake --build build --target GLTFSampleViewer --config Debug`

## 2026-02-10

### Task
对比 `gltf2.frag` 与“参考 项目”后，先做默认材质路径下的 shader 稳健性修复。

### Changes
- 在 `gltf2_uniforms.glsl` 中将 `HAS_*_MAP` 改为仅接受合法 UV 集（`0/1`），并让 `HAS_*_UV_TRANSFORM` 绑定到对应 `HAS_*_MAP`。
- 在 `gltf2_functions.glsl` 新增 `getTexcoordBySet(int)`，所有 UV 采样入口统一改为非法值回退 `v_texcoord_0`。
- 回滚本轮非 shader 改动（`Material.*`），保留 `AnimatedModel::loadMaterials` 的 `createDefaultMaterial` 测试路径。

### Rationale
当前默认材质测试下最容易出现的问题是 UVSet 异常值触发未绑定纹理采样，表现为块状伪影。先在 shader 侧做输入约束和回退路径，可在不改材质加载流程的前提下提升稳定性。

### Notes
- 已执行 `python shaders/glsl/GLTFSampleViewer/compileshaders.py`，4/4 编译通过。
## 2026-02-10

### Task
修复 `gltf2` 中 `MaterialInfo` 未初始化导致的随机材质结果。

### Changes
- 启用 `initMaterialInfo()`，并在 `gltf2_main.glsl` 中改为 `MaterialInfo materialInfo = initMaterialInfo();`。
- 对齐参考实现，给 `MATERIAL_METALLICROUGHNESS/SHEEN/CLEARCOAT/IRIDESCENCE/DIFFUSE_TRANSMISSION/ANISOTROPY` 补齐 `else` 默认赋值。

### Rationale
`MATERIAL_*` 条件在当前实现是运行时表达式，条件不成立时若无默认路径会读取未定义成员，出现随机高光/块状伪影。先保证每条路径都有确定值。

### Notes
- 已执行 `python shaders/glsl/GLTFSampleViewer/compileshaders.py`，4/4 编译通过。
## 2026-02-10

### Task
修复地板对齐函数在缩放不为 1 时出现的远距离偏移问题。

### Changes
- 重写 `AnimatedModel::makeGroundTransformForTargetBBox(...)` 的变换计算：先围绕地板本地 AABB 中心缩放，再基于缩放后 AABB 计算平移。
- 对齐规则保持不变：XZ 对齐目标中心，Y 轴对齐目标 `min.y`（附加 `yOffset`）。

### Rationale
原实现使用“绕原点缩放 + 直接按缩放后中心推平移”，当模型几何中心与原点不一致时会把平移误放大。改为“绕 AABB 中心缩放”后，缩放与平移解耦，结果稳定且可预测。

### Notes
- 已执行 `cmake --build build --target GLTFSampleViewer --config Debug`，构建通过。
## 2026-02-10

### Task
修复 `AnimatedModel::getWorldBBox` 计算偏大问题，并对齐参考项目的按几何包围盒合并策略。

### Changes
- 将 `AnimatedModelNode::getWorldBBox()` 从 `node->bbox`（已做包围球近似）改为按 `mesh.primitives[].bbox` 逐个变换后合并。
- 子节点仍递归合并，`AnimatedModel::getWorldBBox()` 外层接口保持不变。

### Rationale
`loadNode()` 会把 `node->bbox` 球化，若直接用于世界包围盒会系统性放大结果。按 primitive 原始 bbox 合并可避免该误差，和参考项目的“以几何 bbox 为准”思路一致。

### Notes
- 已执行 `cmake --build build --target GLTFSampleViewer --config Debug`，构建通过。
## 2026-02-10

### Task
修复 `AnimatedModel` 中 primitive 包围盒未写回导致的世界包围盒错误。

### Changes
- 调整 `loadNode()` 中 `Primitive` 入队顺序：先计算并填充 `primitive.bbox`，再 `push_back` 到 `node->mesh.primitives`。
- 使 `AnimatedModelNode::getWorldBBox()` 按 `primitive.bbox` 合并时能够拿到有效数据。

### Rationale
原实现先 `push_back`，后续只修改了局部 `primitive`，未回写到容器，导致 `mesh.primitives[].bbox` 经常无效，进而影响地板对齐与场景包围盒。

### Notes
- 已执行 `cmake --build build --target GLTFSampleViewer --config Debug`，构建通过。
## 2026-02-10

### Task
整理模型重载流程并增加地板缩放的 UI 可调入口。

### Changes
- 在 `VulkanGLTFSampleViewer` 中新增 `rebuildSceneModels(...)` 与 `refreshSceneAfterModelReload(...)`，复用 `initScene()` 和 `reloadModel()` 的重复模型加载/场景刷新逻辑。
- 去掉地板对齐时的硬编码 `* 2.0f`，改为直接使用 `floorScaleXZ_`。
- 在 UI 中新增 `Floor Scale XZ` 与 `Floor Y Offset` 控件，参数变化后触发 `reloadModel()`。

### Rationale
当前 `initScene/reloadModel` 同步维护两份加载逻辑，后续改动容易遗漏。拆分为“模型重建 + 场景刷新”后，行为更一致，地板缩放参数也能通过 UI 直接验证与迭代。

### Notes
- 已执行 `cmake --build build --target GLTFSampleViewer --config Debug`，构建通过。

## 2026-02-10

### Task
提取模型加载复用逻辑，并为地板缩放增加 UI 可调参数。

### Changes
- 新增 `rebuildSceneModels(...)`，统一 floor/main/extra 模型重建、地板对齐与骨骼常量更新。
- 新增 `refreshSceneAfterModelReload(...)`，统一相机重建、transmission 检测、环境资源重载与描述符更新。
- `initScene()` 与 `reloadModel()` 改为调用上述复用函数，移除重复代码。
- 移除地板缩放硬编码 `* 2.0f`，改为直接使用 `floorScaleXZ_`。
- UI 增加 `Floor Scale XZ` 与 `Floor Y Offset`，参数改变后触发 `reloadModel()`。

### Rationale
把重复流程拆成“模型重建 + 场景刷新”两步，可减少后续功能迭代时的双份维护风险；地板缩放可视化调参可直接覆盖大模型测试场景。

### Notes
- 已执行 `cmake --build build --target GLTFSampleViewer --config Debug`，构建通过。

## 2026-02-10

### Task
修复地板缩放反复调整导致描述符池耗尽，以及 ImGui 面板悬停时相机误响应输入的问题。

### Changes
- 为 `descriptorPool` 启用 `VK_DESCRIPTOR_POOL_CREATE_FREE_DESCRIPTOR_SET_BIT`，并在 `Material/AnimatedModel/Camera/Light/Enviroment/ShadowPass` 销毁路径补齐 `vkFreeDescriptorSets`。
- 将相机输入拦截条件统一为 `ui.visible && ImGui::GetIO().WantCaptureMouse`，在 `mouseMoved/mouseWheeled` 提前返回，避免 UI 悬停时驱动 `userCamera_`。

### Rationale
反复 `reloadModel()` 会重复分配描述符集，若不显式释放会持续消耗池容量并触发 `VK_ERROR_OUT_OF_POOL_MEMORY`。输入侧使用 `WantCaptureMouse` 与 ImGui 交互语义一致，可避免 UI 与相机竞争鼠标事件。

### Notes
- 已执行 `cmake --build build --target GLTFSampleViewer --config Debug`，构建通过。
- 本次未提交 git，等待人工确认后再提交。

## 2026-02-10

### Task
统一 vkSafe 资源释放接口的空句柄兜底逻辑，移除调用侧对 descriptorPool 的重复判断。

### Changes
- 重构 `base/VulkanTools.h` 中 `vkSafeDestroy* / vkSafeFree*` 宏：支持可选第三参数、内部检查 `device/handle`，并统一置空句柄。
- 加强 `vkSafeFreeDescriptorSets`：内部处理 `device` 或 `descriptorPool` 为空的情况，避免调用点再写 `if (descriptorPool)`。
- 清理 `GLTFSampleViewer` 中相关调用点，去掉 `descriptorPool` 外层判断，保留必要的 `vulkanDevice_` 指针判空。

### Rationale
把空句柄防御收敛到 vkSafe 层可以减少重复分支，避免同类遗漏；同时兼容历史调用中的 `..., nullptr` 形式，降低改造成本并消除宏参数过多警告。

### Notes
- 已执行 `cmake --build build --target GLTFSampleViewer --config Debug`，构建通过。
- 无。

## 2026-02-10

### Task
为 GLTFSampleViewer 接入最小可用阴影链路：新增 shadow.glsl，并将 shadow map 应用于直射光。

### Changes
- 新增 `shaders/glsl/GLTFSampleViewer/shadow.glsl`，实现单张深度图的基础阴影采样（无 PCF/VSM/抗自阴影优化）。
- `gltf2.frag` 引入 `shadow.glsl`，在 `gltf2_main.glsl` 的直射光循环中对方向光应用阴影系数。
- 扩展 `LightUniforms`（新增 `u_ShadowViewProjection/u_ShadowEnabled/u_ShadowBias`）并同步到 GLSL `LightUniforms`。
- 扩展 `LightManager` 描述符布局：新增 `LIGHT_SHADOWMAP_BINDING` 采样器绑定，并提供 `setShadowMap(...)`。
- 在 `createShadowPassResources()` 中将 shadow depth 视图+采样器写入 Light 描述符；在 `updateShadowCamera()` 中更新并上传 shadow VP 矩阵与阴影参数。
- 重新编译 `gltf2.frag.spv`（以及同目录 shader），保证 `spv` 与 `glsl` 同步。

### Rationale
先打通“可见阴影”主干路径，优先验证资源绑定、矩阵空间与直射光叠乘是否正确，再逐步引入偏移优化、PCF/VSM 和级联等质量方案，能减少一次性改动带来的定位成本。

### Notes
- 已执行 `python shaders/glsl/GLTFSampleViewer/compileshaders.py`，5/5 编译通过。
- 已执行 `cmake --build build --target GLTFSampleViewer --config Debug`，构建通过。

## 2026-02-10

### Task
搭建阴影双路线骨架：先完整打通 PCF + NormalBias + RPDB + Pancaking，并预留 VSM 分支入口。

### Changes
- 扩展 `ConstantValue` 与 shader constant id：新增 `SHADOW_MODE`（`None/PCF/VSM`），默认 `PCF`。
- 扩展 `LightUniforms`（C++/GLSL 同步）：新增 `u_ShadowNormalBias`、`u_ShadowRpdb`、`u_ShadowPcfRadius`。
- 重写 `shadow.glsl`：实现 `PCF` 采样路径、NormalBias 与基于导数的 RPDB 组合偏移；保留 `VSM` 占位分支。
- 更新 `shadow_caster.vert`：增加 pancaking（将近平面外深度压到近平面）。
- UI 增加阴影配置入口：`Shadow Mode`、`Shadow Bias`、`Shadow NormalBias`、`Shadow RPDB`、`Shadow PCF Radius`。
- 重新编译 shader 并更新 `gltf2.frag.spv`、`shadow_caster.vert.spv`。

### Rationale
先把“路线切换能力 + PCF 工程可调参数”一次性搭好，后续接入 VSM 只需替换 `VSM` 分支与 moments 生产链路，避免再次改动主渲染/参数通道。

### Notes
- 已执行 `python shaders/glsl/GLTFSampleViewer/compileshaders.py`，5/5 通过。
- 已执行 `cmake --build build --target GLTFSampleViewer --config Debug`，构建通过。

## 2026-02-10

### Task
将阴影相机包围体改为“camera frustum 与场景可见包围盒交集”驱动，并按 light-space 深度执行 caster extrusion 与 pancaking。

### Changes
- 在 `VulkanGLTFSampleViewer.cpp` 增加 frustum 平面提取、AABB/frustum 相交判定、线段裁剪与交集点收集工具函数，用于构建 world-space receiver 点集。
- 重写 `updateShadowCamera()`：先收集 `camera frustum ∩ visible scene bbox` 的 receiver 点，再在 light-space 计算 `zNear_receiver/zFar_receiver`，执行 `zFar += casterExtrusion`，最后平移 light view 做 pancaking 并重建正交投影。

### Rationale
仅使用 frustum 或整场景 bbox 都会导致阴影体积过松；先在 world-space 做交集再转 light-space 取 min/max，可以更贴合可见接收体并稳定控制深度范围，后续再叠加 PCF/VSM 优化更可靠。

### Notes
- 已执行 `cmake --build build --target GLTFSampleViewer --config Debug`，构建通过。

## 2026-02-10

### Task
将阴影接收体改为“CPU 视锥剔除后的可见物体 AABB”驱动，不再做 frustum 与 AABB 的几何求交。

### Changes
- 重写 `updateShadowCamera()`：先用相机 VP 平面做 CPU frustum culling，收集 `sceneModels_` 的可见 world-space AABB，再用这些 AABB 的角点计算 light-space XY 与 `zNear_receiver/zFar_receiver`。
- 保留 `zFar = zFar_receiver + casterExtrusion` 与后续 pancaking（平移 light view，使 near 贴近 0）的流程。
- 删除此前用于 frustum/AABB 几何求交的线段裁剪与交点收集辅助代码，简化维护。

### Rationale
按可见物体 AABB 驱动可避免几何求交复杂度，同时保持“只关注相机可见接收体”的目标，便于后续迭代阴影稳定性和过滤策略。

### Notes
- 已执行 `cmake --build build --target GLTFSampleViewer --config Debug`，构建通过。

## 2026-02-10

### Task
将 GLTFSampleViewer 的阴影相关实现从主文件拆分到独立编译单元，降低 `VulkanGLTFSampleViewer.cpp` 体积与耦合。

### Changes
- 新增 `examples/GLTFSampleViewer/VulkanGLTFSampleViewerShadow.cpp`，集中实现 `ShadowPassResources::destroy`、`createShadowPassResources()`、`updateShadowCamera()`、`recordShadowCasterPass()` 及阴影专用辅助函数。
- 从 `examples/GLTFSampleViewer/VulkanGLTFSampleViewer.cpp` 移除上述阴影实现，仅保留非阴影主流程逻辑。
- 修复拆分过程中的函数遗漏，恢复 `reloadEnviroment()`、`reloadModel()`、`preparePipelines()` 的主文件实现。

### Rationale
阴影链路包含资源创建、相机拟合、pass 录制等完整子系统，单独落在一个 `.cpp` 更便于后续继续扩展 PCF/VSM/CSM，减少主渲染文件阅读与修改成本。

### Notes
- 已执行 `cmake -S . -B build` 与 `cmake --build build --target GLTFSampleViewer --config Debug`，构建通过。

## 2026-02-10

### Task
将 `VulkanGLTFSampleViewer` 的渲染主流程提取到独立源文件，降低主文件耦合度并修复拆分后的构建链路。

### Changes
- 新增 `examples/GLTFSampleViewer/VulkanGLTFSampleViewerRender.cpp`，集中承载 `prepare/buildCommandBuffers/drawScene/updateScene/render` 与 RenderGraph 相关录制和提交逻辑。
- 从 `examples/GLTFSampleViewer/VulkanGLTFSampleViewer.cpp` 移除对应实现，仅保留场景加载、输入处理、资源构建等非渲染主循环逻辑。
- 重新执行 CMake configure 与 `--clean-first` 全量重编，确保新增 `.cpp` 被工程纳入并生成可执行文件。

### Rationale
渲染主循环和场景管理/初始化职责分离后，后续继续拆阴影、后处理、RenderGraph 子路径时更容易定位改动范围，也能减少单文件冲突风险。

### Notes
- 已执行 `cmake -S . -B build` 与 `cmake --build build --target GLTFSampleViewer --config Debug --clean-first`，构建通过。

## 2026-02-10

### Task
为阴影相机接入 Texel Snapping（稳定 XY）与 Z 方向滞回稳定，减少阴影抖动与闪烁。

### Changes
- 在 `updateShadowCamera()` 中新增正交包围盒 Texel 对齐：按阴影分辨率计算 texel 步长并对齐中心。
- 新增 Z 滞回逻辑：near/far 收紧慢、放松快，并加入小阈值死区抑制逐帧微抖。
- 在 `ShadowPassResources` 中增加上一帧 Z 状态缓存，并在资源销毁时重置状态。

### Rationale
阴影稳定性主要受两类抖动影响：XY 方向亚像素漂移和 Z 范围帧间跳变。前者通过 texel 网格对齐消除，后者通过滞回限制收紧速度，能在不改变现有阴影管线结构的前提下提升稳定性。

### Notes
- 已执行 `cmake --build build --target GLTFSampleViewer --config Debug`，构建通过。

## 2026-02-10

### Task
为阴影稳定策略增加 UI 可调参数，并将 Settings 面板拆分为渲染与模型两类。

### Changes
- 在 `VulkanGLTFSampleViewer` 增加阴影稳定参数成员（Texel Snapping 与 Z Hysteresis 及其细分参数）。
- `updateShadowCamera()` 改为使用可配置滞回参数，并支持按开关启用/禁用 Texel Snapping 与 Z Hysteresis。
- `OnUpdateUIOverlay()` 中将 `Settings` 拆分为 `Rendering` 与 `Model` 两个子区块。
- 修复动画下拉框变量误用，改为正确使用 `animationIndex`。

### Rationale
阴影稳定参数需要在不同模型尺度和相机行为下调参验证；同时将设置按职责分组可显著降低维护成本和误操作概率。

### Notes
- 已执行 `cmake --build build --target GLTFSampleViewer --config Debug`，构建通过。

## 2026-02-10

### Task
将 UI 面板结构从单一 `Settings` 改为 `Rendering`、`Model`、`Validation` 并列。

### Changes
- 移除 `Settings` 外层 header。
- 将渲染配置放到 `Rendering`，模型与地板配置放到 `Model`，校验配置保持在 `Validation`。
- 保留并对齐原有触发逻辑：管线重建、环境重载、模型重载、阴影滞回状态重置。

### Rationale
并列结构减少折叠层级，调试时更直接，且后续扩展分区更清晰。

### Notes
- 已执行 `cmake --build build --target GLTFSampleViewer --config Debug`，构建通过。

## 2026-02-10

### Task
拆分阴影设置为独立专栏，并新增 Lights 专栏支持多灯子栏目调参。

### Changes
- 将阴影相关参数从 Rendering 中拆出，新增独立 `Shadow` header。
- 新增 `Lights` header，支持 `Light Count` 调整，并按每个光源生成 `Light i` 子栏目。
- 在每个光源子栏目提供类型、颜色、强度、方向/位置、范围、聚光锥参数编辑。

### Rationale
将阴影与通用渲染参数分离后，面板职责更清晰；按光源分组能直接定位和调试单灯行为，便于后续阴影/光照联调。

### Notes
- 已执行 `cmake --build build --target GLTFSampleViewer --config Debug`，构建通过。

## 2026-02-10

### Task
完成 CSM 阴影主链路接入（不做级联过渡），打通 C++ 资源路径与 GLSL 采样路径。

### Changes
- 重写 `VulkanGLTFSampleViewerShadow.cpp`：改为深度数组贴图、每级 framebuffer/相机 UBO、逐级录制 shadow caster pass。
- `updateShadowCamera()` 改为按级联计算 split、可见物体 AABB 驱动 receiver、支持 texel snapping 与每级 Z hysteresis。
- 对齐 C++/GLSL `LightUniforms` 的 CSM 字段，并补齐 16 字节对齐填充。
- UI `Shadow` 栏新增级联参数（`Shadow Cascades`、`Shadow Split Lambda`、`Shadow Max Distance`），并改为重置级联滞回状态数组。
- 清理 `shadow_caster.vert` 中乱码注释，重新编译 `GLTFSampleViewer` shader。

### Rationale
先把 CSM 的资源生命周期、矩阵更新和采样路径全部闭环，保证后续再叠加 PCF/VSM 细节和稳定化策略时不需要返工底层结构。

### Notes
- 已执行 `cmake --build build --target GLTFSampleViewer --config Debug`，构建通过。
- 已执行 `python shaders/glsl/GLTFSampleViewer/compileshaders.py`，编译通过。

## 2026-02-11

### Task
完成 CSM 第二步：加入 PCF 质量档位、按级联的 NormalBias/RPDB 参数分级、级联可视化调试通道。

### Changes
- 扩展 `LightUniforms`（C++/GLSL 同步）：新增 `u_ShadowPcfQuality` 与 `u_ShadowCascadeBiasScale`，并调整字段布局保证 16 字节对齐。
- 阴影采样改造：`shadow.glsl` 增加 PCF 质量档位半径限制（Low/Medium/High）与按级联插值的 NormalBias/RPDB 缩放。
- 新增 `gltf2_debug.glsl`，将调试逻辑独立；添加 `DEBUG_SHADOW_CASCADE` 通道并在 `gltf2_main.glsl` 输出级联灰阶（cascade0=0.25, cascade3=1.0）。
- UI 增加阴影调参入口：`Shadow PCF Quality`、`NormalBias Near/Far Scale`、`RPDB Near/Far Scale`，并在 Debug 列表加入 `Shadow Cascade`。

### Rationale
先把“阴影质量控制参数”和“可视化验证通道”补齐，可以在不引入过渡混合与 VSM 实现细节的前提下稳定迭代 CSM 质量与参数策略。

### Notes
- 已执行 `python shaders/glsl/GLTFSampleViewer/compileshaders.py`，通过。
- 已执行 `cmake --build build --target GLTFSampleViewer --config Debug`，通过。

## 2026-02-11

### Task
修复 CSM 阴影漏光排查中的两项基线问题：级联越界回退与 shadow caster 剔除策略。

### Changes
- `shadow.glsl` 中 `calculateDirectionalShadow()` 改为从命中级联向更远级联回退采样，越界时继续尝试而不是直接返回全亮。
- `VulkanGLTFSampleViewerShadow.cpp` 中 shadow caster 栅格状态改为 `VK_CULL_MODE_NONE`，用于先排除背面剔除导致的投影缺失。

### Rationale
当前漏光现象优先怀疑级联边界覆盖与投影几何剔除，先建立“覆盖优先、不过早判亮”的采样路径和“不过滤背面”的保守投影路径，便于收敛根因。

### Notes
- 已执行 `python shaders/glsl/GLTFSampleViewer/compileshaders.py`，通过。
- 首次构建遇到 `LNK1168`（可执行文件占用），结束运行中的 `GLTFSampleViewer.exe` 后，`cmake --build build --target GLTFSampleViewer --config Debug` 通过。

## 2026-02-11

### Task
修复 CSM 级联交界处仍然出现的细线漏光问题（接缝缝合）。

### Changes
- 重写 `shadow.glsl` 的级联采样流程：新增 `evaluateCascadeShadow(...)`，先做有效级联回退，再在 split 邻域采样相邻级联并取 `min`。
- 新增 `getCascadeStitchBand(...)`，按级联深度跨度计算接缝检测带宽，专门处理交界处判定跳变。
- 维持 shadow caster 的 `VK_CULL_MODE_NONE` 基线配置，避免投影端剔除干扰接缝定位。

### Rationale
该细线位于 cascade 交界，核心不是单级 bias，而是级联切换瞬间两级结果不一致导致的“亮缝”。在交界带同时采样相邻级联并取更保守结果，可在不做渐变混合的前提下去掉漏光缝。

### Notes
- 已执行 `python shaders/glsl/GLTFSampleViewer/compileshaders.py`，通过。
- 已执行 `cmake --build build --target GLTFSampleViewer --config Debug`，通过。

## 2026-02-11

### Task
重构 `createShadowPassResources`，将阴影资源创建细节下沉到 `ShadowPassResources` 成员函数，保留主干流程可读性。

### Changes
- 在 `ShadowPassResources` 新增分阶段创建函数：深度图像/视图、采样器、RenderPass、Framebuffer、级联相机资源、PipelineLayout、Pipeline，以及 debug label 应用函数。
- `VulkanGLTFSampleViewer::createShadowPassResources()` 改为流程编排：销毁并重建 shadow 资源、更新 light 的 shadow map 绑定、创建相机/管线资源、更新阴影相机。
- 保持 camera/light 逻辑在 viewer 侧，shadow 资源细节集中在 `ShadowPassResources`，避免主函数混入大段 Vulkan 初始化细节。

### Rationale
当前函数承担了“资源创建 + 业务编排”两类职责，维护时难以快速定位阴影资源问题。拆分后主干只表达阶段顺序，底层细节在资源对象内集中管理，后续改 map size、renderpass 依赖、pipeline 状态时风险更低。

### Notes
- 已执行 `cmake --build build --target GLTFSampleViewer --config Debug`，构建通过。

## 2026-02-11

### Task
将阴影可见性裁剪从局部 frustum 实现切换为 `base/frustum.hpp`，并补齐该基础库对 Vulkan NDC 与 AABB 的支持。

### Changes
- 改造 `base/frustum.hpp`：新增 `#pragma once`、按 `GLM_DEPTH_CLIP_SPACE` 区分近平面提取、增加 `checkAABB(min, max)`、法线归一化增加零长度保护。
- `VulkanGLTFSampleViewerShadow.cpp` 引入 `vks::Frustum`，移除本地 `FrustumPlane/buildFrustumPlanes/intersectsFrustumAndBBox` 实现。
- `updateShadowCamera()` 中改为使用 `cameraFrustum.update(vp)` + `checkAABB(worldBBox.min, worldBBox.max)` 进行 CPU 可见性筛选。

### Rationale
统一使用 base 层 frustum 可以减少重复实现，并避免同一工程内出现两套近平面/NDC 语义。此次改造明确对齐 Vulkan 常用 `z=[0,1]`，同时保留 `z=[-1,1]` 分支，便于后续复用。

### Notes
- 已执行 `cmake --build build --target GLTFSampleViewer --config Debug`，构建通过。

## 2026-02-11

### Task
将阴影代码中的 `getBBoxCorners` 工具函数收敛为 `BoundingBox` 成员能力。

### Changes
- 在 `BoundingBox` 新增 `corners()` 声明与实现（`BoundingBox.cpp`）。
- `VulkanGLTFSampleViewerShadow.cpp` 删除局部 `getBBoxCorners`，改为调用 `bbox.corners()`。
- 新增源文件后重新执行 CMake 生成，确保编译系统纳入 `BoundingBox.cpp`。

### Rationale
AABB 八角点属于边界盒本体能力，放在 `BoundingBox` 上更利于复用，也能减少阴影模块内局部几何工具函数堆积。

### Notes
- 已执行 `cmake -S . -B build` 与 `cmake --build build --target GLTFSampleViewer --config Debug`，构建通过。
## 2026-02-11

### Task
在不改动非 RG 路径 `recordScenePasses` 的前提下，新增 RenderGraph 过渡路径的 Shadow/Opaque/Main 三段 pass。

### Changes
- 在 `VulkanGLTFSampleViewer` 新增 `recordRenderGraphShadowPass`、`recordRenderGraphOpaquePass`、`recordRenderGraphMainPass` 三个函数声明与实现。
- 在 `initRenderGraph` 中新增 `ShadowPass -> OpaquePass -> MainRenderPass` 三段式 pass 连接，并用 transfer token attachment 显式建立依赖顺序。
- 保留 `recordScenePasses` 原实现不动；RG 路径通过新增回调复用现有 shadow/opaque/main 绘制逻辑。

### Rationale
当前阶段目标是“增量迁移”而非一次性替换。先把 pass 顺序、职责与依赖在 RG 中显式化，能够降低后续把 barrier/资源状态进一步内收进 RG 的风险，同时不影响非 RG 路径稳定性。

### Notes
- 已执行 `cmake --build build --target GLTFSampleViewer --config Debug`，构建通过。
## 2026-02-11

### Task
整理 `VulkanGLTFSampleViewer.cpp` 结构，按职责分区提升可读性。

### Changes
- 为该文件新增 `#pragma region` 分区：生命周期、初始化与设备能力、渲染准备、场景加载辅助函数、场景管理、管线与阴影、窗口与输入。
- 保持原有函数实现与调用关系不变，仅做结构重排与分组。
- 补回 `RenderGraph` 必要头文件（用于 `unique_ptr` 完整类型销毁），确保构建稳定。

### Rationale
当前文件函数数量较多、职责混杂，先做“无行为变化”的结构化整理，后续继续拆分时能更清晰地定位模块边界并降低维护成本。

### Notes
- 已执行 `cmake --build build --target GLTFSampleViewer --config Debug`，构建通过。
## 2026-02-11

### Task
统一 `#pragma region` 标题为英文，避免 VS 在中文标题下出现兼容性问题。

### Changes
- 将 `examples/GLTFSampleViewer/VulkanGLTFSampleViewer.cpp` 内所有中文 region 标题改为英文。
- 保持函数实现与逻辑不变，仅调整区域标题文本。

### Rationale
region 标题属于编辑器导航辅助信息，不应引入潜在编码/显示差异；统一英文可降低 IDE 解析与显示异常风险。

### Notes
- 已执行 `cmake --build build --target GLTFSampleViewer --config Debug`，构建通过。
## 2026-02-11

### Task
让 RG 路径接管 transmission 颜色图的布局迁移，移除 `recordRenderGraphOpaquePass` 手写 barrier。

### Changes
- 在 `RenderGraph::ResourceHandler` 新增外部图像导入接口 `importImage(ImageId, VkImage)`，并在销毁阶段区分导入图与内部创建图，避免错误释放外部 `VkImage`。
- 在 `initRenderGraph()` 中把 `opaqueFramebuffer` 的 transmission 颜色附件导入 RG，建立 `OpaquePass` 输出颜色目标与 `MainPass` sampled 输入依赖。
- 删除 `recordRenderGraphOpaquePass()` 内对 transmission 图的 `insertImageMemoryBarrier`。
- 在 `refreshSceneAfterModelReload()` 增加 `hasTransmission_` 变化检测，变化时销毁 RG 以强制按新场景状态重建图。

### Rationale
要让 RG 真正承担资源状态管理，关键是把真实读写资源纳入图依赖；仅靠 token pass 顺序无法替代图像布局迁移。导入外部图后，RG 才能在 pass 边界自动生成颜色写入到采样读取的过渡。

### Notes
- 已执行 `cmake --build build --target GLTFSampleViewer --config Debug`，构建通过。
## 2026-02-11

### Task
为 GLTFSampleViewer 接入可用的 VSM 阴影路径（替换原占位实现）。

### Changes
- 阴影资源从“仅深度”扩展为“Depth + Moments”双附件：新增 moments 数组图像/视图并改造 shadow render pass、framebuffer、pipeline（新增 `shadow_caster.frag` 输出 moments）。
- `LightUniforms` 与 GLSL 同步新增 VSM 参数：`u_ShadowVsmMinVariance`、`u_ShadowVsmLightBleedReduction`，并在 UI 暴露调参入口。
- `shadow.glsl` 实现真实 VSM 采样（Chebyshev 上界 + light bleeding reduction），移除 placeholder。
- 根据 `shadowMode` 绑定阴影贴图：PCF 绑定 depth array，VSM 绑定 moments array。
- 更新 `compileshaders.py`，纳入 `shadow_caster.frag` 编译，并重新生成 SPV。

### Rationale
VSM 需要 moments 纹理而不是深度比较纹理，因此必须在阴影 pass 产出 moments 并在光照 pass 采样同一资源。把参数放入 `LightUniforms` 可在不改 shader 结构的前提下做质量与漏光权衡调优。

### Notes
- 已执行 `cmake --build build --target GLTFSampleViewer --config Debug`，构建通过。
- 已执行 `python shaders/glsl/GLTFSampleViewer/compileshaders.py`，编译通过。

## 2026-02-11

### Task
Ϊ VSM Ӱ˫ͨģBlurX + BlurY

### Changes
-  `ShadowPassResources`  VSM ģԴм moments ͼblur render passblur framebuffersblur descriptor setsblur pipelines
-  `recordVsmBlurPass()` `recordShadowCasterPass()` ִÿ BlurX  BlurY
-  `shadow_blur.vert``shadow_blur.frag`  `compileshaders.py`ɶӦ SPV

### Rationale
VSM ԭʼ moments ᵼӰԵȶԲ˫ͨģڳɱɿصǰӰ PCF/VSM ܹ䡣

### Notes
- ǰ blur 뾶̶Ϊ 2ٱ¶ UI Ρ

## 2026-02-11

### Task
޸ GLTFSampleViewer δ mipmap 

### Changes
- չ `Texture2D::fromBuffer`ѡ `generateMipmaps`֧ϴ level0 ͨ blit  mip 
-  `generateMipmaps` ʽԹ̬ `mipLevels`ͬ image usagesampler `maxLod`image view `levelCount`
-  `AnimatedModel::loadTextures`  `fromBuffer` ʱ mipmap ɣ glTF ·

### Rationale
ǰ level0Զ׳˸;ݡΪ glTF  mip ȶԺͻʣͬʱ·ĬΪ䡣

### Notes
- ֤`cmake --build build --target GLTFSampleViewer --config Debug` ͨ
## 2026-02-26

### Task
ǨƲοĿ SMAA ɫ GLTFSampleViewer֤ɶ SPV

### Changes
- ӲοĿǨ `SMAA.h` ׶ shaderEdgeDetection / BlendWeight / Neighborhood `shaders/glsl/GLTFSampleViewer`
- Ǩƺ fragment shader С䣺Ƴǰ̲ڵ include 󶨣Ϊʽ `set/binding` SMAA 㷨á
-  `compileshaders.py` SMAA  shader 룬ɶӦ `.spv`
- ͬǨ `AreaTex.h``SearchTex.h`  `examples/GLTFSampleViewer/SMAA`Ϊ runtime Դ׼

### Rationale
ɡ㷨ɫ + Դģ塱ز֤ͨɽ۽Ⱦ·ߣrender pass / descriptor / framebufferǷ shader ⡣

### Notes
- νǨ SMAA shaderδʱ pass ·

## 2026-02-26

### Task
Integrated SMAA runtime passes in GLTFSampleViewer and added DEBUG visual channels.

### Changes
- Added `VulkanGLTFSampleViewerSMAA.cpp` for SMAA resource creation and pass recording.
- Wired SMAA into render paths (scene -> edge -> blend -> final compose).
- Added debug channels `DEBUG_SMAA_SCENE/EDGE/BLEND/FINAL` and exposed them in UI.
- Added `SMAADebugDisplay.vert/.frag` and updated shader compile list.

### Rationale
Enable end-to-end SMAA with direct visibility of intermediate buffers for faster debugging.

### Notes
- Verified with `cmake -S . -B build` and `cmake --build build --target GLTFSampleViewer --config Debug`.

## 2026-02-26

### Task
Split SMAA in RenderGraph path into explicit passes instead of embedding all three stages inside Main pass.

### Changes
- Added `recordSmaaEdgePass`, `recordSmaaBlendPass`, `recordSmaaResolvePass`; kept `recordSmaaPasses` as non-RG wrapper.
- Replaced `recordRenderGraphMainPass` with `recordRenderGraphMainScenePass` and added RG callbacks for SMAA edge/blend/resolve.
- Extended `initRenderGraph` pass chain to `MainScenePass -> SmaaEdgePass -> SmaaBlendPass -> SmaaResolvePass` using transfer tokens.

### Rationale
This makes RG pass responsibilities explicit and prepares later migration where RG can fully own pass-level dependencies and transitions.

### Notes
- Verified with `cmake --build build --target GLTFSampleViewer --config Debug`.

## 2026-02-26

### Task
Fix RenderPass compatibility validation error in SMAA scene rendering path.

### Changes
- Aligned `SMAA.Scene.RenderPass` external->subpass dependencies with `MainScene.RenderPass` to satisfy pipeline/render pass compatibility checks.
- Added explicit image memory barriers before SMAA edge detection to make Scene color/depth writes visible to fragment sampling.

### Rationale
The sky/model graphics pipelines are created against `MainScene.RenderPass`; using them inside `SMAA.Scene.RenderPass` requires render-pass compatibility.

### Notes
- Kept default `sampleCount_` setting unchanged as requested (1-bit for SMAA debugging).
- Verified build: `cmake --build build --target GLTFSampleViewer --config Debug`.

## 2026-02-26

### Task
Rename SMAA shader filenames and move tone mapping/gamma to SMAA neighborhood resolve stage.

### Changes
- Renamed shader files from `MSAA*` to `SMAA*` and updated compile script + pipeline shader names.
- Updated SMAA push constants to carry exposure and tone-map mode into resolve shader.
- Added tone mapping functions into `SMAANeighborhoodBlending.frag` and apply tone-map/gamma in resolve output.
- When SMAA is enabled, scene pass now uses `TONEMAP_LINEAR` pipelines so post tone-map happens in SMAA resolve.

### Rationale
SMAA should work on linear scene color and produce final display-referred output at resolve, so aliasing is reduced before tone-map/gamma conversion.

### Notes
- Kept default `sampleCount_` unchanged (1-bit) as requested for SMAA debugging.
- Verified with `python shaders/glsl/GLTFSampleViewer/compileshaders.py` and `cmake --build build --target GLTFSampleViewer --config Debug`.

## 2026-02-26

### Task
Extract a shared `tonemapping.glsl` and reuse it in glTF and SMAA resolve shaders.

### Changes
- Added `shaders/glsl/GLTFSampleViewer/tonemapping.glsl` with shared tonemap/gamma helpers.
- Updated `gltf2_header.glsl` to include `tonemapping.glsl` and keep only local wrappers/conversions.
- Updated `SMAANeighborhoodBlending.frag` to include `tonemapping.glsl` and call `toneMapWithExposure`.

### Rationale
Keep one tone-mapping implementation to avoid drift between main shading and SMAA resolve path.

### Notes
- Verified with shader compile script and Debug build.

## 2026-02-26

### Task
?? gltf2 ???????????????????????? `gltf2_header.glsl` ???

### Changes
- ?? `shaders/glsl/GLTFSampleViewer/gltf2_constants.glsl`????? ID?set/binding??????????
- ?? `shaders/glsl/GLTFSampleViewer/common_functions.glsl`??? `sRGBToLinear`?`toneMap` ????????????
- ?? `shaders/glsl/GLTFSampleViewer/debug.hlsl`??? DEBUG ???????????????
- ?? `shaders/glsl/GLTFSampleViewer/gltf2.frag` ? include ????? `gltf2_header.glsl`?`gltf2_debug.glsl`?
- ???? GLSL?`python shaders/glsl/GLTFSampleViewer/compileshaders.py` ???

### Rationale
????/??/?????????? include????????????????????????????

### Notes
- `debug.hlsl` ??? GLSL include ?????

## 2026-02-26

### Task
???? resize ? GLTFSampleViewer ????????

### Changes
- ? `VulkanExampleBase::windowResize` ?? `virtual`???????? resize ???
- ? `VulkanGLTFSampleViewer` ??? `windowResize()`???? RenderGraph???????? swapchain ? framebuffer?
- ? `Camera1` ?? `updateAspectRatio(float)`?? `windowResized()` ????????????????? UBO?
- ?? `windowResized()` ?? transmission/SMAA ?????????

### Rationale
resize ???????? swapchain ???????????????? aspect???????????????????????????????????????????

### Notes
- ??? `cmake --build build --target GLTFSampleViewer --config Debug` ?????

## 2026-02-26

### Task
?? GLTFSampleViewer ? resize ???????? fence ?????? swapchain ?????

### Changes
- `VulkanGLTFSampleViewer::windowResize()` ??????????? `VulkanExampleBase::windowResize()`?
- ?? `GLTF_USE_RENDERGRAPH` ???
  - RG ???? `rgRunnable` ?? fence?
  - ? RG ???? `waitFences` ?? fence?
- ?????????`swapChain.create`?depthStencil ???framebuffer ???overlay resize?
- ? RG ???? command buffer ? wait fence ???????? swapchain image ???
- ???? `getDestWidth()/getDestHeight()` ?????????????????

### Rationale
resize ??????? GPU ??????????? swapchain ???????????????? fence ???????? resize ???????????

### Notes
- ???????`cmake --build build --target GLTFSampleViewer --config Debug`?

## 2026-02-26

### Task
? `GLTF_USE_RENDERGRAPH` ???? transmission ????????? `opaqueFramebuffer_` ???

### Changes
- ? `VulkanGLTFSampleViewer.cpp` ?? `GetTransmissionAttachment`????? transmission ?????
- ? `refreshSceneAfterModelReload`?`reloadEnviroment`?`windowResized` ?? `#if !GLTF_USE_RENDERGRAPH / #else` ???????? RG ? RG ?????
- ?? RG ???? `opaqueFramebuffer_` ????????????????????????

### Rationale
?? RG ????? transmission ????????????????????????????????? `opaqueFramebuffer_` ??????

### Notes
- ??????`cmake --build build --target GLTFSampleViewer --config Debug`?

## 2026-02-26

### Task
????????? RG ?????? GLTFSampleViewer ?????? `GLTF_USE_RENDERGRAPH` ???

### Changes
- `VulkanGLTFSampleViewerRender.cpp` ? `myRrenderFrame` ????? RG ?????? RG ?????
- `VulkanGLTFSampleViewer.cpp` ??? `buildCommandBuffers`????????????? resize ??? `GLTF_USE_RENDERGRAPH` ?????
- `windowResize` ??? RG ?????????? RG fence??? swapchain/depth/framebuffer????????????
- ?? `opaqueFramebuffer_` ???????????????? transmission ?????

### Rationale
??????????? RG ????????????????????????????????????????????? transmission ? RG ?????????

### Notes
- ???????`cmake --build build --target GLTFSampleViewer --config Debug`?

## 2026-02-26

### Task
???? RenderGraph ????????????? framebuffer ????????

### Changes
- ? `Enviroment` ??? `EnvTransmissionSource`?? `VkImage/VkFormat/VkImageLayout` ?? transmission ???
- `Enviroment::load` ???? `EnvTransmissionSource`????? `vks::FramebufferAttachment`?
- `VulkanGLTFSampleViewer` ?? `GetTransmissionSource`????????????????????????

### Rationale
RG ????????????????????????? transmission ????? Vulkan ????????????????????

### Notes
- ????????`cmake --build build --target GLTFSampleViewer --config Debug`?

## 2026-02-26

### Task
???? RG ??? `opaqueFramebuffer_` ???????? transmission ???

### Changes
- ?? `rgTransmissionFramebuffer_` ? `createRgTransmissionFramebuffer()`??? RG ? transmission ????
- `refreshSceneAfterModelReload`?`reloadEnviroment`?`windowResized` ???? `rgTransmissionFramebuffer_` ?? transmission ???
- `recordRenderGraphOpaquePass` ? `initRenderGraph` ? transmission import ???? `rgTransmissionFramebuffer_`????? `opaqueFramebuffer_`?

### Rationale
?? RG ? transmission ????? legacy opaque ???????????????????? RG ?????????????

### Notes
- ????????`cmake --build build --target GLTFSampleViewer --config Debug`?

## 2026-02-26

### Task
? legacy ????? `opaqueFramebuffer_` ???????????????? RG ?????

### Changes
- ? `VulkanGLTFSampleViewer.h` ?? `opaqueFramebuffer_`?`createOpaqueFramebuffer`?`recordScenePasses/drawScene` ? `#if !GLTF_USE_RENDERGRAPH` ???
- ? `VulkanGLTFSampleViewer.cpp` ?? `opaqueFramebuffer_` ?????? `createOpaqueFramebuffer()` ???????? RG ?????
- ?? `recordScenePasses` ??????????? RG ???????

### Rationale
???????? RG?legacy ????????????????????????????????????????? legacy ?????

### Notes
- ??? `GLTF_USE_RENDERGRAPH=1` ? `=0` ?????????????

## 2026-02-26

### Task
? `VulkanExampleBase` ??? `renderPass` ????? UI ????? GLTFSampleViewer ??????????

### Changes
- `base/vulkanexamplebase.h` ?????? `uiRenderPass`?????? `base/vulkanexamplebase.cpp` ????????????
- `base/VulkanRaytracingSample.cpp` ?????? `uiRenderPass`??? base ?????
- `examples/GLTFSampleViewer/VulkanGLTFSampleViewer.h` ?? `MainPassResources`??? viewer ??? `mainPass_.renderPass` ??????????
- `VulkanGLTFSampleViewer.cpp` ???????? `uiRenderPass` ??? `mainPass_.renderPass`??? ImGui ?????
- `VulkanGLTFSampleViewerRender.cpp`?`VulkanGLTFSampleViewerSMAA.cpp` ????????????? `mainPass_.renderPass`?

### Rationale
? base ? RenderPass ????? UI ????GLTFSampleViewer ??????????????????? Main/SMAA/RG ?????????

### Notes
- ????????`cmake --build build --target GLTFSampleViewer --config Debug`?


## 2026-02-26

### Task
?????? resize ?????????????????????????

### Changes
- ? `VulkanExampleBase` ?? `tryPrepareFrame()`?? `vkAcquireNextImageKHR` ?? `OUT_OF_DATE/SUBOPTIMAL` ?????????????????
- ?? `prepareFrame()` ?????????? `tryPrepareFrame()`?
- ?? Win32 ?????`WM_SIZE` ???????????????/?????????`WM_EXITSIZEMOVE` ?????? `windowResize()`?
- `VulkanGLTFSampleViewer::myRrenderFrame()` ???? `tryPrepareFrame()`???????????????? swapchain ??????

### Rationale
??????????? `WM_SIZE`??????? swapchain ???????????????????????? acquire ???????????????????????

### Notes
- ??????`cmake --build build --target GLTFSampleViewer --config Debug`?


## 2026-02-26

### Task
?? resize ????????????????????????????????

### Changes
- ? `VulkanExampleBase` ?? `needResize`?`requestResize()`?`processPendingResize()`????????????
- `nextFrame()` ???? `processPendingResize()`???? `render()` ???? resize?
- Win32 `WM_SIZE` ????? `requestResize()` ???????????? `windowResize()`?
- `tryPrepareFrame()` / `submitFrame()` ?? `OUT_OF_DATE/SUBOPTIMAL` ??????????????????

### Rationale
? swapchain ?????????????????????????? resize ?????????????????????????

### Notes
- ??????`cmake --build build --target GLTFSampleViewer --config Debug`?


## 2026-02-26

### Task
??? resize ????????????????????????????????????

### Changes
- `windowResize()` ????? resize ??????????
- ?? `recreateAfterResize()`????? `windowResize()` ????????
- `processPendingResize()` ???? `recreateAfterResize()`???????????
- `VulkanGLTFSampleViewer` ??? `windowResize()` ????? `recreateAfterResize()` override?
- acquire/present ?? `OUT_OF_DATE` ? `SUBOPTIMAL` ???? resize ?????

### Rationale
????? present/acquire ????????????????????????????????????????????? rebuild?

### Notes
- ??????`cmake --build build --target GLTFSampleViewer --config Debug`?


## 2026-02-26

### Task
???? resize ???????? Win32 ????????????

### Changes
- ? `examples/GLTFSampleViewer/main.cpp` ? `WndProc` ?? `WM_ERASEBKGND` ??????? `1`?
- ? `WndProc` ? `WM_PAINT` ???? `handleMessages` ??? `0`?????? `DefWindowProc` ??????

### Rationale
?? resize ????????????? swapchain???????????????????????????????????????????????????

### Notes
- ??????`cmake --build build --target GLTFSampleViewer --config Debug`?


## 2026-02-27

### Task
????? resize ??????????? `windowResize` ?????? WndProc ????

### Changes
- ?? `base/vulkanexamplebase.cpp` ? `base/vulkanexamplebase.h` ???????????? resize ???
- ?? `examples/GLTFSampleViewer/main.cpp` ? `WndProc` ?????? WndProc ?? `WM_ERASEBKGND/WM_PAINT`?
- ?? `VulkanGLTFSampleViewer` ? `recreateAfterResize/tryPrepareFrame` ??????? `windowResize()` ???

### Rationale
????????????????????????????????????????????????????????????????

### Notes
- ??????`cmake --build build --target GLTFSampleViewer --config Debug`?


## 2026-02-27

### Task
??? WndProc ??????? Windows resize ???????

### Changes
- ? `base/vulkanexamplebase.cpp` ???? `hbrBackground` ? `BLACK_BRUSH` ?? `nullptr`?

### Rationale
WndProc ??? `DefWindowProc`???????????????????? `WM_ERASEBKGND` ???????????? resize ???????

### Notes
- ??????`cmake --build build --target GLTFSampleViewer --config Debug`?


## 2026-02-27

### Task
? Win32 `WM_SIZE` ????? resize ????? `prepareFrame` ?????????

### Changes
- `base/vulkanexamplebase.h` ???? `resizePending`?
- `base/vulkanexamplebase.cpp` ? `WM_SIZE` ???? `destWidth/destHeight` ??? `resizePending`??????? `windowResize()`?
- `prepareFrame()` ???? `resizePending`??????? `windowResize()`?
- `prepareFrame()` ? `submitFrame()` ?? `OUT_OF_DATE/SUBOPTIMAL` ???? `resizePending`???????
- ?? `VulkanGLTFSampleViewer` ? `prepareFrame` ???? `renderWithRenderGraph()`?

### Rationale
?????? `prepareFrame` ????? `WM_SIZE` ????????????????????????????? RG ??? acquire ? submit ??????

### Notes
- ??????`cmake --build build --target GLTFSampleViewer --config Debug`?


## 2026-02-27

### Task
?? RG ????????????? acquire ??????? RenderGraph?

### Changes
- `VulkanExampleBase` ?? `frameAcquired` ??? `isFrameAcquired()`?
- `prepareFrame()` ??? acquire ?? `frameAcquired=true`??????? `false`?
- `renderWithRenderGraph()` ? `prepareFrame()` ??? `isFrameAcquired()`?????????

### Rationale
`prepareFrame()` ?????? resize/acquire ???????RG ??????????????????? swapchain image ?????

### Notes
- ??????`cmake --build build --target GLTFSampleViewer --config Debug`?


## 2026-02-27

### Task
? GLTFSampleViewer ? RenderGraph ????? 2 ? in-flight???? acquire ????????

### Changes
- `examples/GLTFSampleViewer/RenderGraph/RunnableGraph.*` ???????? `VkCommandBuffer/VkSemaphore/Fence`??? `waitForIdle()`??? `run()` ???????
- `base/vulkanexamplebase.*` ?? `selectAcquireSemaphore()` ? `getFrameAcquireSemaphore()`?`prepareFrame()` ?????????? acquire ?????
- `examples/GLTFSampleViewer/VulkanGLTFSampleViewer*` ?? RG ?? acquire ??????????????? `getFrameAcquireSemaphore()` ?? RG ??????????? RG ?????
- `base/VulkanTools.h` ?? `vkSafeDestroySemaphore` ???????????

### Rationale
2 ??????? acquire ???????????? signal/wait ??????????????? acquire+submit ?????????????????????? fence ???????????????

### Notes
- ????`cmake --build build --target GLTFSampleViewer --config Debug`?


## 2026-02-27

### Task
?????? RenderGraph ?? in-flight ?????? GLTFSampleViewer ?? flight ???? `RunnableGraph`?

### Changes
- ? `examples/GLTFSampleViewer/RenderGraph/RunnableGraph.*` ?????????????????????
- `VulkanGLTFSampleViewer` ?? `rgRunnable_` ?? `rgRunnables_[2]`??????????? `RunnableGraph`?
- `initRenderGraph()` ???? runnable?`destroyRenderGraph()` ????? fence ????
- `renderWithRenderGraph()` ? `rgFrameIndex_` ?? runnable ?????????? viewer ? acquire semaphore ???

### Rationale
??????????????????????????????????????????? flight ?????? fence/command/semaphore ??????

### Notes
- ????`cmake --build build --target GLTFSampleViewer --config Debug`?


## 2026-02-27

### Task
???? 2 ? in-flight ? RG ??????????????? UI ???????

### Changes
- `VulkanGLTFSampleViewer` ?? `waitRenderGraphRunnablesIdle()`??????? flight ??? runnable fence?
- `myRrenderFrame()` ?????? runnable ?????????`destroyRenderGraph() + initRenderGraph()`??
- `myRrenderFrame()` ? ImGui ???? `update()` ???? flight ????? UI ??????? GPU ???
- `destroyRenderGraph()` ???? `waitRenderGraphRunnablesIdle()`???????

### Rationale
2 ?????UI ????????????????????????????????????????? fence ?????????????? UI ?????????????

### Notes
- ????`cmake --build build --target GLTFSampleViewer --config Debug`?


## 2026-02-27

### Task
?? flight-frames????????? UBO/SSBO ??? 2 ??????? RG ???????????

### Changes
- `Camera1 / LightManager / Enviroment` ?? `descriptorSet + uniformBuffer` ? 2 ????????? `setFrameIndex()/getDescriptorSet()/getUniformBuffer()`?
- `AnimatedModel::Skin` ??? SSBO ? descriptor set ?? 2 ????`setAnimationTime()` ????????drawable ???? set ????????
- `ShadowPassResources` ????? UBO/descriptor ?? `[frame][cascade]` ????????????? `rgFrameIndex_` ???????
- ???????`updateScene()` ?????????? `Camera/Light/Environment/Model` ??? `frameIndex`????? descriptor ?????? getter?

### Rationale
2 ? in-flight ?????????????????? CPU ??????? GPU ?????????????? UBO/SSBO ??????????????????????????????

### Notes
- ????`cmake --build build --target GLTFSampleViewer --config Debug`?


## 2026-02-27

### Task
为模型重载添加“按飞行帧延迟销毁”机制，避免旧模型/纹理在 GPU 仍可能访问时被提前释放。

### Changes
- 在 `VulkanGLTFSampleViewer` 增加延迟回收容器：`deferredDestroyedModelsByFrame_`，并新增 `retireSceneModel/collectDeferredDestroyedModels/collectAllDeferredDestroyedModels`。
- `rebuildSceneModels()` 与 `initScene()` 不再直接 `destroy` 旧 `sceneModels_`，改为进入延迟回收队列。
- `renderWithRenderGraph()` 在复用当前 flight 槽位前先等待该槽位 fence，再回收该槽位的延迟销毁资源。
- `destroyRenderGraph()` 与析构流程中补充 `collectAllDeferredDestroyedModels()`，确保退出/重建时不遗留延迟资源。

### Rationale
当前使用 2 帧 in-flight 时，模型热更新本质是“旧资源退休 + 新资源创建”。若直接销毁旧模型，其内部纹理、缓冲和描述符可能仍被上一帧命令访问。将销毁动作绑定到 flight 槽位 fence 后，可用最小改动保证生命周期与 GPU 执行顺序一致。

### Notes
- 已验证：`cmake --build build --target GLTFSampleViewer --config Debug` 通过。

## 2026-02-27

### Task
统一飞行帧常量入口，并将 LightManager 的光照参数缓冲从 UBO 切换为 SSBO。

### Changes
- 新增 `examples/GLTFSampleViewer/GLTFFrameConfig.h`，集中定义 `gltfviewer::kMaxFramesInFlight`。
- `Camera1 / Enviroment / AnimatedModel::Skin / ShadowPassResources / VulkanGLTFSampleViewer` 的帧数常量改为引用统一配置，移除分散的硬编码 `2u`。
- `LightManager` 描述符 `LIGHT_BINDING` 从 `VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER` 改为 `VK_DESCRIPTOR_TYPE_STORAGE_BUFFER`，对应缓冲改为 `VK_BUFFER_USAGE_STORAGE_BUFFER_BIT`。
- `LightManager` 内部缓冲命名从 `uniformBuffers_` 调整为 `storageBuffers_`，接口改为 `getStorageBuffer()`，并同步更新调试标注名字为 `.SSBO`。
- `initScene()` 的描述符池增加 `VK_DESCRIPTOR_TYPE_STORAGE_BUFFER` 配额，避免光照 SSBO 分配不足。
- GLSL 中 `gltf2_uniforms.glsl` 的光照块改为 `layout(std430) readonly buffer`，并重新编译 `gltf2.frag.spv`。

### Rationale
飞行帧数量集中管理后，后续从 2 帧扩展到更多帧只需修改一处，能减少同步相关改动遗漏。光照参数切到 SSBO 后，可与后续更大规模光源数据结构保持一致，也减少 UBO 尺寸和布局约束对扩展性的限制。

### Notes
- 已验证：`cmake --build build --target GLTFSampleViewer --config Debug` 通过。

## 2026-02-27

### Task
搭建模型资源管理总类，拆分纹理管理、材质数组、网格资源三个下辖类，并接入 AnimatedModel 加载流程。

### Changes
- 新增 `GLTFTextureResourceManager`：负责纹理创建、销毁、纹理列表访问。
- 新增 `GLTFMaterialArray`：负责材质数组创建、销毁、材质列表访问。
- 新增 `GLTFMeshResourceManager`：负责顶点/索引 GPU 缓冲创建与销毁。
- 新增 `GLTFModelResourceManager`：作为资源总类，统一编排纹理/材质/网格三个子管理器。
- `AnimatedModel` 新增 `resourceMgr_`，`load/reset/loadTextures/loadMaterials` 改为通过资源总类驱动。

### Rationale
将资源生命周期从 `AnimatedModel` 大函数中剥离，先建立“总类 + 子类”骨架，可降低后续多模型与异步上传改造的耦合度，并让“创建/删除/获取列表”职责边界更清晰。

### Notes
- 已验证：`cmake --build build --target GLTFSampleViewer --config Debug` 通过。

## 2026-02-27

### Task
???????? AnimatedModel ????? VulkanGLTFSampleViewer ?????

### Changes
- ?? `GLTFSceneResourceManager` ???????????????????????????
- ?? `GLTFTextureResourceManager`?`GLTFMaterialArray`?`GLTFMeshResourceManager` ????????????????/??/?????
- `VulkanGLTFSampleViewer` ?? `sceneResMgr_`?????? skybox ???/?????????
- ?? `AnimatedModel` ?? `resourceMgr_` ?????????? + glTF ????

### Rationale
??? Viewer ??????? AnimatedModel???????? Viewer ???????????????????????????????????

### Notes
- `AnimatedModel::load()` ??????????????? Viewer ? `sceneResMgr_`

## 2026-02-27

### Task
? Viewer ?????????????????????????

### Changes
- ?? `GLTF*ResourceManager` ????? `SceneResourceFactory`?`TextureFactory`?`MeshFactory`
- ?? `SceneResourceManager`????? `TextureArray`?`MaterialArray`?`MeshArray` ??????
- `VulkanGLTFSampleViewer` ???? `sceneResourceFactory_` ??????? `sceneResourceManager_` ????????
- `AnimatedModel` ???????????????????? glTF ????

### Rationale
?????????????? Viewer ???????????????????????????????? bindless/GPU driven ??????????

### Notes
- ?? `SceneResourceManager` ??????????descriptor/buffer ?????????????????????????

## 2026-02-27

### Task
?????????????????? Mesh.h?????/??/?????? UUID

### Changes
- ?? `examples/GLTFSampleViewer/Mesh.h`?`examples/GLTFSampleViewer/Mesh.cpp`?? `Primitive/Mesh/VertexBuffer/IndexBuffer/Vertex` ? `AnimatedModel.h` ??
- ?? `examples/GLTFSampleViewer/ResourceUuid.h`?`examples/GLTFSampleViewer/ResourceUuid.cpp`??????? UUID
- ?? `base/uuid.h` ? `base/gsl/`?????????? UUID ??????
- `MaterialProperties` ?? `id`?`vks::Texture` ?? `id`?`Mesh` ?? `id`?????/??????
- ?? `SceneResourceManager`??? `MeshArrayEntry/TextureArrayEntry`??????? `Mesh*` ? `vks::Texture2D*`??? `MaterialProperties*`???

### Rationale
?????????????????????????????? UUID ???? bindless ????? GPU Driven ???????????

### Notes
- ??????????????????????????? + ???????


## 2026-02-27

### Task
????????? Geometry ???????/?????????????????

### Changes
- ?? `Geometry`??? `meshes/primitives/vertexBuffer/indexBuffer`????? `AnimatedModel` ??????
- ?? `TextureArray::destroyForModel` ? `MaterialArray::destroyForModel`???????????????????????????????????
- ?? `SceneResourceFactory::loadModel` ??????????????????? `resetModelResources` ?????????

### Rationale
????????????? `MaterialArray/TextureArray` ??`AnimatedModel` ????????????????/??????????????????????????????

### Notes
- ??? `cmake --build build --target GLTFSampleViewer --config Debug` ?????


## 2026-02-27

### Task
?? Viewer ?????? Texture/Material/Geometry ????????? SceneResourceManager?

### Changes
- ?? `SceneResourceManager`?`TextureArray/MaterialArray/MeshArray` ??????????? `ModelResourceBinding` ????????????
- `AnimatedModel` ????????? `loadTextures/loadMaterials/load`???????????? `uploadDescriptorSet2Gpu` ?? `uploadSkinDescriptorSet2Gpu`?
- `SceneResourceFactory` ???????????????????????????? primitive ?????????????
- ??/??/?????????? `SceneResourceManager` ????????????????????????

### Rationale
?? `AnimatedModel` ????????? + GPU?????????????????????????????????????? bindless ???????????

### Notes
- ??? `cmake --build build --target GLTFSampleViewer --config Debug`??????

## 2026-02-27

### Task
????????? UUID ???????? AnimatedModel ???????????????

### Changes
- ?? `examples/GLTFSampleViewer/SceneResourceHandle.h` ? `examples/GLTFSampleViewer/SceneResourceHandle.cpp`??? `SceneResourceHandle<T>`???? `SceneResourceManager* + Uuid`??? `get()` ? `operator->()`??
- ?? `HMaterial/HTexture/HGeometry`??? `SceneResourceManager` ???? UUID ?? `findMaterial/findTexture/findGeometry`?
- `AnimatedModel` ???? `geometry_/textures_/materials_/defaultMaterial_` ??????? `geometryIndex_/materialOffset_/textureOffset_` ??????
- `Material::uploadDescriptorSet2Gpu`?`MaterialArray::uploadDescriptorSet2GpuForModel`?????????????????????
- ??????????`cmake -S . -B build`?`cmake --build build --target GLTFSampleViewer --config Debug`?

### Rationale
?????????????????????????????????????????????????? bindless ?????????

### Notes
- ??????????????assets/????????????? C++ ????????????????

## 2026-02-27

### Task
???????? Viewer ??? SceneManager??????????????

### Changes
- `SceneResourceManager` ???? `SceneManager`?????????????`createModel/retireModel/collectRetiredModels/clearModels`?
- `AnimatedModel` ?? `id_` ? `rootTransform_`???? `HAnimatedModel` ?????
- `VulkanGLTFSampleViewer` ???? `shared_ptr<AnimatedModel>`????? `HAnimatedModel` ??????
- ?????????????????????????????? `SceneManager` ???
- ???????`cmake --build build --target GLTFSampleViewer --config Debug`?

### Rationale
????????????????????? Viewer ??????????????????????????????

### Notes
- ?? `sceneModels_` ???? Viewer ?????????????????????????

## 2026-02-27

### Task
????? SceneManager ?????????? `bindings_` ? `modelRecords_`?

### Changes
- ?? `SceneManager` ?? `bindings_` ? `ModelResourceBinding` ??????????????????? `AnimatedModel`?
- ?? `modelRecords_` ????? `models_ + modelHandles_` ????????????
- `AnimatedModel` ?? `debugName_`????? `modelRecords_` ????????
- ? `TextureArray/MaterialArray/MeshArray` ?? `eraseById`?`removeModel` ????? UUID ?????
- ???????`cmake --build build --target GLTFSampleViewer --config Debug`?

### Rationale
????????????????????????????????????? UUID ??????????????????????

### Notes
- ???????????????????????????????????????????

## 2026-02-28

### Task
?? GLTFSampleViewer ? GPU Driven Indirect ????? Material/Model set???????? UBO ?? SSBO?

### Changes
- ?? set ????? `MATERIAL_MODEL_SET=3`?`MATERIAL_SET` ? `MODEL_SET` ???`LAST_SET` ??? `3`?
- `PbrMaterialUniforms` ???? `*TexIndex` ???? 16 ???????????? `gltfShaderStruct.h` ? `gltf2_uniforms.glsl`?
- ?????? `uniform` ?? `readonly buffer`?C++ ? descriptor type ?? `VK_DESCRIPTOR_TYPE_STORAGE_BUFFER`?
- ?? descriptor layout ?? `SKELETON_BINDING=1`???????????????? descriptor set?2 ? ring??
- ??? `Drawable` ??????? set?`MATERIAL_SET`??`AnimatedModel` ??? draw ????? `MODEL_SET`?
- `preparePipelines()` ? shadow pipeline layout ? setLayout ?????? skeleton set?descriptor pool ? storage/sampler ?????
- ???? GLSL?16/16 ?????? `GLTFSampleViewer` Debug ???

### Rationale
?????????+??????????????? GPU Driven Indirect ???? set ???????????????? SSBO ?????????????????

### Notes
- ?? skeleton ?????? skin?? dummy skin????? descriptor?? skin ????? skin ??????????????????-??????

## 2026-02-28

### Task
? GLTFSampleViewer ? RG ????? GPU Driven Indirect?Phase-1?Opaque?

### Changes
- ?? `GpuDrivenResources`???????/??/primitive/instance/indirect-count ??????? GDR ??/?????
- ?? `SceneManager` ?? `PrimitiveGpu` ? Opaque `InstanceGpu` ????? `MeshFactory` ? VB/IB ?? `VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT`?
- ? `VulkanGLTFSampleViewer` ?? GDR ????????????BDA + descriptor indexing????????????????????? instance/indirect ???
- RenderGraph ?? `GpuCullPass`?`MainScenePass` ? Opaque ?? `vkCmdDrawIndirectCount`???/?????? Opaque ??????
- ????? `gltf_gdr.vert`?`gdr_cull.comp`?`gltf2_gdr_alias.glsl`???? `gltf2_uniforms.glsl` ?? GDR ????? SSBO + bindless ???????
- ?? `compileshaders.py`??? GDR ??????????????? `gltf_gdr.vert.spv`?`gdr_cull.comp.spv`?

### Rationale
Phase-1 ??????? Opaque ?????? GPU ???????????/???????????????????????????????????????????? culling ???? GPU-driven?

### Notes
- ????`cmake -S . -B build`?`cmake --build build --target GLTFSampleViewer --config Debug`?`python shaders/glsl/GLTFSampleViewer/compileshaders.py`?
- ?? compute culling ???????pass-through???????????? frustum/occlusion?

## 2026-02-28

### Task
?? GDR ?????????????????????

### Changes
- ?? `shaders/glsl/GLTFSampleViewer/compileshaders.py`?????? `-D/--macro` ??????
- ?? `shaders/glsl/GLTFSampleViewer/compileshaders_dbg.py`??????????????????
- ?? `shaders/glsl/GLTFSampleViewer/compileshaders_gdr.py` ? `shaders/glsl/GLTFSampleViewer/compileshaders_gdr_dbg.py`????????????? `GDR_INDIRECT=1`?

### Rationale
????? GDR ??????? SPV ??????????? shader ????? pipeline layout ???????????????????? GDR ????????????????????

### Notes
- ??? `compileshaders.py`?`compileshaders_gdr.py`?`compileshaders_gdr_dbg.py` ???????? shader ???

## 2026-02-28

### Task
?? GLTFShaderManager ? shader ????? variant ????????? SPV ????????

### Changes
- ?? `examples/GLTFSampleViewer/GLTFShaderManager.cpp`?`localSpvPath` ???? `shortenCacheName(shaderName, macros)` ???? cache ????????????
- ?? `examples/GLTFSampleViewer/GLTFShaderManager.cpp`?`shortenCacheName` ? `macros` ??????? `shaderName` ???
- ?? `shaders/glsl/GLTFSampleViewer/compileshaders.py`??? `-D/--macro`????? C++ ???????`macroKey`???? md5 ?????
- ?? `shaders/glsl/GLTFSampleViewer/compileshaders_gdr.py`?`shaders/glsl/GLTFSampleViewer/compileshaders_gdr_dbg.py`???????????? `GDR_INDIRECT=1`?

### Rationale
??? shader ????? SPV ????????? variant ???????????????? SPV??? descriptor layout ???????????? C++/Python ??????????????

### Notes
- ??? `compileshaders.py`?`compileshaders_gdr.py`?`compileshaders_gdr_dbg.py` ??????? shader ??

## 2026-02-28

### Task
?? shader variant ???????? C++ ???? Python ?????????

### Changes
- ?? `examples/GLTFSampleViewer/GLTFShaderManager.cpp` ? `shortenCacheName`?
  - `macros` ????? `shaderName`?
  - `macros` ???? 3 ????? `buildSortedPairs` ???
  - `macros` ?????? 3 ????? md5?
- ?? `localSpvPath` ? cache ????????????????
- ?? `shaders/glsl/GLTFSampleViewer/compileshaders.py`?????????? SPV ????

### Rationale
?????????????????????????????????? C++/Python ??????????????

### Notes
- ??? `compileshaders_gdr.py` ? `cmake --build ... GLTFSampleViewer` ???

## 2026-02-28

### Task
????? GDR ??????????? SPV ???

### Changes
- ?? `compileshaders_gdr.py` ? `compileshaders_gdr_dbg.py`????? `compileshaders.py` ???????????
- ? `compileshaders.py` ??? `gltf2.frag` ? `GDR_INDIRECT=1` ???????????????????
- ?????? `__GDR_INDIRECT=1` ?? SPV???????????????

### Rationale
?????????????????????????????????????????????????????????????

### Notes
- ?

## 2026-02-28

### Task
?? GDR ???? `vkCmdDrawIndirectCount` ???? `drawIndirectCount` ???????????

### Changes
- ? `examples/GLTFSampleViewer/VulkanGLTFSampleViewer.h` ?? `gpuVulkan12Features_` ???
- ? `examples/GLTFSampleViewer/VulkanGLTFSampleViewer.cpp:getEnabledFeatures()` ?? `VkPhysicalDeviceVulkan12Features::drawIndirectCount` ?????????????
- ?? `bufferDeviceAddress + descriptor indexing + drawIndirectCount` ?????? GPU Driven?

### Rationale
`vkCmdDrawIndirectCount` ? Vulkan 1.2 ??????? `drawIndirectCount` ??????????????????????????? pNext ???????????

### Notes
- ??? `cmake --build build --target GLTFSampleViewer --config Debug` ?????

## 2026-02-28

### Task
????????????`VkPhysicalDeviceVulkan12Features` ?????????????????

### Changes
- ? `examples/GLTFSampleViewer/VulkanGLTFSampleViewer.cpp` ?????? `VkPhysicalDeviceVulkan12Features` ????? GDR ?????BDA?descriptor indexing?drawIndirectCount??
- ? `examples/GLTFSampleViewer/VulkanGLTFSampleViewer.h` ?????? `gpuBdaFeatures_`?`gpuDescriptorIndexingFeatures_` ???
- ? `base/VulkanDevice.cpp` ???? `VkPhysicalDeviceVulkan12Features` ???????????????????? `VkPhysicalDeviceDescriptorIndexingFeatures`?

### Rationale
Vulkan ??????? `VkPhysicalDeviceVulkan12Features` ???????? pNext ????? 1.2 ???????????? Vulkan 1.2 ??????????????????

### Notes
- ??? `cmake --build build --target GLTFSampleViewer --config Debug`?

## 2026-02-28

### Task
?? `VK_EXT_descriptor_indexing` ? `VkPhysicalDeviceVulkan12Features` ????? `descriptorIndexing` ???????????????

### Changes
- ? `examples/GLTFSampleViewer/VulkanGLTFSampleViewer.cpp:getEnabledFeatures()` ??? `vulkan12Support.descriptorIndexing` ?????
- ?? GDR ????? `gpuVulkan12Features_.descriptorIndexing = VK_TRUE`?

### Rationale
???? `VK_EXT_descriptor_indexing` ? pNext ??? `VkPhysicalDeviceVulkan12Features` ?????? `descriptorIndexing` ????? `VK_TRUE`???????????????

### Notes
- ??????? `GLTFSampleViewer.exe` ????? `LNK1168`????????????????????

## 2026-02-28

### Task
?????? ?WIP: backup GPU driven indirect phase 1? ???????????????

### Changes
- ??????????????????? shader ?????????????
- ???????????? `assets`?`environment_assets`?`model_assets` ?????????

### Rationale
????????????????????????????????????? GPU Driven Indirect Phase-1 ????????

### Notes
- ??????????? `backup/pre_squash_gdr_phase1_head` ????????????


## 2026-02-28

### Task
?? GPU-driven indirect ???????????????????????

### Changes
- ?? `examples/GLTFSampleViewer/GpuDrivenResources.cpp/.h`?? GDR ???????? sRGB ? Linear ????????????? `textureIndex` ??????????????
- ?? `shaders/glsl/GLTFSampleViewer/gltf2_uniforms.glsl` ? `shaders/glsl/GLTFSampleViewer/gltf2_gdr_alias.glsl`????????? sRGB/Linear ?????
- ?? `examples/GLTFSampleViewer/gltfShaderStruct.h` ? `shaders/glsl/GLTFSampleViewer/gltf2_constants.glsl` ? GDR ????????????????? binding?

### Rationale
?????? GDR ???? sRGB ????????????????????????????????????????????????????????????????????????????

### Notes
- ??? `cmake --build build --target GLTFSampleViewer --config Debug -j 8`???????????? warning??


## 2026-03-01

### Task
? RenderGraph ??? draw call ???? CmdLabel??? GPU-driven indirect ???????

### Changes
- ?? `examples/GLTFSampleViewer/VulkanGLTFSampleViewerRender.cpp`?? `recordRenderGraphOpaquePass` ????????????? `drawable.draw()` ???? CmdLabel?
- ?? `examples/GLTFSampleViewer/VulkanGLTFSampleViewerRender.cpp`?? `recordRenderGraphMainScenePass` ??????Legacy ?????? draw ???? CmdLabel?
- ? GPU-driven ??? `vkCmdDrawIndirectCount` ?????? CmdLabel???????????? indirect draw ??

### Rationale
GPU-driven indirect ? draw ??????????? draw ???? draw ???????????????????????/????????????

### Notes
- ??? `cmake --build build --target GLTFSampleViewer --config Debug -j 8`???????????? warning??


## 2026-03-01

### Task
? base ??????????? `strFormat` ?? RG draw label ???

### Changes
- ?? `base/StringHelper.h` ? `base/StringHelper.cpp`??? `vks::StringHelper::strFormat`?`vstrFormat`?`print`?`printFormat`?
- ?? `examples/GLTFSampleViewer/VulkanGLTFSampleViewerRender.cpp`???? draw label ???????? `StringHelper::strFormat(...)`?
- ?? `base` ??????????????? CMake configure?

### Rationale
???????????????????????????????label ??????????????????

### Notes
- ??? `cmake -S . -B build` ? `cmake --build build --target GLTFSampleViewer --config Debug -j 8`???????????? warning??


## 2026-03-01

### Task
?? RG draw label ???????? debugLabel ?????

### Changes
- ?? `examples/GLTFSampleViewer/VulkanGLTFSampleViewerRender.cpp`????? draw ?????? `if (!debugLabel_)` ???
- ?????? `func_drawWithLabel(...)`????????????? CmdLabel???? draw?

### Rationale
`func_drawWithLabel` ?????????????????????????????????????????????

### Notes
- ??? `cmake --build build --target GLTFSampleViewer --config Debug -j 8`???????????? warning??


## 2026-03-01

### Task
???? GPU-driven indirect?? RG ? OpaquePass ? legacy opaque draw ??? indirect draw?

### Changes
- ?? `examples/GLTFSampleViewer/VulkanGLTFSampleViewerRender.cpp`?`recordRenderGraphOpaquePass` ?? GDR indirect ???????? opaque????? legacy ?????? opaque ??????
- ? `recordRenderGraphOpaquePass` ??? compute->drawIndirect ? buffer barrier????????????????
- ?? RG pass ????? `ShadowPass -> GpuCullPass -> OpaquePass -> MainScenePass`?? OpaquePass ?????? cull ???

### Rationale
? OpaquePass ??? legacy draw????? draw call ???????? opaque ?? indirect ???????? pass ? CPU ????????????????????

### Notes
- ??? `cmake --build build --target GLTFSampleViewer --config Debug -j 8`???????????? warning??


## 2026-03-01

### Task
???? GPU-driven indirect??? ShadowPass ???? Opaque ??? draw ??? indirect?

### Changes
- ? `examples/GLTFSampleViewer/GpuDrivenResources.h/.cpp` ?? Shadow ?? GDR ?????`shadow_gdr.vert` + `shadow_caster.frag`????? `getShadowGraphicsPipeline()`?
- ? `examples/GLTFSampleViewer/VulkanGLTFSampleViewerShadow.cpp` ? `recordShadowCasterPass` ??? indirect ??????? Opaque ?? `vkCmdDrawIndirectCount`?????/Transmission/Transparent ? legacy?
- ? `examples/GLTFSampleViewer/VulkanGLTFSampleViewerRender.cpp` ?? RG ??? `GpuCullPass -> ShadowPass -> OpaquePass -> MainScenePass`??? ShadowPass ????? cull ???
- ?? shader?`shaders/glsl/GLTFSampleViewer/shadow_gdr.vert`?

### Rationale
ShadowPass ???? legacy draw call ????????????? Opaque ????? draw call???????????????????????????

### Notes
- ??? `cmake --build build --target GLTFSampleViewer --config Debug -j 8`?????????? warning??


## 2026-03-01

### Task
???? GPU-driven indirect?? ShadowPass ? Transmission/Transparent??????? indirect?

### Changes
- ? `examples/GLTFSampleViewer/SceneManager.h/.cpp` ??????????? Opaque -> Transmission -> Transparent ???? Primitive/Instance ?????? Opaque ???
- ? `examples/GLTFSampleViewer/GpuDrivenResources.h/.cpp` ?? `shadowDrawCountBuffer`?compute ????????`drawCountBuffer` ? CPU ?? Opaque ???
- ? `examples/GLTFSampleViewer/VulkanGLTFSampleViewerShadow.cpp` ? Shadow indirect ?????? `getShadowDrawCountBuffer()`?????? Transmission/Transparent ??? legacy ?????

### Rationale
???????? Opaque?? ShadowPass ???????????????????Opaque/Shadow?+ ????/?????????????????????? ShadowPass?

### Notes
- ??? `cmake --build build --target GLTFSampleViewer --config Debug -j 8`????????? warning??

## 2026-03-03

### Task
?? CPU ???? RAII ???????? GLTFSampleViewer ??????????

### Changes
- ?? `examples/GLTFSampleViewer/TimeProfile.h` ? `examples/GLTFSampleViewer/TimeProfile.cpp`??? `TimeProfileScope` ? `TIMEPROFILE_SCOPE/TIMEPROFILE_FUNCTION` ??
- ?? `_DEBUG` ???????? Debug ???????????ms?????? `stdout` ? Windows `OutputDebugStringA`?
- ? `examples/GLTFSampleViewer/VulkanGLTFSampleViewerRender.cpp`?`examples/GLTFSampleViewer/VulkanGLTFSampleViewerShadow.cpp`?`examples/GLTFSampleViewer/VulkanGLTFSampleViewerSMAA.cpp` ????????????????

### Rationale
?? RAII ???????????????????????? Debug ????????????????

### Notes
- ??? `cmake --build build --target GLTFSampleViewer --config Debug` ???

## 2026-03-03

### Task
将 TimeProfile 改为与 Debug/Release 无关，并增加可配置总开关。

### Changes
- 在 `examples/GLTFSampleViewer/TimeProfile.h` 新增 `TIMEPROFILE_ENABLE` 宏，默认值为 `0`。
- 将原先基于 `_DEBUG` 的宏分支改为基于 `TIMEPROFILE_ENABLE` 控制。

### Rationale
将开关从构建类型解耦，便于在任意配置下按需开启/关闭 CPU 计时统计，避免调试流程受限于 Debug 构建。

### Notes
- 无

## 2026-03-03

### Task
优化 GLTFSampleViewer 的 glb/gltf 加载路径，接入异步图片解码。

### Changes
- 新增 `base/TinyGltfTool.h` 与 `base/TinyGltfTool.cpp`，实现 `TinyGltfTool::loadModelFromFile`，在 `SetImageLoader` 回调阶段只做图片元信息采集，解码在模型解析完成后并行执行。
- `examples/GLTFSampleViewer/VulkanGLTFSampleViewer.cpp` 的模型加载入口改为调用 `TinyGltfTool::loadModelFromFile`。
- 保持 `AnimatedModel` 路径相关文件改动最小，未改动 `base/VulkanglTFModel.cpp`。

### Rationale
图片解码从 glTF 主解析流程拆出后，CPU 密集的 `stbi` 解码可并行执行，减少大模型加载阻塞；同时避免在不使用的旧加载路径上引入额外改造，降低回归风险。

### Notes
- 已执行 `cmake --build build --target GLTFSampleViewer --config Debug`，构建通过。

## 2026-03-03

### Task
为 glb/gltf 加载流程增加可视化进度条能力并接入当前模型加载路径。

### Changes
- 新增 `examples/GLTFSampleViewer/ModelLoadProgress.h` 与 `examples/GLTFSampleViewer/ModelLoadProgress.cpp`，实现 Win32 加载进度窗口与进度更新接口。
- `examples/GLTFSampleViewer/VulkanGLTFSampleViewer.cpp` 增加进度回调透传，主模型加载时显示并刷新进度。
- 保持现有加载逻辑，进度条仅作为可选显示层，不改变资源创建与场景重建顺序。

### Rationale
大型模型加载阶段缺少用户反馈，容易被误判为卡死；在不改动渲染主循环结构的前提下增加独立进度窗口，能快速提升可观测性且改动面可控。

### Notes
- 已执行 `cmake --build build --target GLTFSampleViewer --config Debug`，构建通过。



## 2026-03-03

### Task
修复 GpuDrivenResources 在“无纹理模型”场景下的描述符更新错误。

### Changes
- `examples/GLTFSampleViewer/GpuDrivenResources.h/.cpp` 新增 GDR 内部 1x1 fallback 纹理创建/销毁逻辑，并在更新纹理数组描述符时优先使用该 fallback。
- `examples/GLTFSampleViewer/GpuDrivenResources.h/.cpp` 的 `create()` 新增 `copyQueue` 入参，用于 fallback 纹理上传。
- `examples/GLTFSampleViewer/VulkanGLTFSampleViewer.cpp` 调用 `gpuDrivenResources_->create(...)` 时传入 `queue`。

### Rationale
当场景纹理数组为空时，原逻辑会把 `VK_NULL_HANDLE` 写入 `COMBINED_IMAGE_SAMPLER`，触发 `VUID-VkWriteDescriptorSet-descriptorType-02997`。通过保证至少有一个有效 fallback 纹理，可让无纹理模型稳定走同一套 GDR 采样路径。

### Notes
- 已执行 `cmake --build build --target GLTFSampleViewer --config Debug`，编译通过。


## 2026-03-03

### Task
按照新方案为 GpuDrivenResources 增加硬 fallback(1x1 白纹理)，修复无纹理与失效描述符场景。

### Changes
- `examples/GLTFSampleViewer/GpuDrivenResources.h/.cpp` 新增 fallback 纹理资源（创建/销毁），`create()` 新增 `copyQueue` 参数用于 1x1 纹理上传。
- `examples/GLTFSampleViewer/GpuDrivenResources.cpp` 修改 `updateDescriptorSets()`：`fallbackSrgb/fallbackLinear` 先使用硬 fallback，再尝试被场景纹理覆盖。
- `examples/GLTFSampleViewer/GpuDrivenResources.cpp` 修改描述符提取方式，直接基于 `Texture2D` 当前句柄（`view/sRGBView/sampler`）组装 `VkDescriptorImageInfo`，避免使用可能滋留的 descriptor 缓存值。
- `examples/GLTFSampleViewer/VulkanGLTFSampleViewer.cpp` 创建 GDR 时传入 `queue`。

### Rationale
硬 fallback 能保证 `updateDescriptorSets()` 在“无纹理”时也能写入有效图像描述符；同时将描述信息从 `Texture2D` 当前 Vulkan 句柄实时生成，可降低使用过时 handle 的风险。

### Notes
- 已执行 `cmake --build build --target GLTFSampleViewer --config Debug`，编译通过。


## 2026-03-03

### Task
?? GDR Indirect Phase-2????? Shadow ???? Cull???????????

### Changes
- `examples/GLTFSampleViewer/VulkanGLTFSampleViewerRender.cpp`?? RG ? cull ?? `ShadowGpuCullPass` ? `MainGpuCullPass`??????? Shadow/Main ?????
- `examples/GLTFSampleViewer/VulkanGLTFSampleViewerShadow.cpp`?Shadow ???????? `shadowIndirect/shadowDrawCount`?
- `examples/GLTFSampleViewer/GpuDrivenStructs.h`?`examples/GLTFSampleViewer/VulkanGLTFSampleViewer.h`?`examples/GLTFSampleViewer/VulkanGLTFSampleViewerRender.cpp`??? `GpuCullPushConstants`??????????????????????
- `shaders/glsl/GLTFSampleViewer/gdr_cull.comp`???????????-???? + `atomicAdd` ??????? `shaders/glsl/GLTFSampleViewer/gdr_cull.comp__GDR_INDIRECT=1.spv`?
- `examples/GLTFSampleViewer/GpuDrivenResources.h/.cpp`?????? cull ?????drawCount ???? `TRANSFER_DST` ????????? CPU ???

### Rationale
?/?????? indirect ??????????????????????? drawCount?????????????????????? frustum cull ?? compute ??GPU ???????? indirect ??????????

### Notes
- ???????? 4 ????`91b3f492`?`03cc7251`?`6f0f387b`?`07bff3b9`?
- ??? `cmake --build build --target GLTFSampleViewer --config Debug`??????

## 2026-03-05

### Task
?? GLTF_RG_USE_PURE_MAINSCENE_PASS ????????? CRG MainScenePass ?????

### Changes
- ? `examples/GLTFSampleViewer/VulkanGLTFSampleViewerRender.cpp` ? `initRenderGraph()` ??? `#if GLTF_RG_USE_PURE_MAINSCENE_PASS` ????? swapchain ??????????? MainScenePass ???????????????
- ???? MainScenePass ?? `crg::RenderPass`?`maxPassCount=swapchain image ?`?`getPassIndex=currentBuffer`?????????? `crg::RunnablePass` ???
- ?? `recordRenderGraphMainScenePass()`?????????? begin/end????????? begin/end ??? pass???? `crg::RenderPass` ???
- ?? `RenderGraph/RunnablePasses/RenderPass.hpp` ????? lambda ????? `crg::RunnablePassPtr`?

### Rationale
? CRG ????? framebuffer ??? render pass begin/end ? CRG ? passIndex ?????????????????? SMAA/MSAA ??????????????????

### Notes
- ??? `cmake --build build --target GLTFSampleViewer --config Debug`??????

## 2026-03-05

### Task
?? `GLTF_RG_USE_PURE_MAINSCENE_PASS` ????????? MainScenePass ????

### Changes
- ? `examples/GLTFSampleViewer/VulkanGLTFSampleViewerRender.cpp` ?? `GLTF_RG_USE_PURE_MAINSCENE_PASS` ?????????? 0??
- ? `initRenderGraph()` ???????????? `MainScenePass`?`RunnablePass`?????? token????? Shadow/GpuCull/Opaque/SMAA ??? pass?
- ? `recordRenderGraphMainScenePass()` ??????? SMAA ????? `Transmission/Transparent` ????????? pass ????????

### Rationale
?? RG ?????????????????? pass + ?? render pass???????????? Shadow/SMAA/????????????

### Notes
- ??? `cmake --build build --target GLTFSampleViewer --config Debug`??????

## 2026-03-05

### Task
??? MainScenePass ?????????????? UNDEFINED ??????

### Changes
- ? `examples/GLTFSampleViewer/VulkanGLTFSampleViewer.h` ?? `shadowSampleImageLayoutReady_` ????
- ? `examples/GLTFSampleViewer/VulkanGLTFSampleViewerShadow.cpp` ? `createShadowPassResources()` ??????????????
- ? `examples/GLTFSampleViewer/VulkanGLTFSampleViewerRender.cpp` ? `recordRenderGraphMainScenePass()` ???????????????????? `UNDEFINED` ????????PCF: depth read-only?VSM: shader read-only??

### Rationale
? MainScenePass ????? ShadowPass?CRG ????????????????? shader ???????????????????????????????????????????????

### Notes
- ??? `cmake --build build --target GLTFSampleViewer --config Debug`??????

## 2026-03-05

### Task
?? CRG ??????? CRG ???? render pass????? record ????? begin/end?

### Changes
- ? `examples/GLTFSampleViewer/VulkanGLTFSampleViewer.h` ?? `recordRenderGraphMainScenePassPure(VkCommandBuffer, int)` ???
- ? `examples/GLTFSampleViewer/VulkanGLTFSampleViewerRender.cpp` ?? `recordRenderGraphMainScenePassPure()`???????????????? `vkCmdBeginRenderPass/vkCmdEndRenderPass`?
- ? `examples/GLTFSampleViewer/VulkanGLTFSampleViewerRender.cpp` ? `initRenderGraph()` ??????
  - import swapchain image ???????
  - import depthStencil.image ???????
  - ?? `crg::RenderPass` ???? `recordRenderGraphMainScenePassPure()`?
- ??????????????????????? ShadowPass ?????? `UNDEFINED`?

### Rationale
? CRG ?????????????? render pass ????? CRG ????? record ??????? begin/end???? RG ????? framebuffer ??????????????????

### Notes
- ??? `cmake --build build --target GLTFSampleViewer --config Debug`??????

## 2026-03-05

### Task
??? CRG MainScenePass ???????? barrier ????????

### Changes
- ? `examples/GLTFSampleViewer/VulkanGLTFSampleViewer.h` ?? `recordRenderGraphMainScenePrePassPure(VkCommandBuffer)` ???
- ? `examples/GLTFSampleViewer/VulkanGLTFSampleViewerRender.cpp` ?? `recordRenderGraphMainScenePrePassPure()`?? indirect ????????????????? render pass ????
- ? `initRenderGraph()` ?????? `MainScenePrePass`?RunnablePass????? transfer token ??? `MainScenePass`?RenderPass??
- ? `recordRenderGraphMainScenePassPure()` ???? `vkCmdPipelineBarrier/insertImageMemoryBarrier`?????????

### Rationale
`vkCmdPipelineBarrier` ? render pass ?????? self-dependency??? `MainScenePass` ?????????????? pass ?????? pre-pass ????CRG ?? render pass???????? Vulkan ?????

### Notes
- ??? `cmake --build build --target GLTFSampleViewer --config Debug`??????


## 2026-03-05

### Task
? `GLTF_RG_USE_PURE_MAINSCENE_PASS` ?????? pass?MainScene only?color+depth ????

### Changes
- ? `examples/GLTFSampleViewer/VulkanGLTFSampleViewerRender.cpp` ? `initRenderGraph()` ???? CRG ???
  - ?? swapchain images ? merge ? color target?
  - ?? `depthStencil.image` ?? depth/depth-stencil target?
  - ????? `crg::RenderPass`?`MainScenePass.Pure`?????? `recordRenderGraphMainScenePassPure()`?
- `RenderPass` ?? `getPassIndex = currentBuffer`??? swapchain image ???? `ru::Config.maxPassCount`??? framebuffer ???????????
- ? `recordRenderGraphMainScenePassPure()` ????? GDR indirect ???????? compute->draw ??????? pass ??????

### Rationale
???CRG ?? render pass + framebuffer ????????????????? Shadow/SMAA/GDR??????????????????????????????

### Notes
- ????`cmake --build build --target GLTFSampleViewer --config Debug`?
- ?? pass ????? Shadow/SMAA/GDR cull ???????????????????????


## 2026-03-05

### Task
?? pure CRG ??? `FrameGraph::mergeViews` ????? swapchain image ??? merge??

### Changes
- ? `examples/GLTFSampleViewer/VulkanGLTFSampleViewerRender.cpp` ? `initRenderGraph()` ??? `mergeViews(rgSwapchainViews)`?
- ? `MainScenePass.Pure` ??????? `addOutputColourTarget(rgSwapchainViews)`?? passIndex ?????? swapchain ?? view?

### Rationale
`mergeViews` ?????? image ????????????????? swapchain image?? CRG ????????view ?? + GetPassIndexCallback?????????

### Notes
- ????`cmake --build build --target GLTFSampleViewer --config Debug`?


## 2026-03-05

### Task
?? pure CRG ? pass ???? active render pass ????VUID-02684??

### Changes
- ? `examples/GLTFSampleViewer/VulkanGLTFSampleViewer.h` ?? pure ?????
  - `crg::RenderPass* rgMainScenePurePass_`
  - `VkRenderPass rgMainScenePurePipelinePass_`
  - `bool ensurePureMainScenePipelines(uint32_t passIndex)`
- ? `examples/GLTFSampleViewer/VulkanGLTFSampleViewerRender.cpp`?
  - `MainScenePass.Pure` ????? `crg::RenderPass` runnable ???
  - ?? `ensurePureMainScenePipelines()`???? passIndex ? CRG render pass ??????? model/sky ???
  - `recordRenderGraphMainScenePassPure()` ???????????????????? active render pass ???
  - `initRenderGraph()/destroyRenderGraph()` ?? pure pass ????? render pass ????????

### Rationale
pure CRG ? active render pass ? CRG ??????????? `MainScene.RenderPass` ?????????? CRG ?? pass instance ??? render pass ??/????????? Vulkan render pass ??????

### Notes
- ????`cmake --build build --target GLTFSampleViewer --config Debug`?
- ?????? `GLTF_RG_USE_PURE_MAINSCENE_PASS` ???


## 2026-03-05

### Task
???? pure CRG ? pass ????? descriptor ????VUID-08114?????????????????

### Changes
- ? `shaders/glsl/GLTFSampleViewer/gltf2_uniforms.glsl` ????? `GLTF_TEMP_DISABLE_SHADOW`?? 1 ???? `u_ShadowSampler`?
- ? `shaders/glsl/GLTFSampleViewer/shadow.glsl` ????????
  - ???? `calculateDirectionalShadow()` ???? 1.0?
  - `getShadowCascadeDebugValue()` ???? 0.0?
  - ??????????????
- ? `examples/GLTFSampleViewer/VulkanGLTFSampleViewerRender.cpp` ? `ensurePureMainScenePipelines()` ?? pure ???? shader ?? `GLTF_TEMP_DISABLE_SHADOW=1`?

### Rationale
?? pure CRG ?????? render pass/framebuffer ???????????????? Light set ? `u_ShadowSampler` ??????????????????????????

### Notes
- ????`cmake --build build --target GLTFSampleViewer --config Debug`?
- ??????????????? ShadowPass ???????


## 2026-03-05

### Task
???? pure CRG ? pass ? skybox ??????? render pass ??????

### Changes
- ? `examples/GLTFSampleViewer/VulkanGLTFSampleViewerRender.cpp` ? `recordRenderGraphMainScenePassPure()` ??? skybox ? pipeline ??? draw ???
- ???? pure ??????????????? model pipeline ???

### Rationale
?? validation ???? `Sky.Pipeline.Solid` ? `MainScenePass.Pure` ? render pass ???????? skybox ??????????????????????

### Notes
- ????`cmake --build build --target GLTFSampleViewer --config Debug`?


## 2026-03-05

### Task
?? pure CRG ? pass ? model ?????? render pass?VUID-02684??

### Changes
- ? `examples/GLTFSampleViewer/VulkanGLTFSampleViewerRender.cpp` ? `recordRenderGraphMainScenePassPure()` ????? pure ????????? model ???
  - ?? `modelShaderMacros_` ????? `GLTF_TEMP_DISABLE_SHADOW=1`?
  - ??????? `findModelPipeline()`?????? key ??? `MainScene.RenderPass` ???

### Rationale
?? `ensurePureMainScenePipelines()` ????????? pure ???? draw ????? `modelShaderMacros_` ????????? render pass ?????????? key ?????

### Notes
- ????`cmake --build build --target GLTFSampleViewer --config Debug`?


## 2026-03-05

### Task
??? pure CRG ? pass ??????? render pass ???????VUID-02684??

### Changes
- ? `examples/GLTFSampleViewer/VulkanGLTFSampleViewerRender.cpp` ? `ensurePureMainScenePipelines()` ?????????????? `pipelineMgr_->destroy()`?????????????? CRG render pass ???

### Rationale
?????????????????????? active render pass?????????? render pass ?????????????????????

### Notes
- ????`cmake --build build --target GLTFSampleViewer --config Debug`?
- ??????????????????????


## 2026-03-05

### Task
?? pure CRG ??? swapchain ????????? `COLOR_ATTACHMENT_OPTIMAL` ? present ?????

### Changes
- ? `examples/GLTFSampleViewer/VulkanGLTFSampleViewerRender.cpp` ? `initRenderGraph()`?`GLTF_RG_USE_PURE_MAINSCENE_PASS` ???????? swapchain ?? view ????????
  - `rgGraph_->addOutput(swapView, crg::makeLayoutState(crg::ImageLayout::ePresentSrc));`

### Rationale
CRG ???? pass ?????????????????????????????`vkQueuePresentKHR` ??? `VUID-VkPresentInfoKHR-pImageIndices-01430`????? `ePresentSrc` ??CRG ???????? present ??????

### Notes
- ????`cmake --build build --target GLTFSampleViewer --config Debug`?


## 2026-03-05

### Task
?? pure CRG ???? `vkCmdDrawIndexed` ? render pass ??????

### Changes
- ? `examples/GLTFSampleViewer/VulkanGLTFSampleViewerRender.cpp` ? `recordRenderGraphMainScenePassPure()` ????? `drawUI(cmd)` ???
- ??????????? UI ????? `mainPass_` ?? render pass???????? pure CRG pass?

### Rationale
pure CRG ??? active render pass ? `MainScenePass.Pure*`?? UI ???? `MainScene.RenderPass` ??????????? `VUID-vkCmdDrawIndexed-renderPass-02684`???? UI ?????????????

### Notes
- ??? `cmake --build build --target GLTFSampleViewer --config Debug`?
- ?????? UI???? pure CRG ????????? UI pipeline/render pass?


## 2026-03-05

### Task
?? pure CRG ??????????????

### Changes
- ? `examples/GLTFSampleViewer/VulkanGLTFSampleViewerRender.cpp` ? pure ????? `MainScenePass.Pure` ?????????????
- ?????? `{0.886, 0.886, 0.886, 1.0}`??????? `1.0`?

### Rationale
CRG `addOutput*Target` ?? clear ?? 0?????? 0 ??? `LESS_OR_EQUAL` ???????????????????????? 1.0 ?????????

### Notes
- ??? `cmake --build build --target GLTFSampleViewer --config Debug`?


## 2026-03-06

### Task
? pure ?????? CRG ?????????? pre-pass ???????????????????

### Changes
- ? `examples/GLTFSampleViewer/VulkanGLTFSampleViewerRender.cpp` ?????? `recordRenderGraphMainScenePrePassPure()`?????? `vkCmdPipelineBarrier` ??? `UNDEFINED->READ_ONLY` ???????
- ? `examples/GLTFSampleViewer/VulkanGLTFSampleViewerRender.cpp` ?? `recordRenderGraphMainScenePass()` ? pure ?????????????? mixed ??????????
- ? `examples/GLTFSampleViewer/VulkanGLTFSampleViewer.h` ?? pure CRG ????????`ensurePureMainScenePipelines()`?`recordRenderGraphMainScenePassPure()`?`rgMainScenePurePass_`?`rgMainScenePurePipelinePass_`?

### Rationale
pure ??????? CRG ???? render pass ???????? pre-pass/?????????????????????? SMAA/Shadow ?????????????

### Notes
- ??? `cmake --build build --target GLTFSampleViewer --config Debug`??????
- ????????????????Shadow/SMAA/UI ? pure ????????????


## 2026-03-06

### Task
? pure ??????? Shadow RG ?????????????????

### Changes
- ? `examples/GLTFSampleViewer/VulkanGLTFSampleViewerRender.cpp` ? pure ?? `initRenderGraph()` ??? `ShadowGpuCullPass.Pure -> ShadowPass.Pure -> MainScenePass.Pure` ????
- ? `examples/GLTFSampleViewer/VulkanGLTFSampleViewerRender.cpp` ??? pure ????? `GLTF_TEMP_DISABLE_SHADOW` ????
- ? `examples/GLTFSampleViewer/VulkanGLTFSampleViewerRender.cpp` ? `recordRenderGraphMainScenePassPure()` ?????????????????????????

### Rationale
?? pure ??????????????????????????? `return 1` ?????????? CRG ?????????????? SMAA/UI ? pure ??

### Notes
- ??? `cmake --build build --target GLTFSampleViewer --config Debug`??????
- ????? Shadow ?????pure ????? pass ???????


## 2026-03-06

### Task
?? pure ??????????????????? `Set 2 Binding 1` ?????

### Changes
- ? `examples/GLTFSampleViewer/VulkanGLTFSampleViewerRender.cpp` ? `recordRenderGraphMainScenePassPure()` ????????????????
- ??????????? `depthArrayView/momentsArrayView`??? `LightManager::setShadowMap()`??????? `uploadDescriptorSet2Gpu + vkUpdateDescriptorSets`?

### Rationale
pure ??? pass ??/?????????????????????????????????????? `u_ShadowSampler` ????????????????????????????????

### Notes
- ??? `cmake --build build --target GLTFSampleViewer --config Debug`??????
- ???????????? Light ????????? pure ????????????????


## 2026-03-06

### Task
?? Light ???????????????????????? Set2/Binding1 ??????

### Changes
- ? `examples/GLTFSampleViewer/Light.h` ? `examples/GLTFSampleViewer/Light.cpp` ?? fallback ?????1x1 2D array ?? + sampler?????/?????
- ?? `LightManager::setShadowMap()`??????????? fallback ??????? `u_ShadowEnabled` ? 0?
- ?? `LightManager::uploadDescriptorSet2Gpu()`????????????????? `LIGHT_SHADOWMAP_BINDING`????????????

### Rationale
????????? `u_ShadowSampler` ??Vulkan ???? binding ?????????????????? descriptor ?????????? `VUID-vkCmdDrawIndexed-None-08114`??? fallback ?????????????

### Notes
- ??? `cmake --build build --target GLTFSampleViewer --config Debug`??????
- fallback ??????????????????? `setShadowMap()` ????? shadow map?


## 2026-03-06

### Task
?? pure ??? SMAA ???? `GLTF_RG_USE_PURE_MAINSCENE_PASS=1` ?? MainScene+SMAA ??

### Changes
- ? `examples/GLTFSampleViewer/VulkanGLTFSampleViewerRender.cpp` ? pure ????
  - `MainScenePass.Pure` ??? `smaaEnabled_ && smaaPass_.isReady` ??? SMAA scene ??/???????
  - ?? `SmaaEdgePass.Pure -> SmaaBlendPass.Pure -> SmaaResolvePass.Pure` ? RG ??????????? record ??????
  - `recordRenderGraphMainScenePassPure()` ? SMAA ??????/??????? GDR ???????? SMAA ?????
- ? `examples/GLTFSampleViewer/VulkanGLTFSampleViewer.cpp` ? `prepare()` ??`preparePipelines()` ??????? RG????????????? SMAA/Shadow ?????????

### Rationale
?????? `initScene()` ?? `preparePipelines()`????? RG?pure ??????? SMAA ???????????? `smaaPass_.isReady` ????????? SMAA ??

### Notes
- ??? `cmake --build build --target GLTFSampleViewer --config Debug`??????
- ??? pure SMAA ????????????? `recordSmaa*` ??? barrier/render pass ??? pure ??


## 2026-03-06

### Task
?? pure ??? SMAA Edge Pass ????????oldLayout ??????????

### Changes
- ?? `examples/GLTFSampleViewer/VulkanGLTFSampleViewerSMAA.cpp` ? `recordSmaaEdgePass()`?
- ??? `SMAA.Scene.Color/Depth` ??? `insertImageMemoryBarrier` ?????
- ???? `VkMemoryBarrier`?Color/Depth ? -> Fragment Shader ??????????????? oldLayout?

### Rationale
pure+CRG ????SMAA ?????????????????????? `SHADER_READ_ONLY_OPTIMAL` ???? `COLOR_ATTACHMENT_OPTIMAL` ????? `VUID-VkImageMemoryBarrier-oldLayout-01197`?????????????????????

### Notes
- ??? `cmake --build build --target GLTFSampleViewer --config Debug`?
- ???????? validation???? VUID ?????


## 2026-03-06

### Task
? `GLTF_RG_USE_PURE_MAINSCENE_PASS=1` ?? SMAA ?? CRG ??????? pure ??????? barrier?

### Changes
- ?? `examples/GLTFSampleViewer/VulkanGLTFSampleViewerRender.cpp`?
- pure ??????? `SMAA.Scene/Edge/Blend` ?????SMAA ?? pass ?? `addInputSampled`/`addOutputColourTarget` ????????????? token?
- ?? `examples/GLTFSampleViewer/VulkanGLTFSampleViewerSMAA.cpp`?
- `recordSmaaEdgePass()` ?????????? pure ?????pure ?????? barrier?
- ?? pure ?? SMAA ????????????? CRG ?????????

### Rationale
pure ?????? CRG ???? sampled/color target ??????????????????????? `oldLayout` ????????? CRG ???????????????record ?????? pure barrier?

### Notes
- ??? `cmake --build build --target GLTFSampleViewer --config Debug`?
- ?? SMAA ?? pass ?? `RunnablePass + ?? begin/end render pass`????????? pure CRG ???????????? record?


## 2026-03-06

### Task
? pure ???? SMAA ????? CRG RenderPass ??????? token ????????

### Changes
- ?? `examples/GLTFSampleViewer/VulkanGLTFSampleViewerRender.cpp`?
- `SmaaEdgePass.Pure/SmaaBlendPass.Pure/SmaaResolvePass.Pure` ? `RunnablePass` ?? `crg::RenderPass`?
- pure SMAA ?????? attachment?`MainScene` ???? sampled ??? Edge?Edge ?? sampled ? Blend?Resolve sampled `SceneColor+Blend` ???? swapchain?
- `recordRenderGraphSmaa*` ? pure ?????? `recordSmaa*PassPure()`???? pure ????? begin/end render pass??

### Rationale
pure+CRG ???????/?????????? CRG ????????? transfer token ???? sampled ????????????????????? attachment ????????????

### Notes
- ??? `cmake --build build --target GLTFSampleViewer --config Debug`?
- ?????? validation??? pure ??? `SMAA.Scene.Depth.Image` ?? VUID ????

## 2026-03-06

### Task
修复 pure+CRG 路径下 SMAA pass 的 render pass 兼容性错误（VUID 02684）。

### Changes
- 在 `SMAAPassResources` 中新增 pure 专用 pipeline 及其绑定的 render pass 记录。
- 新增 `ensurePureSmaaPipelines()`，按 CRG 当前 pass 的 `VkRenderPass` 动态创建/重建 pure SMAA pipeline。
- 修改 `recordRenderGraphSmaaEdgePass/BlendPass/ResolvePass` 回调签名，传入 `passIndex`，并在 pure 路径调用上述重建逻辑。
- pure 路径绘制函数改为绑定 pure pipeline，不再复用 legacy `SMAA.*.RenderPass` 上创建的 pipeline。

### Rationale
报错本质是“当前 active render pass 与 pipeline 创建时 render pass 不兼容”。pure+CRG 里 active pass 由 CRG 生成，不能继续绑定 legacy framebuffer 上创建的 SMAA pipeline，必须针对 CRG pass 重新建管线。

### Notes
- 已通过 `cmake --build build --target GLTFSampleViewer --config Debug`。
- 仍需你本地验证运行时：Edge/Blend/Resolve 三段都应无 02684，若后续出现布局类 VUID，再按 pure 资源流继续清理。

## 2026-03-06

### Task
修复 pure SMAA Resolve 仍绑定 legacy pipeline 导致的 render pass 不兼容错误。

### Changes
- 修改 `examples/GLTFSampleViewer/VulkanGLTFSampleViewerSMAA.cpp`。
- `recordSmaaResolvePass()` 恢复为绑定 legacy 管线（`neighborhoodPipeline/debugDisplayPipeline`）。
- `recordSmaaResolvePassPure()` 改为绑定 pure 管线（`neighborhoodPipelinePure/debugDisplayPipelinePure`），并补充空句柄保护返回。

### Rationale
Resolve 的 pure/legacy 管线在前次修复中发生了错位，导致 pure CRG pass 内仍绑定到 `MainScene.RenderPass` 上创建的 legacy pipeline，引发 `VUID-vkCmdDraw-renderPass-02684`。

### Notes
- 已通过 `cmake --build build --target GLTFSampleViewer --config Debug`。
- 请复测 pure+SMAA，重点确认 `SmaaResolvePass.Pure` 不再出现 02684。

## 2026-03-06

### Task
修复 pure 主通道只清屏不出图的问题（恢复主通道完整绘制路径）。

### Changes
- 修改 `examples/GLTFSampleViewer/VulkanGLTFSampleViewerRender.cpp` 的 `recordRenderGraphMainScenePassPure()`。
- 恢复 pure 主通道中的 skybox 绘制。
- pure 主通道不再仅绘制 opaque，补回 transmission/transparent 队列绘制。
- 去掉 pure 下强制关闭 GDR 的临时逻辑，改回与主路径一致的启用条件。

### Rationale
当前 pure 分支存在多处“临时降级”代码，导致在某些场景下没有任何可见几何进入最终输出，结果只剩清屏色。先恢复与主路径一致的绘制分支，避免纯路径被调试分支截断。

### Notes
- 已通过 `cmake --build build --target GLTFSampleViewer --config Debug`。
- 如仍白屏，下一步将直接打印每帧 `opaque/transmission/transparent` draw 数与 GDR drawCount 进行定位。

## 2026-03-06

### Task
修复 pure 主通道内 GDR 间接绘制触发的 render pass 兼容性错误（VUID 02684）。

### Changes
- 修改 `examples/GLTFSampleViewer/VulkanGLTFSampleViewerRender.cpp` 的 `recordRenderGraphMainScenePassPure()`。
- 在 `GLTF_RG_USE_PURE_MAINSCENE_PASS` 分支下临时禁用 `useGpuDrivenOpaque`，强制 pure 主通道使用 legacy 绘制。

### Rationale
`GDR.Pipeline.Graphics.Linear.Solid` 仍是按 legacy `MainScene.RenderPass` 创建，在 pure `MainScenePass.Pure` 中绑定会触发 render pass 不兼容。先回退 legacy 绘制，避免 pure 主通道被 GDR 管线阻断。

### Notes
- 本地编译链接阶段失败：`LNK1168`（`GLTFSampleViewer.exe` 被占用）。
- 需先关闭正在运行的程序，再执行完整构建验证。

## 2026-03-06

### Task
修复 pure SMAA 三个 pass 无 draw 的问题（确保回调使用稳定的 pass 索引）。

### Changes
- 修改 `examples/GLTFSampleViewer/VulkanGLTFSampleViewerRender.cpp`。
- `recordRenderGraphSmaaEdgePass/BlendPass/ResolvePass` 在 pure 分支不再使用 CRG 回调传入的 `passIndex` 去构建 pure 管线。
- 统一改为使用 `currentBuffer` 作为 `ensurePureSmaaPipelines()` 的索引来源。

### Rationale
在 pure 分支中，SMAA pass 的 draw 是否执行依赖 `ensurePureSmaaPipelines()` 是否成功。此前使用回调 `passIndex` 可能导致索引不稳定，进而管线未就绪、回调提前 return，最终 RenderDoc 看到 pass 存在但无 draw。

### Notes
- 已通过 `cmake --build build --target GLTFSampleViewer --config Debug`。
- 请复测 RenderDoc：重点看 `SmaaEdge/Blend/Resolve` 是否都有 fullscreen 三角形 draw。

## 2026-03-06

### Task
修复 `recordSmaaEdgePassPure` 中 pure 管线一直为空导致 SMAA 三个 pass 无 draw 的问题。

### Changes
- 将 `GLTF_RG_USE_PURE_MAINSCENE_PASS` 的默认定义从 `VulkanGLTFSampleViewerRender.cpp` 移到 `VulkanGLTFSampleViewer.h`，让所有编译单元看到同一宏值。
- 删除 `VulkanGLTFSampleViewerRender.cpp` 内的局部默认定义。
- 在 `VulkanGLTFSampleViewerSMAA.cpp` 增加 `RenderPass` 头文件包含，确保可调用 pure pass 的 `getRenderPass()`。

### Rationale
之前该宏只在 `Render.cpp` 生效，`SMAA.cpp` 中被当作未定义（值 0），`ensurePureSmaaPipelines()` 直接走了非 pure 分支返回，导致 `edgePipelinePure` 永远不创建，RenderDoc 看到 SMAA pass 存在但没有 draw。

### Notes
- 已通过 `cmake --build build --target GLTFSampleViewer --config Debug`。
- 需本地运行确认 `recordSmaaEdgePassPure` 不再命中 `edgePipelinePure == VK_NULL_HANDLE`。

## 2026-03-06

### Task
修复 pure+SMAA 第二帧开始触发的 02684（SMAA Resolve pass 内 indexed draw 的 render pass 不兼容）。

### Changes
- 修改 `examples/GLTFSampleViewer/VulkanGLTFSampleViewerRender.cpp`。
- 在 pure 分支 `recordRenderGraphSmaaResolvePass()` 中，将 `recordSmaaResolvePassPure(..., drawOverlay)` 改为 `drawOverlay=false`。

### Rationale
报错点是 `vkCmdDrawIndexed`，来源是 `drawUI()`（ImGui indexed draw）。当前 pure Resolve pass 无 depth 附件，而 UI pipeline 仍基于 legacy `MainScene.RenderPass`，导致 render pass 兼容性错误。先在 pure Resolve 关闭 UI 绘制，保证纯 CRG 主链路稳定。

### Notes
- 已通过 `cmake --build build --target GLTFSampleViewer --config Debug`。
- 后续若需要 UI，需为 pure 最终 pass 单独创建兼容的 UI pipeline。

## 2026-03-06

### Task
在 pure+CRG 路径下恢复 ImGui 绘制，并保持与 Resolve pass 的 render pass 兼容。

### Changes
- 修改 `examples/GLTFSampleViewer/VulkanGLTFSampleViewer.h`，新增 `rgPureUiPipelinePass_` 与 `ensurePureUiPipeline()`。
- 修改 `examples/GLTFSampleViewer/VulkanGLTFSampleViewerRender.cpp`：
- 新增 `ensurePureUiPipeline()`，在 pure 路径按 Resolve pass 的 `VkRenderPass` 重新创建 UI pipeline。
- `recordRenderGraphSmaaResolvePass()` pure 分支在绘制前调用 `ensurePureUiPipeline()`，并恢复 `drawOverlay=true`。
- 在 `initRenderGraph()/destroyRenderGraph()` 中重置 `rgPureUiPipelinePass_`。

### Rationale
ImGui pipeline 与 render pass 强绑定。此前 pure Resolve pass 中禁用 UI 是为了规避 02684。现在改为针对 pure Resolve pass 动态重建 UI pipeline，可在不破坏 pure CRG 流程的前提下恢复 UI。

### Notes
- 已通过 `cmake --build build --target GLTFSampleViewer --config Debug`。
- 若后续切换到非 pure 路径，需要确认 UI pipeline 是否按目标 pass 重新创建。

## 2026-03-06

### Task
在 pure+CRG 路径中将 transmission/transparent 从主通道拆分为独立 pass，并使用独立于 solid 的管线状态。

### Changes
- 扩展 `GLTFPipelineSet`，新增 `transmission/transparent` 管线句柄。
- 在 `GLTFPipelineManager::createPipeline()` 中新增两条混合管线：开启颜色混合并关闭深度写入。
- pure 主路径新增 `recordRenderGraphTransmissionPassPure()` 与 `recordRenderGraphTransparentPassPure()`。
- `initRenderGraph()` pure 分支改为 `MainScene -> TransmissionPass -> TransparentPass -> SMAA` 串联，使用 `addInOutColourTarget/addInOutDepth*Target` 传递同一 color/depth 资源。

### Rationale
透明与透射与 opaque 的状态需求不同（混合/深度写入策略不同），放在同一 pass 和同一 solid 管线会增加排序与覆盖风险。拆分独立 pass 并使用独立管线后，行为更可控，也便于后续单独调试与演进。

### Notes
- 已通过 `cmake --build build --target GLTFSampleViewer --config Debug`。
- 当前仅在 pure+CRG 路径拆分；非 pure 路径保持现状。

## 2026-03-06

### Task
修复 pure+CRG 路径中“pipeline 已销毁后再调用 vkCmdSetViewport”导致的录制期验证错误。

### Changes
- 修改 `examples/GLTFSampleViewer/VulkanGLTFSampleViewerRender.cpp`：
- `recordRenderGraphMainScenePassPure()` 先绑定有效图形管线，再设置 viewport/scissor。
- `recordRenderGraphTransmissionPassPure()` 与 `recordRenderGraphTransparentPassPure()` 同步调整为“先 bind pipeline，再 set viewport/scissor”。
- 修改 `examples/GLTFSampleViewer/VulkanGLTFSampleViewerSMAA.cpp`：
- `recordSmaaEdgePassPure/recordSmaaBlendPassPure/recordSmaaResolvePassPure` 改为先绑定 pure 管线，再设置动态 viewport/scissor。

### Rationale
pure 路径会重建管线对象，若先执行动态状态命令，验证层会检查“当前已绑定管线”并可能命中已销毁句柄。先绑定本次 pass 的有效管线可避免该状态污染。

### Notes
- 已通过 `cmake --build build --target GLTFSampleViewer --config Debug`。
- 若仍有同类错误，需要继续检查是否存在其它 pass 在 bind 前设置动态状态。

## 2026-03-06

### Task
修复 pure+CRG 透明/透射分离后出现的“vkCmdBindPipeline 命中已销毁管线”录制期验证错误。

### Changes
- 修改 `examples/GLTFSampleViewer/VulkanGLTFSampleViewerRender.cpp`：
- `recordRenderGraphTransmissionPassPure()` 去掉对 `ensurePureMainScenePipelines()` 的重复调用。
- `recordRenderGraphTransparentPassPure()` 去掉对 `ensurePureMainScenePipelines()` 的重复调用。

### Rationale
`ensurePureMainScenePipelines()` 在 render pass 变化时会销毁并重建全局模型/天空盒管线。此前在主通道已绑定管线后，又在 transmission/transparent 回调里重复调用该函数，会在同一命令缓冲录制期间销毁已引用管线，触发 `commandBuffer-recording` 类 VUID。去掉重复调用后，避免中途销毁。

### Notes
- 已通过 `cmake --build build --target GLTFSampleViewer --config Debug`。
- 若后续需要为 transmission/transparent 使用与主通道不兼容的 render pass，应引入独立 pipeline manager，避免再次复用/销毁同一套管线。

## 2026-03-06

### Task
修复 pure+CRG 路径下 transmission 采样源为黑色的问题。 

### Changes
- 修改 `examples/GLTFSampleViewer/VulkanGLTFSampleViewerRender.cpp`：
- 在 pure 分支导入 `rgTransmissionFramebuffer_` 对应图像，创建 `RGTransmissionExternal.Pure` 视图。
- 新增 `OpaquePass.Pure`（RunnablePass），复用 `recordRenderGraphOpaquePass()` 先写入 transmission 源图像。
- 主通道 `MainScenePass.Pure` 的输入依赖改为优先依赖 `OpaquePass.Pure` 输出 token，确保 transmission 源先完成。

### Rationale
transmission 着色依赖环境集里的 `u_TransmissionFramebufferSampler`。pure 路径此前没有任何 pass 写入 `rgTransmissionFramebuffer_`，导致采样一直是清屏黑色。补上前置写入 pass 后，transmission 采样可拿到上一阶段场景颜色。

### Notes
- 已通过 `cmake --build build --target GLTFSampleViewer --config Debug`。
- 当前 `OpaquePass.Pure` 仍是 RunnablePass+手工 render pass；后续若要“完全 pure”，需把该 pass 迁移为纯 CRG RenderPass 回调。

## 2026-03-06

### Task
在 pure+CRG 路径中改为“传输源复制”方案，避免 transmission 源黑屏并规避中途销毁管线风险。

### Changes
- 修改 `examples/GLTFSampleViewer/VulkanGLTFSampleViewerRender.cpp`：
- pure 分支新增 `TransmissionSourcePass.Pure`（transfer pass），将主通道颜色复制到 `RGTransmissionExternal.Pure`。
- `TransmissionPass.Pure` 增加对 transmission 外部图像的 `addInputSampledImage` 与前置 transfer 依赖。
- 移除先前 `OpaquePass.Pure` 手工渲染回写 transmission 源的依赖路径。

### Rationale
transmission 需要采样“上一阶段场景颜色”，但 pure 路径原先没有生产该源；直接重用渲染管线去写外部目标会引入 render pass 兼容与管线生命周期风险。改为 transfer 复制后，依赖关系与布局由 RG 管理，路径更稳定。

### Notes
- 已通过 `cmake --build build --target GLTFSampleViewer --config Debug`。
- 该方案要求 transmission 外部图像在运行期可被 transfer 写入；若验证层后续提示 usage/layout 问题，再补齐对应 image usage 与声明。

## 2026-03-06

### Task
为 transmission 复制路径补齐图像 usage，避免 transfer 写入阶段触发用法错误。

### Changes
- 修改 `examples/GLTFSampleViewer/VulkanGLTFSampleViewer.cpp`：
- `createRgTransmissionFramebuffer()` 中 transmission 颜色附件 usage 增加 `VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT`（MSAA resolve 附件与非 MSAA 颜色附件均补齐）。

### Rationale
`TransmissionSourcePass.Pure` 通过 `vkCmdCopyImage` 写入 transmission 外部图像，目标图像必须声明 transfer usage。否则会在验证层触发 image usage 相关 VUID。

### Notes
- 已通过 `cmake --build build --target GLTFSampleViewer --config Debug`。
- 若后续继续细化纯 CRG，可把 transmission 源改为图内 ping-pong 纹理，减少外部导入图像依赖。

## 2026-03-06

### Task
修复 pure+CRG 路径中 MainScene 颜色附件被 CRG 设为 TransferSrc 时的 usage 不匹配报错。

### Changes
- 修改 `examples/GLTFSampleViewer/VulkanGLTFSampleViewerSMAA.cpp`：
- `createSmaaPassResources()` 创建 `SMAA.Scene.Color` 附件时，usage 增加 `VK_IMAGE_USAGE_TRANSFER_SRC_BIT`。

### Rationale
pure 路径新增了 transmission 源复制 pass，CRG 会把 MainScene 颜色附件的最终布局推到 `TRANSFER_SRC_OPTIMAL`。若底层图像未声明 `TRANSFER_SRC` usage，会在 `vkCmdBeginRenderPass` 命中 00898。

### Notes
- 已通过 `cmake --build build --target GLTFSampleViewer --config Debug`。
- 若后续改回非 copy 方案，可再评估是否保留该 usage。

## 2026-03-06

### Task
修复 pure+CRG 中 Transmission/Transparent pass 使用主通道管线导致的 render pass 兼容性错误（02684）。

### Changes
- 修改 `examples/GLTFSampleViewer/GLTFShaderVariant.h/.cpp`：
- `PipelineVariantKey` 新增 `renderPass` 字段，并纳入 `buildKey/hash/equals`。
- 修改 `examples/GLTFSampleViewer/GLTFPipelineManager.cpp`：
- pipeline key 生成时加入当前 `renderPass`，同一常量但不同 pass 会生成独立管线缓存。
- `configure()` 不再因 `renderPass` 变化清空全量缓存（仅 sampleCount/pipelineCache 变化时清空）。
- 修改 `examples/GLTFSampleViewer/VulkanGLTFSampleViewer.h/.cpp`：
- pure 路径新增 `rgTransmissionPurePass_`、`rgTransparentPurePass_` 指针。
- 新增 `ensurePureScenePipelinesForRenderPass(VkRenderPass)`，按目标 pass 渲染通道确保对应管线。
- `recordRenderGraphTransmissionPassPure()` / `recordRenderGraphTransparentPassPure()` 改为使用各自 pass 的 render pass 创建/查找管线。

### Rationale
Transmission/Transparent pass 的 render pass 与 MainScene pass 不同，复用 MainScene 管线必然触发兼容性 VUID。把 `renderPass` 纳入管线变体键后，可以在一个管理器内并存多套 pass 专属管线，同时避免录制过程中反复销毁重建。

### Notes
- 已通过 `cmake --build build --target GLTFSampleViewer --config Debug`。
- 当前仅收敛 pure 路径；非 pure 路径保持原行为。

## 2026-03-07

### Task
稳定 pure CRG 主链路，清理 MainScene/Transmission/Transparent 的临时逻辑。

### Changes
- 在 `examples/GLTFSampleViewer/VulkanGLTFSampleViewerRender.cpp` 新增 `syncShadowMapDescriptorForCurrentMode()`，把阴影描述符更新移到 `updateScene()` 阶段。
- 在 `examples/GLTFSampleViewer/VulkanGLTFSampleViewerRender.cpp` 新增 `ensurePureUiPipelineForRenderPass(VkRenderPass)`，使非 SMAA 路径可在 MainScene pass 绘制 UI。
- 调整 `recordRenderGraphSmaaResolvePass()` 的 pure 分支，UI 管线准备改为使用回调 pass 索引。
- 在 `examples/GLTFSampleViewer/VulkanGLTFSampleViewerShadow.cpp` 中，`createShadowPassResources()` 改为调用统一的阴影描述符同步逻辑，并在重建前清空缓存。
- 在 `examples/GLTFSampleViewer/VulkanGLTFSampleViewer.h` 补充 pure UI/阴影同步所需成员与声明。

### Rationale
将阴影描述符更新与 UI pipeline 绑定从 pass 录制回调中拆出，改为显式辅助流程，避免依赖 legacy 隐式行为。

### Notes
- 已执行 `cmake --build build --config Debug --target GLTFSampleViewer`，构建通过（仅存在既有 warning）。

## 2026-03-07

### Task
推进“GPU-driven 与 pure CRG 兼容”第 1 阶段：打通 pure 主通道的 GDR opaque 路径。

### Changes
- 修改 `examples/GLTFSampleViewer/GpuDrivenResources.h/.cpp`：
- 新增按 `VkRenderPass` 维度的图形管线缓存（`ensureGraphicsPipelines` + renderPass 版 `getGraphicsPipeline`）。
- 将 GDR 图形管线从“单一 render pass”改为“按需创建并缓存多 render pass 变体”，保留 compute/shadow 管线逻辑。
- 修改 `examples/GLTFSampleViewer/VulkanGLTFSampleViewerRender.cpp`：
- `recordRenderGraphMainScenePassPure()` 恢复 GDR 使能判断，不再强制关闭。
- pure 主通道绘制前按当前 pure pass 的 `VkRenderPass` 调用 `ensureGraphicsPipelines`，并使用 renderPass 版 `getGraphicsPipeline`。
- pure 图中新增 `MainGpuCullPass.Pure`，依赖 `ShadowPass.Pure` 后执行，并将其 token 串到 `MainScenePass.Pure` 前置依赖。

### Rationale
pure 路径此前不兼容的核心是：GDR 图形管线只按 legacy render pass 创建，且 pure 图里缺少 main cull 阶段。先补齐这两点，才能在 pure 主通道安全启用 `vkCmdDrawIndirectCount`。

### Notes
- 已执行 `cmake --build build --config Debug --target GLTFSampleViewer`，构建通过（仅既有 warning）。
- 仍需你本地做运行期回归：重点看 pure+GDR 下 Opaque、Transmission、Transparent 与 SMAA 组合。 

## 2026-03-07

### Task
修复 pure+GDR 接入后玻璃再次抖动：避免非 opaque 材质进入 GDR 主通道间接绘制。

### Changes
- 修改 `examples/GLTFSampleViewer/GpuDrivenResources.cpp`。
- `rebuildStaticResources()` 从 `buildPrimitiveGpuArrayAll` 改为 `buildPrimitiveGpuArray`。
- `updatePerFrameResources()` 从 `buildInstanceGpuArrayAll` 改为 `buildInstanceGpuArrayOpaque`。

### Rationale
pure 主通道启用 GDR 后，若把 transparent/transmission 也写入间接绘制列表，会在 opaque pass 发生错误深度写入与叠加，导致玻璃区域出现随镜头变化的块状抖动。当前阶段 GDR 仅接管 opaque，透明/透射继续走独立 pass。

### Notes
- 已执行 `cmake --build build --config Debug --target GLTFSampleViewer`，构建通过（仅既有 warning）。

## 2026-03-07

### Task
继续定位 pure+GDR 玻璃抖动，修复主剔除包围球重复变换导致的错误剔除。

### Changes
- 修改 `examples/GLTFSampleViewer/SceneManager.cpp`。
- 将 `PrimitiveGpu::sphereBounds` 改为写入 primitive 局部空间包围球（不再写世界空间）。
- 保留 shader 侧通过 `instance.model` 转世界空间的流程，避免 CPU/GPU 双重变换。

### Rationale
`gdr_cull.comp` 会把 `sphereBounds` 按 `instance.model` 变换到世界空间；若 CPU 端已写入世界空间包围球，会发生重复变换，导致 frustum cull 抖动与块状伪影（在 transmission 视图中更明显）。

### Notes
- 已执行 `cmake --build build --config Debug --target GLTFSampleViewer`，构建通过（仅既有 warning）。
## 2026-03-07

### Task
修复 pure CRG 下 SMAA 管线每帧重复创建的问题。

### Changes
- 修改 `examples/GLTFSampleViewer/VulkanGLTFSampleViewer.h`，为 pure SMAA 增加按 `VkRenderPass` 维度的 pipeline 缓存表。
- 修改 `examples/GLTFSampleViewer/VulkanGLTFSampleViewerSMAA.cpp`，`ensurePureSmaaPipelines()` 改为命中缓存复用，仅在首次遇到目标 pass 时创建管线。
- 修改 `SMAAPassResources::destroy()`，统一销毁并清理 pure SMAA 的缓存表与活动句柄。

### Rationale
pure CRG 中 resolve pass 可能在不同 render pass 实例下切换。原实现只保留单句柄并在 pass 变化时销毁重建，导致每帧触发 `createPipelineForPass`。改为“按 pass 缓存 + 活动句柄切换”后，可避免频繁创建销毁并稳定运行时开销。

### Notes
- 已执行 `cmake --build build --config Debug --target GLTFSampleViewer`，构建通过。
## 2026-03-07

### Task
按最小改动重构 pure SMAA 初始化：使用就绪标记避免每帧重建管线。

### Changes
- 修改 `examples/GLTFSampleViewer/VulkanGLTFSampleViewer.h`：移除 pure SMAA 的按 pass map 缓存，新增 `isPureReady` 标记。
- 修改 `examples/GLTFSampleViewer/VulkanGLTFSampleViewerSMAA.cpp`：`ensurePureSmaaPipelines()` 增加一次性创建分支，命中 `isPureReady` 后直接返回。
- 修改 `SMAAPassResources::destroy()`：恢复纯句柄销毁路径，并重置 `isPureReady`。

### Rationale
当前目标是先消除“每帧 createPipelineForPass”这个热点，不引入额外缓存容器和复杂生命周期。pure SMAA 管线改为初始化后复用，重建时由现有 `destroy()/createSmaaPassResources()` 统一接管。

### Notes
- 已执行 `cmake --build build --config Debug --target GLTFSampleViewer`，构建通过（仅既有 warning）。
## 2026-03-07

### Task
推进 pure CRG 的 UI 与 SMAA 收口，统一 UI 绘制落点。

### Changes
- 修改 `examples/GLTFSampleViewer/VulkanGLTFSampleViewerRender.cpp`：移除 `recordRenderGraphMainScenePassPure()` 中的 UI 绘制。
- 修改 `examples/GLTFSampleViewer/VulkanGLTFSampleViewerRender.cpp`：在 `recordRenderGraphTransparentPassPure()` 末尾补充 UI 绘制（仅 `SMAA` 关闭时）。

### Rationale
pure CRG 中 MainScene 后还会执行 Transmission/Transparent；若在 MainScene 直接绘制 UI，会被后续透明层覆盖。将 UI 统一到最终颜色阶段：`SMAA 开启 -> Resolve`，`SMAA 关闭 -> Transparent`，可保证叠加顺序稳定。

### Notes
- 已执行 `cmake --build build --config Debug --target GLTFSampleViewer`，构建通过（仅既有 warning）。
## 2026-03-07

### Task
推进 pure CRG 下 GPU-driven indirect 第 2 阶段：补齐 Transmission/Transparent 分层剔除与间接绘制链路。

### Changes
- 修改 `examples/GLTFSampleViewer/SceneManager.h/.cpp`：`buildInstanceGpuArrayAll` 增加 transmission/transparent 计数输出；修正队列筛选，允许 transmission primitive/instance 进入 GDR 数据。
- 修改 `examples/GLTFSampleViewer/GpuDrivenResources.h/.cpp`：
- 每帧记录 Opaque/Transmission/Transparent 三段实例计数；提供按队列查询 offset/count 接口。
- static/per-frame 资源改为基于 `buildPrimitiveGpuArrayAll`、`buildInstanceGpuArrayAll`。
- 图形管线新增 transparent（含 linear）变体，并扩展按队列取管线接口。
- 修改 `examples/GLTFSampleViewer/GpuDrivenStructs.h` 与 `shaders/glsl/GLTFSampleViewer/gdr_cull.comp`：
- cull push constants 新增 `instanceStart`，支持对实例数组子区间剔除。
- 修改 `examples/GLTFSampleViewer/VulkanGLTFSampleViewer.h/.cpp`：
- 新增 `recordRenderGraphTransmissionGpuCullPass` / `recordRenderGraphTransparentGpuCullPass`，并抽取 `recordRenderGraphMainGpuCullPassForQueue`。
- pure 图中新增 `TransmissionGpuCullPass.Pure`、`TransparentGpuCullPass.Pure` 及 token 依赖，串接到对应 render pass。
- pure 的 Transmission/Transparent pass 增加 GPU-driven indirect 绘制与 legacy（skin）回退路径。

### Rationale
第 1 阶段只覆盖 opaque，会保留大量 transmission/transparent draw call。当前改动将“按队列分段实例 + 按队列 cull + 按队列 indirect draw”打通，并通过 CRG token 显式约束顺序，降低 draw call 同时保持与 pure 主链路一致的执行拓扑。

### Notes
- 已执行 `cmake --build build --config Debug --target GLTFSampleViewer`，构建通过（仅既有 warning）。
- 透明混合结果仍受实例写入顺序影响，后续可继续接入 depth key 排序或 GPU sort。 
## 2026-03-07

### Task
修复 Pure CRG 里 TransmissionPass/TransparentPass 的 vkCmdPipelineBarrier 验证错误（VUID-vkCmdPipelineBarrier-None-07889）。

### Changes
- 在 `recordRenderGraphMainGpuCullPassForQueue` 的 compute dispatch 后新增 indirect/readcount 缓冲可见性屏障（`COMPUTE_SHADER` -> `DRAW_INDIRECT`）。
- 删除 `recordRenderGraphTransmissionPassPure` 内部（RenderPass 子通道中）的 `vkCmdPipelineBarrier`。
- 删除 `recordRenderGraphTransparentPassPure` 内部（RenderPass 子通道中）的 `vkCmdPipelineBarrier`。
- 本地重新编译 `GLTFSampleViewer`，确认代码可编译通过。

### Rationale
`vkCmdPipelineBarrier` 不能在未声明 self-dependency 的 RenderPass 子通道内调用。将屏障前移到独立 compute cull pass 末尾，既满足 Vulkan 规范，也能保证后续 indirect draw 读取到最新写入结果。

### Notes
- 该修复针对主场景 main indirect 缓冲的可见性同步；运行时仍建议开启 validation 继续观察是否存在其他 pass 的同步告警。
## 2026-03-07

### Task
Pure CRG 主线同步收口：将 compute->indirect 同步集中到 cull 末尾并规避 draw pass 重复屏障。

### Changes
- 在 `VulkanGLTFSampleViewerRender.cpp` 增加 `insertComputeToIndirectBufferBarrier` 帮助函数，统一 main/shadow 间接绘制缓冲可见性屏障。
- `recordRenderGraphMainGpuCullPassForQueue` 改为调用统一屏障函数，不再内联重复 barrier 代码。
- `recordRenderGraphShadowGpuCullPass` 在 dispatch 后补齐 compute->indirect 屏障。
- `recordShadowCasterPass` 中的 pre-draw 屏障改为仅在 `!GLTF_RG_USE_PURE_MAINSCENE_PASS` 分支保留，避免 pure 主线重复。

### Rationale
Pure CRG 中 main/shadow 都已有独立 cull pass，屏障应在 cull 写入结束后统一落点，避免在 draw 入口分散同步逻辑并降低重复屏障带来的维护风险。

### Notes
- 未改动资产与生成产物；仅调整 pure 主线同步位置与宏分支行为。
## 2026-03-07

### Task
补齐 Pure+Shadow 的 GPU-driven 阴影能力，接入 cutout 片元以修复 MASK 材质阴影。

### Changes
- `GpuDrivenResources` 新增阴影管线变体接口：`getShadowGraphicsPipeline(bool cutout)`，并保留原有无参接口兼容。
- 阴影管线创建改为同时生成 `shadow_caster.frag` 与 `shadow_gdr_cutout.frag` 两套管线，销毁/调试标签同步覆盖。
- `recordShadowCasterPass` 的 GPU-driven 分支改为优先使用 cutout 阴影管线。
- 重写 `shadow_gdr.vert`，补齐传递 `UV0/UV1/MaterialIndex` 到片元，供 `shadow_gdr_cutout.frag` 执行 alpha mask 裁剪。

### Rationale
GPU-driven 阴影的 static 间接绘制需要在片元阶段识别 MASK 材质并执行 discard，否则会得到错误遮挡。通过统一使用可处理 mask 的 cutout 变体，可在不拆分 draw list 的前提下保证正确性。

### Notes
- 当前策略以正确性为先，GPU-driven 阴影默认走 cutout 变体；后续可再按场景是否含 MASK 做性能分流。
## 2026-03-07

### Task
收口 Pure CRG 的 Transmission/Transparent 两条路径，统一间接绘制与调试标签规则。

### Changes
- 在 `VulkanGLTFSampleViewerRender.cpp` 新增队列标签帮助函数：`getGpuDrivenQueueLabel`、`buildPureQueueCaption`、`buildPureQueueDrawLabel`。
- `recordRenderGraphTransmissionPassPure` 与 `recordRenderGraphTransparentPassPure` 统一改为使用 `GpuDrivenDrawQueue queue` 驱动：
  - `hasDrawableInstances` / `getGraphicsPipeline` / `getQueueInstanceCount` 统一走同一套队列参数。
  - GPU-driven indirect 标签统一为 `Draw.GpuDriven.<Queue>.IndirectCount`。
  - legacy draw 标签统一走 `buildPureQueueDrawLabel`。
- Opaque pure pass 的 GPU-driven 标签也统一为同一命名风格（显式 Opaque）。

### Rationale
Transmission 与 Transparent 的行为原本虽接近，但硬编码字符串和队列常量分散，长期容易出现“修一处漏一处”。统一队列驱动与标签生成后，行为一致性和调试可读性更稳定。

### Notes
- 本次不改变绘制功能分支，只做逻辑收口与命名统一。
## 2026-03-07

### Task
完成 Pure CRG 下 SMAA + UI 的管线重建收口，封死按帧重复创建路径。

### Changes
- 重写 `ensurePureSmaaPipelines`：改为按 RenderPass 句柄命中缓存。
  - 新增 `ensurePipelineForPass` 逻辑：`pipeline != null && cachedPass == targetPass` 直接复用。
  - 仅在 RenderPass 变化或管线失效时销毁并重建对应 SMAA 管线。
- `recordRenderGraphSmaaEdgePass / BlendPass / ResolvePass` 统一传入 `passIndex` 给 `ensurePureSmaaPipelines`，避免依赖全局 `currentBuffer`。
- `isPureReady` 状态在失败场景明确回落为 `false`，成功后再置 `true`。

### Rationale
Pure 分支中 RenderPass 实例以帧索引组织，缓存命中条件应基于句柄而非“是否曾创建过”。这样可以避免每帧重建，也能在 resize/rebuild 后正确重建。

### Notes
- UI 管线仍通过 `ensurePureUiPipelineForRenderPass` 按目标 RenderPass 对齐，本次重点是修正 SMAA 的纯路径缓存判定。
## 2026-03-07

### Task
增强 GLTF 与 GDR 的 PSO 缓存可观测性，输出 hit/miss/create 统计用于验证缓存命中行为。

### Changes
- `GLTFPipelineManager` 新增 `GLTFPipelineCacheStats`：统计 model/skybox 的 `hit/miss/create`，并提供只读查询与重置接口。
- `GpuDrivenResources` 新增 `PipelineCacheStats`：统计 graphics `hit/miss/create` 与 shadow 管线创建次数。
- `ensureModelPipeline / ensureSkyboxPipeline / ensureGraphicsPipelines` 接入统计更新逻辑。
- `VulkanGLTFSampleViewerUI.cpp` 在 Rendering 面板增加缓存统计显示：
  - `PSO(Model)`、`PSO(Sky)`、`PSO(GDR)`。

### Rationale
纯看代码很难判断缓存是否稳定命中。引入最小统计后，可直接在运行时确认“预热后不再增长”的目标是否达成，并能区分普通 GLTF 与 GDR 的缓存行为。

### Notes
- 统计为进程内累计值；资源重建后会重置。
## 2026-03-07

### Task
新增 Pure CRG 回归脚本与文档，并支持通过命令行覆盖关键运行开关。

### Changes
- `VulkanGLTFSampleViewer` 新增 `applyStartupArgsFromCommandLine`，支持 `--gltf-model`、`--gltf-model-glb`、`--gltf-gdr`、`--gltf-smaa`、`--gltf-wireframe`。
- 在构造流程中于 `loadSettingsFromIni` 后应用命令行覆盖，保证回归脚本可稳定控制运行配置。
- 新增 `tools/RunPureCrgRegression.ps1`，执行 Pure 主线核心组合并输出 `summary.txt/json`，失败返回非 0。
- 新增 `examples/GLTFSampleViewer/PureCRGRegression.md`，说明回归矩阵、日志路径与通过/失败判据。

### Rationale
Pure CRG 收口后需要可重复执行的最小回归矩阵来快速发现同步、SMAA、透明通道与 GPU-driven 组合回归。命令行覆盖可以避免依赖 UI 手工切换，降低复现成本并提高排查效率。

### Notes
- 已执行 `cmake --build build --config Debug --target GLTFSampleViewer`，编译通过。
- 已执行脚本 smoke（`-SkipBuild -BenchmarkFrames 1`），脚本可运行并生成汇总日志。
## 2026-03-07

### Task
修正 PSO 统计展示语义，避免把累计命中计数误判为缓存异常增长。

### Changes
- `GLTFPipelineCacheStats` 新增 `modelLive`、`skyboxLive`，表示当前缓存中的活跃变体数量。
- `GpuDrivenResources::PipelineCacheStats` 新增 `graphicsLive`，表示当前 GDR 图形管线缓存数量。
- 在 `ensureModelPipeline`、`ensureSkyboxPipeline`、`ensureGraphicsPipelines` 以及缓存清理路径中维护 live 计数。
- UI 文案改为 `L/M/C`：`L` 显示 live 数量，不再把累计 `H` 放在首位展示。

### Rationale
`H` 是累计命中次数，按帧调用 ensure 时必然持续增长，不能直接用于判断是否“每帧重建 PSO”。使用 live 数量可直接观察缓存是否稳定（稳定后应基本不变），更符合定位缓存问题的需求。

### Notes
- 已执行 `cmake --build build --config Debug --target GLTFSampleViewer`，构建通过。
## 2026-03-07

### Task
修复 UI 切换（尤其 SMAA 与常量开关）触发的 RenderGraph 崩溃问题。

### Changes
- 在 `OnUpdateUIOverlay` 中，`Apply Macros` 改为先 `destroyRenderGraph()` 再 `preparePipelines()`。
- `oldConstantValue != constantValue_` 分支改为先 `destroyRenderGraph()` 再 `preparePipelines()`。
- `oldSmaaEnabled != smaaEnabled_` 分支增加 `destroyRenderGraph()`，避免图内记录命令继续引用旧的 render pass/framebuffer。

### Rationale
UI 切换会重建 pipeline/SMAA 资源；若不先销毁并重录 RenderGraph，已记录命令会引用失效 render pass/framebuffer，最终在 `vkCmdBeginRenderPass` 触发崩溃或 validation 错误。

### Notes
- 已执行 `cmake --build build --config Debug --target GLTFSampleViewer`，构建通过。
## 2026-03-07

### Task
修复 Bistro 场景中窗玻璃可见性不稳定问题，回退 pure 路径下透明相关队列的 GPU-driven 绘制。

### Changes
- 修改 `VulkanGLTFSampleViewerRender.cpp`：在 `recordRenderGraphTransmissionPassPure` 中禁用 transmission 队列的 GDR indirect 绘制。
- 修改 `VulkanGLTFSampleViewerRender.cpp`：在 `recordRenderGraphTransparentPassPure` 中禁用 transparent 队列的 GDR indirect 绘制。
- 保留 opaque 与 shadow 的 GPU-driven 路径不变。

### Rationale
当前 GDR 对 transmission/transparent 仅完成剔除与间接绘制，没有提供稳定的后向前排序。Bistro 这类高密度玻璃场景依赖正确混合顺序，继续走 unsorted indirect 会导致窗玻璃随视角出现忽隐忽现。

### Notes
- 已执行 `cmake --build build --config Debug --target GLTFSampleViewer`，构建通过。
- 这是正确性优先的保守回退；后续如需重新启用，需要先补齐透明排序或 GPU sort。

## 2026-03-07

### Task
?? Bistro ??? cutout ???????????????????????

### Changes
- ? `AnimatedModel` ? `ALPHAMODE_MASK` ? drawable ????????? opaque ???
- ? `SceneManager` ? GPU-driven ??????? `ALPHAMODE_BLEND` ?????????? transmission ???? opaque?
- ???? `GLTFSampleViewer`???????????

### Rationale
cutout ???? alpha test ?????????????? `ALPHAMODE_MASK` ????????? opaque ??????????????????????Bistro ?? opaque/cutout??????? alpha-blend ? alpha-test ?????

### Notes
- ??? Bistro ???????????????????????

## 2026-03-07

### Task
?? Bistro ????????????????????? cutout ??????

### Changes
- ? `GLTFPipelineManager` ? glTF ?????????? `VK_CULL_MODE_BACK_BIT` ?? `VK_CULL_MODE_NONE`?
- ? `GpuDrivenResources` ??????? GDR ?????????????? `VK_CULL_MODE_NONE`?
- ???? `GLTFSampleViewer`???????????

### Rationale
????? `doubleSided`?shader ???? `gl_FrontFacing` ?????????????????????????? foliage ???? cutout ?????????????????????/??????????????????????????????????????????

### Notes
- ????????????????????? `doubleSided` ??????????

## 2026-03-07

### Task
????????????? cutout ??????? Bistro ???????? MASK ?????

### Changes
- ? `AnimatedModel` ? drawable ???????? `ALPHAMODE_MASK` ???
- ? `SceneManager` ? GPU-driven primitive/instance ???????? `ALPHAMODE_MASK` ???
- ???? `GLTFSampleViewer`?????????????

### Rationale
???????????????? cutout ?????? opaque ????????/PSO ??????? MASK ???????????????????????

### Notes
- ????????cutout ???????????????????

## 2026-03-07

### Task
???? Bistro ???????????? opaque ? GPU-driven ???

### Changes
- ? `VulkanGLTFSampleViewerRender.cpp` ?? opaque ? GPU-driven ????????
- ? `VulkanGLTFSampleViewerShadow.cpp` ?? shadow ? GPU-driven opaque ????????
- ???? `GLTFSampleViewer`?????????????

### Rationale
cutout ??????????????????? MASK?????????????? static opaque ? indirect/GPU-driven ?????????? legacy ???????????????? GDR ??????? GDR ?????

### Notes
- ???????????????

## 2026-03-08

### Task
?? `GLTF_RG_USE_PURE_MAINSCENE_PASS=0` ???????? pure ? non-pure ???????? pure ???? pass?

### Changes
- ?? `hasTransparent_` ???????????????????????
- pure CRG ??????? transmission/transparent ???????? pass?????????? `TransmissionPass.Pure` ? `TransparentPass.Pure`?
- ? pure ???? transparent pass ???? SMAA ????? `MainScenePass.Pure` ???? UI?
- ??/???????????? RenderGraph ???
- ???? `GLTFSampleViewer`???????????

### Rationale
???? non-pure ? Bistro ??? transmission/transparent ????????? render pass?? pure ???????????? in-out render pass?????? depth/color ?? pass ???????????? pass ??? attachment ????????????????????????

### Notes
- ?????????????????cutout/GDR ?????????????????????? pure ?????

## 2026-03-08

### Task
?? `GLTF_RG_USE_PURE_MAINSCENE_PASS=0` ????????? pure CRG ?? pure ????? pass ???????

### Changes
- ? `initRenderGraph()` ????????????????? transparent ???
- pure ???????????? `TransmissionPass.Pure` ? `TransparentPass.Pure`???? pass ??????? color/depth attachment?
- ?? pure ? UI ????????????????????? pass?????transmission ? transparent????
- ???? `GLTFSampleViewer`???????????

### Rationale
??? pure ???????????????????????? pure ????? render pass ????? transmission/transparent pass ??? attachment ? in-out ??? render pass ????????? depth/color ???????????????????

### Notes
- ???????? Bistro ???????????

## 2026-03-08

### Task
?? Pure CRG ? Bistro ????????????

### Changes
- ?? `RenderPassHolder` ?????????????/?????????? stage ? access mask?
- ???? Pure ?????????????? RenderGraph ????????????

### Rationale
????????????????? render pass ?????????Pure ???? CRG ???? render pass?? non-pure ?? render pass ???????????????????????????????????

### Notes
- ?????? `GLTF_RG_USE_PURE_MAINSCENE_PASS=1` ?? Bistro ?????????

## 2026-03-08

### Task
???? Pure CRG ? Bistro ????????? pure ? non-pure ?????????

### Changes
- ?? `RenderPassHolder` ? render pass ??????????????/?????
- ?? `sampled` ??? RenderPass???????????? stage/access ?? subpass dependency?

### Rationale
Pure ???? SMAA Edge/Blend/Resolve ?? CRG RenderPass?? pass ?????? pass ???/?????????????????? dependency ?????????/????????????????????? sampled ???????????? non-pure ?????? pre-pass barrier ??????

### Notes
- ??? `cmake --build build --config Debug --target GLTFSampleViewer`??????
- ?????? `GLTF_RG_USE_PURE_MAINSCENE_PASS=1` ? `SMAA` ???? Bistro ????

## 2026-03-08

### Task
???? Pure CRG + SMAA ? Bistro ??????????????? SMAA ???

### Changes
- ? pure ???? `SmaaEdge/Blend/Resolve` ? CRG `RenderPass` ??? `RunnablePass`????? legacy SMAA ????? framebuffer/render pass?
- ? pure ??????? `SceneSmaaToken`?? token ?? `Main/Transmission/Transparent -> SMAA Edge -> Blend -> Resolve` ??????
- `recordSmaaEdgePass()` ?????????? barrier ???????????? pure ???

### Rationale
??????????pure + SMAA ?????????????? pure ???????????????? pure ? SMAA ?? `RenderPass` ???/??/?????? SMAA ?????????? legacy ???????????????? pure SMAA???????????????????

### Notes
- ??? `cmake --build build --config Debug --target GLTFSampleViewer`??????
- ??????????????????? SMAA ???? pure CRG???????????? pure RenderPass ??

## 2026-03-08

### Task
?? pure ???? legacy SMAA ????????????????

### Changes
- ? SMAA ???????? `imageLayout` ?? `VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL`?
- ? pure ?? `recordSmaaEdgePass()` ??? `SMAA.Scene.Color/Depth` ??????????
  - Color: `COLOR_ATTACHMENT_OPTIMAL -> SHADER_READ_ONLY_OPTIMAL`
  - Depth: `DEPTH_STENCIL_ATTACHMENT_OPTIMAL -> DEPTH_STENCIL_READ_ONLY_OPTIMAL`

### Rationale
?? pure ???? `SMAA.Scene.Color/Depth` ?? CRG ????????pass ????????? attachment layout?? legacy SMAA Edge ?????????????????????????????????????????? SMAA ??????? legacy??????? Edge ?????????????

### Notes
- ??? `cmake --build build --config Debug --target GLTFSampleViewer`??????
- ?????????????? pass ??????

## 2026-03-08

### Task
??????? pure + SMAA ? Bistro ??????????

### Changes
- ? `pure + SMAA + ? transmission/transparent` ????? `MainScenePass.Pure` ????? `RunnablePass`????? `SMAA.Scene` ??? render pass/framebuffer
- ?? `recordRenderGraphMainScenePassPureToSmaaSceneLegacy()`??????????????? GPU-driven opaque ??

### Rationale
???????????????????non-pure ??????? `SMAA.Scene` render pass?? pure ?? CRG ????? color/depth ???? render pass??? Bistro ?? opaque-only ??????????????????? pure ???? `SMAA.Scene` ????? CRG render pass ???

### Notes
- ??????? Bistro???????? pure ?????? depth/color ? render pass ???????
- ?????????

## 2026-03-08

### Task
?? cutout ??? pure ???????????????????????

### Changes
- ?? `AnimatedModel.cpp`?? `ALPHAMODE_BLEND` ?? transparent ???`MASK/OPAQUE` ???? opaque ??
- ?? `SceneManager.cpp`?GPU-driven ????????? `BLEND` ?? transparent???? transmission ???? opaque

### Rationale
????????? `OPAQUE` ????? transparent ?????? alpha-test ? cutout ?????????????????Bistro ????????????????????? `MASK` ?? opaque???????????????

### Notes
- ?????????

## 2026-03-08

### Task
????????? cutout ??????????????????????

### Changes
- ?? `GLTFPipelineManager.cpp`??????? rasterization state ?????? `VK_CULL_MODE_NONE`
- ?? `GpuDrivenResources.cpp`?GPU-driven ???????????????? `VK_CULL_MODE_NONE`

### Rationale
??????????? render-pass/???????????? `doubleSided` ?? PSO?????????? cutout ????????? `BACK` ????????????????????????????????????????????????

### Notes
- ????????????????? `doubleSided` ?? PSO ???????????
- ?????????

## 2026-03-08

### Task
?? pure + SMAA ? legacy ???????? `recordSmaaEdgePass()` ????????????

### Changes
- ?? `rgUseLegacyMainSceneForSmaa_`???? pure RenderGraph ???????? legacy `SMAA.Scene` ?????
- ?? `recordSmaaEdgePass()`????? legacy ?????????? `COLOR_ATTACHMENT_OPTIMAL/DEPTH_STENCIL_ATTACHMENT_OPTIMAL -> *_READ_ONLY_OPTIMAL` ???????????? non-pure ? memory barrier

### Rationale
legacy `SMAA.Scene` render pass ????scene color/depth ???? render pass final layout ??????????? CRG ???????? attachment layout?????? oldLayout ???? validation?????????????

### Notes
- ?????????

## 2026-03-08

### Task
? Bistro ????? pure ??? BLEND/transmission ? GPU-driven indirect?????????

### Changes
- ?? `VulkanGLTFSampleViewerRender.cpp`?`recordRenderGraphTransmissionPassPure()` ??? transmission ??? GPU-driven indirect
- ?? `VulkanGLTFSampleViewerRender.cpp`?`recordRenderGraphTransparentPassPure()` ??? transparent ??? GPU-driven indirect

### Rationale
??????? BLEND ???? OPAQUE ??????????????????? opaque ?????? pure ??? transparent/transmission ????? GPU-driven indirect??????????????????????????????????????????? legacy ?????????????

### Notes
- ?????????

## 2026-03-08

### Task
?????????????????????????????????

### Changes
- ?? `VulkanDebug.cpp` ??????? validation ????????
- ?? `GLTFPipelineManager.cpp` ? `GpuDrivenResources.cpp` ??????????????
- ?? transparent/transmission ??? legacy ???pure+SMAA ??????? `MASK/BLEND` ??????

### Rationale
???????????????????? GPU-driven indirect ? pure+SMAA ?????????????????????????????????????????????

### Notes
- `RenderPassHolder.cpp` ??????????????????????????????
- ?????????

## 2026-03-08

### Task
?? transparent ???????????????????? pure ???

### Changes
- ?? `Material.cpp` ?? `BLEND` ???? `OPAQUE` ??????
- ?? `AnimatedModel.cpp` ??????????????????
- ?? `VulkanGLTFSampleViewerRender.cpp` ? `pure + SMAA + !hasTransmission_` ?? transparent ????? pass???? `TransparentPass.Pure` ????

### Rationale
???????????????`pure=0` ????? `BLEND->OPAQUE` ? pure ???????????? pure ??? transparent ? pass ????????????????????????????????????????????

### Notes
- ?????????? `SMAA=On && !hasTransmission_` ? transparent ???
## 2026-03-08

### Task
补齐 Cutout 队列与管线维度，为 Pure CRG 独立 CutoutPass 做数据准备。

### Changes
- 在 `AnimatedModel`、`SceneManager`、`GpuDrivenResources` 中新增 `Cutout` 队列、实例计数与偏移顺序。
- 在 `GLTFPipelineManager` 中新增 `cutout` 管线句柄，当前先沿用不混合且开启深度写入的兼容状态。
- 在现有 non-pure / 兼容路径中先将 `cutoutQueue_` 按 opaque 同路径绘制，避免仅重分类就导致物体缺失。

### Rationale
先把 `MASK` 从 `transparent` 中独立出来，建立稳定的数据与管线语义，再单独调整 Pure CRG 的 pass 拓扑。这样可以把“分类修正”和“render pass 重构”拆开，降低回归面。

### Notes
- 本次只补齐 Cutout 维度，Pure CRG 的独立 `CutoutPass.Pure` 放到下一提交。
## 2026-03-08

### Task
为 Pure CRG 建立独立的 `CutoutPass.Pure` 拓扑，并让 `MASK` 不再混入主场景 opaque 绘制。

### Changes
- 在 Pure RenderGraph 中新增 `CutoutPass.Pure`，放在 `MainScenePass.Pure` 之后、Transmission 相关 pass 之前。
- 新增 `recordRenderGraphCutoutPassPure()`，使用 `cutout` 管线单独绘制 `cutoutQueue_`。
- 调整 Pure 场景的最后输出挂接点与 UI 挂接条件，使 CutoutPass 能正确接入后续 SMAA、Transmission 与 Transparent。

### Rationale
`MASK` 语义需要保留深度写入，但又不应继续混在 opaque 主场景里，否则后续 pass 顺序与独立验证都无法成立。先把 CutoutPass 拆出来，可以在不动 transparent 正式收口的前提下，把 pass 拓扑和 attachment 生命周期先稳定下来。

### Notes
- 本次仍保留 `pure + SMAA + !hasTransmission_` 时的 transparent 临时折叠逻辑，下一提交再恢复独立 TransparentPass。
## 2026-03-08

### Task
恢复 Pure CRG 独立 `TransparentPass.Pure`，并收口 transmission / transparent 的跨模型排序逻辑。

### Changes
- 移除 `pure + SMAA + !hasTransmission_` 下把 transparent 折叠进主场景的临时逻辑，恢复独立 `TransparentPass.Pure`。
- 在 `AnimatedModel` 中把 `Drawable.depth_` 改为视空间深度，并在 Pure 的 transmission / transparent pass 中改为跨场景扁平化排序后再绘制。
- 保持 transmission / transparent 的 GPU-driven 关闭，只收口 legacy 透明绘制正确性。

### Rationale
此前的临时折叠只是绕开独立 transparent pass 的错误行为，不能作为最终方案。要让 Pure CRG 结构完整，transparent 必须回到独立 pass，同时排序必须跨模型一致，否则多模型透明物体在视角变化时仍会抖动或整批消失。

### Notes
- 本次仍未启用 transparent / transmission 的 GPU-driven，后续单独收口。
## 2026-03-08

### Task
补齐 Shadow 的 cutout 支持，让 `MASK` 在主场景与阴影路径中使用一致语义。

### Changes
- 为 `ShadowPassResources` 新增 `cutoutPipeline`，并在阴影录制中对 `cutoutQueue_` 单独绑定 cutout 管线。
- 新增 `shadow_cutout.vert` 与 `shadow_cutout.frag`，在片元阶段按 `u_AlphaCutoff` 执行 discard 后再写入 VSM moments。
- 更新 `compileshaders.py`，将新的 shadow cutout shader 纳入编译列表。

### Rationale
`MASK` 若继续沿用普通 shadow caster 管线，会把被 alpha test 裁掉的区域也整块投进阴影，和主场景可见性不一致。单独拆出 cutout shadow 管线，可以把 alpha discard 明确放在阴影栅格化阶段，避免树叶、栅栏、窗框等物体的阴影失真。

### Notes
- GPU-driven shadow 仍沿用现有 `shadow_gdr_cutout.frag`，本次主要补齐 CPU shadow 的 cutout 正确性。
## 2026-03-08

### Task
修正 Pure CRG 在 SMAA 打开时恢复独立 transparent pass 后出现的遮挡错误。

### Changes
- 恢复 `pure + SMAA + !hasTransmission_` 条件下的 transparent 折叠路径，不再强制创建 `TransparentPass.Pure`。
- 当场景存在 `CutoutPass.Pure` 时，将透明折叠绘制放到 cutout pass 末尾；否则仍放在主场景 pass 末尾。
- 保留独立 transparent pass 代码，仅在不命中该兼容条件时继续使用。

### Rationale
当前工程里 non-pure + SMAA 的已验证路径并不是独立 transparent render pass，而是把这批 draw 放在同一 scene pass 中处理。Pure CRG 直接恢复独立 transparent pass 后会改变深度/遮挡行为，导致 Bistro 这类场景出现大面积遮挡错误，因此先回到已验证的兼容路径，避免继续扩散回归。

### Notes
- 这说明 Pure CRG 的真正独立 transparent 方案仍未完成，后续若要继续推进，需要单独设计与 non-pure 对齐的透明语义，而不是只恢复 pass 结构。
## 2026-03-08

### Task
对照验证 non-pure 路径切换到透明专用 PSO 后是否会复现 Bistro 透明遮挡问题。

### Changes
- 在 `recordScenePasses()` 中新增临时对照开关，仅对 `pure=0 + SMAA + 无 transmission` 这条路径生效。
- 保持 `opaque/cutout/transmission` 继续走原有 `solid` 管线，只把 `transparentQueue_` 改为绑定 `mdlPipe->transparent` 后在同一个 `SMAA.ScenePass` 中绘制。
- 不拆额外 render pass，先把 `CRG/pass 拓扑` 变量排除，只验证透明 PSO 语义本身。

### Rationale
如果不改 pass 结构、只切换 `BLEND` 的图形管线语义就能复现问题，根因就不在 Pure CRG 的独立 pass，而在现有透明 PSO 与排序粒度本身。这样能更快确认当前工程的稳定基线其实并未真正使用透明专用 PSO。

### Notes
- 这是定位用改动，待验证后需要决定保留、扩展，还是整体回滚。
## 2026-03-08

### Task
继续定位 Pure 独立透明 pass 的遮挡问题，验证是否由跨场景扁平化排序引入。

### Changes
- 在 `recordRenderGraphTransparentPassPure()` 中改为先对每个 batch 的透明队列做深度排序，再按 scene batch 顺序绘制。
- 暂时移除该路径里的跨场景扁平化 `buildSortedSceneDrawableRefs()` 排序，只保留独立 transparent pass 与透明专用 PSO。
- 保持 non-pure 的对照实验代码不动，用来继续排除 `PSO` 与 `pass 拓扑` 两类变量。

### Rationale
上一轮对照已经证明：在 non-pure + SMAA 中，即使把 `transparentQueue_` 切到透明专用 PSO，只要仍留在同一个 scene pass 中，Bistro 依旧正常。这说明根因不只是透明 PSO，本轮需要继续把“独立 pass”与“排序策略”拆开验证。若 Pure 独立 pass 在对齐 non-pure 的批次顺序后恢复正常，说明问题更可能是当前跨场景扁平化排序不适合该资产，而不是 CRG 拆 pass 本身。

### Notes
- 这是继续定位用改动，待验证后再决定是否保留为正式修复。
## 2026-03-08

### Task
清理透明定位代码，并恢复 transmission 路径以便继续验证 Pure 独立透明修复。

### Changes
- 回滚 `recordScenePasses()` 里的 non-pure 透明对照代码，恢复提交态的 non-pure 绘制路径。
- 回滚 `recordRenderGraphTransmissionPassPure()` 里误改到透明队列的逻辑，恢复 transmission 原有排序与绘制。
- 保留 Pure 独立 `TransparentPass` 的排序修复：先按 batch 内深度排序，再按 scene batch 顺序绘制。

### Rationale
non-pure 对照代码已经完成定位任务，继续保留会污染正式路径。另一方面，前一轮替换过程中误伤了 transmission pass，导致 transmission 物体无法正确进入独立队列；必须先恢复该路径，才能继续验证当前 Pure 透明修复是否对 transmission 产生副作用。

### Notes
- transmission 的实际画面仍需人工复测确认。
## 2026-03-09

### Task
修正 transmission 图形管线误用 cutout/opaque 状态的问题。

### Changes
- 调整 `GLTFPipelineManager::createPipeline()` 内 `transmission` 管线的创建顺序。
- 让 `transmission` 与 `transparent` 一样在开启混合、关闭深度写入后再创建，避免沿用 cutout 的状态。

### Rationale
transmission 依赖上一通道颜色并参与半透明混合，如果仍使用 `blend off + depth write on`，就会在渲染语义上退化为实体表面。这里先修正最直接的 PSO 状态错误，避免继续在错误基线上排查 Pure CRG 结果。

### Notes
- 仍需继续人工验证 pure/non-pure 两条路径下 transmission 的画面是否一致。
## 2026-03-09

### Task
修复主程序目标误编入 `RenderGraph/test` 源文件导致无法重新编译的问题。

### Changes
- 在 `examples/CMakeLists.txt` 中为 `GLTFSampleViewer` 单独收集 `RenderGraph/test` 源文件。
- 从 `RENDERGRAPH_SRC` 中移除 `RenderGraph/test`，避免主程序目标依赖 `gtest` 和已删除的测试文件。

### Rationale
`RenderGraph/test` 属于单元测试代码，不应进入主程序链接范围。继续把它们并入 `GLTFSampleViewer` 会让重新生成后的工程在没有 `gtest` 或测试源码被删除时直接编译失败，阻断正常回归验证。

### Notes
- 当前通过 `MSBuild` 串行编译可以稳定产出新可执行文件；工程仍有第三方库缺失 PDB 的链接警告，但不影响运行。
## 2026-03-09

### Task
修正 Pure `TransparentPass` 仍按 batch 绘制导致跨模型透明排序错误的问题。

### Changes
- 将 `recordRenderGraphTransparentPassPure()` 改为复用 `buildSortedSceneDrawableRefs(..., GpuDrivenDrawQueue::Transparent)`。
- 透明绘制改成按全场景扁平化后的深度顺序提交，并仅在模型切换时重新绑定顶点与索引缓冲。

### Rationale
透明独立 pass 的核心约束是跨模型也要共享同一条深度排序序列，否则每个 batch 内部虽然有序，但 batch 之间仍会出现前后关系颠倒。这里直接复用 transmission 已验证过的扁平化路径，减少两条队列实现继续漂移的风险。

### Notes
- 仍需人工复测 Bistro 等包含多模型透明面的场景，确认画面与预期一致。
## 2026-03-09

### Task
收敛 Pure CRG 多 render pass 管线缓存，避免图重建后继续保留失效 render pass 对应的 PSO。

### Changes
- 为 `GLTFPipelineManager` 增加 `purgePipelinesForRenderPass()`，按 `VkRenderPass` 精确销毁并移除缓存条目。
- 在 `destroyRenderGraph()` 中，在 Pure 各 pass 句柄失效前批量清理其对应的 model/skybox 管线缓存。

### Rationale
Pure CRG 需要在同一个 `GLTFPipelineManager` 里共存多套 render pass 变体，不能在 `configure()` 切 pass 时直接全清，否则会在同一帧录制期间销毁已绑定 PSO。更安全的时机是 RG 真正销毁、相关 render pass 不再被任何命令缓冲引用之后，再按 render pass 精确回收旧缓存。

### Notes
- 当前收口的是 Pure CRG pass 的缓存生命周期；legacy `mainPass_` 变体仍按现有流程保留。
## 2026-03-09

### Task
修复 Pure CRG 销毁阶段按 render pass 清理缓存时的关闭崩溃。

### Changes
- 调整 `destroyRenderGraph()` 内的执行顺序，先按 `rg*PurePass_` 清理对应管线缓存，再释放 `rgRunnables_`。
- 避免在 `Runnable` 已销毁后继续通过悬空的 `crg::RenderPass*` 访问 `getRenderPass()`。

### Rationale
Pure pass 指针实际由 `rgRunnables_` 中的对象拥有。先 `reset()` 再取 `VkRenderPass` 会直接变成 use-after-free，关闭程序时就会在 CRG 的 `RenderPassHolder` 内部越界/崩溃。这里必须先取句柄、后释放拥有者，保证销毁期访问顺序符合对象生命周期。

### Notes
- 这次修复只调整销毁顺序，不改变按 render pass 定点回收缓存的策略。
## 2026-03-09

### Task
修复 Pure `TransmissionPass` 在作为最终输出 pass 时未准备兼容 UI 管线的问题。

### Changes
- 在 `recordRenderGraphTransmissionPassPure()` 中，将 `drawUI(cmd)` 改为先调用 `ensurePureUiPipelineForRenderPass(...)`。
- 仅当 `TransmissionPass` 真正成为最终输出且 `SMAA/Transparent` 未接管时，才在该 pass 内绘制 UI。

### Rationale
UI 管线和 render pass 强耦合。`TransmissionPass.Pure` 作为最后一个颜色 pass 时，如果继续复用此前为别的 render pass 创建的 UI pipeline，就会把兼容性问题隐藏成偶发崩溃或黑屏。这里补上显式准备，保证 UI 绘制与实际 framebuffer/render pass 一致。

### Notes
- 若后续继续拆更多最终输出 pass，需沿用同一规则：谁负责最终呈现，谁负责准备对应的 UI 管线。
## 2026-03-09

### Task
将 Pure CRG 的 Transparent 队列切换为 GDR 路径，并保留透明绘制顺序。

### Changes
- 在 `recordRenderGraphTransparentPassPure()` 中启用 Transparent 队列的 GDR 条件，并让 legacy 仅回退绘制 skinned 模型。
- 扩展 `GpuCullPushConstants` 与 `gdr_cull.comp`，为 Transparent 队列增加“保持输入顺序”的写入模式。
- 在 `GpuDrivenResources::updatePerFrameResources(...)` 中按相机 view 矩阵对 Transparent 实例子区间做稳定排序，再上传到实例缓冲。
- 重新编译 `gdr_cull.comp__GDR_INDIRECT=1.spv`。

### Rationale
Transparent 不能像 Opaque 那样直接用 atomic compact 输出 indirect 命令，否则并行原子写入会打乱 CPU 侧排序结果，导致混合顺序不稳定。这里改为“先按深度排序实例，再按固定槽位写命令、仅用零顶点数表示被剔除实例”，这样既能走 GDR，又不会破坏透明混合的顺序语义。

### Notes
- 当前只对 Transparent 启用了顺序保持；Transmission 仍保持现状，后续若切到 GDR 需要沿用同一策略。
## 2026-03-09

### Task
将 Pure CRG 的 Transmission 队列切换为 GDR 路径，并保留透射绘制顺序。

### Changes
- 在 `recordRenderGraphTransmissionPassPure()` 中启用 Transmission 队列的 GDR 条件，并让 legacy 仅回退绘制 skinned 模型。
- 让 `GpuDrivenResources::getGraphicsPipeline(...)` 对 Transmission 复用透明混合态管线。
- 在 `GpuDrivenResources::updatePerFrameResources(...)` 中按相机 view 深度对 Transmission 子区间做稳定排序。
- 扩展 `recordRenderGraphMainGpuCullPassForQueue()` 的保序条件，让 Transmission 与 Transparent 共用顺序保持型 indirect 输出。
- 重新编译 `gdr_cull.comp__GDR_INDIRECT=1.spv`。

### Rationale
Transmission 和 Transparent 一样依赖稳定的混合顺序；如果继续沿用 atomic compact，compute cull 会把排序打散，导致透射结果不稳定。这里沿用透明队列的策略：实例先按深度排序，再按固定槽位写 indirect 命令；同时复用 blend-on、depth-write-off 的 GDR 图形管线，保证 pure 路径和现有透射状态一致。

### Notes
- 当前 Transmission 仍未做更细的物理差异处理，只是先接入与 Transparent 一致的 GDR 混合路径。
## 2026-03-09

### Task
让 Pure CRG 的 CutoutPass 接入 GDR，并去掉对非 skinned cutout 的重复 legacy 绘制。

### Changes
- 为 `GpuDrivenResources` 增加 `cutout/cutoutLinear` 图形管线，并在队列选择与调试标签里单独区分 `Cutout`。
- 新增 `recordRenderGraphCutoutGpuCullPass()`，在 Pure 图拓扑里为 `CutoutPass.Pure` 增加独立的 compute cull 依赖。
- `recordRenderGraphCutoutPassPure()` 启用 `useGpuDrivenCutout`，非 skinned cutout 只走 GDR，skinned 继续走 legacy。

### Rationale
Cutout 需要独立的深度写入和 alpha-test 语义，不能继续混在 opaque legacy 兼容分支里，否则 Pure 主路径会重复绘制并掩盖真实的 GDR 行为。把 compute cull 与独立 cutout PSO 一起接入后，Pure CRG 的主场景队列职责才是明确的。

### Notes
- 非 Pure 路径的 `CutoutCompat` 仍保留，后续收口提交再统一清理。
## 2026-03-09

### Task
将 Pure CRG 的 Shadow 后处理从阴影投射 pass 中拆出，改为独立的 RG 阶段串接。

### Changes
- 新增 `recordRenderGraphShadowPostPass()`，将 VSM blur 从 `recordShadowCasterPass()` 中拆出。
- `recordScenePasses()` 继续在非 RG 路径里显式调用 `recordVsmBlurPass(cmd)`，保持旧路径行为不变。
- 在 Pure 图拓扑里新增 `ShadowPostPass.Pure`，让 `MainGpuCullPass.Pure` 依赖阴影后处理完成后的 token。

### Rationale
阴影投射与阴影后处理混在同一个记录函数里，会让 Pure CRG 的依赖边界不清晰，也让主场景 pass 难以明确等待“已可采样”的阴影结果。先拆成独立 RG 阶段，至少可以把 shadow 的阶段顺序和主场景依赖链表达清楚，后续再继续纯化具体的 blur/VSM pass。

### Notes
- 当前 shadow blur 仍复用既有 framebuffer/render pass 资源，后续收口提交再继续减少手工录制痕迹。
## 2026-03-09

### Task
将场景资源销毁改为按 frame-slot 延迟回收，并在 Pure CRG/GDR 路径中按需重建静态 GDR 资源。

### Changes
- 为 `SceneManager` 新增延迟销毁记录，`retireModel()` 改为只解绑模型并把 geometry/material/texture 的 UUID 放入按帧槽位的待回收队列。
- `collectRetiredModels()` 改为在安全帧槽位统一销毁模型实例资源与几何体、材质、纹理对象，并增加 `consumeGdrStaticDirty()` 脏标记消费接口。
- 在 `renderWithRenderGraph()` 中，将 retired 资源回收放在当前帧槽位 fence 等待之后，并在检测到静态资源脏时重建 `GpuDrivenResources` 的静态缓冲和描述符。

### Rationale
Pure CRG 和 GDR 会让模型资源在 GPU 队列里跨帧存活，`retireModel()` 里立即释放 geometry/material/texture 会把“CPU 已解绑”误当成“GPU 已完成使用”，这是典型的生命周期错误。改成按 frame-slot 延迟回收后，资源只有在对应 flight 槽位的 fence 确认完成后才会真的释放，同时通过静态脏标记把 primitive/material/descriptor 的重建时机固定下来，避免旧 GDR 绑定继续引用已退休资源。

### Notes
- 这次没有改 `registerModelResources()` 的即时替换语义；当前模型重载路径仍依赖重建 RG 后再替换资源。
## 2026-03-09

### Task
清理 Pure CRG 主路径里已失效的 Cutout 兼容绘制分支，收口 Cutout/Shadow 队列职责。

### Changes
- 从 `recordRenderGraphMainScenePassPureToSmaaSceneLegacy()` 中移除 `CutoutCompat` 的 legacy 兜底绘制，避免主场景 pass 再次补画 cutout。
- 从 `recordRenderGraphCutoutPassPure()` 中移除 `TransparentFolded` 的临时兼容逻辑，保留 `TransparentPass.Pure` 作为透明队列的唯一职责方。
- 重新编译并启动 `GLTFSampleViewer`，确认本次收口不会破坏当前 Pure CRG 路径的构建和启动。

### Rationale
Cutout 已经有独立的 GDR cull 和 `CutoutPass.Pure`，Transparent 也有自己的 pure pass。继续在主场景或 cutout pass 里保留旧的兼容补画，只会让队列职责变得模糊，并在排查重复绘制、闪烁或排序问题时制造噪音。先把已经不再需要的兼容支路裁掉，Pure CRG 的 pass 边界才是清晰的。

### Notes
- 当前 `ShadowPass` 里的 cutout 仍保持 legacy 绘制；这次收口只裁掉主场景纯路径里已经失效的兼容分支。
## 2026-03-09

### Task
将纹理上传改为独立命令任务管理器，避免与 `VulkanDevice` 职责耦合。

### Changes
- 新增 `base/VulkanCommandTaskManager.h/.cpp`，封装一次性命令缓冲创建、异步提交、fence 轮询与完成回调。
- `VulkanTexture` 系列接口增加可选 `CommandTaskManager*` 参数；提供管理器时改为异步提交并在回调里释放 staging 资源，未提供时保持原同步 `flushCommandBuffer` 行为。
- `Enviroment`、`TextureFactory`、`SceneResourceFactory`、`VulkanGLTFSampleViewer` 打通管理器注入链路，并在渲染循环中定期 `collectCompleted(false)` 回收已完成任务。
- 重新构建 `GLTFSampleViewer`（Debug）通过。

### Rationale
纹理上传需要短生命周期命令与 staging 资源回收，但这属于“任务调度”而非 `VulkanDevice` 的核心职责。独立管理器可以把提交策略、回调释放和等待语义集中在同一模块，降低 `VulkanDevice` 耦合度，同时保留旧调用路径以控制改动风险。

### Notes
- 当前默认 copy 队列仍沿用既有传入队列；若后续切换到独立 transfer queue，需要补充队列间同步策略。
## 2026-03-09

### Task
按“命令对象化”重构纹理上传接口：Texture 只接收 `VulkanCommand`，`VulkanCommandRAII` 仅用于作用域提交。

### Changes
- 新增 `base/VulkanCommand.h/.cpp`，实现 `VulkanCommand`（持有命令缓冲、完成回调、submit）与 `VulkanCommandRAII`（构造 begin、析构自动 end+submit）。
- 扩展 `CommandTaskManager`：新增 `allocPrimaryCmd(...)` 返回 `VulkanCommand`，继续保留 fence 追踪与回调回收能力。
- `VulkanTexture` 全部上传入口改为可选 `VulkanCommand* uploadCommand` 参数；传入命令时仅录制与注册 staging 回调，不在 Texture 内部提交命令。
- `SceneResourceFactory::loadModel`、`Enviroment::load` 改为创建局部 `VulkanCommandRAII` 批量录制多次纹理上传，并把 `VulkanCommand` 传给 `TextureFactory`。
- 重新 `cmake -S . -B build` 并构建 `GLTFSampleViewer`（Debug）通过。

### Rationale
把“命令提交生命周期”从 Texture 抽离后，Texture 只关注数据上传录制本身，提交时机由外层批处理控制，职责更单一。`VulkanCommandRAII` 只做作用域管理，不参与业务传参，避免上层接口混入 RAII 语义。

### Notes
- 当前 `VulkanCommandRAII` 采用析构自动提交；若后续需要“录制失败可取消”，可再补充显式 `cancel()` 语义。
## 2026-03-10

### Task
简化上传批次调用写法：去掉 `unique_ptr`，让 `VulkanCommandRAII` 直接提供可空 `command()` 指针。

### Changes
- `VulkanCommandRAII` 增加默认/`nullptr`/`VulkanCommand*` 构造，`command()` 改为返回 `VulkanCommand*`（无效命令返回空指针）。
- `Enviroment::load` 与 `SceneResourceFactory::loadModel` 改为栈对象写法：`VulkanCommandRAII uploadBatch(...)` + `auto* uploadCommand = uploadBatch.command();`。
- 重新构建 `GLTFSampleViewer`（Debug）通过。

### Rationale
上传批次本质是作用域对象，使用栈对象比 `unique_ptr` 更直观，且不用分支管理释放。`command()` 可空后，上层可以统一把命令指针下传给 Texture，无需再维护额外三元表达式分支。

### Notes
- 当前仍保留 `commandTaskManager_` 判空分支，避免无管理器场景崩溃。
## 2026-03-10

### Task
修复 `SceneResourceFactory::loadModel` 结束时 `vkEndCommandBuffer` 非录制态报错。

### Changes
- `CommandTaskManager::submit(...)` 增加 `endCommandBuffer` 参数，允许提交已 `end` 的命令缓冲。
- `VulkanCommand::submit()` 改为根据自身状态决定是否由 `CommandTaskManager` 执行 `vkEndCommandBuffer`，避免重复 `end`。
- 重新构建 `GLTFSampleViewer`（Debug）通过。

### Rationale
此前 `VulkanCommand::submit()` 与 `CommandTaskManager::submit()` 都可能执行 `vkEndCommandBuffer`，在部分路径触发二次 `end`，导致 validation 报错。把“是否需要 end”的责任显式传给提交层可消除该类状态错配。

### Notes
- 若后续新增手动 `end()` 调用路径，仍应统一走 `VulkanCommand::submit()`，避免直接调用 manager 造成状态分叉。
## 2026-03-10

### Task
修复 glTF 顶点属性解析对 stride/组件类型处理不完整导致的局部网格错位问题（龙眼睛错位到茶壶）。

### Changes
- 在 `AnimatedModel.cpp` 增加 accessor 读取辅助函数，统一处理 `ByteStride`、组件大小与归一化转换。
- 顶点装载改为按字节步长读取 `POSITION/NORMAL/TANGENT/TEXCOORD_0/TEXCOORD_1`，不再假设属性紧密连续存储。
- `JOINTS_0` 支持 `UNSIGNED_BYTE/UNSIGNED_SHORT`，`WEIGHTS_0` 支持 `FLOAT/UNSIGNED_BYTE/UNSIGNED_SHORT` 并按规范归一化。
- 法线/切线自动生成判断改为基于 accessor 是否存在，避免被指针类型替换影响。

### Rationale
原实现把多种属性按固定类型和固定步长强制解释，遇到 interleaved buffer 或非 float skin 数据时会读错，最终表现为局部顶点/蒙皮异常。按 accessor 元数据读取可消除该类模型相关偏移错误。

### Notes
- 该修复主要针对 glTF 规范内常见组合；若后续接入稀疏 accessor（sparse）仍需单独补充。
## 2026-03-10

### Task
继续修复同一模型错位问题：补齐 sparse accessor 与非 float 顶点分量读取。

### Changes
- `AnimatedModel.cpp` 新增 `AccessorDataView` 与 `buildAccessorDataView(...)`，统一处理 `bufferView`、`byteStride`、`normalized`、`sparse` 覆盖。
- 顶点属性读取改为通用分量解码（`BYTE/UNSIGNED_BYTE/SHORT/UNSIGNED_SHORT/UNSIGNED_INT/FLOAT`），并按 `normalized` 语义转换为 float。
- 索引装载改为走 accessor 视图路径，支持 stride 与 sparse 索引覆盖，不再依赖“紧密无偏移”的假设。
- 重新编译 `GLTFSampleViewer`（Debug）通过。

### Rationale
部分 glb/gltf 会使用 interleaved+normalized 或 sparse accessor。若仍按固定 float 指针读取，会出现局部面片错位/漂移。将解析逻辑完全绑定 accessor 元数据，可以避免这类模型相关错误。

### Notes
- 关节索引仍写入 `uchar4`，当骨骼索引超过 255 时会截断；这是现有顶点格式约束，不在本次修复范围内。
## 2026-03-10

### Task
继续排查局部子 mesh 错位问题，修正节点矩阵与 inverse bind matrix 的 glTF 语义。

### Changes
- `AnimatedModel::loadNode(...)` 改为当 glTF 节点存在 `matrix` 时直接采用该矩阵，不再与 `TRS` 叠乘。
- `AnimatedModel::setAnimationTime(...)` 同步收口，避免动画更新阶段再次把 `matrix` 与 `TRS` 重复叠加。
- `loadSkins(...)` 的 `inverseBindMatrices` 改为走通用 accessor 读取路径，避免 stride/sparse 场景下直接 `memcpy` 读错。
- 重新编译 `GLTFSampleViewer`（Debug）通过。

### Rationale
“单独挂件/眼球跑到别处”除了顶点 accessor 读取错误，另一类高概率原因就是节点局部变换被重复应用。glTF 规范要求节点使用 `matrix` 与 `TRS` 二选一；继续叠乘会把局部子节点偏移放大到明显错误位置。

### Notes
- 若问题仍存在，下一步应直接在加载后打印“节点名/primitive firstIndex/indexCount/materialIndex/局部矩阵”，核对是解析错还是绘制映射错。
## 2026-03-10

### Task
优化渲染 CPU 侧的场景批次构建，避免同一帧重复执行 `buildSceneDrawBatches`。

### Changes
- 在 `VulkanGLTFSampleViewer` 增加帧级缓存：`frameSceneDrawBatches_`、透明/透射排序引用和 skybox 队列，并在 `updateScene()` 末尾统一重建一次。
- 各个 RG pass 改为直接消费帧级缓存，不再在 `Shadow/Opaque/Main/Cutout/Transmission/Transparent` 这些 pass 内重复调用 `buildSceneDrawBatches`。
- `buildSceneDrawBatches` 增加基于 `std::thread` 的按模型分块并行构建，小场景自动退回单线程，避免为默认两三个模型场景引入额外线程开销。
- 重新构建 `GLTFSampleViewer`（Debug）通过。

### Rationale
原实现会在一帧内被多个 pass 反复调用 `buildSceneDrawBatches`，同一批节点遍历、材质分类和透明深度排序被重复做多次，属于确定性的 CPU 浪费。先把构建收敛到每帧一次，再在“模型级天然可并行”的边界上补标准库线程，可以在不改构建系统的前提下获得更稳定的收益。之所以不直接引入 OpenMP，是为了避免额外编译选项和平台差异把优化问题变成构建维护问题。

### Notes
- 当前并行粒度是“每个 `AnimatedModel` 一次分类”，因此对“单个超大 glb + 很少子模型”的场景收益有限；若后续要继续压榨 CPU，需要再下钻到节点级或 primitive 级任务拆分。
## 2026-03-10

### Task
打开 `TIMEPROFILE` 并补齐场景批次缓存相关的细分统计，便于继续分析 CPU 热点。

### Changes
- `TimeProfile.h` 中将 `TIMEPROFILE_ENABLE` 默认值改为 `1`，让当前工程直接输出耗时日志。
- 在 `rebuildFrameSceneDrawCache()` 中补充 `Scene.SortPerBatchQueues`、`Scene.BuildTransmissionRefs`、`Scene.BuildTransparentRefs`、`Scene.BuildSkyDrawables` 四个细分统计项。
- 重新构建 `GLTFSampleViewer`（Debug）通过。

### Rationale
前一轮优化只是减少了重复构建次数，但是否真的把 CPU 时间压下来，需要把“分类”“排序”“透明引用展开”“skybox 队列构建”拆开看。先把采样点补齐，再根据真实日志决定后续是继续拆任务，还是转向别的热点。

### Notes
- 当前会持续打印时间统计日志；如果后续不再需要，应把 `TIMEPROFILE_ENABLE` 改回 `0` 或在工程配置里覆写。
## 2026-03-10

### Task
把 `buildSceneDrawBatches` 的并行构建从“每帧临时起线程”改为复用常驻线程池。

### Changes
- 新增 `examples/GLTFSampleViewer/TaskThreadPool.h` 与 `examples/GLTFSampleViewer/TaskThreadPool.cpp`，提供阻塞式 `parallelFor(...)`，后台线程常驻复用，主线程也参与执行一段任务。
- `VulkanGLTFSampleViewer` 新增 `sceneDrawBatchThreadPool_` 成员，并在构造时按 `hardware_concurrency() - 1` 初始化默认工作线程数。
- `buildSceneDrawBatches(...)` 改为优先使用线程池并行构建；仅在模型数量较少时退回串行路径，避免小场景被线程调度开销反噬。
- 重新执行 `cmake -S . -B build` 与 `cmake --build build --target GLTFSampleViewer --config Debug`，构建通过。

### Rationale
上一版并行化虽然避免了单线程遍历，但每帧都创建和销毁 `std::thread`，这类开销会直接污染 CPU profile，尤其在场景规模不大时更不划算。把并行能力收敛到一个独立线程池类里，可以保留高内聚、低耦合，同时让并行调度成本稳定可控。

### Notes
- 当前线程池只服务于 `buildSceneDrawBatches`；若后续要扩展到其它 CPU 任务，应继续沿用同一个池，避免再出现多个小池互相争抢核心。
## 2026-03-10

### Task
补齐 `KHR_materials_specular` 的材质结构、binding 常量与默认值，为后续解析和着色打通数据通道。

### Changes
- 扩展 `examples/GLTFSampleViewer/gltfShaderStruct.h` 中的 `PbrMaterialUniforms`，新增 specular 因子、颜色、UV 集、纹理索引与 UV 变换，并同步追加两个材质纹理 binding 常量。
- 扩展 `shaders/glsl/GLTFSampleViewer/gltf2_constants.glsl` 与 `shaders/glsl/GLTFSampleViewer/gltf2_uniforms.glsl`，保持 GLSL 侧材质布局、采样器声明与 `MaterialInfo` 字段一致。
- 在 `examples/GLTFSampleViewer/Material.cpp` 中补上 specular 默认值，并重新执行 `cmake --build build --target GLTFSampleViewer --config Debug` 与 `compileshaders_dbg.py` 验证通过。

### Rationale
`KHR_materials_specular` 后续无论走 legacy descriptor 还是 GDR 材质数组，底层都依赖同一份 `PbrMaterialUniforms` 布局。先把 C++ 与 GLSL 的字段、binding 和默认值一次对齐，后面解析扩展与 shader 计算时才不会把问题混成“数据没进来”还是“着色算错了”。

### Notes
- 这一步只打通数据通道，尚未解析 glTF 扩展内容，也未启用 shader 里的 specular BRDF 计算。
## 2026-03-10

### Task
接入 `KHR_materials_specular` 的材质解析、feature bit 与 legacy descriptor 写入。

### Changes
- `examples/GLTFSampleViewer/Material.cpp` 中新增 `KHR_materials_specular` 的 `specularFactor`、`specularTexture`、`specularColorFactor`、`specularColorTexture` 解析。
- `Material::rebuildFlags()` 新增 `MATERIAL_SPECULAR_BIT` 判定逻辑，确保参数偏离默认值或启用任一 specular 贴图时都会打上材质特征位。
- `Material::uploadDescriptorSet2Gpu()` 补齐 `specularColorTexture` 的 sRGB 采样路径，并重新执行 Debug 构建与 shader 编译验证。

### Rationale
这一步的目标是让 glTF 扩展数据先正确进入材质系统，而不是直接把问题推到 shader 侧。只要参数、纹理索引和 descriptor 都先落稳，后面的 BRDF 计算就能专注处理“怎么算”，不用再混着排查“数据有没有读对”。

### Notes
- 当前只是把 specular 数据解析并上传到 GPU；shader 尚未真正使用这些字段参与光照计算。
## 2026-03-10

### Task
在 legacy shader 路径中接通 `KHR_materials_specular` 的 BRDF 输入与采样逻辑。

### Changes
- 在 `shaders/glsl/GLTFSampleViewer/gltf2_functions.glsl` 中新增 `getSpecularUV()`、`getSpecularColorUV()` 与 `getSpecularInfo(...)`，按规范读取 `specularTexture.a` 与 `specularColorTexture.rgb`。
- 在 `shaders/glsl/GLTFSampleViewer/gltf2_uniforms.glsl` 中启用 legacy 路径下的 `MATERIAL_SPECULAR` 宏，并补齐 specular UV transform 宏与默认初始化值。
- 重新执行 Debug 构建与 `compileshaders_dbg.py`，确保 legacy 与 GDR 变体都能继续编译。

### Rationale
现有 shader 已经为 `KHR_materials_specular` 留了入口，但真正的采样与 Fresnel 输入一直是空的。先把 legacy 路径补完整，可以直接验证 glTF 扩展读进来的数据是否确实影响高光；同时保留 GDR 的编译稳定性，把“材质数组 alias 同步”留到下一步单独收口。

### Notes
- 这一步只让 legacy shader 真正使用 specular 数据；GDR 路径还没有把新增字段映射到 bindless 材质别名。
## 2026-03-10

### Task
把 `KHR_materials_specular` 的新增字段同步接到 GDR 材质数组 alias，保证 bindless 路径也能读到同一套数据。

### Changes
- 在 `shaders/glsl/GLTFSampleViewer/gltf2_gdr_alias.glsl` 中补齐 specular UV、UVTransform、因子和两张纹理的别名映射。
- 在 `shaders/glsl/GLTFSampleViewer/gltf2_uniforms.glsl` 中将 `MATERIAL_SPECULAR` 恢复为全路径可用，让 legacy 与 GDR 共享同一段 fragment shader 逻辑。
- 重新执行 Debug 构建与 `compileshaders_dbg.py`，确认 `gltf2.frag` 与 `gltf2.frag__GDR_INDIRECT=1` 变体都能成功生成。

### Rationale
前一提交虽然已经把 specular 的光照逻辑补起来了，但 GDR 变体仍然看不到这些新增字段，等于 legacy 与 bindless 实际上跑的是两套材质能力。把 alias 同步后，`PbrMaterialUniforms` 才真正成为唯一数据源，后续排查渲染差异时也不会再被“路径不同”干扰。

### Notes
- 当前没有新增 GDR 专用特判；如果后续发现 legacy 与 GDR 视觉仍有差异，优先检查纹理数组中的 sRGB / linear 采样分桶是否完整覆盖所有颜色贴图。
## 2026-03-10

### Task
完成 `KHR_materials_specular` 接入后的收口校验，确认 binding、shader 变体与程序启动链路一致。

### Changes
- 全局检查 specular 相关 binding、材质字段、legacy sampler 与 GDR alias 的引用，确认没有遗漏旧常量或悬空字段。
- 重新执行 `cmake --build build --target GLTFSampleViewer --config Debug` 与 `compileshaders_dbg.py`，验证普通与 `GDR_INDIRECT=1` 变体都能成功生成。
- 启动 `build/bin/Debug/GLTFSampleViewer.exe` 做最小运行验证，确保本轮接入没有引入启动阶段的 shader / pipeline 崩溃。

### Rationale
这一步不是继续加能力，而是把前面四步留下的“可能只编译没跑到”的风险收掉。`KHR_materials_specular` 牵涉材质结构、descriptor binding、shader 变体和 GDR alias，只要其中一个环节漏掉，通常要到运行时才会暴露成 layout mismatch 或采样错槽位，所以需要单独做一轮收口校验。

### Notes
- 本轮只做了最小启动验证，尚未针对官方 `KHR_materials_specular` 样例资源做人工视觉比对。
## 2026-03-10

### Task
拆分 shadow caster 为 opaque/cutout 两段独立 pass，并先收口 legacy 阴影投射规则。

### Changes
- 将 `ShadowPassResources` 扩展为 `opaqueRenderPass` 与 `cutoutRenderPass` 两套主阴影 render pass，并分别创建对应 pipeline。
- 新增 `recordShadowOpaqueCasterPass` 与 `recordShadowCutoutCasterPass`，把 `opaque` 与 `cutout` 阴影绘制拆开，`transmission/transparent` 与 `skinned cutout` 不再进入 shadow caster。
- RenderGraph 中将原单一 `ShadowGpuCullPass/ShadowPass` 拆成 opaque/cutout 两段依赖链，并把 GDR 初始化改为先绑定到 opaque shadow render pass。

### Rationale
当前 cutout shadow 的问题不只是 shader，而是阴影主通道把所有材质类型混在一条 pass 里处理，导致规则和后续 GDR 拆分都无从落地。先把 legacy shadow 的 pass 语义和投影规则收紧，后续再拆 GDR 队列时就不需要继续背兼容包袱。

### Notes
- 这一提交只完成 shadow pass 规则拆分，shadow GDR 仍沿用旧的单队列资源，下一步继续拆成 opaque/cutout 双队列。
## 2026-03-10

### Task
将 shadow GDR 从单一队列拆成 opaque/cutout 双队列资源与双 dispatch 路径。

### Changes
- `GpuDrivenResources::FrameData` 拆出 `shadowOpaque` 与 `shadowCutout` 两套 indirect/count buffer 和 compute descriptor set，并让 shadow pipeline 创建分别绑定 opaque/cutout render pass。
- `SceneManager` 新增 shadow 专用实例构建接口，opaque 继续复用非 skinned opaque，cutout 单独生成非 skinned `MASK` 实例并对齐全局 primitive 索引。
- shadow RG cull/pass 改为按 `GpuDrivenDrawQueue::Opaque/Cutout` 取各自 instance range、descriptor set 和 indirect buffer，legacy 仅保留 skinned opaque 兜底。

### Rationale
前一提交只把 shadow 主通道拆成了两段，但 GDR 仍然把所有 shadow draw 混在一份 indirect/count 结果里，opaque 与 cutout 仍然相互污染。把 shadow GDR 资源、instance range 和 pass 消费点都拆开后，cutout shader 才真正只服务 cutout caster，shadow 行为也才和主渲染队列边界一致。

### Notes
- 这一提交仍保留 `getShadowGraphicsPipeline(bool cutout)` 的旧接口，下一步统一 shader 材质布局时一并改成显式队列语义。
## 2026-03-10

### Task
统一 cutout shadow shader 的材质布局来源，并清理 shadow GDR 的半语义接口。

### Changes
- 新增 `shadow_cutout_material.glsl`，把 cutout shadow 需要的 `PbrMaterialUniforms` 字段集中成单一 include，`shadow_cutout.frag` 与 `shadow_gdr_cutout.frag` 都改为复用它。
- 将 `GpuDrivenResources::getShadowGraphicsPipeline(bool)` 改成 `getShadowGraphicsPipeline(GpuDrivenDrawQueue)`，调用侧显式区分 `Opaque/Cutout`。
- 重新执行 Debug 构建和 `compileshaders_dbg.py`，确认 cutout shadow 相关 shader 与管线路径都能成功通过。

### Rationale
前两步已经把 shadow pass 和 shadow GDR 资源拆开，但 cutout shader 仍然各自手写一份材质布局，`KHR_materials_specular` 这类扩展一旦继续加字段就会再次漂移。把布局抽到共享 include 后，legacy/GDR cutout shadow 至少共用同一份字段定义，后续再扩材质系统时不会只修主渲染忘修 shadow。

### Notes
- 当前 `shadow_gdr_cutout.frag` 仍是仓库里的运行时 shader 文件，`compileshaders_dbg.py` 不会为它生成独立 `.spv`；该路径继续依赖运行时 shader 变体加载。
## 2026-03-11

### Task
为阴影级联相机添加可切换的 frustum 裁切策略（快速/精确），避免大单体物体撑大 light box。

### Changes
- 在 `GLTFConfig.h` 新增 `GLTF_SHADOW_CASCADE_CLIP_MODE` 宏及 `FAST/PRECISE` 模式常量。
- 扩展 `base/frustum.hpp`：新增 `containsPoint/getCorners/clipAABB`，并补齐 `checkSphere/checkAABB` 的 `const` 限定。
- `updateShadowCamera()` 每级构建 `cascadeFrustum`，按宏选择：`FAST` 走 frustum 外包 AABB 与物体 AABB 求交，`PRECISE` 走 `cascadeFrustum.clipAABB(...)` 点集裁切。

### Rationale
把“是否追求更紧裁切”收敛到编译期开关，在保持默认快速路径成本可控的同时，提供精确路径用于大单体场景下的阴影收敛验证与质量对比。

### Notes
- 已分别在 `FAST` 与 `PRECISE` 两种模式下执行 `cmake --build build --target GLTFSampleViewer --config Debug`，均编译通过；存在工程既有 C4819/C4715/LNK4099 警告，本次未处理。
## 2026-03-11

### Task
新增阴影调试通道并引入 `Simple` 阴影模式，用于快速排查 PCF/VSM 问题来源。

### Changes
- 在 C++/GLSL 常量中新增 `DEBUG_SHADOW_RESULT`，并在 UI Debug Channel 列表中暴露 `Shadow Result`。
- 在 C++/GLSL 常量中新增 `SHADOW_MODE_SIMPLE`，并在 UI Shadow Mode 中新增 `Simple` 选项。
- `shadow.glsl` 新增 `calculateShadowSimple(...)` 与 `getDirectionalShadowDebugValue(...)`，`gltf2_main.glsl` 接入 `DEBUG_SHADOW_RESULT` 输出阴影计算灰度结果。

### Rationale
`Simple` 模式使用最小化阴影采样路径（单次比较）可作为基线，能快速判断问题来自级联/偏移还是来自 PCF/VSM 过滤；新增调试通道可直接观察最终阴影因子，减少排查链路。

### Notes
- 已执行 `python shaders/glsl/GLTFSampleViewer/compileshaders_dbg.py` 与 `cmake --build build --target GLTFSampleViewer --config Debug`，均通过；工程既有 C4819/C4715/LNK4099 警告未处理。
## 2026-03-11

### Task
新增 4 个级联阴影贴图调试通道，分别可视化 C0/C1/C2/C3 阴影贴图采样值。

### Changes
- 扩展调试枚举：新增 `DEBUG_SHADOW_MAP_CASCADE_0/1/2/3`，并在 UI Debug Channel 列表中新增对应选项。
- `shadow.glsl` 新增 `getShadowMapDebugValue(worldPos, cascadeIndex)`，通过当前片元 worldPos 投影到指定级联并直接采样 `u_ShadowSampler.r`。
- `gltf2_main.glsl` 与 `debug.hlsl` 接入 4 个新调试通道输出；VSM 下同样显示 moments 贴图的 R 通道。

### Rationale
把每一级联阴影贴图单独可视化后，可以快速区分“级联分配/投影”问题与“滤波/融合”问题；统一显示 R 通道可同时覆盖深度图与 VSM moments 贴图，避免模式间调试口径不一致。

### Notes
- 已执行 `python shaders/glsl/GLTFSampleViewer/compileshaders_dbg.py` 与 `cmake --build build --target GLTFSampleViewer --config Debug`，均通过；工程既有 C4819/C4715/LNK4099 警告未处理。

## 2026-03-11

### Task
将 `DEBUG_SHADOW_MAP_CASCADE_*` 从 `gltf2_main` 内联调试迁移到全屏三角形 debug pass。

### Changes
- 在 `SMAAPassResources` 新增阴影级联 debug 描述符集与 `ShadowMapDebugDisplay` 管线（含 pure render pass 变体）。
- `recordSmaaResolvePass/recordSmaaResolvePassPure` 新增阴影级联通道分支：按 `DEBUG_SHADOW_MAP_CASCADE_0..3` 选择级联，按 `SHADOW_MODE` 在 depth/moments 视图间切换并全屏输出 R 通道。
- 删除 `gltf2_main.glsl` 中 `DEBUG_SHADOW_MAP_CASCADE_*` 的片元内联分支，并在 debug 背景网格排除列表中加入这 4 个通道；新增 `ShadowMapDebugDisplay.frag` 并加入 `compileshaders.py`。

### Rationale
把级联阴影图显示放到独立全屏 pass 后，调试路径与 `DEBUG_SMAA_*` 一致，不再依赖每个模型片元的 worldPos 投影，能直接观察贴图本体，定位阴影贴图生成阶段问题更直接。

### Notes
- 已执行 `python shaders/glsl/GLTFSampleViewer/compileshaders.py` 与 `cmake --build build --target GLTFSampleViewer --config Debug`，均通过；工程既有 C4819/LNK4099 警告未处理。

## 2026-03-11

### Task
复用阴影贴图调试与 SMAA 调试的全屏显示管线，并修复 CMake 工程中缺失 `debug.hlsl` 的问题。

### Changes
- 移除 `ShadowMapDebugDisplay` 专用 shader/pipeline，阴影级联调试改为复用 `SMAADebugDisplay` 管线与 render pass。
- 扩展 `SMAADebugDisplay.frag` 的 push constants 读取 `debugChannel`，在 `DEBUG_SHADOW_MAP_CASCADE_0..3` 时输出采样值 R 通道灰度，其余通道保持原始显示。
- 调整 `examples/CMakeLists.txt`：把 `shaders/glsl/<example>/*.hlsl` 加入工程并标记 `HEADER_FILE_ONLY`，确保 `debug.hlsl` 出现在 VS 工程里但不会触发 HLSL 编译。

### Rationale
同一套全屏调试逻辑只维护一份 shader/pipeline 更稳妥，后续扩展 debug channel 时不容易出现两套实现漂移；`debug.hlsl` 作为 GLSL 侧 include 文件应“可见但不编译”，用 `HEADER_FILE_ONLY` 最符合这个定位。

### Notes
- 已执行 `cmake -S . -B build`、`cmake --build build --config Debug --target GLTFSampleViewer` 与 `python shaders/glsl/GLTFSampleViewer/compileshaders.py`，均通过；工程既有 C4819/LNK4099 警告未处理。

## 2026-03-11

### Task
在 ImGui 中新增“保存相机/加载相机”，用于保存并恢复当前相机关键参数。

### Changes
- 在 `Camera1` 新增 `CameraState` 结构，以及 `saveCurrentState(...)` / `loadCurrentState(...)` 接口，覆盖 `position/direction/up/near/far/fov/aspect/exposure`（并保留 `distance/baseDistance`）。
- `loadCurrentState(...)` 新增方向与上向量到旋转四元数的重建逻辑，并在加载后刷新 UBO。
- 在 `VulkanGLTFSampleViewer` UI 中新增 `Save Camera` / `Load Camera` 按钮与状态提示，加载成功后会清空 shadow Z 滞后有效标记，避免旧级联缓存影响结果。

### Rationale
把保存/加载逻辑放在相机模块而不是 UI 层，能确保相机矩阵、透视参数和 GPU 常量缓冲同步更新，降低后续调试时状态不一致风险。

### Notes
- 已执行 `cmake --build build --config Debug --target GLTFSampleViewer`，编译通过；工程既有 C4819/LNK4099 警告未处理。

## 2026-03-11

### Task
在 `AnimatedModel` 中接入 node 粒度 BVH 缓存与查询接口，为阴影和 CPU 渲染剔除提供基础能力。

### Changes
- 新增 `getDrawableQueueGroupCulled(...)`、`appendVisibleNodeWorldBBoxes(...)`、`hasDrawableNodeBvhData()` 接口，并保留原 `getDrawableQueueGroup(...)` 回退路径。
- 在 `AnimatedModel` 内新增 drawable node 本地包围盒缓存、`external/bvh/v2` BVH 缓存、可见节点查询逻辑与脏标记机制。
- 重构 drawable 收集路径：抽取“单节点追加”逻辑，递归路径与 BVH 命中路径统一复用；动画姿态更新后按实际矩阵变化标记 BVH 脏。

### Rationale
将 node 层级 AABB 预先放入 BVH 后，阴影与渲染都可复用同一套快速可见性查询；动画仅在节点矩阵变化时标脏，可避免无谓重建并保证剔除与当前姿态一致。

### Notes
- 已执行 `cmake --build build --target GLTFSampleViewer -j 8`，编译通过；工程既有 C4819/LNK4099 警告未处理。

## 2026-03-12

### Task
尝试收紧 CSM 的 XY 覆盖范围，减少近级联阴影图有效分辨率浪费。

### Changes
- 在 `updateShadowCamera()` 中新增 `cascadeFrustum.getCorners(...)` 结果，XY 拟合优先使用级联视锥切片角点（失败时回退到 `receiverPoints`）。
- 将 XY padding 从固定 `2%` 调整为基于 texel 尺寸与小比例的自适应边界：`max(2*texel, 0.2% extent)`。

### Rationale
按接收物体包围盒拟合 XY 在大包围盒场景会偏松；改为按 camera slice 约束 XY 能更直接限制阴影覆盖范围。padding 改为 texel 级别可降低不必要外扩。

### Notes
- 已执行 `cmake --build build --target GLTFSampleViewer -j 8`，编译通过；工程既有 C4819/LNK4099 警告未处理。

## 2026-03-12

### Task
修正 `updateShadowCamera()` 中 `#elif 1` 分支的 node 包围盒世界变换。

### Changes
- 在 `#elif 1` 分支内将 `curNode->getWorldMatrix()` 改为 `modelHandle->rootTransform_ * curNode->getWorldMatrix()`。
- 增加 `primitive.bbox` 与 `worldBBox` 有效性判断，避免无效包围盒参与 frustum 检测。

### Rationale
该分支若缺少 `rootTransform_` 会导致可见包围盒处于错误空间，直接放大阴影接收区域并拉低阴影图有效分辨率。

### Notes
- 已执行 `cmake --build build --target GLTFSampleViewer -j 8`，编译通过；工程既有 C4819/LNK4099 警告未处理。

## 2026-03-12

### Task
为 `queryVisibleDrawableNodeIndices` 增加 BVH 为空时的可见性筛选回退实现。

### Changes
- 在 `AnimatedModel::queryVisibleDrawableNodeIndices(...)` 中新增 `drawableNodeBvh_.nodes.empty()` 分支。
- 回退分支按 `drawableNodeLocalBoxes_` 逐盒执行 `frustum.checkAABB(...)`，输出可见节点索引。

### Rationale
当 BVH 因异常或构建路径不可用时，保留线性筛选可避免可见性查询直接失效，保证渲染与阴影剔除流程可继续工作。

### Notes
- 已执行 `cmake --build build --target GLTFSampleViewer -j 8`，编译通过；工程既有 C4819/LNK4099 警告未处理。

## 2026-03-11

### Task
将 CPU 渲染批次构建接入 node 级 BVH 剔除，减少无效 drawable 组装。

### Changes
- `buildSceneDrawBatches(...)` 中新增一次性 `cameraViewProjection` 计算，串行与并行路径统一使用该矩阵。
- 批次构建从 `getDrawableQueueGroup(...)` 切换为 `getDrawableQueueGroupCulled(...)`，并保留 `AnimatedModel` 内部回退逻辑。
- 并行构建 lambda 同步改为传递 `cameraViewProjection`，确保并行/串行行为一致。

### Rationale
在 CPU 批次阶段先做 node 级可见性筛选，可以直接降低后续 opaque/cutout/transmission/transparent 队列的无效条目数量，且不影响 GPU Driven 的现有计算剔除链路。

### Notes
- 已执行 `cmake --build build --target GLTFSampleViewer -j 8`，编译通过；工程既有 C4819/LNK4099 警告未处理。

## 2026-03-11

### Task
将 `updateShadowCamera()` 的可见接收体筛选从 model 粒度切换为 node 粒度。

### Changes
- `updateShadowCamera()` 中可见包围盒收集改为优先调用 `AnimatedModel::appendVisibleNodeWorldBBoxes(...)`，按 node 级 BVH 查询结果追加。
- 当模型无可用 BVH 数据时，保留原有 `model->getWorldBBox().transform(root)` + `cameraFrustum.checkAABB(...)` 回退路径。
- 其余 cascade clip 逻辑（`FAST/PRECISE`）保持不变，仅替换输入包围盒来源。

### Rationale
阴影接收体按 node 粒度筛选可避免“大单体 model 但内部 node 很分散”时退化成整 model 包围盒，减少级联覆盖范围膨胀并提升稳定性。

### Notes
- 已执行 `cmake --build build --target GLTFSampleViewer -j 8`，编译通过；工程既有 C4819/LNK4099 警告未处理。

## 2026-03-11

### Task
将相机保存/加载改为“文件浏览 + INI 序列化/反序列化”，交互方式与 `Open Model File...` 一致。

### Changes
- 在 UI 侧新增 `OpenCameraIniFileDialog` / `SaveCameraIniFileDialog`（Win32），沿用 `OPENFILENAMEW` 弹窗流程选择 `.ini` 文件。
- 新增 `saveCameraStateToIni` / `loadCameraStateFromIni`，把相机参数按 `[Camera]` 节写入/读出（position/direction/up/near/far/fov/aspect/distance/baseDistance/exposure）。
- `Save Camera...` / `Load Camera...` 按钮改为文件驱动流程，并记录 `LastCameraFile` 到 `gltfsampleviewer.ini`，加载成功后重置 shadow Z 滞后缓存。

### Rationale
相机状态调试通常需要跨进程和跨机器复现，落盘为独立 INI 文件比内存槽位更实用；复用现有 Win32 文件对话框风格可减少交互心智负担。

### Notes
- 已执行 `cmake --build build --config Debug --target GLTFSampleViewer`，编译通过；工程既有 C4819/LNK4099 警告未处理。

## 2026-03-11

### Task
整理相机保存/加载 UI 逻辑，把按钮内联流程提取为静态函数。

### Changes
- 新增 `handleSaveCameraToIni(...)` 与 `handleLoadCameraFromIni(...)` 两个静态 helper，封装路径选择、INI 读写和状态提示文本。
- `OnUpdateUIOverlay` 中 `Save Camera...` / `Load Camera...` 按钮改为调用 helper，保留加载成功后重置 shadow Z 滞后缓存。

### Rationale
把按钮点击后的流程从 UI 主体抽离后，`OnUpdateUIOverlay` 更易读，且保存/加载路径和错误处理不再重复堆在渲染参数面板代码中。

### Notes
- 已执行 `cmake --build build --config Debug --target GLTFSampleViewer`，编译通过；工程既有 C4819/LNK4099 警告未处理。

## 2026-03-12

### Task
修正阴影默认距离与级联分割范围，改为基于可见物体有效深度生成 CSM splits。

### Changes
- 将 `ShadowPassResources::maxDistance` 默认值从 `100.0f` 调整为 `20.0f`。
- `updateShadowCamera()` 去除临时单模型调试分支与 `break`，统一收集所有模型可见包围盒，并在 node 级路径无结果时回退到 model 级包围盒。
- 在构建 `cascadeSplits` 前先统计可见包围盒在相机视空间的有效深度区间，使用该区间（含小幅 margin）计算 splits 并更新 `u_ShadowMaxDistance`。
- `queryVisibleDrawableNodeIndices()` 恢复 BVH 查询分支，保留 BVH 为空时线性 fallback。

### Rationale
之前 splits 直接按相机 near/far（再截断 maxDistance）计算，会把前后空白深度也分配进级联，造成有效分辨率浪费；改为按可见物体有效深度区间分割更符合 CSM 目标。临时 `break` 会导致范围统计偏差，必须移除。

### Notes
- 已执行 `cmake --build build --config Release --target GLTFSampleViewer -j 8`，编译通过；工程既有 C4819 警告未处理。

## 2026-03-12

### Task
新增 Shadow Max Distance 自动模式，并接入场景 bbox 估算与 UI 切换。

### Changes
- 在 `VulkanGLTFSampleViewer` 增加 `shadowMaxDistanceAuto_` 与 `shadowMaxDistanceAutoValue_` 成员，默认启用自动模式。
- `updateShadowCamera()` 中新增基于 `getSceneBoundingBox()` + 视空间深度的自动距离估算，上限用于约束 `farClip`；并将实时估算值回写到 UI 展示字段。
- Shadow 面板新增 `Auto Shadow Max Distance` 开关；自动模式下显示估算值并禁用手动滑条。
- 新增 INI 读写：`ShadowMaxDistanceAuto` 与 `ShadowMaxDistance`，支持启动恢复。

### Rationale
不同场景尺度差异很大，固定 `maxDistance` 需要手调；自动模式让阴影距离上限先按场景尺度收敛，再由后续可见物体有效深度分割细化，减少“参数不合场景”导致的分辨率浪费。

### Notes
- 已执行 `cmake --build build --config Release --target GLTFSampleViewer -j 8`，编译通过；工程既有 C4819 警告未处理。

## 2026-03-12

### Task
修正自动阴影距离过大问题，将自动值改为“估算+上限cap”。

### Changes
- `updateShadowCamera()` 中自动模式改为：先估算 `Auto Estimate`，再用手动参数 `Shadow Max Distance` 作为 cap，最终使用 `clamp(auto, near+1, cap)`。
- Shadow UI 增加 `Auto Estimate` 与 `Applied (capped)` 显示；自动模式下把原滑条改为 `Shadow Max Distance Cap`。
- 清理了有效深度统计中的无效语句（`if (boxMinDepth < 0) boxMinDepth = boxMinDepth;`）。

### Rationale
场景 bbox 估算偏全局，在近景里容易得出过大的自动距离；引入 cap 后可保持自动适配能力，同时用人工上限稳定收敛到可接受范围（如 Bistro 近景的 20）。

### Notes
- 已执行 `cmake --build build --config Release --target GLTFSampleViewer -j 8`，编译通过；工程既有 C4819 警告未处理。

## 2026-03-12

### Task
引入第三方库 madmann BVH（v2）源码到 `external/bvh/v2`。

### Changes
- 新增 `external/bvh/v2` 目录下 BVH 核心头文件（builder/node/bbox/ray/vec 等）。
- 新增 `external/bvh/v2/c_api` 的 C 接口实现与对应 CMake 文件。

### Rationale
项目已在 node 级剔除路径中依赖该库能力，直接纳入源码可保证构建环境一致，避免外部依赖缺失导致编译或运行路径不可用。

### Notes
- 未改动现有渲染逻辑；本次仅做第三方源码入库。

## 2026-03-12

### Task
将 UI 的相机存档改为“全设置存档”：`Save Settings` / `Load Settings`。

### Changes
- 把 `Save Camera...` / `Load Camera...` 按钮替换为 `Save Settings...` / `Load Settings...`，并改为调用新的全设置读写逻辑。
- 新增 `ViewerSettingsState` 序列化/反序列化，覆盖 Camera/Model/Rendering/Shadow/Lights 关键参数，INI 格式版本升级为 `format_version=2`。
- 文件路径记忆键由 `LastCameraFile` 改为 `LastSettingsFile`，加载成功后继续重置 shadow Z hysteresis。

### Rationale
调试复现场景需要的不仅是相机状态，通常还依赖阴影参数、灯光、后处理与环境设置；统一存档可显著降低复现成本。

### Notes
- 已执行 `cmake --build build --config Release --target GLTFSampleViewer -j 8`，编译通过；工程既有 C4819 警告未处理。

## 2026-03-12

### Task
重构 AnimatedModel 节点管理：`nodes_` 改为 `AnimatedModelNodeVector`，节点关系从指针改为索引，并由容器统一管理 BVH。

### Changes
- 新增 `AnimatedModelNodeVector`，集中管理节点数组、root 索引、gltf->internal 索引映射，以及 drawable node BVH 缓存/查询。
- `AnimatedModelNode` 的 `parent/children` 从指针改为 `parentIndex/childrenIndices`，`AnimatedModel` 内部加载、动画、关节更新、剔除、draw queue 收集全部改为索引访问。
- `Mesh::rebuild` 与 `SceneManager` 的节点递归逻辑改为“节点容器 + 节点索引”遍历，不再依赖 `AnimatedModelNode*` 树结构。

### Rationale
指针树在动画/BVH/跨模块遍历下容易出现状态分散与接口耦合，改为索引容器后可统一维护拓扑与缓存生命周期，BVH 重建/查询也能内聚在同一数据源上。

### Notes
- 已执行 `cmake --build build --config Release --target GLTFSampleViewer -j 8`，编译通过；工程既有 C4819 警告未处理。
## 2026-03-12

### Task
为材质拾取准备 CPU 侧几何缓存（顶点/索引）。

### Changes
- 在 `Geometry` 中新增 `cpuVertices` 与 `cpuIndices` 只读缓存字段。
- 在 `SceneResourceFactory::loadModel` 中把加载得到的 CPU 顶点/索引转存到 `Geometry`。
- 在 `Geometry::clear`/`destroy` 生命周期中同步清理 CPU 缓存。

### Rationale
三角形精确拾取需要稳定可访问的 CPU 网格数据，直接复用加载阶段数据可避免额外读取或反解 GPU buffer。

### Notes
- 无
## 2026-03-12

### Task
实现材质拾取核心：BVH/AABB 候选筛选 + 三角形精确求交。

### Changes
- 在 `AnimatedModelNodeVector` 增加 `queryRayCandidateDrawableNodeIndices`，支持 BVH 查询与空 BVH 线性回退。
- 在 `AnimatedModel` 增加对应射线候选节点查询对外接口。
- 新增 `MaterialEditor` 模块，完成屏幕射线构建、按模型局部空间求交、最近命中材质记录。
- 对带皮肤动画模型启用 AABB 命中回退，避免 bind pose 三角与动画姿态不一致。

### Rationale
先通过 BVH 缩小候选节点，再进行 primitive 级 AABB 与三角形测试，可在保持精度的同时控制 CPU 代价。

### Notes
- 动画模型当前为 AABB 回退路径，后续如需精确拾取需引入动画后 CPU 顶点更新。
## 2026-03-12

### Task
接入 Alt+左键拾取触发，并增加右侧当前材质信息窗口。

### Changes
- 在 Win32 `OnHandleMessage` 中接入 `Alt + WM_LBUTTONUP` 触发材质拾取，并在 ImGui 捕获鼠标时忽略。
- 在 `VulkanGLTFSampleViewer` 新增 `MaterialEditor` 成员与 `pickMaterialAtScreenPos` 调用链。
- 在 `OnUpdateUIOverlay` 增加独立窗口 `Current Material`，显示命中模型/材质/节点/primitive/距离与命中路径。
- 每帧执行已选中模型有效性检查，模型移除后自动清理选中状态。

### Rationale
将拾取触发与展示解耦于现有左侧调参面板，可在不干扰相机交互的前提下快速定位当前材质。

### Notes
- 当前窗口为信息展示窗口，参数编辑在下一步提交接入。
## 2026-03-12

### Task
实现当前材质核心 PBR 编辑并同步 GPU 资源。

### Changes
- 在 `Current Material` 窗口接入核心参数编辑：BaseColor/Metallic/Roughness/Emissive/EmissiveStrength/AlphaMode/AlphaCutoff/DoubleSided。
- 在 `MaterialEditor` 增加材质有效性检查与 `applySelectedMaterialProperties`，按 `setProperties -> uploadParams2Gpu` 写回。
- 在 `SceneManager` 增加 `markGdrStaticDirty()` 显式标脏接口。
- 在 `GpuDrivenResources` 增加 `refreshMaterialArray()` 公共接口，编辑后刷新材质数组缓冲。
- 当 `AlphaMode` 变化时触发 `markGdrStaticDirty()`，保障 GDR 队列重建。

### Rationale
材质编辑后的 CPU/GPU 一致性需要同时覆盖传统绘制路径与 GDR 路径；其中 AlphaMode 变化会影响队列分类，必须触发静态重建。

### Notes
- 本轮未接入 INI 持久化，编辑结果仅在运行期生效。
## 2026-03-12

### Task
修复材质拾取最近命中问题，并补全材质编辑器的 UVTransform 与纹理浏览替换能力。

### Changes
- 调整 `MaterialEditor::pickFromScreen` 最近命中判定：改为按世界射线参数 `t` 比较最近交点，避免仅按欧氏距离带来的误选。
- 局部射线方向改为使用未归一化方向参与求交，降低跨模型缩放场景下的数值偏差。
- 在 `Current Material` 面板新增纹理槽编辑（BaseColor/Normal/MetallicRoughness/Occlusion/Emissive）、UV Set 选择、UV 平移/缩放/旋转编辑。
- 新增 Win32 纹理文件浏览对话框（`png/ktx/ktx2`），支持将外部纹理加载进场景并绑定到当前材质槽位。
- 材质修改后补齐 GPU 同步：更新材质参数、更新对应模型材质描述符；纹理绑定变化时重建 GDR 静态资源，其他参数变化仅刷新材质数组。
- 在 `VulkanGLTFSampleViewer` 增加 `getVkDevice/getGraphicsQueue` 访问器，供 UI 静态辅助函数安全调用。

### Rationale
拾取需要严格遵循“沿射线最近交点”语义，才能避免上层物体被穿透选中。材质编辑同时涉及 Uniform、Descriptor 和 GDR 纹理数组，必须在一次编辑链路中同步，避免出现 UI 已改但渲染未更新的问题。

### Notes
- 纹理浏览当前仅实现 Win32；非 Win32 平台会返回空路径。
## 2026-03-12

### Task
按参考项目 mfc 的材质面板层级重组 ImGui 材质编辑界面。

### Changes
- 读取并对齐 `参考项目/mfc/Pds3DPropertyPane.cpp` 的材质分组结构。
- 将 `Current Material` 重排为：`Base PBR / Emission / Sheen / Clearcoat / Transmission / Iridescence / Anisotropy / Specular`。
- 把纹理槽编辑（含 UVSet 与 UV Transform）从独立 `Texture Slots` 区迁移到对应分组内，保持“纹理+参数”就近组织。

### Rationale
参考项目的材质面板按材质扩展语义分组，定位参数更直接；按同样层级组织后，调参与排错路径与参考项目一致，避免跨区域来回切换。

### Notes
- 目前仅对齐“分组组织与字段归类”，未引入 MFC 侧的材质库导入/选择控件语义。
## 2026-03-12

### Task
修复材质拾取射线 Y 映射错误，并增强材质槽初始纹理索引恢复逻辑。

### Changes
- `buildWorldRayFromScreen` 的 NDC Y 由 `1 - 2y/h` 改为 `2y/h - 1`，匹配当前 Vulkan 正高度 viewport + 深度 0..1 的逆投影路径。
- 材质槽 UI 增加 `global texture index -> model local texture index` 回填，避免旧数据/混合索引导致槽位初始化显示为 None。
- 移除材质槽绘制阶段的自动清空行为，避免仅打开面板即把材质纹理绑定误改为禁用。
- `pickFromScreen` 增加候选节点空集回退：当 BVH 查询无结果时按全节点可绘制 primitive 扫描，避免因候选筛选失效导致漏选。

### Rationale
屏幕拾取必须与实际渲染坐标系一致；当前工程使用正高度 viewport，而相机投影已在矩阵层做 Y 翻转，若再按 OpenGL 风格反转屏幕 Y 会导致射线镜像。材质槽初始化则需要兼容局部/全局纹理索引，避免 UI 首帧误清空。

### Notes
- 已检查本工程 `vkCmdSetViewport` 调用均传入正高度，未使用负高度 viewport 翻转。
## 2026-03-12

### Task
修复材质纹理槽名称显示与预设相机首次拖拽跳变问题。

### Changes
- 在 `vks::Texture` 增加 `debugName` 字段，用于保存纹理显示名。
- 在 `TextureFactory::createFromGltf` 中优先用 `texture.name`、其次 `image.name`、再次 `image.uri` 文件名回填 `debugName`。
- 材质面板纹理下拉框改为显示纹理名（并附带 `L/G` 索引），不再只显示纯数字索引。
- 外部 `Browse...` 导入纹理时，使用文件名初始化 `debugName`，保证新贴图可读。
- 在 `Camera1::load` 为 glTF 预设相机同步 `rotAround_`，使 orbit 内部状态与当前旋转一致。

### Rationale
纹理槽仅显示索引会导致材质排查效率低；直接使用 glTF 纹理名可以快速定位资源。预设相机未同步 orbit 状态会在第一次拖拽时把旋转重置到默认角度附近，造成突变。

### Notes
- 纹理名在 glTF 未提供时回退为 `Texture N`。
## 2026-03-12

### Task
改造环境资源解析为内置目录与 cache/ibl 统一扫描，并支持动态环境列表选择。

### Changes
- 在 `VulkanGLTFSampleViewer` 新增环境源缓存与解析接口：`refreshEnvironmentAssetList`、`resolveEnviromentImagesPath`。
- 将环境路径拼装改为“cubemap 根目录 + LUT 根目录”解耦，避免缓存环境错误引用 LUT。
- `reloadEnviroment` 与模型重载路径改为通过环境源解析后再加载，UI Environment 下拉改为动态列表。

### Rationale
为后续 IBL 烘焙缓存接入做前置改造，先打通“缓存目录可被渲染系统识别并安全回退”的基础链路，减少后续烘焙步骤的集成风险。

### Notes
- 当前仅完成环境源解析与 UI 动态列表，烘焙流程将在后续提交接入。
## 2026-03-12

### Task
实现环境 IBL 进程内烘焙核心与缓存写入链路（第 2 步提交）。

### Changes
- 新增 `EnvironmentIblBaker.h/.cpp`，实现 Hashing/Baking/Done/Failed/CacheHit 状态机、文件内容+配置哈希、`cache/ibl/<hash>` 输出目录管理与缓存命中校验。
- 新增 Win32 下对 `environment_assets/GltfIblSampler.dll` 的动态加载与 `IBLLib::sample` 调用，生成 `lambertian/ggx/charlie` 三套 ktx2，并同步写出 `source/cubemap.ktx2` 与 `meta.ini`。
- 在 `VulkanGLTFSampleViewer` 增加 `startEnvironmentBake` / `tickEnvironmentBake` 接口与每帧轮询接入；新增 IBL 相关运行时状态成员。
- 新增 `ibl_panorama_to_cubemap.frag`、`ibl_filtering.frag` 两个 GLSL 文件，预留本地 shader 烘焙路径。

### Rationale
优先复用已验证的 Vulkan IBL 采样库完成进程内烘焙，先打通“输入 panorama -> 缓存目录产物 -> 运行时切换”闭环；通过哈希与完整性校验避免重复烘焙并提升稳定性。

### Notes
- 当前烘焙核心依赖 Win32 动态库 `GltfIblSampler.dll`；非 Win32 路径会返回失败状态。
## 2026-03-12

### Task
接入环境 IBL 烘焙的 ImGui 交互与异步 Bake&Use 流程（第 3 步提交）。

### Changes
- 在 `VulkanGLTFSampleViewerUI.cpp` 新增 `OpenPanoramaFileDialog`（Win32），支持 `.hdr/.png/.jpg/.jpeg` 过滤。
- 在 Rendering 面板新增 Environment IBL Bake 区域：`Open Panorama...`、`Bake & Use`、烘焙参数（分辨率/采样数/mip/lodBias）、状态与消息展示。
- `Open Panorama...` 记忆最近路径（`LastPanoramaFile`），`Bake & Use` 调用 `startEnvironmentBake(...)`，由后台状态机轮询完成后自动切换到缓存环境。

### Rationale
将烘焙触发、进度反馈与应用切换放进同一 UI 流程，先保证可操作闭环，减少命令行和手动文件操作依赖。

### Notes
- 旧版 ImGui 不支持 `BeginDisabled`，按钮禁用采用“点击时忽略”的兼容策略。
## 2026-03-12

### Task
持久化 IBL 烘焙 UI 状态并加固缓存失效/环境回退处理（第 4 步提交）。

### Changes
- 在 `loadSettingsFromIni` 新增 IBL 烘焙状态读取：`IblBakePanoramaPath`、分辨率、采样数、mip、lodBias、输出格式。
- 在 UI 每帧对 IBL 烘焙参数与 panorama 路径做变更检测并写回 `gltfsampleviewer.ini`。
- `reloadEnviroment` 增加缺失环境回退提示：解析失败时自动回退 `neutral` 并写入状态消息。
- `handleLoadSettingsFromIni` 在应用设置后强制 `reloadEnviroment()`，保证设置文件里的环境选择立即生效并触发缺失回退。
- `EnvironmentIblBaker` 缓存校验增强：必需文件除存在外还要求文件大小>0，损坏缓存会被视为无效并重新烘焙。

### Rationale
让 IBL 烘焙入口具备完整“可恢复”能力：重启可继续上次参数，缓存损坏可自动修复，设置引用失效环境时有确定性回退路径，避免黑屏或静默失败。

### Notes
- `IblBakeOutputFormat` 当前默认仍为 `R8G8B8A8_UNORM`，后续可在 UI 增加格式下拉再细化验证策略。

## 2026-03-13

### Task
将环境 IBL 烘焙从外部 DLL 动态调用改为源码内嵌直连调用。

### Changes
- 在 `examples/GLTFSampleViewer` 下新增 `IblSampler` 子模块（拷贝 `glTF-IBL-Sampler` 核心源码与内嵌 shader），并纳入 `GLTFSampleViewer` 目标编译。
- 将 `EnvironmentIblBaker` 从 `LoadLibrary/GetProcAddress` 改为直接调用 `IBLLib::sample`，移除 DLL 路径搜索分支。
- 将 IBL 采样器 `ShaderCompiler` 改为基于现有 `shaderc` 编译 GLSL，避免额外引入 `glslang` 构建链。
- 由于仓库缺少 `stb_image_write.h`，将 `STBImage::saveHdr/savePng` 调整为显式返回失败（当前烘焙路径不依赖该分支）。

### Rationale
源码内嵌可以消除运行时 DLL 装载不确定性（路径、符号名、版本不匹配），并让烘焙逻辑与主程序统一发布。复用工程现有 `shaderc` 依赖可降低构建复杂度与符号冲突风险。

### Notes
- 已本地通过 `cmake --build build --target GLTFSampleViewer --config Debug`。
- `saveHdr/savePng` 目前不可用；如后续需要导出 LUT PNG，需补齐 `stb_image_write.h` 或改为项目内其它图像写出方案。

## 2026-03-13

### Task
修复内嵌 IBL 采样器返回 `ShaderCompilationFailed`（code 5）的问题并增强错误可读性。

### Changes
- 修正 `IblSampler/ShaderCompiler.cpp`：当入口函数不是 `main` 时，自动注入宏把目标入口别名到 `main`，兼容 `filter.frag` 中 `panoramaToCubeMap/filterCubeMap` 双入口风格。
- `EnvironmentIblBaker` 新增 `IBLLib::Result` 到字符串的映射，报错从纯数字改为“数字 + 枚举名”。
- 重新编译验证 `GLTFSampleViewer` Debug 目标通过。

### Rationale
该采样器原始实现依赖 glslang 的“自定义 source entry point”能力；改为 shaderc 后如果仍直接传非 `main` 入口，会触发编译失败。通过宏别名保持 shader 不改、入口语义不变，改动最小且稳定。

### Notes
- 当前失败信息会显示如：`IBLLib::sample failed with code 5 (ShaderCompilationFailed)`。

## 2026-03-13

### Task
修复 IBL 内嵌采样器入口编译失败并在烘焙失败时同步输出控制台日志。

### Changes
- 重写 `IblSampler/ShaderCompiler.cpp`，修复非 `main` 入口编译路径：当请求入口不是 `main` 时自动注入宏别名并以 `main` 作为编译入口。
- 在 shader 编译失败时输出完整上下文（stage、requestedEntry、compileEntry、shaderc 原始错误）到 `stdout/stderr` 与 `OutputDebugString`。
- 在 `EnvironmentIblBaker` 的 `IBLLib::sample` 失败路径同步输出错误到 `stdout/stderr` 与 `OutputDebugString`。
- Win32 下新增“按需附加/创建控制台”逻辑，确保 GUI 子系统下也能看到 console 日志。

### Rationale
原始 glTF-IBL-Sampler 依赖 glslang 的自定义入口能力，迁移到 shaderc 后必须显式兼容非 `main` 入口。仅在 UI 文本显示错误会降低排障效率，因此需要把关键失败信息同步输出到控制台和调试输出窗口。

### Notes
- 若从 VS 启动，可在 Output 窗口看到同样错误；若无父控制台，会自动创建控制台窗口。

## 2026-03-13

### Task
修复内嵌 IBL shader 入口兼容导致的 `#version must occur first` 编译错误。

### Changes
- `IblSampler/ShaderCompiler.cpp` 非 `main` 入口策略从“头部宏替换”改为“源码末尾追加 `main` 包装函数调用目标入口”，避免破坏 GLSL `#version` 首行约束。
- `IblSampler/lib.cpp` 中 IBL 两个 fragment pipeline 的入口名改为 `main`，与 shaderc 生成的 SPIR-V 入口保持一致。
- 重新编译确认 `GLTFSampleViewer` Debug 通过。

### Rationale
GLSL 要求 `#version` 必须是首个预处理指令，头部注入宏会直接触发编译失败；通过尾部包装函数可保持源结构不变并兼容 shaderc。pipeline 入口名需与 SPIR-V 导出入口一致，否则会在管线创建阶段失配。

### Notes
- 运行期失败信息仍会同步输出到 UI、console 与 VS 输出窗口。

## 2026-03-13

### Task
继续修复 IBL 内嵌 shader 入口兼容问题，避免 `Missing entry point` 持续出现。

### Changes
- `IblSampler/ShaderCompiler.cpp` 新增入口提升逻辑：优先把 `void <Entry>(` 直接改写为 `void main(`，不再依赖宏插入。
- 保留兜底策略：当未找到函数定义时才追加 `main` 包装函数。
- 编译失败时将最终送编译 GLSL 落盘到 `cache/ibl/last_failed_ibl_shader_stage*_*.glsl`，并打印落盘路径到日志输出。

### Rationale
直接改写函数定义可确保 SPIR-V 存在唯一 `main` 入口，避免某些驱动/编译器在 wrapper 路径下仍报告缺失入口。失败源码落盘可显著提升后续排障效率。

### Notes
- 仍保留 console + OutputDebugString 双通道日志输出。

## 2026-03-14

### Task
修复 `kMaxFramesInFlight=2` 下在启动/模型重载/切换渲染开关后出现的闪白屏问题。

### Changes
- 在 `VulkanGLTFSampleViewer` 新增 `syncAllFlightFrameResources()`，统一在重建后预热全部 flight 帧的 Camera/Light/Environment/Model 动态数据。
- `syncAllFlightFrameResources()` 增加对 GPU-driven 每帧资源的全帧预更新（`updatePerFrameResources`），避免下一帧命中未初始化 indirect/count 数据。
- 在 `prepare()`、`refreshSceneAfterModelReload()` 以及 UI 的 `Apply Macros`、`oldConstantValue`、`oldSmaaEnabled` 重建分支后调用该同步函数。

### Rationale
闪白屏只在双 flight 帧稳定出现，且集中在“资源重建后的下一帧”，本质是某些按帧分配的 UBO/SSBO/Indirect 数据未被同时填充，导致切到另一个 flight 槽位时只执行清屏而缺失有效绘制。通过在重建后一次性同步全部 flight 帧，可以把这类未初始化窗口消除。

### Notes
- 无
