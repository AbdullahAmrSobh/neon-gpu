cmake_minimum_required(VERSION 3.19)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin/$<CONFIG>)
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin/$<CONFIG>)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin/$<CONFIG>)

project(
    RHI
    VERSION 0.1.0
    DESCRIPTION "Renderer Hardware Interface"
    HOMEPAGE_URL "https://github.com/AbdullahAmrSobh/neon-gpu"
    LANGUAGES CXX
)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(EMSCRIPTEN)
    add_compile_options(
        "$<$<COMPILE_LANGUAGE:CXX>:-include>"
        "$<$<COMPILE_LANGUAGE:CXX>:cstdlib>"
    )
endif()

option(TRACY_ENABLE "Enable Tracy profiler" ${PROJECT_IS_TOP_LEVEL})
option(RHI_DEBUG "Enable RHI debug mode" ${PROJECT_IS_TOP_LEVEL})
option(RHI_BUILD_EXAMPLES "Build RHI examples" ${PROJECT_IS_TOP_LEVEL})
if(NOT EMSCRIPTEN)
    option(RHI_BACKEND_VULKAN "Enable RHI Vulkan 1.3 Backend" ON)
    option(RHI_BACKEND_D3D12 "Enable RHI DirectX 12 Backend" OFF)
    option(RHI_BACKEND_WEBGPU "Enable RHI WebGPU Backend" OFF)
    option(RHI_BACKEND_METAL "Enable RHI Metal 3 Backend" ${APPLE})
    option(RHI_BACKEND_DYNAMIC "Enable RHI dynamic runtime dispatch backend" ON)
else()
	set(RHI_BACKEND_WEBGPU ON)
    set(RHI_BACKEND_D3D12 OFF)
    set(RHI_BACKEND_VULKAN OFF)
    set(RHI_BACKEND_METAL OFF)
endif()

message(STATUS "TRACY_ENABLE        : ${TRACY_ENABLE}")
message(STATUS "RHI_DEBUG           : ${RHI_DEBUG}")
message(STATUS "RHI_BACKEND_VULKAN  : ${RHI_BACKEND_VULKAN}")
message(STATUS "RHI_BACKEND_D3D12   : ${RHI_BACKEND_D3D12}")
message(STATUS "RHI_BACKEND_WEBGPU  : ${RHI_BACKEND_WEBGPU}")
message(STATUS "RHI_BACKEND_METAL   : ${RHI_BACKEND_METAL}")
message(STATUS "RHI_BACKEND_DYNAMIC : ${RHI_BACKEND_DYNAMIC}")

if(CMAKE_SOURCE_DIR STREQUAL CMAKE_BINARY_DIR)
    message(FATAL_ERROR "In-source builds are not supported. Please read the BUILDING document before trying to build this project.")
endif()

# ---- Add dependencies ----

include(cmake/CPM.cmake)

set(RHI_TRACY_ENABLE ${TRACY_ENABLE})
if(EMSCRIPTEN)
    set(RHI_TRACY_ENABLE OFF)
endif()
set(TL_ENABLE_TRACY ${RHI_TRACY_ENABLE} CACHE BOOL "Enable Tracy profiler in TL" FORCE)

CPMAddPackage(
    NAME           TL
	GIT_REPOSITORY git@github.com:AbdullahAmrSobh/TL.git
	GIT_TAG        main
)

if(RHI_BACKEND_VULKAN)
	CPMAddPackage(
		NAME           RHI_vma
		GIT_REPOSITORY git@github.com:GPUOpen-LibrariesAndSDKs/VulkanMemoryAllocator.git
		GIT_TAG        v3.3.0
	)

	CPMAddPackage(
		NAME           RHI_volk
		GIT_REPOSITORY git@github.com:zeux/volk.git
		GIT_TAG        1.4.304
	)
endif()

