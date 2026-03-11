#version 450
#extension GL_ARB_shading_language_include : require
#ifdef GDR_INDIRECT
#extension GL_EXT_nonuniform_qualifier : require
#extension GL_EXT_shader_explicit_arithmetic_types_int64 : require
#endif

#include "gltf2_constants.glsl"
#include "gltf2_uniforms.glsl"
#include "common_functions.glsl"
#include "gltf2_functions.glsl"
#include "shadow.glsl"
#include "debug.glsl"
#include "gltf2_main.glsl"
