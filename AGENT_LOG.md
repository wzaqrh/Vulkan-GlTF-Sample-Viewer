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