if(RHI_BACKEND_D3D12)
	CPMAddPackage(
		NAME           RHI_dma
		GIT_REPOSITORY git@github.com:GPUOpen-LibrariesAndSDKs/D3D12MemoryAllocator.git
		GIT_TAG        v2.0.1
	)

	# D3D12 Agility SDK: headers plus the D3D12Core.dll runtime the backend loads (shader model 6.8).
	CPMAddPackage(
		NAME          RHI_agility
		URL           https://api.nuget.org/v3-flatcontainer/microsoft.direct3d.d3d12/1.620.2/microsoft.direct3d.d3d12.1.620.2.nupkg
		URL_HASH      SHA256=70489669c2bbeaf318b62d72b0ac3e753d521387bfc848c9763791c4e920bfcc
		DOWNLOAD_NAME microsoft.direct3d.d3d12.1.620.2.zip
		DOWNLOAD_ONLY YES
	)
	set(RHI_D3D12_AGILITY_BIN "${RHI_agility_SOURCE_DIR}/build/native/bin/x64" CACHE INTERNAL "")
else()
	set(RHI_D3D12_AGILITY_BIN "" CACHE INTERNAL "")
endif()

# Copies the D3D12 Agility SDK runtime into a D3D12 folder next to an executable that creates RHI devices. Keyed on the
# cached runtime path: the caller's scope may not see RHI_BACKEND_D3D12 when RHI is added as a package.
function(rhi_copy_d3d12_runtime target)
	if(RHI_D3D12_AGILITY_BIN)
		add_custom_command(TARGET ${target} POST_BUILD
			COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:${target}>/D3D12"
			COMMAND ${CMAKE_COMMAND} -E copy_if_different
				"${RHI_D3D12_AGILITY_BIN}/D3D12Core.dll"
				"${RHI_D3D12_AGILITY_BIN}/d3d12SDKLayers.dll"
				"${RHI_D3D12_AGILITY_BIN}/D3D12StateObjectCompiler.dll"
				"$<TARGET_FILE_DIR:${target}>/D3D12"
		)
	endif()
endfunction()

if(RHI_BACKEND_METAL)
	# Apple's C++ wrapper for Metal, Foundation and QuartzCore; header-only.
	CPMAddPackage(
		NAME          RHI_metalcpp
		URL           https://developer.apple.com/metal/cpp/files/metal-cpp_macOS15_iOS18.zip
		DOWNLOAD_ONLY YES
	)
endif()

if(RHI_BACKEND_WEBGPU)
	if(EMSCRIPTEN)
		set(DAWN_SUPPORTS_CXX_MODULES OFF CACHE BOOL "Disable unused Dawn C++ modules for WebAssembly" FORCE)
	endif()

	CPMAddPackage(
		NAME           dawn
		GIT_REPOSITORY https://dawn.googlesource.com/dawn
		GIT_TAG        chromium/8008
		OPTIONS
			"DAWN_ENABLE_D3D11 OFF"
			"DAWN_ENABLE_NULL OFF"
			"DAWN_BUILD_MONOLITHIC_LIBRARY STATIC"
			"DAWN_BUILD_SAMPLES OFF"
			"DAWN_FETCH_DEPENDENCIES ON"
			"DAWN_USE_GLFW OFF"
			"DAWN_USE_WAYLAND OFF"
			"DAWN_USE_WINDOWS_UI OFF"
			"DAWN_USE_X11 OFF"
			"TINT_BUILD_TESTS OFF"
	)

	if(EMSCRIPTEN)
		set(RHI_EMDAWNWEBGPU_PORT "${CMAKE_BINARY_DIR}/emdawnwebgpu_pkg/emdawnwebgpu.port.py")
	endif()
endif()

add_subdirectory(neon-gpu)
if(EMSCRIPTEN AND RHI_BACKEND_WEBGPU AND RHI_BUILD_EXAMPLES)
    add_subdirectory(Examples/WebGPU)
endif()
