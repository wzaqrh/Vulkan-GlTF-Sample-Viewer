# Pure CRG 回归测试

## 目标
- 仅覆盖 `GLTF_RG_USE_PURE_MAINSCENE_PASS=1` 主线。
- 覆盖 `GPU-driven / SMAA / Wireframe / Transmission` 关键组合。
- 所有组合失败时脚本返回非 0，便于 CI 或本地快速拦截。

## 运行方式
默认运行（含编译）：

```powershell
powershell -ExecutionPolicy Bypass -File .\tools\RunPureCrgRegression.ps1
```

自定义参数（示例）：

```powershell
powershell -ExecutionPolicy Bypass -File .\tools\RunPureCrgRegression.ps1 `
  -BenchmarkFrames 240 `
  -OutputDir build/regression/pure_crg `
  -SkipBuild
```

## 回归矩阵
- `pure_gdr_smaa_toycar`
- `pure_gdr_no_smaa`
- `pure_gdr_wireframe`
- `pure_legacy_smaa`
- `pure_legacy_no_smaa`
- `pure_gdr_transmission_focus`

说明：
- 当前默认模型是 `ToyCar`，用于覆盖 transmission 玻璃与常见主场景路径。
- 可通过命令行覆盖开关：
- `--gltf-gdr=0/1`
- `--gltf-smaa=0/1`
- `--gltf-wireframe=0/1`
- `--gltf-model=<name_or_path>`
- `--gltf-model-glb=0/1`

## 日志与判定
输出目录：
- `build/regression/pure_crg/<timestamp>/`

输出文件：
- 每个 case 的 `*.stdout.log` / `*.stderr.log`
- `summary.txt`
- `summary.json`

判定规则：
- 进程退出码必须为 0。
- 日志不应出现 `Validation Error` / `ERROR:`。
- 画面人工抽检需无已知回归：
- 玻璃不规则抖动。
- 镜头转动撕裂。
- subpass barrier 相关 validation 错误。

失败标准：
- 任一 case 退出码非 0。
- 任一 case 命中 validation 关键字。
- 任一 case 出现明显抖动、撕裂或崩溃。
