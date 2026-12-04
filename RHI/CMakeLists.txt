set(RHI_BACKEND_VULKAN_LIBRARIES
    volk
    VulkanMemoryAllocator
)

set(RHI_BACKEND_VULKAN_COMPILE_DEFINITIONS
    VK_NO_PROTOTYPES=1
    $<$<PLATFORM_ID:Windows>:VK_USE_PLATFORM_WIN32_KHR=1>
    $<$<PLATFORM_ID:Android>:VK_USE_PLATFORM_ANDROID_KHR=1>
    # RHI uses Volk instead of Vulkan's global prototypes, so Tracy must resolve
    # Vulkan entry points through the instance/device symbol table.
    TRACY_VK_USE_SYMBOL_TABLE
)

set(RHI_BACKEND_D3D12_LIBRARIES
    D3D12MemoryAllocator
    d3d12
    dxgi
    dxguid
)

set(RHI_BACKEND_METAL_LIBRARIES
    "-framework Foundation"
    "-framework Metal"
    "-framework QuartzCore"
)

if(RHI_BACKEND_DYNAMIC)
    set(RHI_COMPILE_BACKEND_DEFINE RHI_COMPILE_BACKEND_DYNAMIC=1)
elseif(RHI_BACKEND_VULKAN)
    set(RHI_COMPILE_BACKEND_DEFINE RHI_COMPILE_BACKEND_VULKAN=1)
elseif(RHI_BACKEND_D3D12)
    set(RHI_COMPILE_BACKEND_DEFINE RHI_COMPILE_BACKEND_D3D12=1)
elseif(RHI_BACKEND_WEBGPU)
    set(RHI_COMPILE_BACKEND_DEFINE RHI_COMPILE_BACKEND_WEBGPU=1)
elseif(RHI_BACKEND_METAL)
    set(RHI_COMPILE_BACKEND_DEFINE RHI_COMPILE_BACKEND_METAL=1)
endif()

add_library(RHI STATIC
    ${CMAKE_CURRENT_SOURCE_DIR}/Include/neon-gpu/neon-gpu.h
    ${CMAKE_CURRENT_SOURCE_DIR}/Source/RHI.cpp
    $<IF:$<BOOL:${RHI_BACKEND_DYNAMIC}>,${CMAKE_CURRENT_SOURCE_DIR}/Source/backends/dynamic.inl,>
    $<IF:$<BOOL:${RHI_BACKEND_VULKAN}>,${CMAKE_CURRENT_SOURCE_DIR}/Source/backends/vulkan.inl,>
    $<IF:$<BOOL:${RHI_BACKEND_D3D12}>,${CMAKE_CURRENT_SOURCE_DIR}/Source/backends/d3d12.inl,>
    $<IF:$<BOOL:${RHI_BACKEND_WEBGPU}>,${CMAKE_CURRENT_SOURCE_DIR}/Source/backends/webgpu.inl,>
    $<IF:$<BOOL:${RHI_BACKEND_METAL}>,${CMAKE_CURRENT_SOURCE_DIR}/Source/backends/metal.inl,>
)
add_library(neon::gpu ALIAS RHI)

target_include_directories(RHI
    PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/Include/"
    PUBLIC "$<BUILD_INTERFACE:${CMAKE_CURRENT_BINARY_DIR}/Export>"
    PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/Source"
    PRIVATE $<$<BOOL:${RHI_BACKEND_D3D12}>:${RHI_dma_SOURCE_DIR}/include>
    PRIVATE $<$<BOOL:${RHI_BACKEND_METAL}>:${RHI_metalcpp_SOURCE_DIR}>
)

if(RHI_BACKEND_D3D12)
    # Ahead of the Windows SDK, so d3d12.h matches the Agility runtime the backend loads.
    target_include_directories(RHI BEFORE PRIVATE "${RHI_agility_SOURCE_DIR}/build/native/include")
endif()

include(GenerateExportHeader)
generate_export_header(RHI
    EXPORT_FILE_NAME ${CMAKE_CURRENT_BINARY_DIR}/Export/neon-gpu/export.h
    EXPORT_MACRO_NAME RHI_EXPORT
    CUSTOM_CONTENT_FROM_VARIABLE pragma_suppress_c4251
)

target_compile_definitions(RHI
    PUBLIC
        RHI_DEBUG=$<IF:$<BOOL:${RHI_DEBUG}>,1,0>
        RHI_PLATFORM_WINDOWS=$<IF:$<BOOL:${RHI_PLATFORM_WINDOWS}>,1,0>
        RHI_PLATFORM_ANDROID=$<IF:$<BOOL:${RHI_PLATFORM_ANDROID}>,1,0>
        RHI_PLATFORM_LINUX=$<IF:$<BOOL:${RHI_PLATFORM_LINUX}>,1,0>
        RHI_BACKEND_D3D12=$<IF:$<BOOL:${RHI_BACKEND_D3D12}>,1,0>
        RHI_BACKEND_VULKAN=$<IF:$<BOOL:${RHI_BACKEND_VULKAN}>,1,0>
        RHI_BACKEND_WEBGPU=$<IF:$<BOOL:${RHI_BACKEND_WEBGPU}>,1,0>
        RHI_BACKEND_METAL=$<IF:$<BOOL:${RHI_BACKEND_METAL}>,1,0>
    PRIVATE
        $<$<BOOL:${RHI_TRACY_ENABLE}>:TRACY_ENABLE>
        $<IF:$<BOOL:${RHI_BACKEND_VULKAN}>,${RHI_BACKEND_VULKAN_COMPILE_DEFINITIONS},>

        ${RHI_COMPILE_BACKEND_DEFINE}
)

target_link_libraries(RHI
    PUBLIC
        TL
    PRIVATE
        $<IF:$<BOOL:${RHI_BACKEND_VULKAN}>,${RHI_BACKEND_VULKAN_LIBRARIES},>
        $<IF:$<BOOL:${RHI_BACKEND_D3D12}>,${RHI_BACKEND_D3D12_LIBRARIES},>
        $<IF:$<BOOL:${RHI_BACKEND_METAL}>,${RHI_BACKEND_METAL_LIBRARIES},>
)

if (RHI_BACKEND_WEBGPU)
    if(EMSCRIPTEN)
        add_dependencies(RHI emdawnwebgpu_pkg)
        target_compile_options(RHI PRIVATE "--use-port=${RHI_EMDAWNWEBGPU_PORT}")
    else()
        target_link_libraries(RHI PRIVATE dawn::webgpu_dawn)
    endif()
endif()
