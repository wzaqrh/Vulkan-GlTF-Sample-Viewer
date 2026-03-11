# AGENTS.md

## Purpose
This file defines how AI agents (e.g. Codex) should interact with this repository.
Follow these rules to maintain consistency, readability, and long-term maintainability.

---

## Project Overview
This is an open-source C++ Vulkan rendering project.
The codebase focuses on explicit control, clarity, and long-term evolution.

---

## Language & Standard
-   Use C++17
-   auto is allowed
-   Exceptions (throw / try-catch) are allowed
-   RTTI is allowed
-   STL is allowed

---

## Comments
- All comments must be written in Chinese
- Prefer explaining *why* a design or Vulkan call is used, not *what* it does
- Important Vulkan concepts must be explained when first introduced, including:
  - synchronization
  - memory ownership and lifetime
  - layout transitions
- Avoid redundant comments that restate obvious code

---

## Code Style Guidelines

### Function Return Style (Guideline)
- Prefer a single return point at the beginning or end of a function
- This is a design philosophy, not a strict rule
- Small amounts of code before or after return are acceptable
- Do not force refactors solely to satisfy this guideline

### Conditional Style
- Single-line condition with single action should be written on one line  
  Example:
  ```cpp
  if (ok) DoSomething();
  ```
- If the body is small, place braces on the same line as the condition
- Keep conditional blocks compact and readable

- Inside loops, if the logic is simple, prefer using `if / else`
  blocks rather than `continue` or other control-flow jumps, so that
  the control flow remains explicit and easy to read

### Preprocessor Macros

- Preprocessor directives (#if / #ifdef / #else / #endif) should not
  excessively affect indentation structure
- Code inside `#if / #else` blocks should normally be indented for
  readability

Example:

``` cpp
void func() {
	#if ENABLE_FEATURE
    	DoFeature();
	#else
    	DoFallback();
	#endif
}
```

- Do not over-indent macro blocks
- For macro-controlled branches (e.g. `#if ... #else ...`), prefer explicit and complete branch bodies for readability and maintenance, even if this introduces some duplicated code

---

## Memory & Resource Management
- new / delete are allowed
- Raw pointers are allowed
- Vulkan resources may be created and destroyed manually
- vkCreate* and vkDestroy* must appear in the same .cpp file
- Avoid cross-module destruction of Vulkan objects
- Resource lifetime must be clearly documented in Chinese comments

---

## File Structure & Organization
- All classes must be split into .h and .cpp files
- Class implementations in headers are not allowed
- Header-only files are allowed ONLY for non-class content:
    -   free functions
    -   macros
    -   constants / enums
    -   simple POD-style structs without methods
-   Prefer creating new files over expanding existing ones
- Each file should have a clear and focused responsibility

---

## Naming
- Follow the existing naming conventions already used in this repository
- Do not introduce new naming styles inconsistently
- When adding new files, classes, or APIs, mirror the closest existing module

---

## Formatting & Tooling
- Follow existing formatting and tooling in the repository
- If .clang-format / clang-tidy / cpplint already exist, follow them strictly
- Do NOT introduce new formatting or linting tools if they do not already exist
- Do not reformat unrelated code

---

## Scope of Changes
- Limit changes to files directly related to the task
- Small refactors are allowed only when clearly related to the current change
- Do not perform large-scale refactors or cleanup unrelated code
- Avoid opportunistic changes

---

## Agent Work Log (AGENT_LOG.md)

- The repository must contain a file named `AGENT_LOG.md` used as the AI agent work log
- For each non-trivial task, append a new entry to `AGENT_LOG.md` after completing the work
- Log entries must be written in Chinese and kept concise
- This log does NOT replace commit messages, documentation, or code comments

### Required Entry Format

```md
## YYYY-MM-DD

### Task
（本次任务目标一句话）

### Changes
- （变更点 1）
- （变更点 2）

### Rationale
（为什么这样改：设计动机 / Vulkan 约束 / 权衡）

### Notes
- （潜在风险 / TODO / 需要人工确认的点；没有则写“无”）
```

---

## When in Doubt
- Ask for clarification instead of guessing
- Prefer explicitness and clarity over cleverness
