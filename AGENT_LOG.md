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
