# RenderGraph 架构说明（GLTFSampleViewer）

下面的说明基于 `examples/GLTFSampleViewer/RenderGraph` 当前实现，按“核心对象 → 编译流程 → 运行期”结构梳理。

## 总体概念
- 这是一个**以资源依赖驱动的渲染图系统**：你描述 Pass 和资源读写关系，系统自动推导执行顺序与布局/访问同步。
- 流程分两阶段：
  - **构建期（FrameGraph）**：声明 Pass、Attachment、资源关系
  - **运行期（RunnableGraph）**：生成可执行图、录制命令、执行同步

## 核心对象与职责

### 1) FrameGraph（构建期入口）
- 管理资源 ID（Buffer/Image/View）创建与 Pass 创建。
- 负责收集 Pass 并调用 `compile()` 生成 `RunnableGraph`。
- 入口文件：`FrameGraph.hpp/.cpp`

### 2) FramePass（Pass 的声明）
- 描述 **输入/输出/读写/采样/存储/目标** 等 Attachment。
- 只描述资源关系，不负责执行。
- 提供 `addInputXxx / addOutputXxx / addInOutXxx` 等接口。
- 入口文件：`FramePass.hpp`

### 3) Attachment / ImageAttachment / BufferAttachment
- `Attachment` 是统一抽象，封装 Image/Buffer。
- 记录访问类型、Load/Store、Layout、Clear 等信息。
- `source` 关系用于跨 pass 追踪依赖。
- 入口文件：`Attachment.hpp`

### 4) GraphBuilder（依赖图生成）
- 从 Pass 的 Attachment 关系构建 DAG。
- 主要步骤：
  - 终点资源推导
  - Pass 依赖推导
  - 去除多余依赖（shortcut）
  - 为每个 pass 生成最小化 transition 列表
- 入口文件：`GraphBuilder.hpp/.cpp`

### 5) RunnableGraph（运行期图）
- 持有资源缓存、命令缓冲与 RunnablePass 列表。
- 提供 `record()`、`run()`。
- 入口文件：`RunnableGraph.hpp`

### 6) RunnablePass（可执行 Pass）
- 由 `FramePass` + 回调构造。
- 生命周期：
  - `initialise`：创建 GPU 资源/管线
  - `record`：写入命令
- 内部管理 layout/access 过渡与隐式动作。
- 入口文件：`RunnablePass.hpp`

### 7) RecordContext（状态与同步）
- 维护每个 pass 的资源状态（layout / access）。
- 负责插入 barrier（Image/Buffer）。
- 提供 `memoryBarrier()`、`copyImage()` 等封装。
- 入口文件：`RecordContext.hpp`

### 8) GraphContext（Vulkan 接口层）
- 缓存 Vulkan 函数指针、设备对象创建/销毁。
- 统一 Debug 标记与资源生命周期管理。
- 入口文件：`GraphContext.hpp`

## 编译流程（描述 → 可执行图）
1. `FrameGraph::createPass()` 创建 `FramePass`。
2. `FramePass` 通过 `addInput/Output/InOut` 描述资源关系。
3. `FrameGraph::compile()` 触发图构建：
   - `GraphBuilder::findEndPoints` 找图终点
   - `GraphBuilder::buildGraph` 建 DAG
   - 生成每个 pass 的 layout/access transition
4. 返回 `RunnableGraph`。

## 运行流程（Record → Run）
1. `RunnableGraph::record()`：按拓扑顺序录制 pass。
2. `RunnablePass::recordCurrentInto()`：写入命令。
3. `RecordContext` 自动插入 barrier。
4. `RunnableGraph::run()`：提交命令与同步。

## 同步与资源生命周期设计点
- **Layout/Access 同步由系统推导**：依赖 Attachment 关系自动插 barrier。
- **资源生命周期在 GraphContext 内统一管理**，避免跨模块释放。
- **执行顺序由依赖决定**，非硬编码。

## 接入时必须注意的点
- 你描述的是“资源关系”，不是执行顺序。
- 任何读/写资源都必须通过 FramePass 接口声明，否则不会进入依赖图。
- RunnablePass 内只做 Vulkan 录制，布局/同步交由 RenderGraph 处理。
