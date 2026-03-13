# Copyright (c) 2016-2024, Sascha Willems
# SPDX-License-Identifier: MIT

# Function for building single example
function(buildExample EXAMPLE_NAME)
	SET(EXAMPLE_FOLDER ${CMAKE_CURRENT_SOURCE_DIR}/${EXAMPLE_NAME})
	message(STATUS "Generating project file for example in ${EXAMPLE_FOLDER}")
	# Main
	file(GLOB SRCINC *.h ${EXAMPLE_FOLDER}/*.h)
	file(GLOB SOURCE *.cpp ${BASE_HEADERS} ${EXAMPLE_FOLDER}/*.cpp ${SRCINC})
	if(${EXAMPLE_NAME} STREQUAL "GLTFSampleViewer")
		file(GLOB_RECURSE RENDERGRAPH_SRC
			${EXAMPLE_FOLDER}/RenderGraph/*.cpp
			${EXAMPLE_FOLDER}/RenderGraph/*.h
			${EXAMPLE_FOLDER}/RenderGraph/*.hpp
			${EXAMPLE_FOLDER}/RenderGraph/*.inl
			${EXAMPLE_FOLDER}/RenderGraph/*.natvis
		)
		file(GLOB_RECURSE RENDERGRAPH_RUNNABLE_SRC
			${EXAMPLE_FOLDER}/RenderGraph/RunnablePasses/*.cpp
			${EXAMPLE_FOLDER}/RenderGraph/RunnablePasses/*.h
			${EXAMPLE_FOLDER}/RenderGraph/RunnablePasses/*.hpp
			${EXAMPLE_FOLDER}/RenderGraph/RunnablePasses/*.inl
			${EXAMPLE_FOLDER}/RenderGraph/RunnablePasses/*.natvis
		)
		file(GLOB_RECURSE RENDERGRAPH_TEST_SRC
			${EXAMPLE_FOLDER}/RenderGraph/test/*.cpp
			${EXAMPLE_FOLDER}/RenderGraph/test/*.h
			${EXAMPLE_FOLDER}/RenderGraph/test/*.hpp
			${EXAMPLE_FOLDER}/RenderGraph/test/*.inl
			${EXAMPLE_FOLDER}/RenderGraph/test/*.natvis
		)
		list(REMOVE_ITEM RENDERGRAPH_SRC ${RENDERGRAPH_RUNNABLE_SRC})
		list(REMOVE_ITEM RENDERGRAPH_SRC ${RENDERGRAPH_TEST_SRC})
		SET(SOURCE ${SOURCE} ${RENDERGRAPH_SRC} ${RENDERGRAPH_RUNNABLE_SRC})
		source_group("RenderGraph" FILES ${RENDERGRAPH_SRC})
		source_group("RenderGraph/RunnablePasses" FILES ${RENDERGRAPH_RUNNABLE_SRC})

		set(IBL_SAMPLER_SRC_DIR "${EXAMPLE_FOLDER}/IblSampler")
		file(GLOB IBL_SAMPLER_SOURCES "${IBL_SAMPLER_SRC_DIR}/*.cpp" "${IBL_SAMPLER_SRC_DIR}/*.h" "${IBL_SAMPLER_SRC_DIR}/shaders/*.*")
		SET(SOURCE ${SOURCE} ${IBL_SAMPLER_SOURCES})
		source_group("IBLSampler" FILES ${IBL_SAMPLER_SOURCES})
	endif()
	SET(MAIN_CPP ${EXAMPLE_FOLDER}/${EXAMPLE_NAME}.cpp)
	if(EXISTS ${EXAMPLE_FOLDER}/main.cpp)
		SET(MAIN_CPP ${EXAMPLE_FOLDER}/main.cpp)
	ENDIF()
	if(EXISTS ${EXAMPLE_FOLDER}/${EXAMPLE_NAME}.h)
		SET(MAIN_HEADER ${EXAMPLE_FOLDER}/${EXAMPLE_NAME}.h)
	ENDIF()
	# imgui example requires additional source files
	IF(${EXAMPLE_NAME} STREQUAL "imgui")
		file(GLOB ADD_SOURCE "../external/imgui/*.cpp")
		SET(SOURCE ${SOURCE} ${ADD_SOURCE})
	ENDIF()
	# wayland requires additional source files
	IF(USE_WAYLAND_WSI)
		SET(SOURCE ${SOURCE} ${CMAKE_BINARY_DIR}/xdg-shell-client-protocol.h ${CMAKE_BINARY_DIR}/xdg-shell-protocol.c)
	ENDIF()
	# Add shaders
	set(SHADER_DIR_GLSL "../shaders/glsl/${EXAMPLE_NAME}")
	file(GLOB SHADERS_GLSL "${SHADER_DIR_GLSL}/*.vert" "${SHADER_DIR_GLSL}/*.frag" "${SHADER_DIR_GLSL}/*.comp" "${SHADER_DIR_GLSL}/*.geom" "${SHADER_DIR_GLSL}/*.tesc" "${SHADER_DIR_GLSL}/*.tese" "${SHADER_DIR_GLSL}/*.mesh" "${SHADER_DIR_GLSL}/*.task" "${SHADER_DIR_GLSL}/*.rgen" "${SHADER_DIR_GLSL}/*.rchit" "${SHADER_DIR_GLSL}/*.rmiss" "${SHADER_DIR_GLSL}/*.rcall" "${SHADER_DIR_GLSL}/*.rahit" "${SHADER_DIR_GLSL}/*.rint" "${SHADER_DIR_GLSL}/*.glsl")
	file(GLOB SHADERS_GLSL_HLSL "${SHADER_DIR_GLSL}/*.hlsl")
	set_source_files_properties(${SHADERS_GLSL_HLSL} PROPERTIES HEADER_FILE_ONLY ON)
	set(SHADER_DIR_HLSL "../shaders/hlsl/${EXAMPLE_NAME}")
	file(GLOB SHADERS_HLSL "${SHADER_DIR_HLSL}/*.vert" "${SHADER_DIR_HLSL}/*.frag" "${SHADER_DIR_HLSL}/*.comp" "${SHADER_DIR_HLSL}/*.geom" "${SHADER_DIR_HLSL}/*.tesc" "${SHADER_DIR_HLSL}/*.tese" "${SHADER_DIR_HLSL}/*.mesh" "${SHADER_DIR_HLSL}/*.task" "${SHADER_DIR_HLSL}/*.rgen" "${SHADER_DIR_HLSL}/*.rchit" "${SHADER_DIR_HLSL}/*.rmiss" "${SHADER_DIR_HLSL}/*.rcall" "${SHADER_DIR_HLSL}/*.rahit" "${SHADER_DIR_HLSL}/*.rint")
	source_group("Shaders\\GLSL" FILES ${SHADERS_GLSL} ${SHADERS_GLSL_HLSL})
	source_group("Shaders\\HLSL" FILES ${SHADERS_HLSL})
	# Add Includes
	source_group("Includes" FILES ${SRCINC})
	# Add optional readme / tutorial
	file(GLOB README_FILES "${EXAMPLE_FOLDER}/*.md")
	if(WIN32)
		add_executable(${EXAMPLE_NAME} WIN32 ${MAIN_CPP} ${SOURCE} ${MAIN_HEADER} ${SHADERS_GLSL} ${SHADERS_GLSL_HLSL} ${SHADERS_HLSL} ${README_FILES})
		target_link_libraries(${EXAMPLE_NAME} base ${Vulkan_LIBRARY} ${WINLIBS})
		set_target_properties(${EXAMPLE_NAME} PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON)
		if(${EXAMPLE_NAME} STREQUAL "GLTFSampleViewer")
			target_compile_definitions(${EXAMPLE_NAME} PRIVATE CRG_BUILD_STATIC)
			target_include_directories(${EXAMPLE_NAME} PRIVATE
				"${EXAMPLE_FOLDER}/IblSampler"
			)
			set(SHADERC_LIB_DIR "${CMAKE_SOURCE_DIR}/external/shaderc/lib")
			if(EXISTS "${CMAKE_SOURCE_DIR}/external/shaderc/include/shaderc/shaderc.h")
				target_include_directories(${EXAMPLE_NAME} PRIVATE "${CMAKE_SOURCE_DIR}/external/shaderc/include")
			elseif(EXISTS "$ENV{VULKAN_SDK}/Include/shaderc/shaderc.h")
				target_include_directories(${EXAMPLE_NAME} PRIVATE "$ENV{VULKAN_SDK}/Include")
			else()
				message(FATAL_ERROR "Shaderc headers not found. Expected external/shaderc/include/shaderc/shaderc.h or $ENV{VULKAN_SDK}/Include/shaderc/shaderc.h.")
			endif()
			if(EXISTS "${SHADERC_LIB_DIR}/shaderc_combined.lib" AND EXISTS "${SHADERC_LIB_DIR}/shaderc_combinedd.lib")
				target_link_libraries(${EXAMPLE_NAME} optimized "${SHADERC_LIB_DIR}/shaderc_combined.lib" debug "${SHADERC_LIB_DIR}/shaderc_combinedd.lib")
			elseif(EXISTS "$ENV{VULKAN_SDK}/Lib/shaderc_combined.lib" AND EXISTS "$ENV{VULKAN_SDK}/Lib/shaderc_combinedd.lib")
				target_link_libraries(${EXAMPLE_NAME} optimized "$ENV{VULKAN_SDK}/Lib/shaderc_combined.lib" debug "$ENV{VULKAN_SDK}/Lib/shaderc_combinedd.lib")
			elseif(EXISTS "${SHADERC_LIB_DIR}/shaderc.lib")
				target_link_libraries(${EXAMPLE_NAME} "${SHADERC_LIB_DIR}/shaderc.lib")
			else()
				message(FATAL_ERROR "Shaderc library not found. Expected external/shaderc/lib or $ENV{VULKAN_SDK}/Lib shaderc libraries.")
			endif()
		endif()
	else(WIN32)
		add_executable(${EXAMPLE_NAME} ${MAIN_CPP} ${SOURCE} ${MAIN_HEADER} ${SHADERS_GLSL} ${SHADERS_GLSL_HLSL} ${SHADERS_HLSL} ${README_FILES})
		target_link_libraries(${EXAMPLE_NAME} base )
		set_target_properties(${EXAMPLE_NAME} PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON)
	endif(WIN32)

	file(MAKE_DIRECTORY ${CMAKE_SOURCE_DIR}/bin)
	set_target_properties(${EXAMPLE_NAME} PROPERTIES VS_DEBUGGER_WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}/bin)
	if(${EXAMPLE_NAME} STREQUAL "texture3d")
		if(APPLE)
			# SRS - Use MacPorts paths as default since the same on x86 and Apple Silicon, can override for homebrew on cmake command line
			if(NOT OpenMP_omp_LIBRARY AND EXISTS /opt/local/lib/libomp/libomp.dylib)
				set(OpenMP_omp_LIBRARY /opt/local/lib/libomp/libomp.dylib)
			endif()
			if(CMAKE_C_COMPILER_ID MATCHES "Clang\$")
				set(OpenMP_C_FLAGS "-Xclang -fopenmp")
				set(OpenMP_C_LIB_NAMES "omp")
				if(NOT OpenMP_C_INCLUDE_DIR AND EXISTS /opt/local/include/libomp)
					set(OpenMP_C_INCLUDE_DIR /opt/local/include/libomp)
				endif()
			endif()
			if(CMAKE_CXX_COMPILER_ID MATCHES "Clang\$")
				set(OpenMP_CXX_FLAGS "-Xclang -fopenmp")
				set(OpenMP_CXX_LIB_NAMES "omp")
				if(NOT OpenMP_CXX_INCLUDE_DIR AND EXISTS /opt/local/include/libomp)
					set(OpenMP_CXX_INCLUDE_DIR /opt/local/include/libomp)
				endif()
			endif()
		endif()
		find_package(OpenMP)
		if(OpenMP_CXX_FOUND)
			set_target_properties(${EXAMPLE_NAME} PROPERTIES COMPILE_FLAGS ${OpenMP_CXX_FLAGS})
			target_include_directories(${EXAMPLE_NAME} PRIVATE ${OpenMP_CXX_INCLUDE_DIRS})
			target_link_libraries(${EXAMPLE_NAME} ${OpenMP_CXX_LIBRARIES})
		endif()
	endif()

	if(RESOURCE_INSTALL_DIR)
		install(TARGETS ${EXAMPLE_NAME} DESTINATION ${CMAKE_INSTALL_BINDIR})
	endif()
endfunction(buildExample)

# Build all examples
function(buildExamples)
	foreach(EXAMPLE ${EXAMPLES})
		buildExample(${EXAMPLE})
	endforeach(EXAMPLE)
endfunction(buildExamples)

set(EXAMPLES
	GLTFSampleViewer
)

buildExamples()
