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
