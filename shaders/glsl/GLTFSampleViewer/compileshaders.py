#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
Compile GLSL shaders in this folder into SPIR-V.
Prefers glslc (Vulkan SDK). Falls back to glslangvalidator if needed.
"""

from __future__ import annotations

import argparse
import hashlib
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


def parse_args() -> argparse.Namespace:
    parser = argparse.ArgumentParser()
    parser.add_argument("-D", "--macro", dest="global_macros", action="append", default=[])
    return parser.parse_args()


def parse_macro(macro: str) -> tuple[str, int] | None:
    m = macro.strip()
    if not m:
        return None
    if "=" not in m:
        return m, 1
    name, value = m.split("=", 1)
    name = name.strip()
    value = value.strip()
    if not name:
        return None
    try:
        return name, int(value)
    except ValueError:
        print(f"Skip invalid macro value: {macro}")
        return None


def normalize_macros(macros: list[str] | None) -> list[tuple[str, int]]:
    macro_map: dict[str, int] = {}
    for raw in macros or []:
        parsed = parse_macro(raw)
        if not parsed:
            continue
        macro_map[parsed[0]] = parsed[1]
    return sorted(macro_map.items(), key=lambda x: (x[0], x[1]))


def build_macro_key(sorted_macros: list[tuple[str, int]]) -> str:
    return "".join([f"{name}={value};" for name, value in sorted_macros])


def build_sorted_pairs(sorted_macros: list[tuple[str, int]]) -> list[str]:
    return [f"{name}={value}" for name, value in sorted_macros]


def shorten_variant_name(shader_name: str, sorted_macros: list[tuple[str, int]]) -> str:
    if not sorted_macros:
        return shader_name

    pairs = build_sorted_pairs(sorted_macros)
    if not pairs:
        return shader_name

    if len(pairs) >= 3:
        suffix = hashlib.md5(f"{shader_name}|{build_macro_key(sorted_macros)}".encode("utf-8")).hexdigest()
    else:
        suffix = "_".join(pairs)

    if not suffix:
        return shader_name
    return f"{shader_name}__{suffix}"


def build_spv_output_path(shader: Path, sorted_macros: list[tuple[str, int]]) -> Path:
    stem = shorten_variant_name(shader.name, sorted_macros)
    return shader.parent / f"{stem}.spv"


def merge_macro_inputs(local_macros: list[str] | None, global_macros: list[str]) -> list[str]:
    merged: list[str] = []
    for macro in local_macros or []:
        merged.append(macro)
    for macro in global_macros:
        merged.append(macro)
    return merged


def compile_file(
    tool: list[str],
    tool_name: str,
    shader: Path,
    out: Path,
    include_dir: Path,
    sorted_macros: list[tuple[str, int]],
    debug: bool = False,
) -> bool:
    macro_args: list[str] = [f"-D{name}={value}" for name, value in sorted_macros]

    if tool_name == "glslc":
        debug_args = ["-g"] if debug else []
        cmd = [*tool, *debug_args, "-I", str(include_dir), *macro_args, str(shader), "-o", str(out)]
    else:
        cmd = [*tool, "-V", "-I", str(include_dir), *macro_args, str(shader), "-o", str(out)]
    return run(cmd)


def build_shader_list(script_dir: Path) -> list[tuple[Path, list[str]]]:
    return [
        (script_dir / "gltf.vert", []),
        (script_dir / "gltf_gdr.vert", ["GDR_INDIRECT=1"]),
        (script_dir / "gltf2.frag", []),
        (script_dir / "gltf2.frag", ["GDR_INDIRECT=1"]),
        (script_dir / "gdr_cull.comp", ["GDR_INDIRECT=1"]),
        (script_dir / "shadow_caster.vert", []),
        (script_dir / "shadow_caster.frag", []),
        (script_dir / "shadow_cutout.vert", []),
        (script_dir / "shadow_cutout.frag", []),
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


def main(debug: bool = False) -> int:
    args = parse_args()
    script_dir = Path(__file__).resolve().parent
    tool, tool_name = find_tool()
    shaders = build_shader_list(script_dir)

    total = 0
    ok = 0
    for shader, local_macros in shaders:
        if not shader.exists():
            print(f"Skip missing shader: {shader}")
            continue

        merged = merge_macro_inputs(local_macros, args.global_macros)
        sorted_macros = normalize_macros(merged)

        total += 1
        out = build_spv_output_path(shader, sorted_macros)
        if compile_file(tool, tool_name, shader, out, script_dir, sorted_macros, debug):
            ok += 1

    print(f"Done. total={total} ok={ok} fail={total - ok}")
    return 0 if ok == total else 1


if __name__ == "__main__":
    raise SystemExit(main(False))
