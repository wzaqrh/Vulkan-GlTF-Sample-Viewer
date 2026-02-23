#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
Compile GLSL shaders in this folder into SPIR-V.
Prefers glslc (Vulkan SDK). Falls back to glslangvalidator if needed.
"""

from __future__ import annotations

import shutil
import subprocess
import sys
from pathlib import Path


def find_tool() -> tuple[list[str], str]:
    glslc = shutil.which("glslc")
    if glslc:
        return [glslc], "glslc"
    glslang = shutil.which("glslangvalidator")
    if glslang:
        return [glslang], "glslangvalidator"
    print("Error: glslc or glslangvalidator not found on PATH.")
    sys.exit(1)


def run(cmd: list[str]) -> bool:
    try:
        print(" ".join(cmd))
        subprocess.run(cmd, check=True, text=True)
        return True
    except subprocess.CalledProcessError as exc:
        print(f"Failed: {exc}")
        return False


def compile_file(
    tool: list[str],
    tool_name: str,
    shader: Path,
    out: Path,
    include_dir: Path,
    macros: list[str] | None = None,
) -> bool:
    macro_args: list[str] = []
    if macros:
        for macro in macros:
            macro_args.append(f"-D{macro}")

    if tool_name == "glslc":
        cmd = [*tool, "-I", str(include_dir), *macro_args, str(shader), "-o", str(out)]
    else:
        # glslangvalidator needs -V and -I for includes
        cmd = [*tool, "-V", "-I", str(include_dir), *macro_args, str(shader), "-o", str(out)]
    return run(cmd)


def main() -> int:
    script_dir = Path(__file__).resolve().parent
    tool, tool_name = find_tool()

    shaders = [
        (script_dir / "gltf.vert", []),
        (script_dir / "gltf2.frag", []),
        (script_dir / "shadow_caster.vert", []),
        (script_dir / "shadow_caster.frag", []),
        (script_dir / "shadow_blur.vert", []),
        (script_dir / "shadow_blur.frag", []),
        (script_dir / "SMAAEdgeDetection.vert", []),
        (script_dir / "SMAAEdgeDetection.frag", []),
        (script_dir / "SMAABlendWeight.vert", []),
        (script_dir / "SMAABlendWeight.frag", []),
        (script_dir / "SMAANeighborhoodBlending.vert", []),
        (script_dir / "SMAANeighborhoodBlending.frag", []),
        (script_dir / "SMAADebugDisplay.vert", []),
        (script_dir / "SMAADebugDisplay.frag", []),
        (script_dir / "sky.vert", []),
        (script_dir / "sky.frag", []),
    ]

    total = 0
    ok = 0
    for shader, macros in shaders:
        if not shader.exists():
            print(f"Skip missing shader: {shader}")
            continue
        total += 1
        out = shader.with_suffix(shader.suffix + ".spv")
        if compile_file(tool, tool_name, shader, out, script_dir, macros):
            ok += 1

    print(f"Done. total={total} ok={ok} fail={total - ok}")
    return 0 if ok == total else 1


if __name__ == "__main__":
    raise SystemExit(main())
