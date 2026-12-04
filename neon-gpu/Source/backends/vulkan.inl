#pragma once

#define VOLK_IMPLEMENTATION

#include <TL/Assert.hpp>
#define VMA_ASSERT(expr) TL_ASSERT(expr)
#define VMA_IMPLEMENTATION

#ifdef RHI_PLATFORM_WINDOWS
    #define WIN32_LEAN_AND_MEAN
    #define NOMINMAX
#else
    #error "Current platfrom is not supported yet"
#endif

#include <neon-gpu/neon-gpu.h>

#include <TL/Allocator/Allocator.hpp>
#include <TL/Allocator/Arena.hpp>
#include <TL/Containers/InlineVector.hpp>
#include <TL/Containers/String.hpp>
#include <TL/Containers/StringView.hpp>
#include <TL/Containers/Vector.hpp>
#include <TL/Fmt.hpp>
#include <TL/Log.hpp>

#include <volk.h>
#include <vk_mem_alloc.h>

#include <tracy/Tracy.hpp>
#include <tracy/TracyVulkan.hpp>

#include <algorithm>
#include <atomic>
#include <bit>
#include <cstring>
#include <mutex>
#include <optional>

namespace neon::gpu::vulkan
{
    namespace Limits
    {
        inline constexpr size_t ColorAttachments       = 8;
        inline constexpr size_t DescriptorSets         = 4;
        inline constexpr size_t DescriptorBindings     = 64;
        inline constexpr size_t DescriptorBatch        = 64;
        inline constexpr size_t PushConstantRanges     = 16;
        inline constexpr size_t ShaderStages           = 16;
        inline constexpr size_t VertexBindings         = 32;
        inline constexpr size_t VertexAttributes       = 64;
        inline constexpr size_t QueueFences            = 16;
        inline constexpr size_t QueueCommandBuffers    = 64;
        inline constexpr size_t QueueSwapchains        = 8;
        inline constexpr size_t CommandListsPerPool    = 64;
        inline constexpr size_t CommandBatch           = 64;
        inline constexpr size_t BarrierBatch           = 64;
        inline constexpr size_t AccelerationStructures = 64;
        inline constexpr size_t AccelerationGeometries = 64;
        inline constexpr size_t EnumerationEntries     = 512;
        inline constexpr size_t PhysicalDevices        = 16;
        inline constexpr size_t QueueFamilies          = 32;
    } // namespace Limits

    inline static const char* _resultToString(VkResult result)
    {
        switch (result)
        {
        case VK_SUCCESS: return "VK_SUCCESS";
        case VK_NOT_READY: return "VK_NOT_READY";
        case VK_TIMEOUT: return "VK_TIMEOUT";
        case VK_EVENT_SET: return "VK_EVENT_SET";
        case VK_EVENT_RESET: return "VK_EVENT_RESET";
        case VK_INCOMPLETE: return "VK_INCOMPLETE";
        case VK_ERROR_OUT_OF_HOST_MEMORY: return "VK_ERROR_OUT_OF_HOST_MEMORY";
        case VK_ERROR_OUT_OF_DEVICE_MEMORY: return "VK_ERROR_OUT_OF_DEVICE_MEMORY";
        case VK_ERROR_INITIALIZATION_FAILED: return "VK_ERROR_INITIALIZATION_FAILED";
        case VK_ERROR_DEVICE_LOST: return "VK_ERROR_DEVICE_LOST";
        case VK_ERROR_MEMORY_MAP_FAILED: return "VK_ERROR_MEMORY_MAP_FAILED";
        case VK_ERROR_LAYER_NOT_PRESENT: return "VK_ERROR_LAYER_NOT_PRESENT";
        case VK_ERROR_EXTENSION_NOT_PRESENT: return "VK_ERROR_EXTENSION_NOT_PRESENT";
        case VK_ERROR_FEATURE_NOT_PRESENT: return "VK_ERROR_FEATURE_NOT_PRESENT";
        case VK_ERROR_INCOMPATIBLE_DRIVER: return "VK_ERROR_INCOMPATIBLE_DRIVER";
        case VK_ERROR_TOO_MANY_OBJECTS: return "VK_ERROR_TOO_MANY_OBJECTS";
        case VK_ERROR_FORMAT_NOT_SUPPORTED: return "VK_ERROR_FORMAT_NOT_SUPPORTED";
        case VK_ERROR_FRAGMENTED_POOL: return "VK_ERROR_FRAGMENTED_POOL";
        case VK_ERROR_UNKNOWN: return "VK_ERROR_UNKNOWN";
        case VK_ERROR_OUT_OF_POOL_MEMORY: return "VK_ERROR_OUT_OF_POOL_MEMORY";
        case VK_ERROR_INVALID_EXTERNAL_HANDLE: return "VK_ERROR_INVALID_EXTERNAL_HANDLE";
        case VK_ERROR_FRAGMENTATION: return "VK_ERROR_FRAGMENTATION";
        case VK_ERROR_INVALID_OPAQUE_CAPTURE_ADDRESS: return "VK_ERROR_INVALID_OPAQUE_CAPTURE_ADDRESS";
        case VK_PIPELINE_COMPILE_REQUIRED: return "VK_PIPELINE_COMPILE_REQUIRED";
        case VK_ERROR_SURFACE_LOST_KHR: return "VK_ERROR_SURFACE_LOST_KHR";
        case VK_ERROR_NATIVE_WINDOW_IN_USE_KHR: return "VK_ERROR_NATIVE_WINDOW_IN_USE_KHR";
        case VK_SUBOPTIMAL_KHR: return "VK_SUBOPTIMAL_KHR";
        case VK_ERROR_OUT_OF_DATE_KHR: return "VK_ERROR_OUT_OF_DATE_KHR";
        case VK_ERROR_INCOMPATIBLE_DISPLAY_KHR: return "VK_ERROR_INCOMPATIBLE_DISPLAY_KHR";
        case VK_ERROR_VALIDATION_FAILED_EXT: return "VK_ERROR_VALIDATION_FAILED_EXT";
        case VK_ERROR_INVALID_SHADER_NV: return "VK_ERROR_INVALID_SHADER_NV";
        case VK_ERROR_IMAGE_USAGE_NOT_SUPPORTED_KHR: return "VK_ERROR_IMAGE_USAGE_NOT_SUPPORTED_KHR";
        case VK_ERROR_VIDEO_PICTURE_LAYOUT_NOT_SUPPORTED_KHR: return "VK_ERROR_VIDEO_PICTURE_LAYOUT_NOT_SUPPORTED_KHR";
        case VK_ERROR_VIDEO_PROFILE_OPERATION_NOT_SUPPORTED_KHR: return "VK_ERROR_VIDEO_PROFILE_OPERATION_NOT_SUPPORTED_KHR";
        case VK_ERROR_VIDEO_PROFILE_FORMAT_NOT_SUPPORTED_KHR: return "VK_ERROR_VIDEO_PROFILE_FORMAT_NOT_SUPPORTED_KHR";
        case VK_ERROR_VIDEO_PROFILE_CODEC_NOT_SUPPORTED_KHR: return "VK_ERROR_VIDEO_PROFILE_CODEC_NOT_SUPPORTED_KHR";
        case VK_ERROR_VIDEO_STD_VERSION_NOT_SUPPORTED_KHR: return "VK_ERROR_VIDEO_STD_VERSION_NOT_SUPPORTED_KHR";
        case VK_ERROR_INVALID_DRM_FORMAT_MODIFIER_PLANE_LAYOUT_EXT: return "VK_ERROR_INVALID_DRM_FORMAT_MODIFIER_PLANE_LAYOUT_EXT";
        case VK_ERROR_NOT_PERMITTED_KHR: return "VK_ERROR_NOT_PERMITTED_KHR";
        case VK_ERROR_FULL_SCREEN_EXCLUSIVE_MODE_LOST_EXT: return "VK_ERROR_FULL_SCREEN_EXCLUSIVE_MODE_LOST_EXT";
        case VK_THREAD_IDLE_KHR: return "VK_THREAD_IDLE_KHR";
        case VK_THREAD_DONE_KHR: return "VK_THREAD_DONE_KHR";
        case VK_OPERATION_DEFERRED_KHR: return "VK_OPERATION_DEFERRED_KHR";
        case VK_OPERATION_NOT_DEFERRED_KHR: return "VK_OPERATION_NOT_DEFERRED_KHR";
        case VK_ERROR_INVALID_VIDEO_STD_PARAMETERS_KHR: return "VK_ERROR_INVALID_VIDEO_STD_PARAMETERS_KHR";
        case VK_ERROR_COMPRESSION_EXHAUSTED_EXT: return "VK_ERROR_COMPRESSION_EXHAUSTED_EXT";
        case VK_INCOMPATIBLE_SHADER_BINARY_EXT: return "VK_INCOMPATIBLE_SHADER_BINARY_EXT";
        case VK_PIPELINE_BINARY_MISSING_KHR: return "VK_PIPELINE_BINARY_MISSING_KHR";
        case VK_ERROR_NOT_ENOUGH_SPACE_KHR: return "VK_ERROR_NOT_ENOUGH_SPACE_KHR";
        case VK_RESULT_MAX_ENUM: return "VK_RESULT_MAX_ENUM";
        default: return "VK_RESULT_UNKNOWN";
        }
    }

// Evaluates a Vulkan call once, asserting success and logging the decoded VkResult on failure.
#define VK_CHECK(expr)                                                                           \
    do                                                                                           \
    {                                                                                            \
        VkResult vkCheckResult_ = (expr);                                                        \
        if (vkCheckResult_ != VK_SUCCESS)                                                        \
            ::TL::LogError(#expr " failed: {}", ::neon::gpu::vulkan::_resultToString(vkCheckResult_)); \
        TL_ASSERT(vkCheckResult_ == VK_SUCCESS);                                                 \
    } while (0)

    // Builds a debug-utils label, unpacking a 0xAARRGGBB-style BGRA color into the normalized color array.
    inline static VkDebugUtilsLabelEXT _makeDebugLabel(const char* name, uint32_t bgra)
    {
        return VkDebugUtilsLabelEXT{
            .sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_LABEL_EXT,
            .pNext = nullptr,
            .pLabelName = name,
            .color = {
                ((bgra >> 16) & 0xFF) / 255.0f,
                ((bgra >> 8) & 0xFF) / 255.0f,
                (bgra & 0xFF) / 255.0f,
                ((bgra >> 24) & 0xFF) / 255.0f,
            },
        };
    }

    inline static VkFormat _convertFormat(Format format)
    {
        TL_ASSERT(format < Format::COUNT);
        switch (format)
        {
        case Format::Unknown: return VK_FORMAT_UNDEFINED;
        case Format::R8_UINT: return VK_FORMAT_R8_UINT;
        case Format::R8_SINT: return VK_FORMAT_R8_SINT;
        case Format::R8_UNORM: return VK_FORMAT_R8_UNORM;
        case Format::R8_SNORM: return VK_FORMAT_R8_SNORM;
        case Format::RG8_UINT: return VK_FORMAT_R8G8_UINT;
        case Format::RG8_SINT: return VK_FORMAT_R8G8_SINT;
        case Format::RG8_UNORM: return VK_FORMAT_R8G8_UNORM;
        case Format::RG8_SNORM: return VK_FORMAT_R8G8_SNORM;
        case Format::R16_UINT: return VK_FORMAT_R16_UINT;
        case Format::R16_SINT: return VK_FORMAT_R16_SINT;
        case Format::R16_UNORM: return VK_FORMAT_R16_UNORM;
        case Format::R16_SNORM: return VK_FORMAT_R16_SNORM;
        case Format::R16_FLOAT: return VK_FORMAT_R16_SFLOAT;
        case Format::BGRA4_UNORM: return VK_FORMAT_B4G4R4A4_UNORM_PACK16;
        case Format::B5G6R5_UNORM: return VK_FORMAT_B5G6R5_UNORM_PACK16;
        case Format::B5G5R5A1_UNORM: return VK_FORMAT_B5G5R5A1_UNORM_PACK16;
        case Format::RGBA8_UINT: return VK_FORMAT_R8G8B8A8_UINT;
        case Format::RGBA8_SINT: return VK_FORMAT_R8G8B8A8_SINT;
        case Format::RGBA8_UNORM: return VK_FORMAT_R8G8B8A8_UNORM;
        case Format::RGBA8_SNORM: return VK_FORMAT_R8G8B8A8_SNORM;
        case Format::BGRA8_UNORM: return VK_FORMAT_B8G8R8A8_UNORM;
        case Format::SRGBA8_UNORM: return VK_FORMAT_R8G8B8A8_SRGB;
        case Format::SBGRA8_UNORM: return VK_FORMAT_B8G8R8A8_SRGB;
        case Format::R10G10B10A2_UNORM: return VK_FORMAT_A2B10G10R10_UNORM_PACK32;
        case Format::R11G11B10_FLOAT: return VK_FORMAT_B10G11R11_UFLOAT_PACK32;
        case Format::RG16_UINT: return VK_FORMAT_R16G16_UINT;
        case Format::RG16_SINT: return VK_FORMAT_R16G16_SINT;
        case Format::RG16_UNORM: return VK_FORMAT_R16G16_UNORM;
        case Format::RG16_SNORM: return VK_FORMAT_R16G16_SNORM;
        case Format::RG16_FLOAT: return VK_FORMAT_R16G16_SFLOAT;
        case Format::R32_UINT: return VK_FORMAT_R32_UINT;
        case Format::R32_SINT: return VK_FORMAT_R32_SINT;
        case Format::R32_FLOAT: return VK_FORMAT_R32_SFLOAT;
        case Format::RGBA16_UINT: return VK_FORMAT_R16G16B16A16_UINT;
        case Format::RGBA16_SINT: return VK_FORMAT_R16G16B16A16_SINT;
        case Format::RGBA16_FLOAT: return VK_FORMAT_R16G16B16A16_SFLOAT;
        case Format::RGBA16_UNORM: return VK_FORMAT_R16G16B16A16_UNORM;
        case Format::RGBA16_SNORM: return VK_FORMAT_R16G16B16A16_SNORM;
        case Format::RG32_UINT: return VK_FORMAT_R32G32_UINT;
        case Format::RG32_SINT: return VK_FORMAT_R32G32_SINT;
        case Format::RG32_FLOAT: return VK_FORMAT_R32G32_SFLOAT;
        case Format::RGB32_UINT: return VK_FORMAT_R32G32B32_UINT;
        case Format::RGB32_SINT: return VK_FORMAT_R32G32B32_SINT;
        case Format::RGB32_FLOAT: return VK_FORMAT_R32G32B32_SFLOAT;
        case Format::RGBA32_UINT: return VK_FORMAT_R32G32B32A32_UINT;
        case Format::RGBA32_SINT: return VK_FORMAT_R32G32B32A32_SINT;
        case Format::RGBA32_FLOAT: return VK_FORMAT_R32G32B32A32_SFLOAT;
        case Format::D16: return VK_FORMAT_D16_UNORM;
        case Format::D24S8: return VK_FORMAT_D24_UNORM_S8_UINT;
        case Format::X24G8_UINT: return VK_FORMAT_D24_UNORM_S8_UINT;
        case Format::D32: return VK_FORMAT_D32_SFLOAT;
        case Format::D32S8: return VK_FORMAT_D32_SFLOAT_S8_UINT;
        case Format::X32G8_UINT: return VK_FORMAT_D32_SFLOAT_S8_UINT;
        case Format::BC1_UNORM: return VK_FORMAT_BC1_RGBA_UNORM_BLOCK;
        case Format::BC1_UNORM_SRGB: return VK_FORMAT_BC1_RGBA_SRGB_BLOCK;
        case Format::BC2_UNORM: return VK_FORMAT_BC2_UNORM_BLOCK;
        case Format::BC2_UNORM_SRGB: return VK_FORMAT_BC2_SRGB_BLOCK;
        case Format::BC3_UNORM: return VK_FORMAT_BC3_UNORM_BLOCK;
        case Format::BC3_UNORM_SRGB: return VK_FORMAT_BC3_SRGB_BLOCK;
        case Format::BC4_UNORM: return VK_FORMAT_BC4_UNORM_BLOCK;
        case Format::BC4_SNORM: return VK_FORMAT_BC4_SNORM_BLOCK;
        case Format::BC5_UNORM: return VK_FORMAT_BC5_UNORM_BLOCK;
        case Format::BC5_SNORM: return VK_FORMAT_BC5_SNORM_BLOCK;
        case Format::BC6H_UFLOAT: return VK_FORMAT_BC6H_UFLOAT_BLOCK;
        case Format::BC6H_SFLOAT: return VK_FORMAT_BC6H_SFLOAT_BLOCK;
        case Format::BC7_UNORM: return VK_FORMAT_BC7_UNORM_BLOCK;
        case Format::BC7_UNORM_SRGB: return VK_FORMAT_BC7_SRGB_BLOCK;
        default: return VK_FORMAT_UNDEFINED;
        }
    }

    inline static VkIndexType _convertIndexType(IndexType indexType)
    {
        switch (indexType)
        {
        case IndexType::uint8: return VK_INDEX_TYPE_UINT8;
        case IndexType::uint16: return VK_INDEX_TYPE_UINT16;
        case IndexType::uint32: return VK_INDEX_TYPE_UINT32;
        }
        TL_UNREACHABLE();
        return VK_INDEX_TYPE_MAX_ENUM;
    }

    inline static VkAccelerationStructureGeometryKHR
    _convertGeometryData(const AccelerationStructureGeometry& trianglesData)
    {
        switch (trianglesData.geometryType)
        {
        case GeometryType::Aabbs:
            return VkAccelerationStructureGeometryKHR{
                .sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_KHR,
                .pNext = nullptr,
                .geometryType = VK_GEOMETRY_TYPE_AABBS_KHR,
                .geometry = {
                    .aabbs = {
                        .sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_AABBS_DATA_KHR,
                        .pNext = nullptr,
                        .data = {.deviceAddress = trianglesData.data},
                        .stride = trianglesData.stride,
                    },
                },
                .flags = {},
            };
        case GeometryType::Triangles:
            return VkAccelerationStructureGeometryKHR{
                .sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_KHR,
                .pNext = nullptr,
                .geometryType = VK_GEOMETRY_TYPE_TRIANGLES_KHR,
                .geometry = {
                    .triangles = {
                        .sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_TRIANGLES_DATA_KHR,
                        .pNext = nullptr,
                        .vertexFormat = _convertFormat(trianglesData.vertexFormat),
                        .vertexData = {.deviceAddress = trianglesData.data},
                        .vertexStride = trianglesData.stride,
                        .maxVertex = trianglesData.count,
                        .indexType = _convertIndexType(trianglesData.indexType),
                        .indexData = {.deviceAddress = trianglesData.indexData},
                        .transformData = {.deviceAddress = trianglesData.transformData},
                    },
                },
                .flags = {},
            };
        }
        TL_UNREACHABLE();
        return {};
    }

    inline static VkPipelineStageFlags2 _convertPipelineStageFlags(TL::Flags<PipelineStage> pipelineStages)
    {
        VkPipelineStageFlags2 stageFlags = {};
        if (pipelineStages & PipelineStage::TopOfPipe) stageFlags |= VK_PIPELINE_STAGE_2_TOP_OF_PIPE_BIT;
        if (pipelineStages & PipelineStage::DrawIndirect) stageFlags |= VK_PIPELINE_STAGE_2_DRAW_INDIRECT_BIT;
        if (pipelineStages & PipelineStage::VertexInput) stageFlags |= VK_PIPELINE_STAGE_2_VERTEX_INPUT_BIT;
        if (pipelineStages & PipelineStage::VertexShader) stageFlags |= VK_PIPELINE_STAGE_2_VERTEX_SHADER_BIT;
        if (pipelineStages & PipelineStage::TessellationControlShader) stageFlags |= VK_PIPELINE_STAGE_2_TESSELLATION_CONTROL_SHADER_BIT;
        if (pipelineStages & PipelineStage::TessellationEvaluationShader) stageFlags |= VK_PIPELINE_STAGE_2_TESSELLATION_EVALUATION_SHADER_BIT;
        if (pipelineStages & PipelineStage::PixelShader) stageFlags |= VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT;
        if (pipelineStages & PipelineStage::EarlyFragmentTests) stageFlags |= VK_PIPELINE_STAGE_2_EARLY_FRAGMENT_TESTS_BIT;
        if (pipelineStages & PipelineStage::LateFragmentTests) stageFlags |= VK_PIPELINE_STAGE_2_LATE_FRAGMENT_TESTS_BIT;
        if (pipelineStages & PipelineStage::ColorAttachmentOutput) stageFlags |= VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT;
        if (pipelineStages & PipelineStage::ComputeShader) stageFlags |= VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT;
        if (pipelineStages & PipelineStage::Transfer) stageFlags |= VK_PIPELINE_STAGE_2_TRANSFER_BIT;
        if (pipelineStages & PipelineStage::BottomOfPipe) stageFlags |= VK_PIPELINE_STAGE_2_BOTTOM_OF_PIPE_BIT;
        if (pipelineStages & PipelineStage::Host) stageFlags |= VK_PIPELINE_STAGE_2_HOST_BIT;
        if (pipelineStages & PipelineStage::AllGraphics) stageFlags |= VK_PIPELINE_STAGE_2_ALL_GRAPHICS_BIT;
        if (pipelineStages & PipelineStage::AllCommands) stageFlags |= VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT;
        if (pipelineStages & PipelineStage::Copy) stageFlags |= VK_PIPELINE_STAGE_2_COPY_BIT;
        if (pipelineStages & PipelineStage::Resolve) stageFlags |= VK_PIPELINE_STAGE_2_RESOLVE_BIT;
        if (pipelineStages & PipelineStage::Blit) stageFlags |= VK_PIPELINE_STAGE_2_BLIT_BIT;
        if (pipelineStages & PipelineStage::Clear) stageFlags |= VK_PIPELINE_STAGE_2_CLEAR_BIT;
        if (pipelineStages & PipelineStage::IndexInput) stageFlags |= VK_PIPELINE_STAGE_2_INDEX_INPUT_BIT;
        if (pipelineStages & PipelineStage::VertexAttributeInput) stageFlags |= VK_PIPELINE_STAGE_2_VERTEX_ATTRIBUTE_INPUT_BIT;
        if (pipelineStages & PipelineStage::PreRasterizationShaders) stageFlags |= VK_PIPELINE_STAGE_2_PRE_RASTERIZATION_SHADERS_BIT;
        if (pipelineStages & PipelineStage::TransformFeedback) stageFlags |= VK_PIPELINE_STAGE_2_TRANSFORM_FEEDBACK_BIT_EXT;
        if (pipelineStages & PipelineStage::ConditionalRendering) stageFlags |= VK_PIPELINE_STAGE_2_CONDITIONAL_RENDERING_BIT_EXT;
        if (pipelineStages & PipelineStage::FragmentShadingRateAttachment) stageFlags |= VK_PIPELINE_STAGE_2_FRAGMENT_SHADING_RATE_ATTACHMENT_BIT_KHR;
        if (pipelineStages & PipelineStage::AccelerationStructureBuild) stageFlags |= VK_PIPELINE_STAGE_2_ACCELERATION_STRUCTURE_BUILD_BIT_KHR;
        if (pipelineStages & PipelineStage::RayTracingShader) stageFlags |= VK_PIPELINE_STAGE_2_RAY_TRACING_SHADER_BIT_KHR;
        if (pipelineStages & PipelineStage::TaskShader) stageFlags |= VK_PIPELINE_STAGE_2_TASK_SHADER_BIT_EXT;
        if (pipelineStages & PipelineStage::MeshShader) stageFlags |= VK_PIPELINE_STAGE_2_MESH_SHADER_BIT_EXT;
        if (pipelineStages & PipelineStage::AccelerationStructureCopy) stageFlags |= VK_PIPELINE_STAGE_2_ACCELERATION_STRUCTURE_COPY_BIT_KHR;
        return stageFlags;
    }

    struct IDevice;
    struct IQueue;
    struct ICommandList;
    struct IBindGroup;
    struct IBindGroupLayout;

    inline static VkExtent2D _convertExtent2D(Size2D size)
    {
        return {size.width, size.height};
    }

    inline static VkExtent3D _convertExtent3D(Size3D size)
    {
        return {size.width, size.height, size.depth};
    }

    inline static VkOffset3D _convertOffset3D(Offset3D offset)
    {
        return {offset.x, offset.y, offset.z};
    }

    inline static VkDescriptorType _convertDescriptorType(BindingType bindingType)
    {
        switch (bindingType)
        {
        case BindingType::None: break;
        case BindingType::Sampler: return VK_DESCRIPTOR_TYPE_SAMPLER;
        case BindingType::SampledImage: return VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE;
        case BindingType::StorageImage:
        case BindingType::RWStorageImage: return VK_DESCRIPTOR_TYPE_STORAGE_IMAGE;
        case BindingType::UniformBuffer: return VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
        case BindingType::StorageBuffer:
        case BindingType::RWStorageBuffer: return VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
        case BindingType::UniformBufferDynamic: return VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC;
        case BindingType::StorageBufferDynamic:
        case BindingType::RWStorageBufferDynamic: return VK_DESCRIPTOR_TYPE_STORAGE_BUFFER_DYNAMIC;
        case BindingType::UniformTexelBuffer: return VK_DESCRIPTOR_TYPE_UNIFORM_TEXEL_BUFFER;
        case BindingType::StorageTexelBuffer:
        case BindingType::RWStorageTexelBuffer: return VK_DESCRIPTOR_TYPE_STORAGE_TEXEL_BUFFER;
        case BindingType::InputAttachment: return VK_DESCRIPTOR_TYPE_INPUT_ATTACHMENT;
        case BindingType::AccelerationStructure: return VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR;
        }
        TL_UNREACHABLE();
        return VK_DESCRIPTOR_TYPE_MAX_ENUM;
    }

    struct IFence : Fence
    {
        VkSemaphore semaphore;
        std::atomic_uint64_t value;
    };

    struct IBindGroupLayout : BindGroupLayout
    {
        VkDescriptorSetLayout handle = VK_NULL_HANDLE;
        TL::InlineVector<ShaderBinding, 64> shaderBindings;
        bool hasBindless = false;
    };

    struct IBindGroup : BindGroup
    {
        VkDescriptorSet descriptorSet;
        IBindGroupLayout* bindGroupLayout;
    };

    struct IShaderModule : ShaderModule
    {
        VkShaderModule m_shaderModule;
    };

    struct IPipelineLayout : PipelineLayout
    {
        VkPipelineLayout handle;
        IBindGroupLayout* bindGroupLayouts[4];
        VkShaderStageFlags pushConstantStages = 0;
    };

    struct IGraphicsPipeline : GraphicsPipeline
    {
        VkPipeline handle;
        IPipelineLayout* layout;
    };

    struct IComputePipeline : ComputePipeline
    {
        VkPipeline handle;
        IPipelineLayout* layout;
    };

    struct IRayTracingPipeline : RayTracingPipeline
    {
        VkPipeline handle;
        IPipelineLayout* layout;
    };

    struct IQueryPool : QueryPool
    {
        VkQueryPool handle;
        VkQueryType type;
    };

    struct IBuffer : Buffer
    {
        VkBuffer handle;
        VmaAllocation allocation;
        VkDeviceAddress address;
    };

    struct IImage : Image
    {
        VkImage handle;
        VmaAllocation allocation;
        ImageType type;

        // TODO: the following should be removed
        Size3D size;
        Format format;
        ImageSubresourceRange subresources;
    };

    struct IImageView : ImageView
    {
        VkImageView handle = VK_NULL_HANDLE;
        Format format = Format::Unknown;
        ImageSubresourceRange subresource = {}; // Resolved counts, aspects masked to the format.
    };

    struct ISampler : Sampler
    {
        VkSampler handle;
    };

    struct IAccelerationStructure : AccelerationStructure
    {
        VkAccelerationStructureKHR handle = VK_NULL_HANDLE;

        VkDeviceAddress address = 0;

        AccelerationStructureSizesInfo sizes = {};

        // Build flags chosen at creation; the size query and the actual build must use the
        // same flags or the build will require more memory than the AS/scratch was sized for.
        VkBuildAccelerationStructureFlagsKHR buildFlags = {};

        // TODO: instead of having a buffer per AS, we should suballocate from a buffer pool
        VkBuffer buffer = VK_NULL_HANDLE;
        VmaAllocation allocation = VK_NULL_HANDLE;
    };

    struct IMicromap : Micromap
    {
        VkMicromapEXT handle;
        VmaAllocation allocation;
    };

    struct ISwapchain : Swapchain
    {
        constexpr static auto MaxImageCount = 4;

        TL::String m_name;

        VkSwapchainKHR m_swapchain = VK_NULL_HANDLE;
        VkSurfaceKHR m_surface = VK_NULL_HANDLE;

        uint32_t m_acquireSemaphoreIndex = 0;
        VkSemaphore m_acquireSemaphore[MaxImageCount] = {};
        uint32_t m_currentAcquireIndex = 0;
        IFence m_acquireFences[MaxImageCount] = {};
        VkSemaphore m_presentSemaphore[MaxImageCount] = {};
        uint32_t m_imageIndex = {};
        bool m_imageAcquired = false;
        VkImage m_images[MaxImageCount] = {};
        VkImageView m_imageViews[MaxImageCount] = {};
        SwapchainConfigureInfo m_configuration = {};
        uint32_t m_imageCount = 0;
        IImage* m_imageHandle = nullptr;
        IImageView* m_viewHandle = nullptr;
    };

    // One batch of descriptor writes in stack storage. Info arrays are indexed by write slot.
    struct DescriptorWrites
    {
        VkWriteDescriptorSet writes[Limits::DescriptorBatch];
        VkDescriptorBufferInfo bufferInfos[Limits::DescriptorBatch];
        VkDescriptorImageInfo imageInfos[Limits::DescriptorBatch];
        VkAccelerationStructureKHR accelerationHandles[Limits::DescriptorBatch];
        VkWriteDescriptorSetAccelerationStructureKHR accelerationInfos[Limits::DescriptorBatch];
        uint32_t count;
    };

    // Fills `out` with the next batch of writes from `updateInfo`, starting at entry `cursor` (buffers, images, samplers,
    // then acceleration structures) and advancing it. Returns false once every entry has been collected.
    inline static bool _collectDescriptorWrites(DescriptorWrites& out, IBindGroupLayout* layout, VkDescriptorSet dstSet, const BindGroupUpdateInfo& updateInfo, size_t& cursor)
    {
        out.count = 0;

        auto write = [&](uint32_t dstBinding, uint32_t dstArrayElement, VkDescriptorType descriptorType) -> uint32_t
        {
            out.writes[out.count] = {
                .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
                .dstSet = dstSet,
                .dstBinding = dstBinding,
                .dstArrayElement = dstArrayElement,
                .descriptorCount = 1,
                .descriptorType = descriptorType,
            };
            return out.count++;
        };

        // `cursor - base` wraps when cursor is behind a segment, but that only happens once the batch is full,
        // and the count check short-circuits first.
        size_t base = 0;
        for (; out.count < Limits::DescriptorBatch && cursor - base < updateInfo.buffers.size(); ++cursor)
        {
            const BindGroupBufferUpdate& update = updateInfo.buffers[cursor - base];
            const uint32_t i = write(update.dstBinding, update.dstArrayElement, _convertDescriptorType(layout->shaderBindings[update.dstBinding].type));
            out.bufferInfos[i] = {
                .buffer = static_cast<const IBuffer*>(update.buffer.buffer)->handle,
                .offset = update.buffer.offset,
                .range = update.buffer.range == 0 ? VK_WHOLE_SIZE : update.buffer.range,
            };
            out.writes[i].pBufferInfo = &out.bufferInfos[i];
        }
        base += updateInfo.buffers.size();

        for (; out.count < Limits::DescriptorBatch && cursor - base < updateInfo.images.size(); ++cursor)
        {
            const BindGroupImageUpdate& update = updateInfo.images[cursor - base];
            const bool storage = _convertDescriptorType(layout->shaderBindings[update.dstBinding].type) == VK_DESCRIPTOR_TYPE_STORAGE_IMAGE;
            const uint32_t i = write(update.dstBinding, update.dstArrayElement, storage ? VK_DESCRIPTOR_TYPE_STORAGE_IMAGE : VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE);
            out.imageInfos[i] = {
                .sampler = VK_NULL_HANDLE,
                .imageView = static_cast<const IImageView*>(update.image)->handle,
                .imageLayout = storage ? VK_IMAGE_LAYOUT_GENERAL : VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
            };
            out.writes[i].pImageInfo = &out.imageInfos[i];
        }
        base += updateInfo.images.size();

        for (; out.count < Limits::DescriptorBatch && cursor - base < updateInfo.samplers.size(); ++cursor)
        {
            const BindGroupSamplerUpdate& update = updateInfo.samplers[cursor - base];
            const uint32_t i = write(update.dstBinding, update.dstArrayElement, VK_DESCRIPTOR_TYPE_SAMPLER);
            out.imageInfos[i] = {.sampler = static_cast<const ISampler*>(update.sampler)->handle};
            out.writes[i].pImageInfo = &out.imageInfos[i];
        }
        base += updateInfo.samplers.size();

        for (; out.count < Limits::DescriptorBatch && cursor - base < updateInfo.accelerationStructures.size(); ++cursor)
        {
            const BindGroupAccelerationStructureUpdate& update = updateInfo.accelerationStructures[cursor - base];
            const uint32_t i = write(update.dstBinding, update.dstArrayElement, VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR);
            out.accelerationHandles[i] = static_cast<const IAccelerationStructure*>(update.accelerationStructure)->handle;
            out.accelerationInfos[i] = {
                .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET_ACCELERATION_STRUCTURE_KHR,
                .accelerationStructureCount = 1,
                .pAccelerationStructures = &out.accelerationHandles[i],
            };
            out.writes[i].pNext = &out.accelerationInfos[i];
        }

        return out.count != 0;
    }

    struct ICommandPool : gpu::CommandPool
    {
        TL::Arena arena;
        IDevice* device;
        IQueue* queue;
        VkCommandPool commandPool;
        TL::InlineVector<ICommandList*, 64> commandList;
    };

    struct ICommandList : gpu::CommandList
    {
        IDevice* device = nullptr;
        ICommandPool* commandPool = nullptr;
        VkCommandBuffer commandBuffer = VK_NULL_HANDLE;
        TL::InlineVector<void*, 64> tracyScopes;
        PipelineLayout* pipelineLayout = nullptr;
        VkPipelineBindPoint pipelineBindPoint = VK_PIPELINE_BIND_POINT_MAX_ENUM;
        bool hasVertexBuffer         : 1;
        bool hasIndexBuffer          : 1;
        bool isGraphicsPipelineBound : 1;
        bool isComputePipelineBound  : 1;
        bool hasViewportSet          : 1;
        bool hasScissorSet           : 1;
    };

    enum class DeferredResourceType : uint8_t
    {
        Allocation,
        Buffer,
        BufferView,
        Image,
        ImageView,
        Sampler,
        Pipeline,
        DescriptorPool,
        QueryPool,
        Swapchain,
        Surface,
        Semaphore,
        AccelerationStructure,
        Micromap,
    };

    struct DeferredResource
    {
        uint64_t timeline;
        uint64_t handle;
        DeferredResourceType type;
    };

    struct DeleteQueue
    {
        TL::Vector<DeferredResource> m_entries;

        void _push(uint64_t timeline, VmaAllocation h) { _push(DeferredResourceType::Allocation, timeline, h); }

        void _push(uint64_t timeline, VkBuffer h) { _push(DeferredResourceType::Buffer, timeline, h); }

        void _push(uint64_t timeline, VkBufferView h) { _push(DeferredResourceType::BufferView, timeline, h); }

        void _push(uint64_t timeline, VkImage h) { _push(DeferredResourceType::Image, timeline, h); }

        void _push(uint64_t timeline, VkImageView h) { _push(DeferredResourceType::ImageView, timeline, h); }

        void _push(uint64_t timeline, VkSampler h) { _push(DeferredResourceType::Sampler, timeline, h); }

        void _push(uint64_t timeline, VkPipeline h) { _push(DeferredResourceType::Pipeline, timeline, h); }

        void _push(uint64_t timeline, VkDescriptorPool h) { _push(DeferredResourceType::DescriptorPool, timeline, h); }

        void _push(uint64_t timeline, VkQueryPool h) { _push(DeferredResourceType::QueryPool, timeline, h); }

        void _push(uint64_t timeline, VkSwapchainKHR h) { _push(DeferredResourceType::Swapchain, timeline, h); }

        void _push(uint64_t timeline, VkSurfaceKHR h) { _push(DeferredResourceType::Surface, timeline, h); }

        void _push(uint64_t timeline, VkSemaphore h) { _push(DeferredResourceType::Semaphore, timeline, h); }

        void _push(uint64_t timeline, VkAccelerationStructureKHR h) { _push(DeferredResourceType::AccelerationStructure, timeline, h); }

        void _push(uint64_t timeline, VkMicromapEXT h) { _push(DeferredResourceType::Micromap, timeline, h); }

        template<typename ResourceType>
        void _push(DeferredResourceType type, uint64_t timeline, ResourceType resource)
        {
            uint64_t handle = std::bit_cast<uint64_t>(resource);
#if TL_DEBUG
            for (const DeferredResource& entry : m_entries)
            {
                TL_ASSERT((entry.type != type || entry.handle != handle), "Object was already requested for deletion");
            }
#endif
            m_entries.push_back({.timeline = timeline, .handle = handle, .type = type});
        }

        void _flush(IDevice* device, uint64_t timeline);
    };

    struct IQueue : gpu::Queue
    {
        IDevice* m_device;
        VkQueue m_queue;
        VkSemaphore m_submissionTimeline = VK_NULL_HANDLE;
        void* m_tracyContext = nullptr;
        std::mutex m_tracyCollectMutex;
        uint32_t m_familyIndex;
        std::atomic_uint64_t m_lastSubmitValue{0};
    };

    struct IDevice : gpu::Device
    {
        BackendType m_backend;
        DeviceLimits m_limits;
        DeviceFeatures m_features = {};

        VkInstance m_instance = VK_NULL_HANDLE;
        VkDebugUtilsMessengerEXT m_debugUtilsMessenger = VK_NULL_HANDLE;
        VkPhysicalDevice m_physicalDevice = VK_NULL_HANDLE;
        VkDevice m_device = VK_NULL_HANDLE;
        VmaAllocator m_deviceAllocator = VK_NULL_HANDLE;
        IQueue m_queue[uint32_t(QueueType::Transfer) + 1] = {};
        VkDescriptorPool m_descriptorPool = VK_NULL_HANDLE;
        DeleteQueue m_destroyQueue;

        void _setDebugName(VkObjectType type, uint64_t handle, TL::StringView name) const;


        // Internal accessor returning backend queue state directly (facade-free).
        IQueue* _getQueue(QueueType queueType) { return &m_queue[(uint32_t)queueType]; }
    };

    ////////////////////////////////////////////////////////////////////////////////////////////////////////////
    // DeleteQueue
    ////////////////////////////////////////////////////////////////////////////////////////////////////////////

    // Entries are destroyed in submission order, so each _push site must push child-first
    // (views before the image/buffer they view, resources before their memory allocation).
    void DeleteQueue::_flush(IDevice* device, uint64_t timeline)
    {
        size_t count = 0;
        for (const DeferredResource& entry : m_entries)
        {
            if (entry.timeline <= timeline)
            {
                switch (entry.type)
                {
                case DeferredResourceType::Allocation: vmaFreeMemory(device->m_deviceAllocator, std::bit_cast<VmaAllocation>(entry.handle)); break;
                case DeferredResourceType::Buffer: vkDestroyBuffer(device->m_device, std::bit_cast<VkBuffer>(entry.handle), nullptr); break;
                case DeferredResourceType::BufferView: vkDestroyBufferView(device->m_device, std::bit_cast<VkBufferView>(entry.handle), nullptr); break;
                case DeferredResourceType::Image: vkDestroyImage(device->m_device, std::bit_cast<VkImage>(entry.handle), nullptr); break;
                case DeferredResourceType::ImageView: vkDestroyImageView(device->m_device, std::bit_cast<VkImageView>(entry.handle), nullptr); break;
                case DeferredResourceType::Sampler: vkDestroySampler(device->m_device, std::bit_cast<VkSampler>(entry.handle), nullptr); break;
                case DeferredResourceType::Pipeline: vkDestroyPipeline(device->m_device, std::bit_cast<VkPipeline>(entry.handle), nullptr); break;
                case DeferredResourceType::DescriptorPool: vkDestroyDescriptorPool(device->m_device, std::bit_cast<VkDescriptorPool>(entry.handle), nullptr); break;
                case DeferredResourceType::QueryPool: vkDestroyQueryPool(device->m_device, std::bit_cast<VkQueryPool>(entry.handle), nullptr); break;
                case DeferredResourceType::Swapchain: vkDestroySwapchainKHR(device->m_device, std::bit_cast<VkSwapchainKHR>(entry.handle), nullptr); break;
                case DeferredResourceType::Surface: vkDestroySurfaceKHR(device->m_instance, std::bit_cast<VkSurfaceKHR>(entry.handle), nullptr); break;
                case DeferredResourceType::Semaphore: vkDestroySemaphore(device->m_device, std::bit_cast<VkSemaphore>(entry.handle), nullptr); break;
                case DeferredResourceType::AccelerationStructure: vkDestroyAccelerationStructureKHR(device->m_device, std::bit_cast<VkAccelerationStructureKHR>(entry.handle), nullptr); break;
                case DeferredResourceType::Micromap: vkDestroyMicromapEXT(device->m_device, std::bit_cast<VkMicromapEXT>(entry.handle), nullptr); break;
                }
            }
            else
            {
                m_entries[count++] = entry;
            }
        }
        m_entries.resize(count);
    }

    inline static VkBool32 _debugMessengerCallbacks(VkDebugUtilsMessageSeverityFlagBitsEXT messageSeverity, VkDebugUtilsMessageTypeFlagsEXT messageTypes, const VkDebugUtilsMessengerCallbackDataEXT* pCallbackData, void* pUserData)
    {
        const char* message = pCallbackData->pMessage;

        switch (messageSeverity)
        {
        case VK_DEBUG_UTILS_MESSAGE_SEVERITY_VERBOSE_BIT_EXT: TL::LogInfo("{}", message); break;
        case VK_DEBUG_UTILS_MESSAGE_SEVERITY_INFO_BIT_EXT: TL::LogInfo("{}", message); break;
        case VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT: TL::LogWarn("{}", message); break;
        case VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT: TL::LogError("{}", message); break;
        default: TL_UNREACHABLE();
        }

        return VK_FALSE;
    }

    ////////////////////////////////////////////////////////////////////////////////////////////////////////////
    // IQueue
    ////////////////////////////////////////////////////////////////////////////////////////////////////////////

    inline static void _queueInit(IDevice* device, IQueue* self, const char* debugName, uint32_t familyIndex, uint32_t queueIndex, VkQueueFlags queueFlags, uint32_t timestampValidBits)
    {
        ZoneScoped;
        if (debugName)
            ZoneText(debugName, std::strlen(debugName));

        self->m_device = device;
        self->m_familyIndex = familyIndex;
        self->m_lastSubmitValue.store(0, std::memory_order_relaxed);

        vkGetDeviceQueue(device->m_device, familyIndex, queueIndex, &self->m_queue);
        if (debugName)
            self->m_device->_setDebugName(VK_OBJECT_TYPE_QUEUE, (uint64_t)self->m_queue, debugName);

        VkSemaphoreTypeCreateInfo timelineInfo{
            .sType = VK_STRUCTURE_TYPE_SEMAPHORE_TYPE_CREATE_INFO,
            .semaphoreType = VK_SEMAPHORE_TYPE_TIMELINE,
            .initialValue = 0,
        };
        VkSemaphoreCreateInfo semaphoreInfo{
            .sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO,
            .pNext = &timelineInfo,
        };
        VK_CHECK(vkCreateSemaphore(device->m_device, &semaphoreInfo, nullptr, &self->m_submissionTimeline));
        if (debugName)
            self->m_device->_setDebugName(VK_OBJECT_TYPE_SEMAPHORE, (uint64_t)self->m_submissionTimeline, TL::fmt("{}: submission timeline", debugName));

#if defined(TRACY_ENABLE)
        const VkQueueFlags tracyQueueCapabilities = VK_QUEUE_GRAPHICS_BIT | VK_QUEUE_COMPUTE_BIT;
        if ((queueFlags & tracyQueueCapabilities) == 0 || timestampValidBits == 0)
            return;

        VkCommandPoolCreateInfo poolInfo{
            .sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO,
            .flags = VK_COMMAND_POOL_CREATE_TRANSIENT_BIT | VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT,
            .queueFamilyIndex = familyIndex,
        };
        VkCommandPool tracyCommandPool = VK_NULL_HANDLE;
        VK_CHECK(vkCreateCommandPool(device->m_device, &poolInfo, nullptr, &tracyCommandPool));

        VkCommandBufferAllocateInfo allocateInfo{
            .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,
            .commandPool = tracyCommandPool,
            .level = VK_COMMAND_BUFFER_LEVEL_PRIMARY,
            .commandBufferCount = 1,
        };
        VkCommandBuffer tracyCommandBuffer = VK_NULL_HANDLE;
        VK_CHECK(vkAllocateCommandBuffers(device->m_device, &allocateInfo, &tracyCommandBuffer));

        {
            ZoneScopedN("TracyVkContext");
            self->m_tracyContext = TracyVkContext(device->m_instance, device->m_physicalDevice, device->m_device, self->m_queue, tracyCommandBuffer, vkGetInstanceProcAddr, vkGetDeviceProcAddr);
        }
        if (debugName)
            TracyVkContextName(static_cast<TracyVkCtx>(self->m_tracyContext), debugName, static_cast<uint16_t>(std::strlen(debugName)));
        vkFreeCommandBuffers(device->m_device, tracyCommandPool, 1, &tracyCommandBuffer);
        vkDestroyCommandPool(device->m_device, tracyCommandPool, nullptr);
#endif
    }

    inline static void _queueShutdown(IQueue* self)
    {
        ZoneScoped;
        vkQueueWaitIdle(self->m_queue);
#if defined(TRACY_ENABLE)
        if (self->m_tracyContext)
        {
            TracyVkDestroy(static_cast<TracyVkCtx>(self->m_tracyContext));
            self->m_tracyContext = nullptr;
        }
#endif
        vkDestroySemaphore(self->m_device->m_device, self->m_submissionTimeline, nullptr);
        self->m_submissionTimeline = VK_NULL_HANDLE;
    }

    inline static void queueBeginAnnotation(IQueue* self, const char* name, uint32_t bgra)
    {
        if (vkQueueBeginDebugUtilsLabelEXT)
        {
            VkDebugUtilsLabelEXT label = _makeDebugLabel(name, bgra);
            vkQueueBeginDebugUtilsLabelEXT(self->m_queue, &label);
        }
    }

    inline static void queueEndAnnotation(IQueue* self)
    {
        if (vkQueueEndDebugUtilsLabelEXT)
        {
            vkQueueEndDebugUtilsLabelEXT(self->m_queue);
        }
    }

    inline static void queueInsertAnnotation(IQueue* self, const char* name, uint32_t bgra)
    {
        if (vkQueueInsertDebugUtilsLabelEXT)
        {
            VkDebugUtilsLabelEXT label = _makeDebugLabel(name, bgra);
            vkQueueInsertDebugUtilsLabelEXT(self->m_queue, &label);
        }
    }

    inline static void queueSubmit(IQueue* self, const QueueSubmitInfo& submitInfo)
    {
        TL_ASSERT(submitInfo.waitFences.size() <= Limits::QueueFences, "Too many queue wait fences");
        TL_ASSERT(submitInfo.signalFences.size() + submitInfo.presentSwapchains.size() <= Limits::QueueFences, "Too many queue signal fences");
        TL_ASSERT(submitInfo.commandLists.size() <= Limits::QueueCommandBuffers, "Too many submitted command buffers");
        TL_ASSERT(submitInfo.presentSwapchains.size() <= Limits::QueueSwapchains, "Too many presented swapchains");
        TL::InlineVector<VkSemaphoreSubmitInfo, Limits::QueueFences> waitSemaphores;
        TL::InlineVector<VkCommandBufferSubmitInfo, Limits::QueueCommandBuffers> commandBufferSubmitInfos;
        TL::InlineVector<VkSemaphoreSubmitInfo, Limits::QueueFences> signalSemaphores;

        for (auto _fence : submitInfo.waitFences)
        {
            auto fence = (IFence*)_fence.fence;
            waitSemaphores.push_back({
                .sType = VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO,
                .semaphore = fence->semaphore,
                .value = _fence.value,
                .stageMask = _convertPipelineStageFlags(_fence.stage),
            });
        }

        for (auto _fence : submitInfo.signalFences)
        {
            auto fence = (IFence*)_fence.fence;
            signalSemaphores.push_back({
                .sType = VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO,
                .semaphore = fence->semaphore,
                .value = _fence.value,
                .stageMask = _convertPipelineStageFlags(_fence.stage),
            });
        }

        for (auto cmd : submitInfo.commandLists)
        {
            auto commandList = (ICommandList*)cmd;
            commandBufferSubmitInfos.push_back({
                .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_SUBMIT_INFO,
                .commandBuffer = commandList->commandBuffer,
            });
        }

        for (auto _swapchain : submitInfo.presentSwapchains)
        {
            ISwapchain* swapchain = (ISwapchain*)_swapchain;

            TL_ASSERT(swapchain->m_imageAcquired);
            VkSemaphore presentSemaphore = swapchain->m_presentSemaphore[swapchain->m_imageIndex];
            signalSemaphores.push_back({
                .sType = VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO,
                .semaphore = presentSemaphore,
                .stageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT,
            });
        }

        const uint64_t submitValue = self->m_lastSubmitValue.fetch_add(1, std::memory_order_relaxed) + 1;
        signalSemaphores.push_back({
            .sType = VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO,
            .semaphore = self->m_submissionTimeline,
            .value = submitValue,
            .stageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT,
        });

        VkSubmitInfo2 vksubmitInfo = {
            .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO_2,
            .pNext = nullptr,
            .flags = {},
            .waitSemaphoreInfoCount = (uint32_t)waitSemaphores.size(),
            .pWaitSemaphoreInfos = waitSemaphores.data(),
            .commandBufferInfoCount = (uint32_t)commandBufferSubmitInfos.size(),
            .pCommandBufferInfos = commandBufferSubmitInfos.data(),
            .signalSemaphoreInfoCount = (uint32_t)signalSemaphores.size(),
            .pSignalSemaphoreInfos = signalSemaphores.data(),
        };
        VK_CHECK(vkQueueSubmit2(self->m_queue, 1, &vksubmitInfo, VK_NULL_HANDLE));

        if (submitInfo.presentSwapchains.empty() == false)
        {
            TL::InlineVector<VkSwapchainKHR, Limits::QueueSwapchains> swapchains;
            TL::InlineVector<uint32_t, Limits::QueueSwapchains> imageIndices;
            TL::InlineVector<VkSemaphore, Limits::QueueSwapchains> presentWaitSemaphores;

            for (auto _swapchain : submitInfo.presentSwapchains)
            {
                ISwapchain* swapchain = (ISwapchain*)_swapchain;
                VkSemaphore semaphore = swapchain->m_presentSemaphore[swapchain->m_imageIndex];
                presentWaitSemaphores.push_back(semaphore);
                imageIndices.push_back(swapchain->m_imageIndex);
                swapchains.push_back(swapchain->m_swapchain);
            }

            VkPresentInfoKHR presentInfos{
                .sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR,
                .pNext = 0,
                .waitSemaphoreCount = (uint32_t)presentWaitSemaphores.size(),
                .pWaitSemaphores = presentWaitSemaphores.data(),
                .swapchainCount = (uint32_t)swapchains.size(),
                .pSwapchains = swapchains.data(),
                .pImageIndices = imageIndices.data(),
                .pResults = nullptr,
            };
            vkQueuePresentKHR(self->m_queue, &presentInfos);
            for (auto _swapchain : submitInfo.presentSwapchains)
                ((ISwapchain*)_swapchain)->m_imageAcquired = false;
        }
    }

    inline static void queueWaitIdle(IQueue* self)
    {
        vkQueueWaitIdle(self->m_queue);
    }

    inline static void queueWaitFence(IQueue* self, Fence* _fence, uint64_t value)
    {
        IFence* fence = (IFence*)_fence;
        VkSemaphoreWaitInfo waitInfo{
            .sType = VK_STRUCTURE_TYPE_SEMAPHORE_WAIT_INFO,
            .pNext = nullptr,
            .flags = 0,
            .semaphoreCount = 1,
            .pSemaphores = &fence->semaphore,
            .pValues = &value,
        };
        VK_CHECK(vkWaitSemaphores(self->m_device->m_device, &waitInfo, UINT64_MAX));
    }

    ///

    inline static Device* createDevice(BackendType, const ApplicationInfo& appInfo)
    {
        TL::LogInfo("RHI: initializing Vulkan device");
        auto device = TL::constructFrom<IDevice>(TL::Context::getDefaultAllocator());
        ZoneScoped;

        device->m_backend = BackendType::Vulkan1_3;

        {
            ZoneScopedN("volkInitialize");
            VK_CHECK(volkInitialize());
        }

        constexpr bool EnableAsyncQueues = true;

        TL::InlineVector<const char*, 4> requiredInstanceLayers;
        TL::InlineVector<const char*, 8> requiredInstanceExtensions{
            VK_KHR_SURFACE_EXTENSION_NAME,
#ifdef VK_USE_PLATFORM_WIN32_KHR
            VK_KHR_WIN32_SURFACE_EXTENSION_NAME,
#endif
#ifdef VK_USE_PLATFORM_ANDROID_KHR
            VK_KHR_ANDROID_SURFACE_EXTENSION_NAME,
#endif
        };

        // The validation layer only exists where a Vulkan SDK (or a packaged layer) installed it; phones have none.
        bool enableValidation = false;
        if constexpr (RHI_DEBUG)
        {
            uint32_t layerCount = 0;
            VK_CHECK(vkEnumerateInstanceLayerProperties(&layerCount, nullptr));
            TL::Vector<VkLayerProperties> layers(layerCount);
            VK_CHECK(vkEnumerateInstanceLayerProperties(&layerCount, layers.data()));
            for (const VkLayerProperties& layer : layers)
                enableValidation |= strcmp(layer.layerName, "VK_LAYER_KHRONOS_validation") == 0;

            if (enableValidation)
            {
                requiredInstanceLayers.push_back("VK_LAYER_KHRONOS_validation");
                requiredInstanceExtensions.push_back(VK_EXT_DEBUG_UTILS_EXTENSION_NAME);
            }
            else
            {
                TL::LogWarn("RHI: VK_LAYER_KHRONOS_validation is not installed; running without validation");
            }
        }

        VkApplicationInfo applicationInfo{
            .sType = VK_STRUCTURE_TYPE_APPLICATION_INFO,
            .pNext = nullptr,
            .pApplicationName = appInfo.applicationName,
            .applicationVersion = VK_MAKE_API_VERSION(0, appInfo.applicationVersion.major, appInfo.applicationVersion.minor, appInfo.applicationVersion.patch),
            .pEngineName = appInfo.engineName,
            .engineVersion = VK_MAKE_API_VERSION(0, appInfo.engineVersion.major, appInfo.engineVersion.minor, appInfo.engineVersion.patch),
            .apiVersion = VK_API_VERSION_1_3,
        };
        VkDebugUtilsMessengerCreateInfoEXT debugUtilsCI{
            .sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_MESSENGER_CREATE_INFO_EXT,
            .flags = 0,
            .messageSeverity = VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT,
            .messageType = VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_TYPE_PERFORMANCE_BIT_EXT,
            .pfnUserCallback = _debugMessengerCallbacks,
            .pUserData = device,
        };
        VkInstanceCreateInfo instanceCI{
            .sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO,
            .pNext = enableValidation ? &debugUtilsCI : nullptr,
            .flags = {},
            .pApplicationInfo = &applicationInfo,
            .enabledLayerCount = (uint32_t)requiredInstanceLayers.size(),
            .ppEnabledLayerNames = requiredInstanceLayers.empty() ? nullptr : requiredInstanceLayers.data(),
            .enabledExtensionCount = (uint32_t)requiredInstanceExtensions.size(),
            .ppEnabledExtensionNames = requiredInstanceExtensions.empty() ? nullptr : requiredInstanceExtensions.data(),
        };

        {
            ZoneScopedN("vkCreateInstance");
            VK_CHECK(vkCreateInstance(&instanceCI, nullptr, &device->m_instance));
        }

        {
            ZoneScopedN("volkLoadInstanceOnly");
            volkLoadInstanceOnly(device->m_instance);
        }

        // Select the physical device

        TL::InlineVector<const char*, 4> requiredDeviceLayers;
        TL::InlineVector<const char*, 16> requiredDeviceExtensions{
            VK_KHR_SWAPCHAIN_EXTENSION_NAME,
            // VK_KHR_CALIBRATED_TIMESTAMPS_EXTENSION_NAME,
        };

        // The selected device's extensions; the optional feature groups are decided from them after selection.
        TL::InlineVector<VkExtensionProperties, Limits::EnumerationEntries> deviceExtensions;

        {
            ZoneScopedN("Select physical device");
            uint32_t physicalDeviceCount;
            VK_CHECK(vkEnumeratePhysicalDevices(device->m_instance, &physicalDeviceCount, nullptr));
            TL_ASSERT(physicalDeviceCount <= Limits::PhysicalDevices, "Too many Vulkan physical devices");
            TL::InlineVector<VkPhysicalDevice, Limits::PhysicalDevices> physicalDevices;
            physicalDevices.resize(physicalDeviceCount);
            VK_CHECK(vkEnumeratePhysicalDevices(device->m_instance, &physicalDeviceCount, physicalDevices.data()));
            for (VkPhysicalDevice physicalDevice : physicalDevices)
            {
                TL::InlineVector<VkLayerProperties, Limits::EnumerationEntries> availableDeviceLayers;
                {
                    uint32_t deviceLayerCount;
                    VK_CHECK(vkEnumerateDeviceLayerProperties(physicalDevice, &deviceLayerCount, nullptr));
                    TL_ASSERT(deviceLayerCount <= Limits::EnumerationEntries, "Too many Vulkan device layers");
                    availableDeviceLayers.resize(deviceLayerCount);
                    VK_CHECK(vkEnumerateDeviceLayerProperties(physicalDevice, &deviceLayerCount, availableDeviceLayers.data()));
                }

                TL::InlineVector<VkExtensionProperties, Limits::EnumerationEntries> availableDeviceExtensions;
                {
                    uint32_t extensionsCount;
                    VK_CHECK(vkEnumerateDeviceExtensionProperties(physicalDevice, nullptr, &extensionsCount, nullptr));
                    TL_ASSERT(extensionsCount <= Limits::EnumerationEntries, "Too many Vulkan device extensions");
                    availableDeviceExtensions.resize(extensionsCount);
                    VK_CHECK(vkEnumerateDeviceExtensionProperties(physicalDevice, nullptr, &extensionsCount, availableDeviceExtensions.data()));
                }

                // search for a suitable physical device if it contains the required extensions
                bool containAllLayers = std::all_of(requiredDeviceLayers.begin(), requiredDeviceLayers.end(), [&](const char* layer)
                    {
                        return std::any_of(availableDeviceLayers.begin(), availableDeviceLayers.end(), [layer](const VkLayerProperties& available)
                            {
                                return std::strcmp(available.layerName, layer) == 0;
                            });
                    });

                bool containAllExtensions = std::all_of(requiredDeviceExtensions.begin(), requiredDeviceExtensions.end(), [&](const char* ext)
                    {
                        return std::any_of(availableDeviceExtensions.begin(), availableDeviceExtensions.end(), [ext](const VkExtensionProperties& available)
                            {
                                return std::strcmp(available.extensionName, ext) == 0;
                            });
                    });

                if (containAllLayers && containAllExtensions)
                {
                    device->m_physicalDevice = physicalDevice;
                    deviceExtensions = availableDeviceExtensions;
                    break;
                }
            }

            TL_ASSERT(device->m_physicalDevice != VK_NULL_HANDLE && "No suitable physical device found");
        }

        auto hasExtension = [&](const char* name)
        {
            return std::any_of(deviceExtensions.begin(), deviceExtensions.end(), [name](const VkExtensionProperties& available)
                {
                    return std::strcmp(available.extensionName, name) == 0;
                });
        };
        auto appendToChain = [](void**& tail, auto& next)
        {
            *tail = &next;
            tail = &next.pNext;
        };

        bool hasPushDescriptorExtensions = hasExtension(VK_KHR_PUSH_DESCRIPTOR_EXTENSION_NAME) && hasExtension(VK_KHR_MAINTENANCE_6_EXTENSION_NAME);
        bool hasMeshShaderExtension = hasExtension(VK_EXT_MESH_SHADER_EXTENSION_NAME);
        bool hasRayTracingExtensions =
            hasExtension(VK_KHR_DEFERRED_HOST_OPERATIONS_EXTENSION_NAME) &&
            hasExtension(VK_KHR_RAY_TRACING_PIPELINE_EXTENSION_NAME) &&
            hasExtension(VK_KHR_ACCELERATION_STRUCTURE_EXTENSION_NAME) &&
            hasExtension(VK_KHR_RAY_QUERY_EXTENSION_NAME) &&
            hasExtension(VK_KHR_RAY_TRACING_POSITION_FETCH_EXTENSION_NAME);
        bool hasDeviceGeneratedCommandsExtension = hasExtension(VK_EXT_DEVICE_GENERATED_COMMANDS_EXTENSION_NAME);
        bool hasRobustnessExtensions             = hasExtension(VK_EXT_ROBUSTNESS_2_EXTENSION_NAME) && hasExtension(VK_EXT_PIPELINE_ROBUSTNESS_EXTENSION_NAME);

        VkPhysicalDeviceDeviceGeneratedCommandsFeaturesEXT supportedDeviceGeneratedCommands{.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DEVICE_GENERATED_COMMANDS_FEATURES_EXT};
        VkPhysicalDeviceMeshShaderFeaturesEXT              supportedMeshShader{.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MESH_SHADER_FEATURES_EXT};
        VkPhysicalDeviceRayTracingPipelineFeaturesKHR      supportedRayTracingPipeline{.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_RAY_TRACING_PIPELINE_FEATURES_KHR};
        VkPhysicalDeviceAccelerationStructureFeaturesKHR   supportedAccelerationStructure{.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ACCELERATION_STRUCTURE_FEATURES_KHR};
        VkPhysicalDeviceRayQueryFeaturesKHR                supportedRayQuery{.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_RAY_QUERY_FEATURES_KHR};
        VkPhysicalDeviceRayTracingPositionFetchFeaturesKHR supportedRayTracingPositionFetch{.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_RAY_TRACING_POSITION_FETCH_FEATURES_KHR};
        VkPhysicalDeviceRobustness2FeaturesEXT             supportedRobustness2{.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ROBUSTNESS_2_FEATURES_EXT};
        VkPhysicalDevicePipelineRobustnessFeaturesEXT      supportedPipelineRobustness{.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PIPELINE_ROBUSTNESS_FEATURES_EXT};
        VkPhysicalDeviceVulkan13Features                   supported13{.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES};
        VkPhysicalDeviceVulkan12Features                   supported12{.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES, .pNext = &supported13};
        VkPhysicalDeviceVulkan11Features                   supported11{.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_1_FEATURES, .pNext = &supported12};
        VkPhysicalDeviceFeatures2                          supported{.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2, .pNext = &supported11};
        {
            void** tail = &supported13.pNext;
            if (hasDeviceGeneratedCommandsExtension)
                appendToChain(tail, supportedDeviceGeneratedCommands);
            if (hasMeshShaderExtension)
                appendToChain(tail, supportedMeshShader);
            if (hasRayTracingExtensions)
            {
                appendToChain(tail, supportedRayTracingPipeline);
                appendToChain(tail, supportedAccelerationStructure);
                appendToChain(tail, supportedRayQuery);
                appendToChain(tail, supportedRayTracingPositionFetch);
            }
            if (hasRobustnessExtensions)
            {
                appendToChain(tail, supportedRobustness2);
                appendToChain(tail, supportedPipelineRobustness);
            }
            vkGetPhysicalDeviceFeatures2(device->m_physicalDevice, &supported);
        }

        bool enablePushDescriptors = hasPushDescriptorExtensions;
        bool enableMeshShaders = hasMeshShaderExtension && supportedMeshShader.taskShader && supportedMeshShader.meshShader;
        bool enableRayTracing =
            hasRayTracingExtensions &&
            supportedRayTracingPipeline.rayTracingPipeline &&
            supportedAccelerationStructure.accelerationStructure &&
            supportedRayQuery.rayQuery &&
            supportedRayTracingPositionFetch.rayTracingPositionFetch;
        bool enableDeviceGeneratedCommands = hasDeviceGeneratedCommandsExtension && supportedDeviceGeneratedCommands.deviceGeneratedCommands;
        bool enableRobustness =
            appInfo.enableVulkanRobustness &&
            hasRobustnessExtensions &&
            supportedPipelineRobustness.pipelineRobustness &&
            supported.features.robustBufferAccess;
        // What a BindlessArraySize binding is created with (see createBindGroupLayout).
        bool enableBindless =
            supported12.descriptorIndexing &&
            supported12.runtimeDescriptorArray &&
            supported12.descriptorBindingPartiallyBound &&
            supported12.descriptorBindingVariableDescriptorCount &&
            supported12.descriptorBindingSampledImageUpdateAfterBind &&
            supported12.descriptorBindingUpdateUnusedWhilePending &&
            supported12.shaderSampledImageArrayNonUniformIndexing;

        if (appInfo.enableVulkanRobustness && !enableRobustness)
            TL::LogWarn("RHI: robustness was requested but the device doesn't support it");

        if (enablePushDescriptors)
        {
            requiredDeviceExtensions.push_back(VK_KHR_PUSH_DESCRIPTOR_EXTENSION_NAME);
            requiredDeviceExtensions.push_back(VK_KHR_MAINTENANCE_6_EXTENSION_NAME);
        }
        if (enableMeshShaders)
        {
            requiredDeviceExtensions.push_back(VK_EXT_MESH_SHADER_EXTENSION_NAME);
        }
        if (enableRayTracing)
        {
            requiredDeviceExtensions.push_back(VK_KHR_DEFERRED_HOST_OPERATIONS_EXTENSION_NAME);
            requiredDeviceExtensions.push_back(VK_KHR_RAY_TRACING_PIPELINE_EXTENSION_NAME);
            requiredDeviceExtensions.push_back(VK_KHR_ACCELERATION_STRUCTURE_EXTENSION_NAME);
            requiredDeviceExtensions.push_back(VK_KHR_RAY_QUERY_EXTENSION_NAME);
            requiredDeviceExtensions.push_back(VK_KHR_RAY_TRACING_POSITION_FETCH_EXTENSION_NAME);
        }
        if (enableDeviceGeneratedCommands)
        {
            requiredDeviceExtensions.push_back(VK_EXT_DEVICE_GENERATED_COMMANDS_EXTENSION_NAME);
        }
        if (enableRobustness)
        {
            requiredDeviceExtensions.push_back(VK_EXT_ROBUSTNESS_2_EXTENSION_NAME);
            requiredDeviceExtensions.push_back(VK_EXT_PIPELINE_ROBUSTNESS_EXTENSION_NAME);
        }

        uint32_t graphicsQueueFamilyIndex = UINT32_MAX;
        uint32_t transferQueueFamilyIndex = UINT32_MAX;
        uint32_t computeQueueFamilyIndex = UINT32_MAX;

        uint32_t queueFamilyPropertiesCount;
        vkGetPhysicalDeviceQueueFamilyProperties(device->m_physicalDevice, &queueFamilyPropertiesCount, nullptr);
        TL_ASSERT(queueFamilyPropertiesCount <= Limits::QueueFamilies, "Too many Vulkan queue families");
        TL::InlineVector<VkQueueFamilyProperties, Limits::QueueFamilies> queueFamilyProperties;
        queueFamilyProperties.resize(queueFamilyPropertiesCount);
        vkGetPhysicalDeviceQueueFamilyProperties(device->m_physicalDevice, &queueFamilyPropertiesCount, queueFamilyProperties.data());

        for (uint32_t queueFamilyIndex = 0; queueFamilyIndex < uint32_t(queueFamilyProperties.size()); ++queueFamilyIndex)
        {
            const auto& queueFamilyProperty = queueFamilyProperties[queueFamilyIndex];

            if (graphicsQueueFamilyIndex == UINT32_MAX &&
                (queueFamilyProperty.queueFlags & VK_QUEUE_GRAPHICS_BIT))
            {
                graphicsQueueFamilyIndex = queueFamilyIndex;
                continue;
            }

            if constexpr (EnableAsyncQueues)
            {
                if (computeQueueFamilyIndex == UINT32_MAX &&
                    (queueFamilyProperty.queueFlags & VK_QUEUE_COMPUTE_BIT))
                {
                    computeQueueFamilyIndex = queueFamilyIndex;
                }
                else if (transferQueueFamilyIndex == UINT32_MAX &&
                         (queueFamilyProperty.queueFlags & VK_QUEUE_TRANSFER_BIT))
                {
                    transferQueueFamilyIndex = queueFamilyIndex;
                }
            }
        }

        float queuePriority = 1.0f;

        TL::InlineVector<VkDeviceQueueCreateInfo, 3> queueCreateInfos;

        VkDeviceQueueCreateInfo queueCI{
            .sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO,
            .pNext = nullptr,
            .flags = 0,
            .queueCount = 1,
            .pQueuePriorities = &queuePriority,
        };

        if (graphicsQueueFamilyIndex != UINT32_MAX)
        {
            queueCI.queueFamilyIndex = graphicsQueueFamilyIndex;
            queueCreateInfos.push_back(queueCI);
        }
        if (computeQueueFamilyIndex != UINT32_MAX)
        {
            queueCI.queueFamilyIndex = computeQueueFamilyIndex;
            queueCreateInfos.push_back(queueCI);
        }
        if (transferQueueFamilyIndex != UINT32_MAX)
        {
            queueCI.queueFamilyIndex = transferQueueFamilyIndex;
            queueCreateInfos.push_back(queueCI);
        }

        void* pNext = nullptr;

        VkPhysicalDeviceDeviceGeneratedCommandsFeaturesEXT deviceGeneratedCommandsFeatures{
            .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DEVICE_GENERATED_COMMANDS_FEATURES_EXT,
            .pNext = pNext,
            .deviceGeneratedCommands = VK_TRUE,
            .dynamicGeneratedPipelineLayout = VK_TRUE,
        };
        if (enableDeviceGeneratedCommands) pNext = &deviceGeneratedCommandsFeatures;

        VkPhysicalDeviceMeshShaderFeaturesEXT meshShaderFeatures{
            .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MESH_SHADER_FEATURES_EXT,
            .pNext = pNext,
            .taskShader = VK_TRUE,
            .meshShader = VK_TRUE,
            .multiviewMeshShader = VK_FALSE,
            .primitiveFragmentShadingRateMeshShader = VK_FALSE,
            .meshShaderQueries = VK_TRUE,
        };
        if (enableMeshShaders) pNext = &meshShaderFeatures;

        VkPhysicalDeviceRayTracingPipelineFeaturesKHR rayTracingPipelineFeatures{
            .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_RAY_TRACING_PIPELINE_FEATURES_KHR,
            .pNext = pNext,
            .rayTracingPipeline = VK_TRUE,
            .rayTracingPipelineShaderGroupHandleCaptureReplay = VK_TRUE,
            .rayTracingPipelineShaderGroupHandleCaptureReplayMixed = VK_FALSE,
            .rayTracingPipelineTraceRaysIndirect = VK_TRUE,
            .rayTraversalPrimitiveCulling = VK_TRUE,
        };
        VkPhysicalDeviceAccelerationStructureFeaturesKHR accelerationStructureFeatures{
            .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ACCELERATION_STRUCTURE_FEATURES_KHR,
            .pNext = &rayTracingPipelineFeatures,
            .accelerationStructure = VK_TRUE,
            .accelerationStructureCaptureReplay = VK_TRUE,
            .accelerationStructureIndirectBuild = VK_FALSE, // TODO: test
            .accelerationStructureHostCommands = VK_FALSE,  // TODO: test
            .descriptorBindingAccelerationStructureUpdateAfterBind = VK_TRUE,
        };
        VkPhysicalDeviceRayQueryFeaturesKHR rayQueryFeatures{
            .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_RAY_QUERY_FEATURES_KHR,
            .pNext = &accelerationStructureFeatures,
            .rayQuery = VK_TRUE,
        };
        VkPhysicalDeviceRayTracingPositionFetchFeaturesKHR rayTracingPositionFetchFeaturesKHR{
            .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_RAY_TRACING_POSITION_FETCH_FEATURES_KHR,
            .pNext = &rayQueryFeatures,
            .rayTracingPositionFetch = VK_TRUE,
        };

        if (enableRayTracing) pNext = &rayTracingPositionFetchFeaturesKHR;

        VkPhysicalDeviceRobustness2FeaturesEXT robustness2Features{
            .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ROBUSTNESS_2_FEATURES_EXT,
            .pNext = pNext,
            .robustBufferAccess2 = VK_TRUE,
            .robustImageAccess2 = VK_TRUE,
            .nullDescriptor = VK_TRUE,
        };
        VkPhysicalDevicePipelineRobustnessFeaturesEXT pipelineRobustnessFeatures{
            .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PIPELINE_ROBUSTNESS_FEATURES_EXT,
            .pNext = &robustness2Features,
            .pipelineRobustness = VK_TRUE,
        };
        if (enableRobustness) pNext = &pipelineRobustnessFeatures;

        VkPhysicalDeviceVulkan13Features features13{
            .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES,
            .pNext = pNext,
            .robustImageAccess = enableRobustness ? VK_TRUE : VK_FALSE,
            .inlineUniformBlock = VK_FALSE,
            .descriptorBindingInlineUniformBlockUpdateAfterBind = VK_FALSE,
            .pipelineCreationCacheControl = VK_FALSE,
            .privateData = VK_FALSE,
            .shaderDemoteToHelperInvocation = VK_FALSE,
            .shaderTerminateInvocation = VK_FALSE,
            .subgroupSizeControl = VK_FALSE,
            .computeFullSubgroups = VK_FALSE,
            .synchronization2 = VK_TRUE,
            .textureCompressionASTC_HDR = VK_FALSE,
            .shaderZeroInitializeWorkgroupMemory = VK_FALSE,
            .dynamicRendering = VK_TRUE,
            .shaderIntegerDotProduct = VK_FALSE,
            .maintenance4 = VK_FALSE,
        };
        VkPhysicalDeviceVulkan12Features features12{
            .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES,
            .pNext = &features13,
            .samplerMirrorClampToEdge = VK_FALSE,
            .drawIndirectCount = VK_TRUE,
            .storageBuffer8BitAccess = VK_FALSE,
            .uniformAndStorageBuffer8BitAccess = VK_TRUE,
            .storagePushConstant8 = VK_TRUE,
            .shaderBufferInt64Atomics = VK_FALSE,
            .shaderSharedInt64Atomics = VK_FALSE,
            .shaderFloat16 = VK_TRUE, // shaders declare the SPIR-V Float16 capability (half in bxdf)
            .shaderInt8 = VK_TRUE,
            .descriptorIndexing = VK_TRUE,
            .shaderInputAttachmentArrayDynamicIndexing = VK_FALSE,
            .shaderUniformTexelBufferArrayDynamicIndexing = VK_FALSE,
            .shaderStorageTexelBufferArrayDynamicIndexing = VK_FALSE,
            .shaderUniformBufferArrayNonUniformIndexing = VK_FALSE,
            .shaderSampledImageArrayNonUniformIndexing = VK_TRUE,
            .shaderStorageBufferArrayNonUniformIndexing = VK_FALSE,
            .shaderStorageImageArrayNonUniformIndexing = VK_TRUE,
            .shaderInputAttachmentArrayNonUniformIndexing = VK_TRUE,
            .shaderUniformTexelBufferArrayNonUniformIndexing = VK_FALSE,
            .shaderStorageTexelBufferArrayNonUniformIndexing = VK_FALSE,
            .descriptorBindingUniformBufferUpdateAfterBind = VK_TRUE,
            .descriptorBindingSampledImageUpdateAfterBind = VK_TRUE,
            .descriptorBindingStorageImageUpdateAfterBind = VK_TRUE,
            .descriptorBindingStorageBufferUpdateAfterBind = VK_TRUE,
            .descriptorBindingUniformTexelBufferUpdateAfterBind = VK_TRUE,
            .descriptorBindingStorageTexelBufferUpdateAfterBind = VK_TRUE,
            .descriptorBindingUpdateUnusedWhilePending = VK_TRUE,
            .descriptorBindingPartiallyBound = VK_TRUE,
            .descriptorBindingVariableDescriptorCount = VK_TRUE,
            .runtimeDescriptorArray = VK_TRUE,
            .samplerFilterMinmax = VK_FALSE,
            // FIXME: Check android support
            .scalarBlockLayout = supported12.scalarBlockLayout, // shaders compiled with D3D buffer layouts need it
            .imagelessFramebuffer = VK_FALSE,
            .uniformBufferStandardLayout = VK_FALSE,
            .shaderSubgroupExtendedTypes = VK_FALSE,
            .separateDepthStencilLayouts = VK_FALSE,
            .hostQueryReset = VK_FALSE,
            .timelineSemaphore = VK_TRUE,
            .bufferDeviceAddress = VK_TRUE,
            .bufferDeviceAddressCaptureReplay = RHI_DEBUG ? VK_TRUE : VK_FALSE,
            .bufferDeviceAddressMultiDevice = VK_FALSE,
            .vulkanMemoryModel = VK_FALSE,
            .vulkanMemoryModelDeviceScope = VK_FALSE,
            .vulkanMemoryModelAvailabilityVisibilityChains = VK_FALSE,
            .shaderOutputViewportIndex = VK_FALSE,
            .shaderOutputLayer = VK_FALSE,
            .subgroupBroadcastDynamicId = VK_FALSE,
        };
        VkPhysicalDeviceVulkan11Features features11{
            .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_1_FEATURES,
            .pNext = &features12,
            .storageBuffer16BitAccess = VK_FALSE,
            .uniformAndStorageBuffer16BitAccess = VK_FALSE,
            .storagePushConstant16 = VK_TRUE,
            .storageInputOutput16 = VK_FALSE,
            .multiview = VK_FALSE,
            .multiviewGeometryShader = VK_FALSE,
            .multiviewTessellationShader = VK_FALSE,
            .variablePointersStorageBuffer = VK_FALSE,
            .variablePointers = VK_FALSE,
            .protectedMemory = VK_FALSE,
            .samplerYcbcrConversion = VK_FALSE,
            .shaderDrawParameters = VK_TRUE,
        };
        VkPhysicalDeviceFeatures2 features{
            .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2,
            .pNext = &features11,
            .features = {
                .robustBufferAccess = enableRobustness ? VK_TRUE : VK_FALSE,
                .fullDrawIndexUint32 = VK_FALSE,
                .imageCubeArray = VK_TRUE,
                .independentBlend = VK_TRUE,
                .geometryShader = VK_FALSE,
                .tessellationShader = VK_FALSE,
                .sampleRateShading = VK_FALSE,
                .dualSrcBlend = VK_FALSE,
                .logicOp = VK_FALSE,
                .multiDrawIndirect = VK_TRUE,
                .drawIndirectFirstInstance = VK_TRUE,
                .depthClamp = VK_FALSE,
                .depthBiasClamp = VK_FALSE,
                .fillModeNonSolid = VK_FALSE,
                .depthBounds = VK_FALSE,
                .wideLines = VK_FALSE,
                .largePoints = VK_FALSE,
                .alphaToOne = VK_FALSE,
                .multiViewport = VK_FALSE,
                .samplerAnisotropy = VK_TRUE,
                .textureCompressionETC2 = VK_FALSE,
                .textureCompressionASTC_LDR = VK_FALSE,
                .textureCompressionBC = VK_FALSE,
                .occlusionQueryPrecise = VK_FALSE,
                .pipelineStatisticsQuery = VK_TRUE,
                .vertexPipelineStoresAndAtomics = VK_FALSE,
                .fragmentStoresAndAtomics = VK_FALSE,
                .shaderTessellationAndGeometryPointSize = VK_FALSE,
                .shaderImageGatherExtended = VK_FALSE,
                .shaderStorageImageExtendedFormats = VK_FALSE,
                .shaderStorageImageMultisample = VK_FALSE,
                .shaderStorageImageReadWithoutFormat = VK_FALSE,
                .shaderStorageImageWriteWithoutFormat = VK_FALSE,
                .shaderUniformBufferArrayDynamicIndexing = VK_FALSE,
                .shaderSampledImageArrayDynamicIndexing = VK_FALSE,
                .shaderStorageBufferArrayDynamicIndexing = VK_FALSE,
                .shaderStorageImageArrayDynamicIndexing = VK_FALSE,
                .shaderClipDistance = VK_FALSE,
                .shaderCullDistance = VK_FALSE,
                .shaderFloat64 = VK_FALSE,
                .shaderInt64 = VK_FALSE,
                .shaderInt16 = VK_TRUE,
                .shaderResourceResidency = VK_FALSE,
                .shaderResourceMinLod = VK_FALSE,
                .sparseBinding = VK_FALSE,
                .sparseResidencyBuffer = VK_FALSE,
                .sparseResidencyImage2D = VK_FALSE,
                .sparseResidencyImage3D = VK_FALSE,
                .sparseResidency2Samples = VK_FALSE,
                .sparseResidency4Samples = VK_FALSE,
                .sparseResidency8Samples = VK_FALSE,
                .sparseResidency16Samples = VK_FALSE,
                .sparseResidencyAliased = VK_FALSE,
                .variableMultisampleRate = VK_FALSE,
                .inheritedQueries = VK_FALSE,
            },
        };

        // Request only what the device supports. Feature structs are sType, pNext, then VkBool32s, so they mask member-wise.
        auto keepSupported = [](const char* name, auto& requested, const auto& supported)
        {
            static_assert(sizeof(requested) == sizeof(supported));
            constexpr size_t header = sizeof(VkBaseOutStructure);
            auto*            want   = reinterpret_cast<VkBool32*>(reinterpret_cast<uint8_t*>(&requested) + header);
            auto*            have   = reinterpret_cast<const VkBool32*>(reinterpret_cast<const uint8_t*>(&supported) + header);
            uint32_t         unsupportedCount = 0;
            for (size_t i = 0; i < (sizeof(requested) - header) / sizeof(VkBool32); ++i)
            {
                unsupportedCount += want[i] && !have[i];
                want[i] = want[i] && have[i];
            }
            if (unsupportedCount)
                TL::LogWarn("RHI: {} requested {} feature(s) the device doesn't support; they stay disabled", name, unsupportedCount);
        };
        keepSupported("VkPhysicalDeviceFeatures", features, supported);
        keepSupported("VkPhysicalDeviceVulkan11Features", features11, supported11);
        keepSupported("VkPhysicalDeviceVulkan12Features", features12, supported12);
        keepSupported("VkPhysicalDeviceVulkan13Features", features13, supported13);
        if (enableDeviceGeneratedCommands)
            keepSupported("VkPhysicalDeviceDeviceGeneratedCommandsFeaturesEXT", deviceGeneratedCommandsFeatures, supportedDeviceGeneratedCommands);
        if (enableMeshShaders)
            keepSupported("VkPhysicalDeviceMeshShaderFeaturesEXT", meshShaderFeatures, supportedMeshShader);
        if (enableRayTracing)
        {
            keepSupported("VkPhysicalDeviceRayTracingPipelineFeaturesKHR", rayTracingPipelineFeatures, supportedRayTracingPipeline);
            keepSupported("VkPhysicalDeviceAccelerationStructureFeaturesKHR", accelerationStructureFeatures, supportedAccelerationStructure);
            keepSupported("VkPhysicalDeviceRayQueryFeaturesKHR", rayQueryFeatures, supportedRayQuery);
            keepSupported("VkPhysicalDeviceRayTracingPositionFetchFeaturesKHR", rayTracingPositionFetchFeaturesKHR, supportedRayTracingPositionFetch);
        }
        if (enableRobustness)
        {
            keepSupported("VkPhysicalDeviceRobustness2FeaturesEXT", robustness2Features, supportedRobustness2);
            keepSupported("VkPhysicalDevicePipelineRobustnessFeaturesEXT", pipelineRobustnessFeatures, supportedPipelineRobustness);
        }

        VkDeviceCreateInfo deviceCI{
            .sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO,
            .pNext = &features,
            .flags = 0,
            .queueCreateInfoCount = (uint32_t)queueCreateInfos.size(),
            .pQueueCreateInfos = queueCreateInfos.data(),
            .enabledLayerCount = (uint32_t)requiredDeviceLayers.size(),
            .ppEnabledLayerNames = requiredDeviceLayers.empty() ? nullptr : requiredDeviceLayers.data(),
            .enabledExtensionCount = (uint32_t)requiredDeviceExtensions.size(),
            .ppEnabledExtensionNames = requiredDeviceExtensions.empty() ? nullptr : requiredDeviceExtensions.data(),
            .pEnabledFeatures = nullptr,
        };

        {
            ZoneScopedN("vkCreateDevice");
            VK_CHECK(vkCreateDevice(device->m_physicalDevice, &deviceCI, nullptr, &device->m_device));
        }

        {
            ZoneScopedN("volkLoadDevice");
            volkLoadDevice(device->m_device);
        }

        VmaVulkanFunctions vulkanFunctions{
            .vkGetInstanceProcAddr = vkGetInstanceProcAddr,
            .vkGetDeviceProcAddr = vkGetDeviceProcAddr,
            .vkGetPhysicalDeviceProperties = vkGetPhysicalDeviceProperties,
            .vkGetPhysicalDeviceMemoryProperties = vkGetPhysicalDeviceMemoryProperties,
            .vkAllocateMemory = vkAllocateMemory,
            .vkFreeMemory = vkFreeMemory,
            .vkMapMemory = vkMapMemory,
            .vkUnmapMemory = vkUnmapMemory,
            .vkFlushMappedMemoryRanges = vkFlushMappedMemoryRanges,
            .vkInvalidateMappedMemoryRanges = vkInvalidateMappedMemoryRanges,
            .vkBindBufferMemory = vkBindBufferMemory,
            .vkBindImageMemory = vkBindImageMemory,
            .vkGetBufferMemoryRequirements = vkGetBufferMemoryRequirements,
            .vkGetImageMemoryRequirements = vkGetImageMemoryRequirements,
            .vkCreateBuffer = vkCreateBuffer,
            .vkDestroyBuffer = vkDestroyBuffer,
            .vkCreateImage = vkCreateImage,
            .vkDestroyImage = vkDestroyImage,
            .vkCmdCopyBuffer = vkCmdCopyBuffer,
#if VMA_DEDICATED_ALLOCATION || VMA_VULKAN_VERSION >= 1001000
            .vkGetBufferMemoryRequirements2KHR = vkGetBufferMemoryRequirements2KHR,
            .vkGetImageMemoryRequirements2KHR = vkGetImageMemoryRequirements2KHR,
#endif
#if VMA_BIND_MEMORY2 || VMA_VULKAN_VERSION >= 1001000
            .vkBindBufferMemory2KHR = vkBindBufferMemory2KHR,
            .vkBindImageMemory2KHR = vkBindImageMemory2KHR,
#endif
#if VMA_MEMORY_BUDGET || VMA_VULKAN_VERSION >= 1001000
            .vkGetPhysicalDeviceMemoryProperties2KHR = vkGetPhysicalDeviceMemoryProperties2KHR,
#endif
#if VMA_KHR_MAINTENANCE4 || VMA_VULKAN_VERSION >= 1003000
            .vkGetDeviceBufferMemoryRequirements = vkGetDeviceBufferMemoryRequirements,
            .vkGetDeviceImageMemoryRequirements = vkGetDeviceImageMemoryRequirements,
#endif
#if VMA_EXTERNAL_MEMORY_WIN32
            .vkGetMemoryWin32HandleKHR = vkGetMemoryWin32HandleKHR,
#endif
        };

        VmaAllocatorCreateInfo vmaCI{
            .flags = VMA_ALLOCATOR_CREATE_BUFFER_DEVICE_ADDRESS_BIT,
            .physicalDevice = device->m_physicalDevice,
            .device = device->m_device,
            .pVulkanFunctions = &vulkanFunctions,
            .instance = device->m_instance,
            .vulkanApiVersion = VK_API_VERSION_1_3,
        };
        {
            ZoneScopedN("vmaCreateAllocator");
            VK_CHECK(vmaCreateAllocator(&vmaCI, &device->m_deviceAllocator));
        }

        // The optional groups' properties stay zero when the group is off.
        VkPhysicalDeviceRayTracingPipelinePropertiesKHR rayTracingPipelineProperties = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_RAY_TRACING_PIPELINE_PROPERTIES_KHR, .pNext = nullptr};
        VkPhysicalDeviceAccelerationStructurePropertiesKHR accelerationStructureProperties = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ACCELERATION_STRUCTURE_PROPERTIES_KHR, .pNext = nullptr};
        VkPhysicalDeviceMeshShaderPropertiesEXT meshShadersFeatures = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MESH_SHADER_PROPERTIES_EXT, .pNext = nullptr};
        VkPhysicalDevicePushDescriptorProperties pushDescriptorProperties = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PUSH_DESCRIPTOR_PROPERTIES_KHR, .pNext = nullptr};
        VkPhysicalDeviceVulkan13Properties deviceProperties13 = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_PROPERTIES, .pNext = nullptr};
        VkPhysicalDeviceVulkan12Properties deviceProperties12 = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_PROPERTIES, .pNext = &deviceProperties13};
        VkPhysicalDeviceVulkan11Properties deviceProperties11 = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_1_PROPERTIES, .pNext = &deviceProperties12};
        VkPhysicalDeviceProperties2 deviceProperties = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2, .pNext = &deviceProperties11};
        {
            void** tail = &deviceProperties13.pNext;
            if (enablePushDescriptors)
                appendToChain(tail, pushDescriptorProperties);
            if (enableMeshShaders)
                appendToChain(tail, meshShadersFeatures);
            if (enableRayTracing)
            {
                appendToChain(tail, accelerationStructureProperties);
                appendToChain(tail, rayTracingPipelineProperties);
            }
            vkGetPhysicalDeviceProperties2(device->m_physicalDevice, &deviceProperties);
        }

        // Fill DeviceLimits
        device->m_limits.minUniformBufferOffsetAlignment = uint32_t(deviceProperties.properties.limits.minUniformBufferOffsetAlignment);
        device->m_limits.minStorageBufferOffsetAlignment = uint32_t(deviceProperties.properties.limits.minStorageBufferOffsetAlignment);
        device->m_limits.minAccelerationStructureScratchOffsetAlignment = accelerationStructureProperties.minAccelerationStructureScratchOffsetAlignment;
        device->m_limits.maxMeshWorkGroupInvocations = meshShadersFeatures.maxMeshWorkGroupInvocations;
        device->m_limits.maxMeshWorkGroupSize[0] = meshShadersFeatures.maxMeshWorkGroupSize[0];
        device->m_limits.maxMeshWorkGroupSize[1] = meshShadersFeatures.maxMeshWorkGroupSize[1];
        device->m_limits.maxMeshWorkGroupSize[2] = meshShadersFeatures.maxMeshWorkGroupSize[2];
        device->m_limits.rayTracingShaderGroupHandleSize = rayTracingPipelineProperties.shaderGroupHandleSize;
        device->m_limits.rayTracingShaderGroupHandleAlignment = rayTracingPipelineProperties.shaderGroupHandleAlignment;
        device->m_limits.rayTracingShaderGroupBaseAlignment = rayTracingPipelineProperties.shaderGroupBaseAlignment;
        device->m_limits.timestampPeriodNs = deviceProperties.properties.limits.timestampPeriod;
        device->m_limits.timestampValidBits = queueFamilyProperties[graphicsQueueFamilyIndex].timestampValidBits;

        device->m_features.hasTimestampQueries = queueFamilyProperties[graphicsQueueFamilyIndex].timestampValidBits != 0 && deviceProperties.properties.limits.timestampPeriod > 0.0f;
        device->m_features.hasPipelineStatisticsQueries = features.features.pipelineStatisticsQuery == VK_TRUE;
        device->m_features.hasMeshShaderPipelineStatistics = device->m_features.hasPipelineStatisticsQueries && enableMeshShaders && meshShaderFeatures.meshShaderQueries == VK_TRUE;
        device->m_features.hasRaytracing = enableRayTracing;
        device->m_features.hasMeshShaders = enableMeshShaders;
        device->m_features.hasPushBindGroups = enablePushDescriptors;
        device->m_features.hasStorageImages = true;
        device->m_features.hasBindless = enableBindless;
        TL::LogInfo(
            "RHI: {}: ray tracing {}, mesh shaders {}, push bind groups {}, bindless {}",
            static_cast<const char*>(deviceProperties.properties.deviceName), // as char[256], std::format prints the trailing NULs
            enableRayTracing,
            enableMeshShaders,
            enablePushDescriptors,
            enableBindless);
        _queueInit(device, &device->m_queue[(uint32_t)QueueType::Graphics], "Graphics", graphicsQueueFamilyIndex, 0, queueFamilyProperties[graphicsQueueFamilyIndex].queueFlags, queueFamilyProperties[graphicsQueueFamilyIndex].timestampValidBits);

        if (computeQueueFamilyIndex != UINT32_MAX)
        {
            _queueInit(device, &device->m_queue[(uint32_t)QueueType::Compute], "Compute", computeQueueFamilyIndex, 0, queueFamilyProperties[computeQueueFamilyIndex].queueFlags, queueFamilyProperties[computeQueueFamilyIndex].timestampValidBits);
        }

        if (transferQueueFamilyIndex != UINT32_MAX)
        {
            _queueInit(device, &device->m_queue[(uint32_t)QueueType::Transfer], "Transfer", transferQueueFamilyIndex, 0, queueFamilyProperties[transferQueueFamilyIndex].queueFlags, queueFamilyProperties[transferQueueFamilyIndex].timestampValidBits);
        }

        {
            ZoneScopedN("vkCreateDescriptorPool");

            /// @todo: (don't do self)
            VkDescriptorPoolSize poolSizes[] = {
                {VK_DESCRIPTOR_TYPE_SAMPLER, 2048 * 10},
                {VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, 2048 * 10},
                {VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, 2048 * 10},
                {VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 2048 * 10},
                {VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 2048 * 10},
                {VK_DESCRIPTOR_TYPE_UNIFORM_TEXEL_BUFFER, 2048 * 10},
                {VK_DESCRIPTOR_TYPE_STORAGE_TEXEL_BUFFER, 2048 * 10},
                {VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC, 2048 * 10},
                {VK_DESCRIPTOR_TYPE_STORAGE_BUFFER_DYNAMIC, 2048 * 10},
                {VK_DESCRIPTOR_TYPE_INPUT_ATTACHMENT, 2048 * 10},
                {VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR, 2048 * 10}, // last: dropped without ray tracing
            };
            VkDescriptorPoolCreateInfo poolCI{
                .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO,
                .pNext = nullptr,
                .flags = VK_DESCRIPTOR_POOL_CREATE_FREE_DESCRIPTOR_SET_BIT | (enableBindless ? VK_DESCRIPTOR_POOL_CREATE_UPDATE_AFTER_BIND_BIT : 0u),
                // Some drivers (Samsung Xclipse) allocate and clear memory for every set up front: 4M sets took ~4 GB.
                .maxSets = 16 * 1024,
                .poolSizeCount = uint32_t(std::size(poolSizes)) - (enableRayTracing ? 0u : 1u),
                .pPoolSizes = poolSizes,
            };
            VK_CHECK(vkCreateDescriptorPool(device->m_device, &poolCI, nullptr, &device->m_descriptorPool));
        }
        return device;
    }

    inline static void destroyDevice(Device* _device)
    {
        auto device = (IDevice*)_device;
        ZoneScoped;
        // Presents aren't tracked by the submission timeline, so the queue must drain before the flush.
        vkDeviceWaitIdle(device->m_device);
        device->m_destroyQueue._flush(device, UINT64_MAX);
        TL_ASSERT(device->m_destroyQueue.m_entries.empty());
        vkDestroyDescriptorPool(device->m_device, device->m_descriptorPool, nullptr);

        _queueShutdown(&device->m_queue[(int)QueueType::Transfer]);
        _queueShutdown(&device->m_queue[(int)QueueType::Compute]);
        _queueShutdown(&device->m_queue[(int)QueueType::Graphics]);

        {
            ZoneScopedN("vmaDestroyAllocator");
            vmaDestroyAllocator(device->m_deviceAllocator);
        }
        {
            ZoneScopedN("vkDestroyDevice");
            vkDestroyDevice(device->m_device, nullptr);
        }
        if (device->m_debugUtilsMessenger != VK_NULL_HANDLE)
        {
            vkDestroyDebugUtilsMessengerEXT(device->m_instance, device->m_debugUtilsMessenger, nullptr);
        }
        {
            ZoneScopedN("vkDestroyInstance");
            vkDestroyInstance(device->m_instance, nullptr);
        }
        TL::destructFrom(TL::Context::getDefaultAllocator(), device);
    }

    void IDevice::_setDebugName(VkObjectType type, uint64_t handle, TL::StringView name) const
    {
        if (handle == 0 /* VK_NULL_HANDLE */) return;

        if (auto fn = vkSetDebugUtilsObjectNameEXT; fn && !name.empty())
        {
            // pObjectName must be null-terminated, which a StringView does not guarantee.
            char nameBuffer[256];
            const size_t length = std::min(name.size(), sizeof(nameBuffer) - 1);
            memcpy(nameBuffer, name.data(), length);
            nameBuffer[length] = '\0';

            VkDebugUtilsObjectNameInfoEXT nameInfo{
                .sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_OBJECT_NAME_INFO_EXT,
                .pNext = nullptr,
                .objectType = type,
                .objectHandle = handle,
                .pObjectName = nameBuffer,
            };
            fn(m_device, &nameInfo);
        }
    }

    ////////////////////////////////////////////////////////////////////////////////////////////////////////////
    // Resources
    ////////////////////////////////////////////////////////////////////////////////////////////////////////////

    inline static Format _convertFormat(VkFormat format)
    {
        switch (format)
        {
        case VK_FORMAT_UNDEFINED: return Format::Unknown;
        case VK_FORMAT_R8_UINT: return Format::R8_UINT;
        case VK_FORMAT_R8_SINT: return Format::R8_SINT;
        case VK_FORMAT_R8_UNORM: return Format::R8_UNORM;
        case VK_FORMAT_R8_SNORM: return Format::R8_SNORM;
        case VK_FORMAT_R8G8_UINT: return Format::RG8_UINT;
        case VK_FORMAT_R8G8_SINT: return Format::RG8_SINT;
        case VK_FORMAT_R8G8_UNORM: return Format::RG8_UNORM;
        case VK_FORMAT_R8G8_SNORM: return Format::RG8_SNORM;
        case VK_FORMAT_R16_UINT: return Format::R16_UINT;
        case VK_FORMAT_R16_SINT: return Format::R16_SINT;
        case VK_FORMAT_R16_UNORM: return Format::R16_UNORM;
        case VK_FORMAT_R16_SNORM: return Format::R16_SNORM;
        case VK_FORMAT_R16_SFLOAT: return Format::R16_FLOAT;
        case VK_FORMAT_B4G4R4A4_UNORM_PACK16: return Format::BGRA4_UNORM;
        case VK_FORMAT_B5G6R5_UNORM_PACK16: return Format::B5G6R5_UNORM;
        case VK_FORMAT_B5G5R5A1_UNORM_PACK16: return Format::B5G5R5A1_UNORM;
        case VK_FORMAT_R8G8B8A8_UINT: return Format::RGBA8_UINT;
        case VK_FORMAT_R8G8B8A8_SINT: return Format::RGBA8_SINT;
        case VK_FORMAT_R8G8B8A8_UNORM: return Format::RGBA8_UNORM;
        case VK_FORMAT_R8G8B8A8_SNORM: return Format::RGBA8_SNORM;
        case VK_FORMAT_B8G8R8A8_UNORM: return Format::BGRA8_UNORM;
        case VK_FORMAT_R8G8B8A8_SRGB: return Format::SRGBA8_UNORM;
        case VK_FORMAT_B8G8R8A8_SRGB: return Format::SBGRA8_UNORM;
        case VK_FORMAT_A2B10G10R10_UNORM_PACK32: return Format::R10G10B10A2_UNORM;
        case VK_FORMAT_B10G11R11_UFLOAT_PACK32: return Format::R11G11B10_FLOAT;
        case VK_FORMAT_R16G16_UINT: return Format::RG16_UINT;
        case VK_FORMAT_R16G16_SINT: return Format::RG16_SINT;
        case VK_FORMAT_R16G16_UNORM: return Format::RG16_UNORM;
        case VK_FORMAT_R16G16_SNORM: return Format::RG16_SNORM;
        case VK_FORMAT_R16G16_SFLOAT: return Format::RG16_FLOAT;
        case VK_FORMAT_R32_UINT: return Format::R32_UINT;
        case VK_FORMAT_R32_SINT: return Format::R32_SINT;
        case VK_FORMAT_R32_SFLOAT: return Format::R32_FLOAT;
        case VK_FORMAT_R16G16B16A16_UINT: return Format::RGBA16_UINT;
        case VK_FORMAT_R16G16B16A16_SINT: return Format::RGBA16_SINT;
        case VK_FORMAT_R16G16B16A16_SFLOAT: return Format::RGBA16_FLOAT;
        case VK_FORMAT_R16G16B16A16_UNORM: return Format::RGBA16_UNORM;
        case VK_FORMAT_R16G16B16A16_SNORM: return Format::RGBA16_SNORM;
        case VK_FORMAT_R32G32_UINT: return Format::RG32_UINT;
        case VK_FORMAT_R32G32_SINT: return Format::RG32_SINT;
        case VK_FORMAT_R32G32_SFLOAT: return Format::RG32_FLOAT;
        case VK_FORMAT_R32G32B32_UINT: return Format::RGB32_UINT;
        case VK_FORMAT_R32G32B32_SINT: return Format::RGB32_SINT;
        case VK_FORMAT_R32G32B32_SFLOAT: return Format::RGB32_FLOAT;
        case VK_FORMAT_R32G32B32A32_UINT: return Format::RGBA32_UINT;
        case VK_FORMAT_R32G32B32A32_SINT: return Format::RGBA32_SINT;
        case VK_FORMAT_R32G32B32A32_SFLOAT: return Format::RGBA32_FLOAT;
        case VK_FORMAT_D16_UNORM: return Format::D16;
        case VK_FORMAT_D24_UNORM_S8_UINT: return Format::D24S8;
        case VK_FORMAT_D32_SFLOAT: return Format::D32;
        case VK_FORMAT_D32_SFLOAT_S8_UINT: return Format::D32S8;
        case VK_FORMAT_BC1_RGBA_UNORM_BLOCK: return Format::BC1_UNORM;
        case VK_FORMAT_BC1_RGBA_SRGB_BLOCK: return Format::BC1_UNORM_SRGB;
        case VK_FORMAT_BC2_UNORM_BLOCK: return Format::BC2_UNORM;
        case VK_FORMAT_BC2_SRGB_BLOCK: return Format::BC2_UNORM_SRGB;
        case VK_FORMAT_BC3_UNORM_BLOCK: return Format::BC3_UNORM;
        case VK_FORMAT_BC3_SRGB_BLOCK: return Format::BC3_UNORM_SRGB;
        case VK_FORMAT_BC4_UNORM_BLOCK: return Format::BC4_UNORM;
        case VK_FORMAT_BC4_SNORM_BLOCK: return Format::BC4_SNORM;
        case VK_FORMAT_BC5_UNORM_BLOCK: return Format::BC5_UNORM;
        case VK_FORMAT_BC5_SNORM_BLOCK: return Format::BC5_SNORM;
        case VK_FORMAT_BC6H_UFLOAT_BLOCK: return Format::BC6H_UFLOAT;
        case VK_FORMAT_BC6H_SFLOAT_BLOCK: return Format::BC6H_SFLOAT;
        case VK_FORMAT_BC7_UNORM_BLOCK: return Format::BC7_UNORM;
        case VK_FORMAT_BC7_SRGB_BLOCK: return Format::BC7_UNORM_SRGB;
        default: TL_UNREACHABLE(); return Format::Unknown;
        }
    }

    inline static VkSampleCountFlagBits _convertSampleCount(SampleCount sampleCount)
    {
        switch (sampleCount)
        {
        case SampleCount::None: return VK_SAMPLE_COUNT_1_BIT;
        case SampleCount::Samples1: return VK_SAMPLE_COUNT_1_BIT;
        case SampleCount::Samples2: return VK_SAMPLE_COUNT_2_BIT;
        case SampleCount::Samples4: return VK_SAMPLE_COUNT_4_BIT;
        case SampleCount::Samples8: return VK_SAMPLE_COUNT_8_BIT;
        case SampleCount::Samples16: return VK_SAMPLE_COUNT_16_BIT;
        case SampleCount::Samples32: return VK_SAMPLE_COUNT_32_BIT;
        case SampleCount::Samples64: return VK_SAMPLE_COUNT_64_BIT;
        default: TL_UNREACHABLE(); return VK_SAMPLE_COUNT_FLAG_BITS_MAX_ENUM;
        }
    }

    inline static VkBuildAccelerationStructureFlagsKHR
    _convertBuildFlags(TL::Flags<AccelerationStructureFlags> flags)
    {
        // TODO: PREFER_FAST_TRACE is always requested, is that nessecerry?
        VkBuildAccelerationStructureFlagsKHR result = VK_BUILD_ACCELERATION_STRUCTURE_PREFER_FAST_TRACE_BIT_KHR;
        if (flags & AccelerationStructureFlags::AllowUpdate) result |= VK_BUILD_ACCELERATION_STRUCTURE_ALLOW_UPDATE_BIT_KHR;
        if (flags & AccelerationStructureFlags::AllowCompaction) result |= VK_BUILD_ACCELERATION_STRUCTURE_ALLOW_COMPACTION_BIT_KHR;
        return result;
    }

    inline static VkQueryType _convertQueryType(QueryType queryType)
    {
        switch (queryType)
        {
        case QueryType::Occlusion: return VK_QUERY_TYPE_OCCLUSION;
        case QueryType::Timestamp: return VK_QUERY_TYPE_TIMESTAMP;
        case QueryType::AccelerationStructureSize: return VK_QUERY_TYPE_ACCELERATION_STRUCTURE_SIZE_KHR;
        case QueryType::AccelerationStructureCompactedSize: return VK_QUERY_TYPE_ACCELERATION_STRUCTURE_COMPACTED_SIZE_KHR;
        case QueryType::PipelineStatistics: return VK_QUERY_TYPE_PIPELINE_STATISTICS;
        case QueryType::MicromapSize: return VK_QUERY_TYPE_MICROMAP_SERIALIZATION_SIZE_EXT;
        }
        TL_UNREACHABLE();
        return VK_QUERY_TYPE_MAX_ENUM;
    }

    inline static VkBufferUsageFlags _convertBufferUsageFlags(TL::Flags<BufferUsage> bufferUsageFlags)
    {
        VkBufferUsageFlags result = 0;
        if (bufferUsageFlags & BufferUsage::Storage) result |= VK_BUFFER_USAGE_STORAGE_BUFFER_BIT;
        if (bufferUsageFlags & BufferUsage::Uniform) result |= VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT;
        if (bufferUsageFlags & BufferUsage::Vertex) result |= VK_BUFFER_USAGE_VERTEX_BUFFER_BIT;
        if (bufferUsageFlags & BufferUsage::Index) result |= VK_BUFFER_USAGE_INDEX_BUFFER_BIT;
        if (bufferUsageFlags & BufferUsage::CopySrc) result |= VK_BUFFER_USAGE_TRANSFER_SRC_BIT;
        if (bufferUsageFlags & BufferUsage::CopyDst) result |= VK_BUFFER_USAGE_TRANSFER_DST_BIT;
        if (bufferUsageFlags & BufferUsage::Indirect) result |= VK_BUFFER_USAGE_INDIRECT_BUFFER_BIT;
        if (bufferUsageFlags & BufferUsage::DeviceBufferAddress) result |= VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT;
        if (bufferUsageFlags & BufferUsage::AccelerationStructureInput) result |= VK_BUFFER_USAGE_ACCELERATION_STRUCTURE_BUILD_INPUT_READ_ONLY_BIT_KHR | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT;
        if (bufferUsageFlags & BufferUsage::AccelerationStructureBuildScratch) result |= VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT | VK_BUFFER_USAGE_STORAGE_BUFFER_BIT;
        if (bufferUsageFlags & BufferUsage::RayTracingShaderBindingTable) result |= VK_BUFFER_USAGE_SHADER_BINDING_TABLE_BIT_KHR | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT;
        return result;
    }

    inline static VkImageUsageFlags _convertImageUsageFlags(TL::Flags<ImageUsage> imageUsageFlags)
    {
        VkImageUsageFlags result = 0;
        if (imageUsageFlags & ImageUsage::ShaderResource) result |= VK_IMAGE_USAGE_SAMPLED_BIT;
        if (imageUsageFlags & ImageUsage::StorageResource) result |= VK_IMAGE_USAGE_STORAGE_BIT;
        if (imageUsageFlags & ImageUsage::Color) result |= VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
        if (imageUsageFlags & ImageUsage::Depth) result |= VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT;
        if (imageUsageFlags & ImageUsage::Stencil) result |= VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT;
        if (imageUsageFlags & ImageUsage::CopySrc) result |= VK_IMAGE_USAGE_TRANSFER_SRC_BIT;
        if (imageUsageFlags & ImageUsage::CopyDst) result |= VK_IMAGE_USAGE_TRANSFER_DST_BIT;
        return result;
    }

    inline static VkImageType _convertImageType(ImageType imageType)
    {
        switch (imageType)
        {
        case ImageType::None: return VK_IMAGE_TYPE_MAX_ENUM;
        case ImageType::Image1D: return VK_IMAGE_TYPE_1D;
        case ImageType::Image2D: return VK_IMAGE_TYPE_2D;
        case ImageType::Image3D: return VK_IMAGE_TYPE_3D;
        }
        TL_UNREACHABLE();
        return VK_IMAGE_TYPE_MAX_ENUM;
    }

    inline static VkImageViewType _convertImageViewType(ImageViewType imageType)
    {
        switch (imageType)
        {
        case ImageViewType::View1D: return VK_IMAGE_VIEW_TYPE_1D;
        case ImageViewType::View1DArray: return VK_IMAGE_VIEW_TYPE_1D_ARRAY;
        case ImageViewType::View2D: return VK_IMAGE_VIEW_TYPE_2D;
        case ImageViewType::View2DArray: return VK_IMAGE_VIEW_TYPE_2D_ARRAY;
        case ImageViewType::View3D: return VK_IMAGE_VIEW_TYPE_3D;
        case ImageViewType::CubeMap: return VK_IMAGE_VIEW_TYPE_CUBE;
        case ImageViewType::CubeMapArray: return VK_IMAGE_VIEW_TYPE_CUBE_ARRAY;
        case ImageViewType::None: return VK_IMAGE_VIEW_TYPE_MAX_ENUM;
        }
        TL_UNREACHABLE();
        return VK_IMAGE_VIEW_TYPE_MAX_ENUM;
    }

    inline static VkImageAspectFlags _convertImageAspect(TL::Flags<ImageAspect> imageAspect, Format format)
    {
        FormatInfo formatInfo = getFormatInfo(format);
        VkImageAspectFlags outFlags = 0;
        if (formatInfo.hasDepth || formatInfo.hasStencil)
        {
            if (imageAspect & ImageAspect::Depth) outFlags |= VK_IMAGE_ASPECT_DEPTH_BIT;
            if (imageAspect & ImageAspect::Stencil) outFlags |= VK_IMAGE_ASPECT_STENCIL_BIT;
        }
        else
        {
            if (imageAspect & ImageAspect::Color) outFlags |= VK_IMAGE_ASPECT_COLOR_BIT;
        }

        TL_ASSERT(outFlags != 0);
        return outFlags;
    }

    inline static VkComponentSwizzle _convertComponentSwizzle(ComponentSwizzle componentSwizzle)
    {
        switch (componentSwizzle)
        {
        case ComponentSwizzle::Identity: return VK_COMPONENT_SWIZZLE_IDENTITY;
        case ComponentSwizzle::Zero: return VK_COMPONENT_SWIZZLE_ZERO;
        case ComponentSwizzle::One: return VK_COMPONENT_SWIZZLE_ONE;
        case ComponentSwizzle::R: return VK_COMPONENT_SWIZZLE_R;
        case ComponentSwizzle::G: return VK_COMPONENT_SWIZZLE_G;
        case ComponentSwizzle::B: return VK_COMPONENT_SWIZZLE_B;
        case ComponentSwizzle::A: return VK_COMPONENT_SWIZZLE_A;
        }
        TL_UNREACHABLE();
        return VK_COMPONENT_SWIZZLE_IDENTITY;
    }

    inline static VkImageSubresourceRange _convertSubresourceRange(const ImageSubresourceRange& subresource, Format format)
    {
        return VkImageSubresourceRange{
            .aspectMask = _convertImageAspect(subresource.imageAspects, format),
            .baseMipLevel = subresource.mipBase,
            .levelCount = subresource.mipLevelCount == AllMipLevels ? VK_REMAINING_MIP_LEVELS : subresource.mipLevelCount,
            .baseArrayLayer = subresource.arrayBase,
            .layerCount = subresource.arrayCount == AllLayers ? VK_REMAINING_ARRAY_LAYERS : subresource.arrayCount,
        };
    }

    inline static ImageViewType _getDefaultImageViewType(ImageType imageType, uint32_t layerCount)
    {
        switch (imageType)
        {
        case ImageType::Image1D: return layerCount == 1 ? ImageViewType::View1D : ImageViewType::View1DArray;
        case ImageType::Image2D: return layerCount == 1 ? ImageViewType::View2D : ImageViewType::View2DArray;
        case ImageType::Image3D: return ImageViewType::View3D;
        case ImageType::None: break;
        }
        TL_UNREACHABLE();
        return ImageViewType::None;
    }

    inline static VkComponentMapping _convertComponentMapping(ComponentMapping componentMapping)
    {
        VkComponentMapping mapping{
            .r = _convertComponentSwizzle(componentMapping.r),
            .g = _convertComponentSwizzle(componentMapping.g),
            .b = _convertComponentSwizzle(componentMapping.b),
            .a = _convertComponentSwizzle(componentMapping.a),
        };
        return mapping;
    }

    inline static VkFilter _convertFilter(SamplerFilter samplerFilter)
    {
        switch (samplerFilter)
        {
        case SamplerFilter::Point: return VK_FILTER_NEAREST;
        case SamplerFilter::Linear: return VK_FILTER_LINEAR;
        }
        TL_UNREACHABLE();
        return VK_FILTER_MAX_ENUM;
    }

    inline static VkSamplerAddressMode _convertSamplerAddressMode(SamplerAddressMode addressMode)
    {
        switch (addressMode)
        {
        case SamplerAddressMode::Repeat: return VK_SAMPLER_ADDRESS_MODE_REPEAT;
        case SamplerAddressMode::Clamp: return VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
        }
        TL_UNREACHABLE();
        return VK_SAMPLER_ADDRESS_MODE_MAX_ENUM;
    }

    inline static VkCompareOp _convertCompareOp(CompareOperator compareOperator)
    {
        switch (compareOperator)
        {
        case CompareOperator::Undefined: return VK_COMPARE_OP_NEVER;
        case CompareOperator::Never: return VK_COMPARE_OP_NEVER;
        case CompareOperator::Equal: return VK_COMPARE_OP_EQUAL;
        case CompareOperator::NotEqual: return VK_COMPARE_OP_NOT_EQUAL;
        case CompareOperator::Greater: return VK_COMPARE_OP_GREATER;
        case CompareOperator::GreaterOrEqual: return VK_COMPARE_OP_GREATER_OR_EQUAL;
        case CompareOperator::Less: return VK_COMPARE_OP_LESS;
        case CompareOperator::LessOrEqual: return VK_COMPARE_OP_LESS_OR_EQUAL;
        case CompareOperator::Always: return VK_COMPARE_OP_ALWAYS;
        }
        TL_UNREACHABLE();
        return VK_COMPARE_OP_MAX_ENUM;
    }

    inline static VkBool32 _convertBool(bool value)
    {
        return value ? VK_TRUE : VK_FALSE;
    }

    inline static VkShaderStageFlagBits _convertShaderStage(ShaderStage shaderStage)
    {
        switch (shaderStage)
        {
        case ShaderStage::None: break;
        case ShaderStage::Vertex: return VK_SHADER_STAGE_VERTEX_BIT;
        case ShaderStage::Pixel: return VK_SHADER_STAGE_FRAGMENT_BIT;
        case ShaderStage::Compute: return VK_SHADER_STAGE_COMPUTE_BIT;
        case ShaderStage::Hull: return VK_SHADER_STAGE_TESSELLATION_CONTROL_BIT;
        case ShaderStage::Domain: return VK_SHADER_STAGE_TESSELLATION_EVALUATION_BIT;
        case ShaderStage::RayGen: return VK_SHADER_STAGE_RAYGEN_BIT_KHR;
        case ShaderStage::RayIntersect: return VK_SHADER_STAGE_INTERSECTION_BIT_KHR;
        case ShaderStage::RayAnyHit: return VK_SHADER_STAGE_ANY_HIT_BIT_KHR;
        case ShaderStage::RayClosestHit: return VK_SHADER_STAGE_CLOSEST_HIT_BIT_KHR;
        case ShaderStage::RayMiss: return VK_SHADER_STAGE_MISS_BIT_KHR;
        case ShaderStage::RayCallable: return VK_SHADER_STAGE_CALLABLE_BIT_KHR;
        case ShaderStage::Mesh: return VK_SHADER_STAGE_MESH_BIT_EXT;
        case ShaderStage::Amplification: return VK_SHADER_STAGE_TASK_BIT_EXT;
        case ShaderStage::AllGraphics: return VK_SHADER_STAGE_ALL_GRAPHICS;
        case ShaderStage::AllStages: return VK_SHADER_STAGE_ALL;
        }
        TL_UNREACHABLE();
        return VK_SHADER_STAGE_FLAG_BITS_MAX_ENUM;
    }

    inline static VkShaderStageFlags _convertShaderStage(TL::Flags<ShaderStage> shaderStageFlags)
    {
        VkShaderStageFlags result = 0;
        if (shaderStageFlags & ShaderStage::Vertex) result |= VK_SHADER_STAGE_VERTEX_BIT;
        if (shaderStageFlags & ShaderStage::Pixel) result |= VK_SHADER_STAGE_FRAGMENT_BIT;
        if (shaderStageFlags & ShaderStage::Compute) result |= VK_SHADER_STAGE_COMPUTE_BIT;
        if (shaderStageFlags & ShaderStage::Hull) result |= VK_SHADER_STAGE_TESSELLATION_CONTROL_BIT;
        if (shaderStageFlags & ShaderStage::Domain) result |= VK_SHADER_STAGE_TESSELLATION_EVALUATION_BIT;
        if (shaderStageFlags & ShaderStage::RayGen) result |= VK_SHADER_STAGE_RAYGEN_BIT_KHR;
        if (shaderStageFlags & ShaderStage::RayIntersect) result |= VK_SHADER_STAGE_INTERSECTION_BIT_KHR;
        if (shaderStageFlags & ShaderStage::RayAnyHit) result |= VK_SHADER_STAGE_ANY_HIT_BIT_KHR;
        if (shaderStageFlags & ShaderStage::RayClosestHit) result |= VK_SHADER_STAGE_CLOSEST_HIT_BIT_KHR;
        if (shaderStageFlags & ShaderStage::RayMiss) result |= VK_SHADER_STAGE_MISS_BIT_KHR;
        if (shaderStageFlags & ShaderStage::RayCallable) result |= VK_SHADER_STAGE_CALLABLE_BIT_KHR;
        if (shaderStageFlags & ShaderStage::Mesh) result |= VK_SHADER_STAGE_MESH_BIT_EXT;
        if (shaderStageFlags & ShaderStage::Amplification) result |= VK_SHADER_STAGE_TASK_BIT_EXT;
        return result;
    }

    inline static VkVertexInputRate _convertVertexInputRate(PipelineVertexInputRate inputRate)
    {
        switch (inputRate)
        {
        case PipelineVertexInputRate::None: break;
        case PipelineVertexInputRate::PerInstance: return VK_VERTEX_INPUT_RATE_INSTANCE;
        case PipelineVertexInputRate::PerVertex: return VK_VERTEX_INPUT_RATE_VERTEX;
        }
        TL_UNREACHABLE();
        return VK_VERTEX_INPUT_RATE_MAX_ENUM;
    }

    inline static VkCullModeFlags _convertCullModeFlags(PipelineRasterizerStateCullMode cullMode)
    {
        switch (cullMode)
        {
        case PipelineRasterizerStateCullMode::None: return VK_CULL_MODE_NONE;
        case PipelineRasterizerStateCullMode::FrontFace: return VK_CULL_MODE_FRONT_BIT;
        case PipelineRasterizerStateCullMode::BackFace: return VK_CULL_MODE_BACK_BIT;
        case PipelineRasterizerStateCullMode::Discard: return VK_CULL_MODE_FLAG_BITS_MAX_ENUM;
        }
        TL_UNREACHABLE();
        return VK_CULL_MODE_FLAG_BITS_MAX_ENUM;
    }

    inline static VkPolygonMode _convertPolygonMode(PipelineRasterizerStateFillMode fillMode)
    {
        switch (fillMode)
        {
        case PipelineRasterizerStateFillMode::Point: return VK_POLYGON_MODE_POINT;
        case PipelineRasterizerStateFillMode::Triangle: return VK_POLYGON_MODE_FILL;
        case PipelineRasterizerStateFillMode::Line: return VK_POLYGON_MODE_LINE;
        }
        TL_UNREACHABLE();
        return VK_POLYGON_MODE_MAX_ENUM;
    }

    inline static VkPrimitiveTopology _convertPrimitiveTopology(PipelineTopologyMode topologyMode)
    {
        switch (topologyMode)
        {
        case PipelineTopologyMode::Points: return VK_PRIMITIVE_TOPOLOGY_POINT_LIST;
        case PipelineTopologyMode::Lines: return VK_PRIMITIVE_TOPOLOGY_LINE_LIST;
        case PipelineTopologyMode::Triangles: return VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
        }
        TL_UNREACHABLE();
        return VK_PRIMITIVE_TOPOLOGY_MAX_ENUM;
    }

    inline static VkFrontFace _convertFrontFace(PipelineRasterizerStateFrontFace frontFace)
    {
        switch (frontFace)
        {
        case PipelineRasterizerStateFrontFace::Clockwise: return VK_FRONT_FACE_CLOCKWISE;
        case PipelineRasterizerStateFrontFace::CounterClockwise: return VK_FRONT_FACE_COUNTER_CLOCKWISE;
        }
        TL_UNREACHABLE();
        return VK_FRONT_FACE_MAX_ENUM;
    }

    inline static VkBlendFactor _convertBlendFactor(BlendFactor blendFactor)
    {
        switch (blendFactor)
        {
        case BlendFactor::Zero: return VK_BLEND_FACTOR_ZERO;
        case BlendFactor::One: return VK_BLEND_FACTOR_ONE;
        case BlendFactor::SrcColor: return VK_BLEND_FACTOR_SRC_COLOR;
        case BlendFactor::OneMinusSrcColor: return VK_BLEND_FACTOR_ONE_MINUS_SRC_COLOR;
        case BlendFactor::DstColor: return VK_BLEND_FACTOR_DST_COLOR;
        case BlendFactor::OneMinusDstColor: return VK_BLEND_FACTOR_ONE_MINUS_DST_COLOR;
        case BlendFactor::SrcAlpha: return VK_BLEND_FACTOR_SRC_ALPHA;
        case BlendFactor::OneMinusSrcAlpha: return VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
        case BlendFactor::DstAlpha: return VK_BLEND_FACTOR_DST_ALPHA;
        case BlendFactor::OneMinusDstAlpha: return VK_BLEND_FACTOR_ONE_MINUS_DST_ALPHA;
        case BlendFactor::ConstantColor: return VK_BLEND_FACTOR_CONSTANT_COLOR;
        case BlendFactor::OneMinusConstantColor: return VK_BLEND_FACTOR_ONE_MINUS_CONSTANT_COLOR;
        case BlendFactor::ConstantAlpha: return VK_BLEND_FACTOR_CONSTANT_ALPHA;
        case BlendFactor::OneMinusConstantAlpha: return VK_BLEND_FACTOR_ONE_MINUS_CONSTANT_ALPHA;
        }
        TL_UNREACHABLE();
        return VK_BLEND_FACTOR_MAX_ENUM;
    }

    inline static VkBlendOp _convertBlendOp(BlendEquation blendEquation)
    {
        switch (blendEquation)
        {
        case BlendEquation::Add: return VK_BLEND_OP_ADD;
        case BlendEquation::Subtract: return VK_BLEND_OP_SUBTRACT;
        case BlendEquation::ReverseSubtract: return VK_BLEND_OP_REVERSE_SUBTRACT;
        case BlendEquation::Min: return VK_BLEND_OP_MIN;
        case BlendEquation::Max: return VK_BLEND_OP_MAX;
        }
        TL_UNREACHABLE();
        return VK_BLEND_OP_MAX_ENUM;
    }

    inline static VkPresentModeKHR _convertToPresentMode(SwapchainPresentMode presentMode)
    {
        switch (presentMode)
        {
        case SwapchainPresentMode::None: break;
        case SwapchainPresentMode::Immediate: return VK_PRESENT_MODE_IMMEDIATE_KHR;
        case SwapchainPresentMode::Fifo: return VK_PRESENT_MODE_FIFO_KHR;
        case SwapchainPresentMode::FifoRelaxed: return VK_PRESENT_MODE_FIFO_RELAXED_KHR;
        case SwapchainPresentMode::Mailbox: return VK_PRESENT_MODE_MAILBOX_KHR;
        }
        TL_UNREACHABLE();
        return VK_PRESENT_MODE_MAX_ENUM_KHR;
    }

    inline static VkCompositeAlphaFlagBitsKHR _convertToAlphaMode(SwapchainAlphaMode alphaMode)
    {
        switch (alphaMode)
        {
        case SwapchainAlphaMode::None: return VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
        case SwapchainAlphaMode::PreMultiplied: return VK_COMPOSITE_ALPHA_PRE_MULTIPLIED_BIT_KHR;
        case SwapchainAlphaMode::PostMultiplied: return VK_COMPOSITE_ALPHA_POST_MULTIPLIED_BIT_KHR;
        }
        TL_UNREACHABLE();
        return VK_COMPOSITE_ALPHA_FLAG_BITS_MAX_ENUM_KHR;
    }

    // Defined at the end of the file, with the rest of the platform code.
    inline static void _createSurface(IDevice& device, const SwapchainCreateInfo& createInfo, VkSurfaceKHR& outSurface);

    ////////////////////////////////////////////////////////////////////////
    // IBindGroupLayout
    ////////////////////////////////////////////////////////////////////////

    inline static BindGroupLayout* createBindGroupLayout(IDevice* self, const BindGroupLayoutCreateInfo& createInfo)
    {
        auto bindGroupLayout = TL::constructFrom<IBindGroupLayout>(TL::Context::getDefaultAllocator());
        TL_ASSERT(createInfo.bindings.size() <= Limits::DescriptorBindings, "Too many descriptor bindings in one layout");
        bindGroupLayout->shaderBindings.clear();
        for (const ShaderBinding& binding : createInfo.bindings)
            bindGroupLayout->shaderBindings.push_back(binding);

        TL::InlineVector<VkDescriptorBindingFlags, Limits::DescriptorBindings> bindingFlags;
        TL::InlineVector<VkDescriptorSetLayoutBinding, Limits::DescriptorBindings> setLayoutBindings;

        // Query the physical device limits for descriptor counts
        VkPhysicalDeviceProperties2 properties{};
        properties.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2;

        VkPhysicalDeviceDescriptorIndexingProperties descriptorIndexingProps{};
        descriptorIndexingProps.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DESCRIPTOR_INDEXING_PROPERTIES;
        properties.pNext = &descriptorIndexingProps;

        vkGetPhysicalDeviceProperties2(self->m_physicalDevice, &properties);

        /// @todo: subtract 100 to reserve for pass inputs
        uint32_t maxBindlessSampledImages = descriptorIndexingProps.maxPerStageDescriptorUpdateAfterBindSampledImages - 100;

        for (uint32_t bindingIndex = 0; bindingIndex < createInfo.bindings.size(); bindingIndex++)
        {
            auto binding = createInfo.bindings[bindingIndex];

            // TODO: Update Vulkan handling for ShaderBinding::samplerType and imageViewType.
            auto isBindless = binding.arrayCount == BindlessArraySize;
            TL_ASSERT((!isBindless || self->m_features.hasBindless) && "bindless binding on a device without DeviceFeatures::hasBindless");

            VkDescriptorSetLayoutBinding layoutBinding{
                .binding = bindingIndex,
                .descriptorType = _convertDescriptorType(binding.type),
                .descriptorCount = isBindless ? maxBindlessSampledImages : binding.arrayCount,
                .stageFlags = _convertShaderStage(binding.stages),
                .pImmutableSamplers = nullptr,
            };
            setLayoutBindings.push_back(layoutBinding);

            if (isBindless)
            {
                VkDescriptorBindingFlags flags =
                    VK_DESCRIPTOR_BINDING_VARIABLE_DESCRIPTOR_COUNT_BIT |
                    VK_DESCRIPTOR_BINDING_PARTIALLY_BOUND_BIT |
                    VK_DESCRIPTOR_BINDING_UPDATE_AFTER_BIND_BIT |
                    VK_DESCRIPTOR_BINDING_UPDATE_UNUSED_WHILE_PENDING_BIT;
                bindingFlags.push_back(flags);
                bindGroupLayout->hasBindless = true;
            }
            else
            {
                bindingFlags.push_back(0);
            }
        }

        VkDescriptorSetLayoutBindingFlagsCreateInfo layoutBindingFlagsCI{
            .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_BINDING_FLAGS_CREATE_INFO,
            .pNext = nullptr,
            .bindingCount = (uint32_t)bindingFlags.size(),
            .pBindingFlags = bindingFlags.data(),
        };

        // UPDATE_AFTER_BIND is only needed for bindless layouts (their bindings carry the matching  per-binding flag).
        VkDescriptorSetLayoutCreateFlags layoutFlags = 0;
        TL_ASSERT((!createInfo.pushable || self->m_features.hasPushBindGroups) && "pushable layout on a device without DeviceFeatures::hasPushBindGroups");
        if (createInfo.pushable)
            layoutFlags |= VK_DESCRIPTOR_SET_LAYOUT_CREATE_PUSH_DESCRIPTOR_BIT;
        if (bindGroupLayout->hasBindless)
            layoutFlags |= VK_DESCRIPTOR_SET_LAYOUT_CREATE_UPDATE_AFTER_BIND_POOL_BIT;

        VkDescriptorSetLayoutCreateInfo layoutCI{
            .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
            .pNext = bindGroupLayout->hasBindless ? &layoutBindingFlagsCI : nullptr,
            .flags = layoutFlags,
            .bindingCount = (uint32_t)setLayoutBindings.size(),
            .pBindings = setLayoutBindings.data(),
        };

        VK_CHECK(vkCreateDescriptorSetLayout(self->m_device, &layoutCI, nullptr, &bindGroupLayout->handle));
        if (createInfo.name)
        {
            self->_setDebugName(VK_OBJECT_TYPE_DESCRIPTOR_SET_LAYOUT, (uint64_t)bindGroupLayout->handle, createInfo.name);
        }
        return bindGroupLayout;
    }

    inline static void destroyBindGroupLayout(IDevice* self, BindGroupLayout* resource)
    {
        auto bindGroupLayout = (IBindGroupLayout*)resource;
        vkDestroyDescriptorSetLayout(self->m_device, bindGroupLayout->handle, nullptr);
        TL::destructFrom(TL::Context::getDefaultAllocator(), bindGroupLayout);
    }

    ////////////////////////////////////////////////////////////////////////
    // IBindGroup
    ////////////////////////////////////////////////////////////////////////

    inline static BindGroup* createBindGroup(IDevice* self, const BindGroupCreateInfo& createInfo)
    {
        auto bindGroup = TL::constructFrom<IBindGroup>(TL::Context::getDefaultAllocator());
        bindGroup->bindGroupLayout = (IBindGroupLayout*)(createInfo.layout);

        uint32_t bindlessArrayCount = createInfo.bindlessArrayCount;
        VkDescriptorSetVariableDescriptorCountAllocateInfo variableDescriptorCountInfo{
            .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_VARIABLE_DESCRIPTOR_COUNT_ALLOCATE_INFO,
            .pNext = nullptr,
            .descriptorSetCount = 1,
            .pDescriptorCounts = &bindlessArrayCount,
        };
        VkDescriptorSetAllocateInfo allocateInfo{
            .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,
            .pNext = bindGroup->bindGroupLayout->hasBindless ? &variableDescriptorCountInfo : nullptr,
            .descriptorPool = self->m_descriptorPool,
            .descriptorSetCount = 1,
            .pSetLayouts = &bindGroup->bindGroupLayout->handle,
        };
        VK_CHECK(vkAllocateDescriptorSets(self->m_device, &allocateInfo, &bindGroup->descriptorSet));
        if (createInfo.name)
            self->_setDebugName(VK_OBJECT_TYPE_DESCRIPTOR_SET, (uint64_t)bindGroup->descriptorSet, createInfo.name);
        return bindGroup;
    }

    inline static void destroyBindGroup(IDevice* self, BindGroup* resource)
    {
        auto bindGroup = (IBindGroup*)resource;
        // todo self should be deleted throuh deletion queue
        vkFreeDescriptorSets(self->m_device, self->m_descriptorPool, 1, &bindGroup->descriptorSet);
        TL::destructFrom(TL::Context::getDefaultAllocator(), bindGroup);
    }

    inline static void bindGroupUpdate(IDevice* self, BindGroup* _bindGroup, const BindGroupUpdateInfo& updateInfo)
    {
        auto* bindGroup = (IBindGroup*)_bindGroup;
        DescriptorWrites batch;
        size_t cursor = 0;
        while (_collectDescriptorWrites(batch, bindGroup->bindGroupLayout, bindGroup->descriptorSet, updateInfo, cursor))
            vkUpdateDescriptorSets(self->m_device, batch.count, batch.writes, 0, nullptr);
    }

    ////////////////////////////////////////////////////////////////////////
    // IFence
    ////////////////////////////////////////////////////////////////////////

    inline static Fence* createFence(IDevice* self, const FenceCreateInfo& createInfo)
    {
        auto fence = TL::constructFrom<IFence>(TL::Context::getDefaultAllocator());
        VkSemaphoreTypeCreateInfo semaphoreTypeCI = {
            .sType = VK_STRUCTURE_TYPE_SEMAPHORE_TYPE_CREATE_INFO,
            .semaphoreType = VK_SEMAPHORE_TYPE_TIMELINE,
            .initialValue = createInfo.initialValue,
        };

        VkSemaphoreCreateInfo semaphoreCI{
            .sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO,
            .pNext = &semaphoreTypeCI,
        };

        VK_CHECK(vkCreateSemaphore(self->m_device, &semaphoreCI, nullptr, &fence->semaphore));
        if (createInfo.name)
        {
            self->_setDebugName(VK_OBJECT_TYPE_SEMAPHORE, (uint64_t)fence->semaphore, createInfo.name);
        }
        return fence;
    }

    inline static void destroyFence(IDevice* self, Fence* resource)
    {
        auto fence = (IFence*)resource;
        auto frame = (self->_getQueue(QueueType::Graphics))->m_lastSubmitValue.load();
        if (fence->semaphore)
            self->m_destroyQueue._push(frame, fence->semaphore);
        TL::destructFrom(TL::Context::getDefaultAllocator(), fence);
    }

    ////////////////////////////////////////////////////////////////////////
    // IShaderModule
    ////////////////////////////////////////////////////////////////////////

    inline static ShaderModule* createShaderModule(IDevice* self, const ShaderModuleCreateInfo& createInfo)
    {
        auto shaderModule = TL::constructFrom<IShaderModule>(TL::Context::getDefaultAllocator());
        VkShaderModuleCreateInfo shaderModuleCI{
            .sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO,
            .pNext = nullptr,
            .flags = {},
            .codeSize = createInfo.code.size_bytes(),
            .pCode = createInfo.code.data(),
        };
        VK_CHECK(vkCreateShaderModule(self->m_device, &shaderModuleCI, nullptr, &shaderModule->m_shaderModule));
        if (createInfo.name)
            self->_setDebugName(VK_OBJECT_TYPE_SHADER_MODULE, (uint64_t)shaderModule->m_shaderModule, createInfo.name);
        return shaderModule;
    }

    inline static void destroyShaderModule(IDevice* self, ShaderModule* resource)
    {
        auto shaderModule = (IShaderModule*)resource;
        vkDestroyShaderModule(self->m_device, shaderModule->m_shaderModule, nullptr);
        TL::destructFrom(TL::Context::getDefaultAllocator(), shaderModule);
    }

    ////////////////////////////////////////////////////////////////////////
    // IPipelineLayout
    ////////////////////////////////////////////////////////////////////////

    inline static PipelineLayout* createPipelineLayout(IDevice* self, const PipelineLayoutCreateInfo& createInfo)
    {
        auto pipelineLayout = TL::constructFrom<IPipelineLayout>(TL::Context::getDefaultAllocator());
        TL_ASSERT(createInfo.layouts.size() <= Limits::DescriptorSets, "Too many descriptor-set layouts in one pipeline layout");
        TL_ASSERT(createInfo.pushConstants.size() <= Limits::PushConstantRanges, "Too many push-constant ranges");
        TL::InlineVector<VkDescriptorSetLayout, Limits::DescriptorSets> descriptorSetLayouts;
        uint32_t index = 0;
        for (auto bindGroupLayout : createInfo.layouts)
        {
            auto layout = (IBindGroupLayout*)(bindGroupLayout);
            descriptorSetLayouts.push_back(layout->handle);
            pipelineLayout->bindGroupLayouts[index++] = (IBindGroupLayout*)bindGroupLayout;
        }

        TL::InlineVector<VkPushConstantRange, Limits::PushConstantRanges> pushConstantRanges;
        pipelineLayout->pushConstantStages = 0;
        for (auto range : createInfo.pushConstants)
        {
            auto stageFlags = _convertShaderStage(range.stages);
            pipelineLayout->pushConstantStages |= stageFlags;
            pushConstantRanges.push_back({
                .stageFlags = stageFlags,
                .offset = range.offset,
                .size = range.size,
            });
        }

        VkPipelineLayoutCreateInfo pipelineLayouCI{
            .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
            .pNext = nullptr,
            .flags = 0,
            .setLayoutCount = uint32_t(descriptorSetLayouts.size()),
            .pSetLayouts = descriptorSetLayouts.data(),
            .pushConstantRangeCount = uint32_t(pushConstantRanges.size()),
            .pPushConstantRanges = pushConstantRanges.data(),
        };
        VK_CHECK(vkCreatePipelineLayout(self->m_device, &pipelineLayouCI, nullptr, &pipelineLayout->handle));
        if (createInfo.name)
        {
            self->_setDebugName(VK_OBJECT_TYPE_PIPELINE_LAYOUT, (uint64_t)pipelineLayout->handle, createInfo.name);
        }
        return pipelineLayout;
    }

    inline static void destroyPipelineLayout(IDevice* self, PipelineLayout* resource)
    {
        auto pipelineLayout = (IPipelineLayout*)resource;
        vkDestroyPipelineLayout(self->m_device, pipelineLayout->handle, nullptr);
        TL::destructFrom(TL::Context::getDefaultAllocator(), pipelineLayout);
    }

    ////////////////////////////////////////////////////////////////////////
    // IGraphicsPipeline
    ////////////////////////////////////////////////////////////////////////

    VkPipelineShaderStageCreateInfo _convertShaderStageCreateInfo(PipelineShaderStage stage)
    {
        auto shaderModule = (IShaderModule*)stage.module;

        return {
            .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
            .pNext = nullptr,
            .flags = 0,
            .stage = _convertShaderStage(stage.stage),
            .module = shaderModule->m_shaderModule,
            .pName = stage.name,
            .pSpecializationInfo = nullptr,
        };
    }

    inline static GraphicsPipeline* createGraphicsPipeline(IDevice* self, const GraphicsPipelineCreateInfo& createInfo)
    {
        auto graphicsPipeline = TL::constructFrom<IGraphicsPipeline>(TL::Context::getDefaultAllocator());
        TL_ASSERT(createInfo.shaderStages.size() <= Limits::ShaderStages, "Too many graphics shader stages");
        TL_ASSERT(createInfo.vertexBufferBindings.size() <= Limits::VertexBindings, "Too many vertex bindings");
        TL_ASSERT(createInfo.renderTargetLayout.colors.size() <= Limits::ColorAttachments, "Too many color attachments");
        TL::InlineVector<VkPipelineShaderStageCreateInfo, Limits::ShaderStages> shaderStageCIs;
        for (const auto& stage : createInfo.shaderStages)
        {
            shaderStageCIs.push_back(_convertShaderStageCreateInfo(stage));
        }

        TL::InlineVector<VkVertexInputBindingDescription, Limits::VertexBindings> vertexBindings;
        TL::InlineVector<VkVertexInputAttributeDescription, Limits::VertexAttributes> vertexAttributes;
        for (const auto& bindingDesc : createInfo.vertexBufferBindings)
        {
            VkVertexInputBindingDescription binding{
                .binding = (uint32_t)vertexBindings.size(),
                .stride = bindingDesc.stride,
                .inputRate = _convertVertexInputRate(bindingDesc.stepRate),
            };
            for (const auto& attributeDesc : bindingDesc.attributes)
            {
                TL_ASSERT(vertexAttributes.size() + 1 <= Limits::VertexAttributes, "Too many vertex attributes");
                VkVertexInputAttributeDescription attribute{
                    .location = (uint32_t)vertexAttributes.size(),
                    .binding = (uint32_t)vertexBindings.size(),
                    .format = _convertFormat(attributeDesc.format),
                    .offset = attributeDesc.offset,
                };
                vertexAttributes.push_back(attribute);
            }
            vertexBindings.push_back(binding);
        }

        VkPipelineVertexInputStateCreateInfo vertexInputStateCI{
            .sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO,
            .pNext = nullptr,
            .flags = 0,
            .vertexBindingDescriptionCount = (uint32_t)vertexBindings.size(),
            .pVertexBindingDescriptions = vertexBindings.data(),
            .vertexAttributeDescriptionCount = (uint32_t)vertexAttributes.size(),
            .pVertexAttributeDescriptions = vertexAttributes.data(),
        };

        VkPipelineInputAssemblyStateCreateInfo inputAssemblyStateCI{
            .sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO,
            .pNext = nullptr,
            .flags = 0,
            .topology = _convertPrimitiveTopology(createInfo.topologyMode),
            .primitiveRestartEnable = VK_FALSE,
        };

        VkPipelineTessellationStateCreateInfo tessellationStateCI{
            .sType = VK_STRUCTURE_TYPE_PIPELINE_TESSELLATION_STATE_CREATE_INFO,
            .pNext = nullptr,
            .flags = 0,
            .patchControlPoints = 0,
        };

        VkPipelineViewportStateCreateInfo viewportStateCI{
            .sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO,
            .pNext = nullptr,
            .flags = 0,
            .viewportCount = 1,
            .pViewports = nullptr,
            .scissorCount = 1,
            .pScissors = nullptr,
        };

        VkPipelineRasterizationStateCreateInfo rasterizationStateCI{
            .sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO,
            .pNext = nullptr,
            .flags = 0,
            .depthClampEnable = VK_FALSE,
            .rasterizerDiscardEnable = VK_FALSE,
            .polygonMode = _convertPolygonMode(createInfo.rasterizationState.fillMode),
            .cullMode = _convertCullModeFlags(createInfo.rasterizationState.cullMode),
            .frontFace = _convertFrontFace(createInfo.rasterizationState.frontFace),
            .depthBiasEnable = VK_FALSE,
            .depthBiasConstantFactor = 0.0f,
            .depthBiasClamp = 0.0f,
            .depthBiasSlopeFactor = 0.0f,
            .lineWidth = createInfo.rasterizationState.lineWidth,
        };

        VkPipelineMultisampleStateCreateInfo multisampleStateCI{
            .sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO,
            .pNext = nullptr,
            .flags = 0,
            .rasterizationSamples = _convertSampleCount(createInfo.multisampleState.sampleCount),
            .sampleShadingEnable = _convertBool(createInfo.multisampleState.sampleShading),
            .minSampleShading = 1.0f,
            .pSampleMask = nullptr,
            .alphaToCoverageEnable = VK_FALSE,
            .alphaToOneEnable = VK_FALSE,
        };

        VkPipelineDepthStencilStateCreateInfo depthStencilStateCI{
            .sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO,
            .pNext = nullptr,
            .flags = 0,
            .depthTestEnable = _convertBool(createInfo.depthStencilState.depthTestEnable),
            .depthWriteEnable = _convertBool(createInfo.depthStencilState.depthWriteEnable),
            .depthCompareOp = _convertCompareOp(createInfo.depthStencilState.compareOperator),
            .depthBoundsTestEnable = VK_FALSE,
            .stencilTestEnable = _convertBool(createInfo.depthStencilState.stencilTestEnable),
            .front = {},
            .back = {},
            .minDepthBounds = 0.0,
            .maxDepthBounds = 1.0,
        };

        VkDynamicState dynamicStates[] = {VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR};
        VkPipelineDynamicStateCreateInfo dynamicStateCI{
            .sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO,
            .pNext = nullptr,
            .flags = 0,
            .dynamicStateCount = sizeof(dynamicStates) / sizeof(VkDynamicState),
            .pDynamicStates = dynamicStates,
        };

        TL::InlineVector<VkFormat, Limits::ColorAttachments> colorAttachmentFormats;
        for (auto format : createInfo.renderTargetLayout.colors)
        {
            colorAttachmentFormats.push_back(_convertFormat(format));
        }

        TL::InlineVector<VkPipelineColorBlendAttachmentState, Limits::ColorAttachments> pipelineColorBlendAttachmentStates;

        for (auto blendState : createInfo.colorBlendState.blendStates)
        {
            VkPipelineColorBlendAttachmentState state{
                .blendEnable = blendState.blendEnable ? VK_TRUE : VK_FALSE,
                .srcColorBlendFactor = _convertBlendFactor(blendState.srcColor),
                .dstColorBlendFactor = _convertBlendFactor(blendState.dstColor),
                .colorBlendOp = _convertBlendOp(blendState.colorBlendOp),
                .srcAlphaBlendFactor = _convertBlendFactor(blendState.srcAlpha),
                .dstAlphaBlendFactor = _convertBlendFactor(blendState.dstAlpha),
                .alphaBlendOp = _convertBlendOp(blendState.alphaBlendOp),
                .colorWriteMask = 0,
            };
            if (blendState.writeMask & ColorWriteMask::Red) state.colorWriteMask |= VK_COLOR_COMPONENT_R_BIT;
            if (blendState.writeMask & ColorWriteMask::Green) state.colorWriteMask |= VK_COLOR_COMPONENT_G_BIT;
            if (blendState.writeMask & ColorWriteMask::Blue) state.colorWriteMask |= VK_COLOR_COMPONENT_B_BIT;
            if (blendState.writeMask & ColorWriteMask::Alpha) state.colorWriteMask |= VK_COLOR_COMPONENT_A_BIT;

            pipelineColorBlendAttachmentStates.push_back(state);
        }

        // attachmentCount below is the color attachment count, so a caller that supplied
        // fewer blend states than attachments would leave Vulkan reading uninitialized
        // memory (silently zeroing colorWriteMask, so those attachments never get written).
        // Pad with a sensible default instead.
        //
        // TODO: Replace self with an assertion.
        while (pipelineColorBlendAttachmentStates.size() < colorAttachmentFormats.size())
        {
            pipelineColorBlendAttachmentStates.push_back(VkPipelineColorBlendAttachmentState{
                .blendEnable = VK_FALSE,
                .srcColorBlendFactor = VK_BLEND_FACTOR_ONE,
                .dstColorBlendFactor = VK_BLEND_FACTOR_ZERO,
                .colorBlendOp = VK_BLEND_OP_ADD,
                .srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE,
                .dstAlphaBlendFactor = VK_BLEND_FACTOR_ZERO,
                .alphaBlendOp = VK_BLEND_OP_ADD,
                .colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT,
            });
        }

        auto [r, g, b, a] = createInfo.colorBlendState.blendConstants;
        VkPipelineColorBlendStateCreateInfo colorBlendStateCI{
            .sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO,
            .pNext = nullptr,
            .flags = 0,
            .logicOpEnable = VK_FALSE,
            .logicOp = VK_LOGIC_OP_SET,
            .attachmentCount = (uint32_t)colorAttachmentFormats.size(),
            .pAttachments = pipelineColorBlendAttachmentStates.data(),
            .blendConstants = {r, g, b, a},
        };

        VkPipelineRenderingCreateInfo renderTargetLayout{
            .sType = VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO,
            .pNext = nullptr,
            .viewMask = 0,
            .colorAttachmentCount = (uint32_t)colorAttachmentFormats.size(),
            .pColorAttachmentFormats = colorAttachmentFormats.data(),
            .depthAttachmentFormat = _convertFormat(createInfo.renderTargetLayout.depth),
            .stencilAttachmentFormat = _convertFormat(createInfo.renderTargetLayout.stencil),
        };

        graphicsPipeline->layout = (IPipelineLayout*)createInfo.layout;

        VkGraphicsPipelineCreateInfo graphicsPipelineCI{
            .sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO,
            .pNext = &renderTargetLayout,
            .flags = 0,
            .stageCount = (uint32_t)shaderStageCIs.size(),
            .pStages = shaderStageCIs.data(),
            .pVertexInputState = &vertexInputStateCI,
            .pInputAssemblyState = &inputAssemblyStateCI,
            .pTessellationState = &tessellationStateCI,
            .pViewportState = &viewportStateCI,
            .pRasterizationState = &rasterizationStateCI,
            .pMultisampleState = &multisampleStateCI,
            .pDepthStencilState = &depthStencilStateCI,
            .pColorBlendState = &colorBlendStateCI,
            .pDynamicState = &dynamicStateCI,
            .layout = graphicsPipeline->layout->handle,
            .renderPass = VK_NULL_HANDLE,
            .subpass = 0,
            .basePipelineHandle = VK_NULL_HANDLE,
            .basePipelineIndex = 0,
        };

        VK_CHECK(vkCreateGraphicsPipelines(self->m_device, VK_NULL_HANDLE, 1, &graphicsPipelineCI, nullptr, &graphicsPipeline->handle));
        if (createInfo.name)
        {
            self->_setDebugName(VK_OBJECT_TYPE_PIPELINE, (uint64_t)graphicsPipeline->handle, createInfo.name);
        }
        return graphicsPipeline;
    }

    inline static void destroyGraphicsPipeline(IDevice* self, GraphicsPipeline* resource)
    {
        auto graphicsPipeline = (IGraphicsPipeline*)resource;
        auto frame = (self->_getQueue(QueueType::Graphics))->m_lastSubmitValue.load();

        if (graphicsPipeline->handle)
            self->m_destroyQueue._push(frame, graphicsPipeline->handle);
        TL::destructFrom(TL::Context::getDefaultAllocator(), graphicsPipeline);
    }

    ////////////////////////////////////////////////////////////////////////
    // IComputePipeline
    ////////////////////////////////////////////////////////////////////////

    inline static ComputePipeline* createComputePipeline(IDevice* self, const ComputePipelineCreateInfo& createInfo)
    {
        auto computePipeline = TL::constructFrom<IComputePipeline>(TL::Context::getDefaultAllocator());
        computePipeline->layout = (IPipelineLayout*)createInfo.layout;
        auto shaderStage = _convertShaderStageCreateInfo(createInfo.computeShader);

        VkComputePipelineCreateInfo computePipelineCI{
            .sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO,
            .pNext = nullptr,
            .flags = {},
            .stage = shaderStage,
            .layout = computePipeline->layout->handle,
            .basePipelineHandle = VK_NULL_HANDLE,
            .basePipelineIndex = 0,
        };

        VK_CHECK(vkCreateComputePipelines(self->m_device, VK_NULL_HANDLE, 1, &computePipelineCI, nullptr, &computePipeline->handle));
        if (createInfo.name)
            self->_setDebugName(VK_OBJECT_TYPE_PIPELINE, (uint64_t)computePipeline->handle, createInfo.name);
        return computePipeline;
    }

    inline static void destroyComputePipeline(IDevice* self, ComputePipeline* resource)
    {
        auto computePipeline = (IComputePipeline*)resource;
        auto frame = (self->_getQueue(QueueType::Graphics))->m_lastSubmitValue.load();

        if (computePipeline->handle)
            self->m_destroyQueue._push(frame, computePipeline->handle);
        TL::destructFrom(TL::Context::getDefaultAllocator(), computePipeline);
    }

    ////////////////////////////////////////////////////////////////////////
    // IRayTracingPipeline
    ////////////////////////////////////////////////////////////////////////

    inline static VkRayTracingShaderGroupTypeKHR _convertRayTracingShaderGroupType(RayTracingGroupType type)
    {
        switch (type)
        {
        case RayTracingGroupType::General: return VK_RAY_TRACING_SHADER_GROUP_TYPE_GENERAL_KHR;
        case RayTracingGroupType::TrianglesHitGroup: return VK_RAY_TRACING_SHADER_GROUP_TYPE_TRIANGLES_HIT_GROUP_KHR;
        case RayTracingGroupType::ProceduralHitGroup: return VK_RAY_TRACING_SHADER_GROUP_TYPE_PROCEDURAL_HIT_GROUP_KHR;
        }
        return VK_RAY_TRACING_SHADER_GROUP_TYPE_MAX_ENUM_KHR;
    }

    inline static RayTracingPipeline* createRayTracingPipeline(IDevice* self, const RayTracingPipelineCreateInfo& createInfo)
    {
        auto rayTracingPipeline = TL::constructFrom<IRayTracingPipeline>(TL::Context::getDefaultAllocator());
        rayTracingPipeline->layout = (IPipelineLayout*)createInfo.layout;

        TL_ASSERT(createInfo.shaderStages.size() <= Limits::ShaderStages, "Too many ray-tracing shader stages");
        TL_ASSERT(createInfo.shaderGroups.size() <= Limits::AccelerationStructures, "Too many ray-tracing shader groups");
        TL::InlineVector<VkPipelineShaderStageCreateInfo, Limits::ShaderStages> shaderStagesCI;
        for (const auto& stage : createInfo.shaderStages)
        {
            shaderStagesCI.push_back(_convertShaderStageCreateInfo(stage));
        }

        TL::InlineVector<VkRayTracingShaderGroupCreateInfoKHR, Limits::AccelerationStructures> shaderGroupsCI;
        for (const auto& groupInfo : createInfo.shaderGroups)
        {
            shaderGroupsCI.push_back({
                .sType = VK_STRUCTURE_TYPE_RAY_TRACING_SHADER_GROUP_CREATE_INFO_KHR,
                .pNext = nullptr,
                .type = _convertRayTracingShaderGroupType(groupInfo.type),
                .generalShader = groupInfo.generalShader,
                .closestHitShader = groupInfo.closestHitShader,
                .anyHitShader = groupInfo.anyHitShader,
                .intersectionShader = groupInfo.intersectionShader,
                .pShaderGroupCaptureReplayHandle = nullptr,
            });
        }

        VkRayTracingPipelineCreateInfoKHR pipelineCI{
            .sType = VK_STRUCTURE_TYPE_RAY_TRACING_PIPELINE_CREATE_INFO_KHR,
            .pNext = nullptr,
            .flags = 0,
            .stageCount = (uint32_t)shaderStagesCI.size(),
            .pStages = shaderStagesCI.data(),
            .groupCount = (uint32_t)shaderGroupsCI.size(),
            .pGroups = shaderGroupsCI.data(),
            .maxPipelineRayRecursionDepth = createInfo.maxRecursionDepth,
            .pLibraryInfo = nullptr,
            .pLibraryInterface = nullptr,
            .pDynamicState = nullptr,
            .layout = rayTracingPipeline->layout->handle,
            .basePipelineHandle = VK_NULL_HANDLE,
            .basePipelineIndex = 0,
        };

        VK_CHECK(vkCreateRayTracingPipelinesKHR(self->m_device, VK_NULL_HANDLE, VK_NULL_HANDLE, 1, &pipelineCI, nullptr, &rayTracingPipeline->handle));

        if (createInfo.name)
            self->_setDebugName(VK_OBJECT_TYPE_PIPELINE, (uint64_t)rayTracingPipeline->handle, createInfo.name);
        return rayTracingPipeline;
    }

    inline static void destroyRayTracingPipeline(IDevice* self, RayTracingPipeline* resource)
    {
        auto rayTracingPipeline = (IRayTracingPipeline*)resource;
        auto frame = (self->_getQueue(QueueType::Graphics))->m_lastSubmitValue.load();

        if (rayTracingPipeline->handle)
            self->m_destroyQueue._push(frame, rayTracingPipeline->handle);
        TL::destructFrom(TL::Context::getDefaultAllocator(), rayTracingPipeline);
    }

    inline static void rayTracingPipelineGetShaderBindingTableEntry(IDevice* self, RayTracingPipeline* _rayTracingPipeline, uint32_t group, size_t size, void* dstHandle)
    {
        auto* rayTracingPipeline = (IRayTracingPipeline*)_rayTracingPipeline;
        VK_CHECK(vkGetRayTracingShaderGroupHandlesKHR(self->m_device, rayTracingPipeline->handle, group, 1, size, dstHandle));
    }

    ////////////////////////////////////////////////////////////////////////
    // QueryPool
    /////////////////////////////////////////////////////////////////////

    inline static QueryPool* createQueryPool(IDevice* self, const QueryPoolCreateInfo& createInfo)
    {
        auto queryPool = TL::constructFrom<IQueryPool>(TL::Context::getDefaultAllocator());
        VkQueryPoolCreateInfo queryPoolCI{
            .sType = VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO,
            .pNext = nullptr,
            .flags = 0,
            .queryType = _convertQueryType(createInfo.type),
            .queryCount = createInfo.count,
            .pipelineStatistics = 0,
        };

        // clang-format off
        if (queryPoolCI.queryType == VK_QUERY_TYPE_PIPELINE_STATISTICS)
        {
            queryPoolCI.pipelineStatistics = VK_QUERY_PIPELINE_STATISTIC_INPUT_ASSEMBLY_VERTICES_BIT
                | VK_QUERY_PIPELINE_STATISTIC_INPUT_ASSEMBLY_PRIMITIVES_BIT
                | VK_QUERY_PIPELINE_STATISTIC_VERTEX_SHADER_INVOCATIONS_BIT
                | VK_QUERY_PIPELINE_STATISTIC_GEOMETRY_SHADER_INVOCATIONS_BIT
                | VK_QUERY_PIPELINE_STATISTIC_GEOMETRY_SHADER_PRIMITIVES_BIT
                | VK_QUERY_PIPELINE_STATISTIC_CLIPPING_INVOCATIONS_BIT
                | VK_QUERY_PIPELINE_STATISTIC_CLIPPING_PRIMITIVES_BIT
                | VK_QUERY_PIPELINE_STATISTIC_FRAGMENT_SHADER_INVOCATIONS_BIT
                | VK_QUERY_PIPELINE_STATISTIC_TESSELLATION_CONTROL_SHADER_PATCHES_BIT
                | VK_QUERY_PIPELINE_STATISTIC_TESSELLATION_EVALUATION_SHADER_INVOCATIONS_BIT
                | VK_QUERY_PIPELINE_STATISTIC_COMPUTE_SHADER_INVOCATIONS_BIT;
            if (self->m_features.hasMeshShaderPipelineStatistics)
                queryPoolCI.pipelineStatistics |= VK_QUERY_PIPELINE_STATISTIC_TASK_SHADER_INVOCATIONS_BIT_EXT | VK_QUERY_PIPELINE_STATISTIC_MESH_SHADER_INVOCATIONS_BIT_EXT;
        }
        // clang-format on

        VK_CHECK(vkCreateQueryPool(self->m_device, &queryPoolCI, nullptr, &queryPool->handle));
        queryPool->type = queryPoolCI.queryType;
        if (createInfo.name)
            self->_setDebugName(VK_OBJECT_TYPE_QUERY_POOL, (uint64_t)queryPool->handle, createInfo.name);
        return queryPool;
    }

    inline static void destroyQueryPool(IDevice* self, QueryPool* resource)
    {
        auto queryPool = (IQueryPool*)resource;
        auto frame = (self->_getQueue(QueueType::Graphics))->m_lastSubmitValue.load();

        if (queryPool->handle)
            self->m_destroyQueue._push(frame, queryPool->handle);
        TL::destructFrom(TL::Context::getDefaultAllocator(), queryPool);
    }

    ////////////////////////////////////////////////////////////////////////
    // IBuffer
    ////////////////////////////////////////////////////////////////////////

    inline static Buffer* createBuffer(IDevice* self, const BufferCreateInfo& createInfo)
    {
        auto buffer = TL::constructFrom<IBuffer>(TL::Context::getDefaultAllocator());
        VmaAllocationCreateFlags allocationFlags = 0;
        VkMemoryPropertyFlags requiredFlags = 0;
        if (createInfo.usageFlags & BufferUsage::HostMapped)
        {
            allocationFlags = VMA_ALLOCATION_CREATE_HOST_ACCESS_RANDOM_BIT;
            requiredFlags = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT;
        }

        VmaAllocationCreateInfo allocationCI{
            .flags = allocationFlags,
            .usage = VMA_MEMORY_USAGE_AUTO_PREFER_DEVICE,
            .requiredFlags = requiredFlags,
            .preferredFlags = 0,
            .memoryTypeBits = 0,
            .pool = VK_NULL_HANDLE,
            .pUserData = nullptr,
            .priority = 0.0f,
        };
        VkBufferCreateInfo bufferCI{
            .sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,
            .pNext = nullptr,
            .flags = 0,
            .size = createInfo.byteSize,
            .usage = _convertBufferUsageFlags(createInfo.usageFlags),
            .sharingMode = VK_SHARING_MODE_EXCLUSIVE,
            .queueFamilyIndexCount = 0,
            .pQueueFamilyIndices = nullptr,
        };
        VK_CHECK(vmaCreateBuffer(self->m_deviceAllocator, &bufferCI, &allocationCI, &buffer->handle, &buffer->allocation, nullptr));

        if (createInfo.name)
        {
            self->_setDebugName(VK_OBJECT_TYPE_BUFFER, (uint64_t)buffer->handle, createInfo.name);
            vmaSetAllocationName(self->m_deviceAllocator, buffer->allocation, createInfo.name);
        }

        if (bufferCI.usage & VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT)
        {
            VkBufferDeviceAddressInfo info{
                .sType = VK_STRUCTURE_TYPE_BUFFER_DEVICE_ADDRESS_INFO,
                .pNext = nullptr,
                .buffer = buffer->handle,
            };
            buffer->address = vkGetBufferDeviceAddress(self->m_device, &info);
        }
        return buffer;
    }

    inline static void destroyBuffer(IDevice* self, Buffer* resource)
    {
        auto buffer = (IBuffer*)resource;
        auto frame = (self->_getQueue(QueueType::Graphics))->m_lastSubmitValue.load();

        if (buffer->handle)
            self->m_destroyQueue._push(frame, buffer->handle);

        if (buffer->allocation)
            self->m_destroyQueue._push(frame, buffer->allocation);
        TL::destructFrom(TL::Context::getDefaultAllocator(), buffer);
    }

    inline static DeviceMemoryPtr bufferMap(IDevice* self, Buffer* _buffer, uint64_t offset, uint64_t sizeBytes)
    {
        (void)sizeBytes;
        auto* buffer = (IBuffer*)_buffer;
        DeviceMemoryPtr ptr = nullptr;
        VK_CHECK(vmaMapMemory(self->m_deviceAllocator, buffer->allocation, &ptr));
        return ptr ? (char*)ptr + offset : nullptr;
    }

    inline static void bufferUnmap(IDevice* self, Buffer* _buffer)
    {
        auto* buffer = (IBuffer*)_buffer;
        vmaFlushAllocation(self->m_deviceAllocator, buffer->allocation, 0, VK_WHOLE_SIZE);
        vmaUnmapMemory(self->m_deviceAllocator, buffer->allocation);
    }

    inline static void bufferWriteMapped(IDevice* self, Buffer* _buffer, uint64_t offset, const void* src, size_t size)
    {
        auto* buffer = (IBuffer*)_buffer;
        VmaAllocationInfo allocationInfo;
        vmaGetAllocationInfo(self->m_deviceAllocator, buffer->allocation, &allocationInfo);
        TL_ASSERT(allocationInfo.pMappedData && "WriteMappedBuffer on a buffer that is not mapped");
        std::memcpy((char*)allocationInfo.pMappedData + offset, src, size);
    }

    inline static void bufferReadMapped(IDevice* self, Buffer* _buffer, uint64_t offset, void* dst, size_t size)
    {
        auto* buffer = (IBuffer*)_buffer;
        VmaAllocationInfo allocationInfo;
        vmaGetAllocationInfo(self->m_deviceAllocator, buffer->allocation, &allocationInfo);
        TL_ASSERT(allocationInfo.pMappedData && "ReadMappedBuffer on a buffer that is not mapped");
        vmaInvalidateAllocation(self->m_deviceAllocator, buffer->allocation, offset, size);
        std::memcpy(dst, (const char*)allocationInfo.pMappedData + offset, size);
    }

    ////////////////////////////////////////////////////////////////////////
    // IImage
    ////////////////////////////////////////////////////////////////////////

    inline static Image* createImage(IDevice* self, const ImageCreateInfo& createInfo)
    {
        auto image = TL::constructFrom<IImage>(TL::Context::getDefaultAllocator());
        image->type = createInfo.type;
        image->format = createInfo.format;

        // Lets CreateImageView make CubeMap / CubeMapArray views of square layer-6+ images.
        const bool cubeCompatible = createInfo.type == ImageType::Image2D &&
                                    createInfo.arrayCount >= 6 &&
                                    createInfo.size.width == createInfo.size.height &&
                                    createInfo.sampleCount == SampleCount::Samples1;

        VmaAllocationCreateInfo allocationInfo{
            .flags = 0,
            .usage = VMA_MEMORY_USAGE_GPU_ONLY,
            .requiredFlags = VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT,
            .preferredFlags = 0,
            .memoryTypeBits = 0,
            .pool = VK_NULL_HANDLE,
            .pUserData = nullptr,
            .priority = 0.0f,
        };
        VkImageCreateInfo imageCI{
            .sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,
            .pNext = nullptr,
            .flags = cubeCompatible ? VK_IMAGE_CREATE_CUBE_COMPATIBLE_BIT : 0u,
            .imageType = _convertImageType(createInfo.type),
            .format = _convertFormat(createInfo.format),
            .extent = _convertExtent3D(createInfo.size),
            .mipLevels = createInfo.mipLevels,
            .arrayLayers = createInfo.arrayCount,
            .samples = _convertSampleCount(createInfo.sampleCount),
            .tiling = VK_IMAGE_TILING_OPTIMAL,
            .usage = _convertImageUsageFlags(createInfo.usageFlags),
            .sharingMode = VK_SHARING_MODE_EXCLUSIVE,
            .queueFamilyIndexCount = 0,
            .pQueueFamilyIndices = nullptr,
            .initialLayout = VK_IMAGE_LAYOUT_UNDEFINED,
        };
        VK_CHECK(vkCreateImage(self->m_device, &imageCI, nullptr, &image->handle));

        VK_CHECK(vmaAllocateMemoryForImage(self->m_deviceAllocator, image->handle, &allocationInfo, &image->allocation, nullptr));

        vmaBindImageMemory(self->m_deviceAllocator, image->allocation, image->handle);

        if (createInfo.name)
        {
            self->_setDebugName(VK_OBJECT_TYPE_IMAGE, (uint64_t)image->handle, createInfo.name);
            vmaSetAllocationName(self->m_deviceAllocator, image->allocation, createInfo.name);
        }

        auto formatInfo = getFormatInfo(image->format);
        TL::Flags<ImageAspect> aspects = ImageAspect::None;
        if (formatInfo.hasDepth) aspects |= ImageAspect::Depth;
        if (formatInfo.hasStencil) aspects |= ImageAspect::Stencil;
        if (formatInfo.hasRed || formatInfo.hasGreen || formatInfo.hasBlue || formatInfo.hasAlpha) aspects |= ImageAspect::Color;

        image->size = createInfo.size;
        image->format = createInfo.format;
        image->subresources = {
            .imageAspects = aspects,
            .mipBase = 0,
            .mipLevelCount = (uint8_t)createInfo.mipLevels,
            .arrayBase = 0,
            .arrayCount = (uint8_t)createInfo.arrayCount,
        };
        return image;
    }

    inline static void destroyImage(IDevice* self, Image* resource)
    {
        auto image = (IImage*)resource;
        auto frame = (self->_getQueue(QueueType::Graphics))->m_lastSubmitValue.load();

        if (image->handle)
            self->m_destroyQueue._push(frame, image->handle);

        if (image->allocation)
            self->m_destroyQueue._push(frame, image->allocation);
        TL::destructFrom(TL::Context::getDefaultAllocator(), image);
    }

    ////////////////////////////////////////////////////////////////////////
    // IImageView
    ////////////////////////////////////////////////////////////////////////

    inline static ImageView* createImageView(IDevice* self, const ImageViewCreateInfo& createInfo)
    {
        auto imageView = TL::constructFrom<IImageView>(TL::Context::getDefaultAllocator());
        auto* image = (IImage*)createInfo.image;
        TL_ASSERT(image, "ImageViewCreateInfo::image is null");

        imageView->format = createInfo.format == Format::Unknown ? image->format : createInfo.format;

        // Replace the "all" sentinels with real counts (barriers and attachments read them back) and mask the
        // aspects to what the image has.
        imageView->subresource = createInfo.subresource;
        if (imageView->subresource.mipLevelCount == AllMipLevels)
            imageView->subresource.mipLevelCount = image->subresources.mipLevelCount - imageView->subresource.mipBase;
        if (imageView->subresource.arrayCount == AllLayers)
            imageView->subresource.arrayCount = image->subresources.arrayCount - imageView->subresource.arrayBase;
        imageView->subresource.imageAspects &= image->subresources.imageAspects;

        const ImageViewType viewType = createInfo.viewType == ImageViewType::None
                                           ? _getDefaultImageViewType(image->type, imageView->subresource.arrayCount)
                                           : createInfo.viewType;

        VkImageViewCreateInfo imageViewCI{
            .sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
            .pNext = nullptr,
            .flags = 0,
            .image = image->handle,
            .viewType = _convertImageViewType(viewType),
            .format = _convertFormat(imageView->format),
            .components = _convertComponentMapping(createInfo.components),
            .subresourceRange = _convertSubresourceRange(imageView->subresource, imageView->format),
        };
        VK_CHECK(vkCreateImageView(self->m_device, &imageViewCI, nullptr, &imageView->handle));

        if (createInfo.name)
            self->_setDebugName(VK_OBJECT_TYPE_IMAGE_VIEW, (uint64_t)imageView->handle, createInfo.name);

        return imageView;
    }

    inline static void destroyImageView(IDevice* self, ImageView* resource)
    {
        auto imageView = (IImageView*)resource;
        auto frame = (self->_getQueue(QueueType::Graphics))->m_lastSubmitValue.load();

        if (imageView->handle)
            self->m_destroyQueue._push(frame, imageView->handle);
        TL::destructFrom(TL::Context::getDefaultAllocator(), imageView);
    }

    ////////////////////////////////////////////////////////////////////////
    // IAccelerationStructure
    ////////////////////////////////////////////////////////////////////////

    inline static AccelerationStructure* createAccelerationStructure(IDevice* self, const AccelerationStructureCreateInfo& createInfo)
    {
        auto accelerationStructure = TL::constructFrom<IAccelerationStructure>(TL::Context::getDefaultAllocator());

        TL_ASSERT(createInfo.geometries.size() <= Limits::AccelerationGeometries, "Too many acceleration-structure geometries");
        TL::InlineVector<VkAccelerationStructureGeometryKHR, Limits::AccelerationGeometries> geometries;
        TL::InlineVector<uint32_t, Limits::AccelerationGeometries> primitiveCounts;

        if (createInfo.type == AccelerationStructureType::BottomLevel)
        {
            for (const auto& geometry : createInfo.geometries)
            {
                geometries.push_back(_convertGeometryData(geometry));
                if (geometry.geometryType == GeometryType::Triangles)
                {
                    uint32_t triangleNum = (geometry.indexCount ? geometry.indexCount : geometry.count) / 3;
                    primitiveCounts.push_back(triangleNum);
                }
                else
                {
                    primitiveCounts.push_back(geometry.count);
                }
            }
        }
        else
        {
            // A TLAS has exactly one geometry of type INSTANCES; the instance count is
            // conveyed as its primitive count, not as multiple geometries.
            VkAccelerationStructureGeometryKHR instancesGeometry{
                .sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_KHR,
                .pNext = nullptr,
                .geometryType = VK_GEOMETRY_TYPE_INSTANCES_KHR,
                .geometry = {
                    .instances = {
                        .sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_INSTANCES_DATA_KHR,
                        .pNext = nullptr,
                        .arrayOfPointers = VK_FALSE,
                        .data = {.deviceAddress = 0},
                    },
                },
                .flags = {},
            };
            geometries.push_back(instancesGeometry);
            primitiveCounts.push_back((uint32_t)createInfo.instances.size());
        }

        accelerationStructure->buildFlags = _convertBuildFlags(createInfo.flags);

        VkAccelerationStructureBuildGeometryInfoKHR buildInfo{
            .sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_BUILD_GEOMETRY_INFO_KHR,
            .pNext = nullptr,
            .type = (createInfo.type == AccelerationStructureType::BottomLevel) ? VK_ACCELERATION_STRUCTURE_TYPE_BOTTOM_LEVEL_KHR : VK_ACCELERATION_STRUCTURE_TYPE_TOP_LEVEL_KHR,
            .flags = accelerationStructure->buildFlags,
            .mode = VK_BUILD_ACCELERATION_STRUCTURE_MODE_BUILD_KHR,
            .srcAccelerationStructure = VK_NULL_HANDLE, // TODO: support update mode with src AS
            .dstAccelerationStructure = VK_NULL_HANDLE, // TODO: dst AS from buildInfo
            .geometryCount = (uint32_t)geometries.size(),
            .pGeometries = geometries.data(),
            .ppGeometries = nullptr,
            .scratchData = {.deviceAddress = 0}, // TODO: scratch buffer device address
        };

        VkAccelerationStructureBuildSizesInfoKHR sizeInfo{
            .sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_BUILD_SIZES_INFO_KHR,
        };
        vkGetAccelerationStructureBuildSizesKHR(self->m_device, VK_ACCELERATION_STRUCTURE_BUILD_TYPE_DEVICE_KHR, &buildInfo, primitiveCounts.data(), &sizeInfo);

        accelerationStructure->sizes = {
            .size = sizeInfo.accelerationStructureSize,
            .buildScratchSize = sizeInfo.buildScratchSize,
            .updateScratchSize = sizeInfo.updateScratchSize,
        };

        VkBuffer asBuffer;
        size_t asBufferOffset;

        {
            VkBufferCreateInfo bufferCI{
                .sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,
                .pNext = nullptr,
                .flags = 0,
                .size = sizeInfo.accelerationStructureSize,
                .usage = VK_BUFFER_USAGE_ACCELERATION_STRUCTURE_STORAGE_BIT_KHR | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT | VK_BUFFER_USAGE_TRANSFER_SRC_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT,
                .sharingMode = VK_SHARING_MODE_EXCLUSIVE,
                .queueFamilyIndexCount = 0,
                .pQueueFamilyIndices = nullptr,
            };

            VmaAllocationCreateInfo allocationCI{
                .usage = VMA_MEMORY_USAGE_AUTO_PREFER_DEVICE,
            };

            VK_CHECK(vmaCreateBuffer(self->m_deviceAllocator, &bufferCI, &allocationCI, &asBuffer, &accelerationStructure->allocation, nullptr));
            accelerationStructure->buffer = asBuffer;
            asBufferOffset = 0;
        }

        VkAccelerationStructureCreateInfoKHR ci{
            .sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_CREATE_INFO_KHR,
            .pNext = nullptr,
            .createFlags = {},
            .buffer = asBuffer,
            .offset = asBufferOffset,
            .size = sizeInfo.accelerationStructureSize,
            .type = (createInfo.type == AccelerationStructureType::BottomLevel) ? VK_ACCELERATION_STRUCTURE_TYPE_BOTTOM_LEVEL_KHR : VK_ACCELERATION_STRUCTURE_TYPE_TOP_LEVEL_KHR,
            .deviceAddress = {},
        };
        VK_CHECK(vkCreateAccelerationStructureKHR(self->m_device, &ci, nullptr, &accelerationStructure->handle));

        VkAccelerationStructureDeviceAddressInfoKHR accellStructAddrInfo{
            .sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_DEVICE_ADDRESS_INFO_KHR,
            .pNext = nullptr,
            .accelerationStructure = accelerationStructure->handle,
        };
        accelerationStructure->address = vkGetAccelerationStructureDeviceAddressKHR(self->m_device, &accellStructAddrInfo);

        if (createInfo.name)
        {
            self->_setDebugName(VK_OBJECT_TYPE_ACCELERATION_STRUCTURE_KHR, (uint64_t)accelerationStructure->handle, createInfo.name);
            self->_setDebugName(VK_OBJECT_TYPE_BUFFER, (uint64_t)asBuffer, createInfo.name);
        }
        return accelerationStructure;
    }

    inline static void destroyAccelerationStructure(IDevice* self, AccelerationStructure* handle)
    {
        auto accelerationStructure = (IAccelerationStructure*)handle;
        auto frame = (self->_getQueue(QueueType::Graphics))->m_lastSubmitValue.load();
        if (accelerationStructure->handle) self->m_destroyQueue._push(frame, accelerationStructure->handle);
        if (accelerationStructure->buffer) self->m_destroyQueue._push(frame, accelerationStructure->buffer);
        if (accelerationStructure->allocation) self->m_destroyQueue._push(frame, accelerationStructure->allocation);
        TL::destructFrom(TL::Context::getDefaultAllocator(), accelerationStructure);
    }

    /////////////////////////////////////////////////////////////////////////
    /// IMicromap
    /////////////////////////////////////////////////////////////////////////

    inline static Micromap* createMicromap(IDevice* self, const MicromapCreateInfo& createInfo)
    {
        auto micromap = TL::constructFrom<IMicromap>(TL::Context::getDefaultAllocator());
        TL_UNREACHABLE_MSG("TODO: Implement!");
        return micromap;
    }

    inline static void destroyMicromap(IDevice* self, Micromap* handle)
    {
        auto micromap = (IMicromap*)handle;
        TL_UNREACHABLE_MSG("TODO: Implement!");
        TL::destructFrom(TL::Context::getDefaultAllocator(), micromap);
    }

    ////////////////////////////////////////////////////////////////////////
    // ISampler
    ////////////////////////////////////////////////////////////////////////

    inline static Sampler* createSampler(IDevice* self, const SamplerCreateInfo& createInfo)
    {
        auto sampler = TL::constructFrom<ISampler>(TL::Context::getDefaultAllocator());
        VkSamplerCreateInfo samplerCI{
            .sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO,
            .pNext = nullptr,
            .flags = 0,
            .magFilter = _convertFilter(createInfo.filterMag),
            .minFilter = _convertFilter(createInfo.filterMin),
            .mipmapMode = createInfo.filterMip == SamplerFilter::Linear ? VK_SAMPLER_MIPMAP_MODE_LINEAR : VK_SAMPLER_MIPMAP_MODE_NEAREST,
            .addressModeU = _convertSamplerAddressMode(createInfo.addressU),
            .addressModeV = _convertSamplerAddressMode(createInfo.addressV),
            .addressModeW = _convertSamplerAddressMode(createInfo.addressW),
            .mipLodBias = createInfo.mipLodBias,
            .anisotropyEnable = VK_TRUE,
            .maxAnisotropy = 1.0f,
            .compareEnable = createInfo.compare != CompareOperator::Undefined ? VK_TRUE : VK_FALSE,
            .compareOp = _convertCompareOp(createInfo.compare),
            .minLod = createInfo.minLod,
            .maxLod = createInfo.maxLod,
            .borderColor = VK_BORDER_COLOR_FLOAT_OPAQUE_WHITE,
            .unnormalizedCoordinates = VK_FALSE,
        };
        VK_CHECK(vkCreateSampler(self->m_device, &samplerCI, nullptr, &sampler->handle));
        if (createInfo.name)
        {
            self->_setDebugName(VK_OBJECT_TYPE_SAMPLER, (uint64_t)sampler->handle, createInfo.name);
        }
        return sampler;
    }

    inline static void destroySampler(IDevice* self, Sampler* resource)
    {
        auto sampler = (ISampler*)resource;
        auto frame = (self->_getQueue(QueueType::Graphics))->m_lastSubmitValue.load();
        self->m_destroyQueue._push(frame, sampler->handle);
        TL::destructFrom(TL::Context::getDefaultAllocator(), sampler);
    }

    ////////////////////////////////////////////////////////////////////////
    // ISwapchain
    ////////////////////////////////////////////////////////////////////////

    inline static Swapchain* createSwapchain(IDevice* self, const SwapchainCreateInfo& createInfo)
    {
        auto swapchain = TL::constructFrom<ISwapchain>(TL::Context::getDefaultAllocator());
        swapchain->m_name = createInfo.name ? createInfo.name : "";
        _createSurface(*self, createInfo, swapchain->m_surface);

        swapchain->m_imageHandle = TL::construct<IImage>();
        // Not created through CreateImageView: it is retargeted on every acquire.
        swapchain->m_viewHandle = TL::construct<IImageView>();

        for (uint32_t i = 0; i < ISwapchain::MaxImageCount; ++i)
        {
            VkSemaphoreCreateInfo semaphoreCI{.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
            VK_CHECK(vkCreateSemaphore(self->m_device, &semaphoreCI, nullptr, &swapchain->m_acquireSemaphore[i]));
            VK_CHECK(vkCreateSemaphore(self->m_device, &semaphoreCI, nullptr, &swapchain->m_presentSemaphore[i]));
            if (createInfo.name)
            {
                self->_setDebugName(VK_OBJECT_TYPE_SEMAPHORE, (uint64_t)swapchain->m_acquireSemaphore[i], TL::fmt("swapchain: {} - acquire[{}]", createInfo.name, i));
                self->_setDebugName(VK_OBJECT_TYPE_SEMAPHORE, (uint64_t)swapchain->m_presentSemaphore[i], TL::fmt("swapchain: {} - present[{}]", createInfo.name, i));
            }
            // Wrap the binary acquire semaphore as a Fence handle so the render graph can
            // reference it without knowing Vulkan internals.
            swapchain->m_acquireFences[i].semaphore = swapchain->m_acquireSemaphore[i];
        }
        return swapchain;
    }

    inline static void destroySwapchain(IDevice* self, Swapchain* resource)
    {
        auto swapchain = (ISwapchain*)resource;
        auto frame = (self->_getQueue(QueueType::Graphics))->m_lastSubmitValue.load();

        for (uint32_t i = 0; i < ISwapchain::MaxImageCount; ++i)
        {
            if (swapchain->m_acquireSemaphore[i])
            {
                self->m_destroyQueue._push(frame, swapchain->m_acquireSemaphore[i]);
            }
            if (swapchain->m_presentSemaphore[i])
            {
                self->m_destroyQueue._push(frame, swapchain->m_presentSemaphore[i]);
            }
        }

        for (uint32_t i = 0; i < ISwapchain::MaxImageCount; ++i)
        {
            if (swapchain->m_imageViews[i])
            {
                self->m_destroyQueue._push(frame, swapchain->m_imageViews[i]);
            }
        }

        if (swapchain->m_swapchain)
        {
            self->m_destroyQueue._push(frame, swapchain->m_swapchain);
        }

        if (swapchain->m_surface)
        {
            self->m_destroyQueue._push(frame, swapchain->m_surface);
        }

        TL::free(swapchain->m_viewHandle);
        TL::free(swapchain->m_imageHandle);
        TL::destructFrom(TL::Context::getDefaultAllocator(), swapchain);
    }

    inline static uint32_t swapchainGetImagesCount(IDevice* self, Swapchain* _swapchain)
    {
        auto* swapchain = (ISwapchain*)_swapchain;
        return swapchain->m_imageCount;
    }

    inline static SurfaceCapabilities swapchainGetSurfaceCapabilities(IDevice* self, Swapchain* _swapchain)
    {
        auto* swapchain = (ISwapchain*)_swapchain;
        TL_ASSERT(swapchain->m_surface);

        VkSurfaceCapabilitiesKHR capabilities;
        VK_CHECK(vkGetPhysicalDeviceSurfaceCapabilitiesKHR(self->m_physicalDevice, swapchain->m_surface, &capabilities));

        SurfaceCapabilities output{};

        // Add image size and count limits
        {
            output.minImageSize = {capabilities.minImageExtent.width, capabilities.minImageExtent.height};
            output.maxImageSize = {capabilities.maxImageExtent.width, capabilities.maxImageExtent.height};
            output.minImageCount = capabilities.minImageCount;
            output.maxImageCount = capabilities.maxImageCount;
        }

        // Add image usage flags
        {
            if (capabilities.supportedUsageFlags & VK_IMAGE_USAGE_SAMPLED_BIT) output.usages |= ImageUsage::ShaderResource;
            if (capabilities.supportedUsageFlags & VK_IMAGE_USAGE_STORAGE_BIT) output.usages |= ImageUsage::StorageResource;
            if (capabilities.supportedUsageFlags & VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT) output.usages |= ImageUsage::Color;
            if (capabilities.supportedUsageFlags & VK_IMAGE_USAGE_TRANSFER_DST_BIT) output.usages |= ImageUsage::CopyDst;
        }

        // Add formats
        {
            uint32_t formatCount{0};
            VK_CHECK(vkGetPhysicalDeviceSurfaceFormatsKHR(self->m_physicalDevice, swapchain->m_surface, &formatCount, nullptr));
            TL_ASSERT(formatCount <= Limits::EnumerationEntries, "Too many Vulkan surface formats");
            TL::InlineVector<VkSurfaceFormatKHR, Limits::EnumerationEntries> formats;
            formats.resize(formatCount);
            VK_CHECK(vkGetPhysicalDeviceSurfaceFormatsKHR(self->m_physicalDevice, swapchain->m_surface, &formatCount, formats.data()));
            for (const auto& surfaceFormat : formats)
            {
                output.formats.push_back(_convertFormat(surfaceFormat.format));
            }
        }

        // Add composite alpha modes
        {
            auto alpha = capabilities.supportedCompositeAlpha;
            if (alpha & VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR) output.alphaModes |= SwapchainAlphaMode::None;
            if (alpha & VK_COMPOSITE_ALPHA_PRE_MULTIPLIED_BIT_KHR) output.alphaModes |= SwapchainAlphaMode::PreMultiplied;
            if (alpha & VK_COMPOSITE_ALPHA_POST_MULTIPLIED_BIT_KHR) output.alphaModes |= SwapchainAlphaMode::PostMultiplied;
        }

        // Add present modes
        {
            uint32_t presentModeCount{0};
            VK_CHECK(vkGetPhysicalDeviceSurfacePresentModesKHR(self->m_physicalDevice, swapchain->m_surface, &presentModeCount, nullptr));
            TL_ASSERT(presentModeCount <= Limits::EnumerationEntries, "Too many Vulkan present modes");
            TL::InlineVector<VkPresentModeKHR, Limits::EnumerationEntries> presentModes;
            presentModes.resize(presentModeCount);
            VK_CHECK(vkGetPhysicalDeviceSurfacePresentModesKHR(self->m_physicalDevice, swapchain->m_surface, &presentModeCount, presentModes.data()));
            for (VkPresentModeKHR mode : presentModes)
            {
                switch (mode)
                {
                case VK_PRESENT_MODE_IMMEDIATE_KHR: output.presentModes |= SwapchainPresentMode::Immediate; break;
                case VK_PRESENT_MODE_MAILBOX_KHR: output.presentModes |= SwapchainPresentMode::Mailbox; break;
                case VK_PRESENT_MODE_FIFO_KHR: output.presentModes |= SwapchainPresentMode::Fifo; break;
                case VK_PRESENT_MODE_FIFO_RELAXED_KHR: output.presentModes |= SwapchainPresentMode::FifoRelaxed; break;
                default: TL_UNREACHABLE(); break;
                }
            }
        }
        return output;
    }

    inline static SwapchainResult swapchainConfigure(IDevice* self, Swapchain* _swapchain, const SwapchainConfigureInfo& configInfo)
    {
        auto* swapchain = (ISwapchain*)_swapchain;
        TL_ASSERT(configInfo.imageCount <= swapchain->MaxImageCount, "Swapchain returned more images than supported.");

        // Query surface capabilities
        VkSurfaceCapabilitiesKHR surfaceCaps;
        VK_CHECK(vkGetPhysicalDeviceSurfaceCapabilitiesKHR(self->m_physicalDevice, swapchain->m_surface, &surfaceCaps));

        // Validate image usage flags
        VkImageUsageFlags imageUsage = _convertImageUsageFlags(configInfo.imageUsage);
        TL_ASSERT((imageUsage & surfaceCaps.supportedUsageFlags) == imageUsage, "Swapchain image usage not supported by the surface");

        // Clamp extent to supported range
        VkExtent2D extent = _convertExtent2D(configInfo.size);
        extent.width = std::clamp(extent.width, surfaceCaps.minImageExtent.width, surfaceCaps.maxImageExtent.width);
        extent.height = std::clamp(extent.height, surfaceCaps.minImageExtent.height, surfaceCaps.maxImageExtent.height);
        if (extent.width != configInfo.size.width || extent.height != configInfo.size.height)
        {
            TL::LogWarn(
                "Swapchain size clamped from requested ({}, {}) to supported ({}, {})",
                configInfo.size.width,
                configInfo.size.height,
                extent.width,
                extent.height);
        }

        // Clamp image count to supported range
        const uint32_t maxImageCount = surfaceCaps.maxImageCount == 0 ? uint32_t(swapchain->MaxImageCount) : std::min(surfaceCaps.maxImageCount, uint32_t(swapchain->MaxImageCount));
        uint32_t imageCount = std::clamp(configInfo.imageCount, surfaceCaps.minImageCount, maxImageCount);
        if (imageCount != configInfo.imageCount)
        {
            TL::LogWarn(
                "Swapchain image count clamped from requested ({}) to supported ({}, min: {}, max: {})",
                configInfo.imageCount,
                imageCount,
                surfaceCaps.minImageCount,
                surfaceCaps.maxImageCount);
        }

        // Select surface format
        VkSurfaceFormatKHR surfaceFormat{};
        {
            uint32_t formatCount{0};
            VK_CHECK(vkGetPhysicalDeviceSurfaceFormatsKHR(self->m_physicalDevice, swapchain->m_surface, &formatCount, nullptr));

            TL_ASSERT(formatCount <= Limits::EnumerationEntries, "Too many Vulkan surface formats");
            TL::InlineVector<VkSurfaceFormatKHR, Limits::EnumerationEntries> surfaceFormats;
            surfaceFormats.resize(formatCount);
            VK_CHECK(vkGetPhysicalDeviceSurfaceFormatsKHR(self->m_physicalDevice, swapchain->m_surface, &formatCount, surfaceFormats.data()));

            VkFormat desiredFormat = _convertFormat(configInfo.format);
            bool found = false;
            for (const auto& currSurfaceFormat : surfaceFormats)
            {
                if (currSurfaceFormat.format == desiredFormat)
                {
                    surfaceFormat = currSurfaceFormat;
                    found = true;
                    break;
                }
            }
            TL_ASSERT(found);
        }

        VkSwapchainCreateInfoKHR createInfo{
            .sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR,
            .pNext = nullptr,
            .flags = 0,
            .surface = swapchain->m_surface,
            .minImageCount = imageCount,
            .imageFormat = surfaceFormat.format,
            .imageColorSpace = surfaceFormat.colorSpace,
            .imageExtent = extent,
            .imageArrayLayers = 1,
            .imageUsage = imageUsage,
            .imageSharingMode = VK_SHARING_MODE_EXCLUSIVE,
            .queueFamilyIndexCount = 0,
            .pQueueFamilyIndices = nullptr,
            .preTransform = VK_SURFACE_TRANSFORM_IDENTITY_BIT_KHR,
            .compositeAlpha = _convertToAlphaMode(configInfo.alphaMode),
            .presentMode = _convertToPresentMode(configInfo.presentMode),
            .clipped = VK_TRUE,
            .oldSwapchain = swapchain->m_swapchain,
        };
        VkSwapchainKHR newSwapchain = VK_NULL_HANDLE;
        if (VkResult result = vkCreateSwapchainKHR(self->m_device, &createInfo, nullptr, &newSwapchain); result != VK_SUCCESS)
        {
            TL::LogError("Failed to create swapchain (result: {})", _resultToString(result));
            switch (result)
            {
            case VK_ERROR_OUT_OF_DATE_KHR:      return SwapchainResult::ErrorOutOfDate;
            case VK_ERROR_SURFACE_LOST_KHR:     return SwapchainResult::ErrorSurfaceLost;
            case VK_ERROR_DEVICE_LOST:          return SwapchainResult::ErrorDeviceLost;
            case VK_ERROR_OUT_OF_HOST_MEMORY:
            case VK_ERROR_OUT_OF_DEVICE_MEMORY: return SwapchainResult::ErrorOutOfMemory;
            default:                            return SwapchainResult::ErrorUnknown;
            }
        }
        swapchain->m_swapchain = newSwapchain;
        swapchain->m_configuration = configInfo;
        swapchain->m_configuration.imageCount = imageCount;
        swapchain->m_configuration.size = {extent.width, extent.height};

        if (!swapchain->m_name.empty())
            self->_setDebugName(VK_OBJECT_TYPE_SWAPCHAIN_KHR, (uint64_t)swapchain->m_swapchain, swapchain->m_name);

        // Destroy old image views and old swapchain if present
        {
            auto frame = (self->_getQueue(QueueType::Graphics))->m_lastSubmitValue.load();
            for (uint32_t i = 0; i < swapchain->MaxImageCount; i++)
            {
                if (swapchain->m_imageViews[i] != VK_NULL_HANDLE)
                {
                    self->m_destroyQueue._push(frame, swapchain->m_imageViews[i]);
                    swapchain->m_imageViews[i] = VK_NULL_HANDLE;
                }
            }

            if (createInfo.oldSwapchain)
            {
                self->m_destroyQueue._push(frame, createInfo.oldSwapchain);
            }
        }

        VK_CHECK(vkGetSwapchainImagesKHR(self->m_device, swapchain->m_swapchain, &swapchain->m_imageCount, nullptr));

        VK_CHECK(vkGetSwapchainImagesKHR(self->m_device, swapchain->m_swapchain, &swapchain->m_imageCount, swapchain->m_images));

        for (uint32_t i = 0; i < swapchain->m_imageCount; i++)
        {
            VkImageViewCreateInfo imageViewCI{
                .sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
                .pNext = nullptr,
                .flags = 0,
                .image = swapchain->m_images[i],
                .viewType = VK_IMAGE_VIEW_TYPE_2D,
                .format = surfaceFormat.format,
                .components = {VK_COMPONENT_SWIZZLE_IDENTITY, VK_COMPONENT_SWIZZLE_IDENTITY, VK_COMPONENT_SWIZZLE_IDENTITY, VK_COMPONENT_SWIZZLE_IDENTITY},
                .subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, VK_REMAINING_MIP_LEVELS, 0, VK_REMAINING_ARRAY_LAYERS},
            };
            VK_CHECK(vkCreateImageView(self->m_device, &imageViewCI, nullptr, &swapchain->m_imageViews[i]));
            if (!swapchain->m_name.empty())
            {
                self->_setDebugName(VK_OBJECT_TYPE_IMAGE, (uint64_t)swapchain->m_images[i], TL::fmt("swapchain: {} - image [{}]", swapchain->m_name, i));
                self->_setDebugName(VK_OBJECT_TYPE_IMAGE_VIEW, (uint64_t)swapchain->m_imageViews[i], TL::fmt("swapchain: {} - view [{}]", swapchain->m_name, i));
            }
        }

        swapchain->m_imageAcquired = false;
        return SwapchainResult::Success;
    }

    inline static SwapchainResult swapchainResize(IDevice* self, Swapchain* _swapchain, const Size2D& size)
    {
        auto* swapchain = (ISwapchain*)_swapchain;
        SwapchainConfigureInfo resized = swapchain->m_configuration;
        resized.size = size;
        return swapchainConfigure(self, swapchain, resized);
    }

    inline static VkResult _swapchainAcquireNextImage(IDevice* self, Swapchain* _swapchain)
    {
        auto* swapchain = (ISwapchain*)_swapchain;
        swapchain->m_currentAcquireIndex = swapchain->m_acquireSemaphoreIndex;
        VkSemaphore imageAcquireFence = swapchain->m_acquireSemaphore[swapchain->m_currentAcquireIndex];

        VkResult result = VK_SUCCESS;
        VkAcquireNextImageInfoKHR acquireInfo{
            .sType = VK_STRUCTURE_TYPE_ACQUIRE_NEXT_IMAGE_INFO_KHR,
            .pNext = nullptr,
            .swapchain = swapchain->m_swapchain,
            .timeout = UINT64_MAX,
            .semaphore = imageAcquireFence,
            .fence = VK_NULL_HANDLE,
            .deviceMask = 0x00000001,
        };
        result = vkAcquireNextImage2KHR(self->m_device, &acquireInfo, &swapchain->m_imageIndex);

        auto updateCurrentImage = [swapchain]()
        {
            auto [width, height] = swapchain->m_configuration.size;
            if (auto image = (IImage*)(swapchain->m_imageHandle))
            {
                image->handle = swapchain->m_images[swapchain->m_imageIndex];
                image->type = ImageType::Image2D;
                image->format = swapchain->m_configuration.format;
                image->size = {width, height};
                image->subresources = {ImageAspect::Color, 0, 1, 0, 1};
            }
            if (auto view = (IImageView*)(swapchain->m_viewHandle))
            {
                view->handle = swapchain->m_imageViews[swapchain->m_imageIndex];
                view->format = swapchain->m_configuration.format;
                view->subresource = {ImageAspect::Color, 0, 1, 0, 1};
            }
        };

        if (result == VK_SUCCESS || result == VK_SUBOPTIMAL_KHR)
        {
            updateCurrentImage();
            swapchain->m_acquireSemaphoreIndex = (swapchain->m_acquireSemaphoreIndex + 1) % swapchain->MaxImageCount;
            swapchain->m_imageAcquired = true;
        }
        else if (result == VK_ERROR_OUT_OF_DATE_KHR)
        {
            TL::LogWarn("Swapchain is out of date, attempting to reconfigure (result: {})", _resultToString(result));
            (void)swapchainConfigure(self, swapchain, swapchain->m_configuration);
            result = _swapchainAcquireNextImage(self, swapchain);
        }
        else
        {
            TL::LogError("Failed to acquire next swapchain image (result: {})", _resultToString(result));
        }

        return result;
    }

    inline static SwapchainAcquireResult swapchainAcquireImage(IDevice* self, Swapchain* _swapchain)
    {
        auto* swapchain = (ISwapchain*)_swapchain;
        if (!swapchain->m_imageAcquired)
        {
            VkResult result = _swapchainAcquireNextImage(self, swapchain);
            if (result != VK_SUCCESS && result != VK_SUBOPTIMAL_KHR)
                return {};
        }
        return {swapchain->m_imageHandle, swapchain->m_viewHandle, &swapchain->m_acquireFences[swapchain->m_currentAcquireIndex]};
    }

    ////////////////////////////////////////////////////////////////////////////////////////////////////////////
    // Command list
    ////////////////////////////////////////////////////////////////////////////////////////////////////////////

    inline static VkAccessFlags2 _getAccessFlags2(ImageUsage usage, TL::Flags<Access> access)
    {
        VkAccessFlags2 result = VK_ACCESS_2_NONE;
        switch (usage)
        {
        case ImageUsage::ShaderResource:
            if (access & Access::Read) result |= VK_ACCESS_2_SHADER_READ_BIT;
            break;
        case ImageUsage::StorageResource:
            if (access & Access::Read) result |= VK_ACCESS_2_SHADER_STORAGE_READ_BIT;
            if (access & Access::Write) result |= VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT;
            break;
        case ImageUsage::CopySrc:
        case ImageUsage::CopyDst:
            if (access & Access::Read) result |= VK_ACCESS_2_TRANSFER_READ_BIT;
            if (access & Access::Write) result |= VK_ACCESS_2_TRANSFER_WRITE_BIT;
            break;
        case ImageUsage::Color:
            if (access & Access::Read) result |= VK_ACCESS_2_COLOR_ATTACHMENT_READ_BIT;
            if (access & Access::Write) result |= VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT;
            break;
        case ImageUsage::Depth:
        case ImageUsage::Stencil:
        case ImageUsage::DepthStencil:
            if (access & Access::Read) result |= VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_READ_BIT;
            if (access & Access::Write) result |= VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
            break;
        case ImageUsage::Present:
            if (access & Access::Read) result |= VK_ACCESS_2_NONE;
            if (access & Access::Write) result |= VK_ACCESS_2_NONE;
            break;
        default: break;
        };
        return result;
    }

    inline static VkAccessFlags2 _getAccessFlags2(BufferUsage usage, TL::Flags<Access> access)
    {
        VkAccessFlags2 result = VK_ACCESS_2_NONE;
        switch (usage)
        {
        case BufferUsage::Vertex:
            result |= VK_ACCESS_2_VERTEX_ATTRIBUTE_READ_BIT;
            TL_ASSERT((access & Access::Write) == Access::None, "BufferUsage::Vertex can't have write access");
            break;
        case BufferUsage::Index:
            result |= VK_ACCESS_2_INDEX_READ_BIT;
            TL_ASSERT((access & Access::Write) == Access::None, "BufferUsage::Index can't have write access");
            break;
        case BufferUsage::Uniform:
            if (access & Access::Read) result |= VK_ACCESS_2_UNIFORM_READ_BIT;
            TL_ASSERT((access & Access::Write) == Access::None, "BufferUsage::Uniform can't have write access");
            break;
        case BufferUsage::Storage:
            if (access & Access::Read) result |= VK_ACCESS_2_SHADER_STORAGE_READ_BIT;
            if (access & Access::Write) result |= VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT;
            break;
        case BufferUsage::CopySrc:
        case BufferUsage::CopyDst:
            if (access & Access::Read) result |= VK_ACCESS_2_TRANSFER_READ_BIT;
            if (access & Access::Write) result |= VK_ACCESS_2_TRANSFER_WRITE_BIT;
            break;
        case BufferUsage::Indirect:
            result |= VK_ACCESS_2_INDIRECT_COMMAND_READ_BIT;
        default: break;
        };
        return result;
    }

    inline static VkImageLayout _getImageLayout(ImageUsage usage, TL::Flags<Access> access, TL::Flags<ImageAspect> aspect)
    {
        bool isReadOnly = access == Access::Read;
        switch (usage)
        {
        case ImageUsage::None: return VK_IMAGE_LAYOUT_UNDEFINED;
        case ImageUsage::ShaderResource:
            {
                if (aspect & ImageAspect::Color)
                {
                    return isReadOnly ? VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL : VK_IMAGE_LAYOUT_GENERAL;
                }
                else if (aspect & ImageAspect::DepthStencil)
                {
                    return isReadOnly ? VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL : VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
                }
                else if (aspect & ImageAspect::Depth)
                {
                    return isReadOnly ? VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_STENCIL_READ_ONLY_OPTIMAL : VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL;
                }
                else if (aspect & ImageAspect::Stencil)
                {
                    return isReadOnly ? VK_IMAGE_LAYOUT_DEPTH_READ_ONLY_STENCIL_ATTACHMENT_OPTIMAL : VK_IMAGE_LAYOUT_STENCIL_ATTACHMENT_OPTIMAL;
                }

                TL_UNREACHABLE();
                return VK_IMAGE_LAYOUT_GENERAL;
            }
        case ImageUsage::StorageResource: return VK_IMAGE_LAYOUT_GENERAL;
        case ImageUsage::Color: return VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
        // TODO: use <DEPTH/STENCIL>_READ_ONLY_OPTIMAL
        case ImageUsage::Depth: return VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL;
        case ImageUsage::Stencil: return VK_IMAGE_LAYOUT_STENCIL_ATTACHMENT_OPTIMAL;
        case ImageUsage::DepthStencil: return VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
        case ImageUsage::CopySrc: return VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
        case ImageUsage::CopyDst: return VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
        case ImageUsage::Present: return VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;
        }
        TL_UNREACHABLE();
        return VK_IMAGE_LAYOUT_UNDEFINED;
    }

    inline static VkAttachmentLoadOp _convertLoadOp(LoadOperation op)
    {
        switch (op)
        {
        case LoadOperation::DontCare: return VK_ATTACHMENT_LOAD_OP_DONT_CARE;
        case LoadOperation::Load: return VK_ATTACHMENT_LOAD_OP_LOAD;
        case LoadOperation::Discard: return VK_ATTACHMENT_LOAD_OP_CLEAR;
        }
        TL_UNREACHABLE();
        return VK_ATTACHMENT_LOAD_OP_MAX_ENUM;
    }

    inline static VkAttachmentStoreOp _convertStoreOp(StoreOperation op)
    {
        switch (op)
        {
        case StoreOperation::DontCare: return VK_ATTACHMENT_STORE_OP_DONT_CARE;
        case StoreOperation::Store: return VK_ATTACHMENT_STORE_OP_STORE;
        }
        TL_UNREACHABLE();
        return VK_ATTACHMENT_STORE_OP_MAX_ENUM;
    }

    inline static VkResolveModeFlagBits _convertResolveMode(ResolveMode resolveMode)
    {
        switch (resolveMode)
        {
        case ResolveMode::None: return VK_RESOLVE_MODE_NONE;
        case ResolveMode::Min: return VK_RESOLVE_MODE_MIN_BIT;
        case ResolveMode::Max: return VK_RESOLVE_MODE_MAX_BIT;
        case ResolveMode::Avg: return VK_RESOLVE_MODE_AVERAGE_BIT;
        }
        TL_UNREACHABLE();
        return VK_RESOLVE_MODE_FLAG_BITS_MAX_ENUM;
    }

    inline static VkPipelineBindPoint _convertBindPoint(BindPoint bp)
    {
        switch (bp)
        {
        case BindPoint::Graphics: return VK_PIPELINE_BIND_POINT_GRAPHICS;
        case BindPoint::Compute: return VK_PIPELINE_BIND_POINT_COMPUTE;
        case BindPoint::RayTracing: return VK_PIPELINE_BIND_POINT_RAY_TRACING_KHR;
        }
        TL_UNREACHABLE();
        return VK_PIPELINE_BIND_POINT_MAX_ENUM;
    }

    struct BarrierStage
    {
        VkPipelineStageFlags2 stageMask = VK_PIPELINE_STAGE_2_NONE;
        VkAccessFlags2 accessMask = VK_ACCESS_2_NONE;
        VkImageLayout layout = VK_IMAGE_LAYOUT_UNDEFINED;
        uint32_t queueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    };

    inline static VkImageSubresourceLayers _convertSubresourceLayers(const ImageCopyInfo& copyInfo, Format format)
    {
        return VkImageSubresourceLayers{
            .aspectMask = _convertImageAspect(copyInfo.aspect, format),
            .mipLevel = copyInfo.mipLevel,
            .baseArrayLayer = copyInfo.arrayLayer,
            .layerCount = 1,
        };
    }

    inline static BarrierStage _convertBarrierState(const BarrierState& barrierState)
    {
        // Global memory barrier: no resource usage is known here, so use the generic memory
        // access flags, which are valid against any pipeline stage.
        VkAccessFlags2 accessMask = VK_ACCESS_2_NONE;
        if (barrierState.access & Access::Read) accessMask |= VK_ACCESS_2_MEMORY_READ_BIT;
        if (barrierState.access & Access::Write) accessMask |= VK_ACCESS_2_MEMORY_WRITE_BIT;
        return {
            .stageMask = _convertPipelineStageFlags(barrierState.stage),
            .accessMask = accessMask,
            .layout = VK_IMAGE_LAYOUT_UNDEFINED,
            .queueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
        };
    }

    inline static BarrierStage _convertBarrierState(const ImageBarrierState& barrierState)
    {
        return {
            .stageMask = _convertPipelineStageFlags(barrierState.stage),
            .accessMask = _getAccessFlags2(barrierState.usage, barrierState.access),
            .layout = _getImageLayout(barrierState.usage, barrierState.access, ImageAspect::All),
            .queueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
        };
    }

    inline static BarrierStage _convertBarrierState(const BufferBarrierState& barrierState)
    {
        return {
            .stageMask = _convertPipelineStageFlags(barrierState.stage),
            .accessMask = _getAccessFlags2(barrierState.usage, barrierState.access),
            .layout = VK_IMAGE_LAYOUT_UNDEFINED,
            .queueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
        };
    }

    inline static VkStridedDeviceAddressRegionKHR _convertStridedDeviceAddressRegion(const StridedDeviceAddressRegion& r)
    {
        // NOTE: DispatchRaysInfo carries no SBT buffer handle, so `offset` is the region's absolute
        // device address (caller must add the SBT buffer's base address), not a buffer-relative offset.
        return VkStridedDeviceAddressRegionKHR{
            .deviceAddress = (VkDeviceAddress)r.offset,
            .stride = r.stride,
            .size = r.size,
        };
    };

    //////////////////////////////////////////////////////////////////////////////////////////
    /// ICommandPool
    //////////////////////////////////////////////////////////////////////////////////////////

    inline static CommandPool* createCommandPool(IDevice* self, const CommandPoolCreateInfo& createInfo)
    {
        auto pool = TL::constructFrom<ICommandPool>(TL::Context::getDefaultAllocator());
        pool->device = self;
        IQueue* queue = self->_getQueue(createInfo.queue);
        pool->queue = queue;

        VkCommandPoolCreateInfo poolInfo = {
            .sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO,
            .pNext = nullptr,
            .flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT,
            .queueFamilyIndex = queue->m_familyIndex,
        };

        VK_CHECK(vkCreateCommandPool(self->m_device, &poolInfo, nullptr, &pool->commandPool));
        if (createInfo.name)
            self->_setDebugName(VK_OBJECT_TYPE_COMMAND_POOL, (uint64_t)pool->commandPool, createInfo.name);
        return pool;
    }

    inline static void destroyCommandPool(IDevice* self, CommandPool* resource)
    {
        auto pool = (ICommandPool*)resource;
        vkDestroyCommandPool(self->m_device, pool->commandPool, nullptr);
        TL::destructFrom(TL::Context::getDefaultAllocator(), pool);
    }

    inline static void commandPoolReset(ICommandPool* self)
    {
        vkResetCommandPool(self->device->m_device, self->commandPool, VK_COMMAND_POOL_RESET_RELEASE_RESOURCES_BIT);
        self->arena.reset();
    }

    inline static CommandList* commandPoolAllocate(ICommandPool* self)
    {
        TL_ASSERT(self->commandList.size() + 1 <= Limits::CommandListsPerPool, "Command-pool command-list capacity exceeded");
        VkCommandBufferAllocateInfo allocateInfo = {
            VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,
            nullptr,
            self->commandPool,
            VK_COMMAND_BUFFER_LEVEL_PRIMARY,
            1,
        };
        ICommandList* commandList = TL::constructFrom<ICommandList>(&self->arena);
        commandList->device = self->device;
        commandList->commandPool = self;
        VK_CHECK(vkAllocateCommandBuffers(self->device->m_device, &allocateInfo, &commandList->commandBuffer));
        return commandList;
    }

    //////////////////////////////////////////////////////////////////////////////////////////
    /// CommandList
    //////////////////////////////////////////////////////////////////////////////////////////

    inline static void cmdBegin(ICommandList* self)
    {
        TL_ASSERT(self->tracyScopes.empty(), "Command list began with unclosed debug markers");

        VkCommandBufferBeginInfo beginInfo{
            .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,
            .pNext = nullptr,
            .flags = 0,
            .pInheritanceInfo = nullptr,
        };
        vkBeginCommandBuffer(self->commandBuffer, &beginInfo);
#if defined(TRACY_ENABLE)
        if (auto tracyContext = static_cast<TracyVkCtx>(self->commandPool->queue->m_tracyContext))
        {
            const std::lock_guard lock(self->commandPool->queue->m_tracyCollectMutex);
            TracyVkCollect(tracyContext, self->commandBuffer);
        }
#endif
    }

    inline static void cmdEnd(ICommandList* self)
    {
        TL_ASSERT(self->tracyScopes.empty(), "Command list ended with unclosed debug markers");
#if defined(TRACY_ENABLE)
        while (!self->tracyScopes.empty())
        {
            static_cast<tracy::VkCtxScope*>(self->tracyScopes.back())->~VkCtxScope();
            self->tracyScopes.pop_back();
        }
#endif

        vkEndCommandBuffer(self->commandBuffer);
    }

    inline static void cmdPushDebugMarker(ICommandList* self, TL_MAYBE_UNUSED const char* name, TL_MAYBE_UNUSED uint32_t bgra)
    {
#if defined(TRACY_ENABLE)
        if (auto tracyContext = static_cast<TracyVkCtx>(self->commandPool->queue->m_tracyContext))
        {
            TL_ASSERT(self->tracyScopes.size() + 1 <= self->tracyScopes.capacity(), "Command-list debug-marker nesting exceeded Tracy scope capacity");
            auto* scope = TL::constructFrom<tracy::VkCtxScope>(
                &self->commandPool->arena,
                tracyContext,
                __LINE__,
                __FILE__,
                sizeof(__FILE__) - 1,
                __func__,
                std::strlen(__func__),
                name,
                std::strlen(name),
                self->commandBuffer,
                true);
            self->tracyScopes.push_back(scope);
        }
#endif

#if RHI_DEBUG
        if (auto fn = vkCmdBeginDebugUtilsLabelEXT)
        {
            VkDebugUtilsLabelEXT info = _makeDebugLabel(name, bgra);
            fn(self->commandBuffer, &info);
        }
#endif
    }

    inline static void cmdPopDebugMarker(ICommandList* self)
    {
#if defined(TRACY_ENABLE)
        if (self->commandPool->queue->m_tracyContext)
        {
            TL_ASSERT(!self->tracyScopes.empty(), "Debug-marker pop has no matching push");
            if (!self->tracyScopes.empty())
            {
                static_cast<tracy::VkCtxScope*>(self->tracyScopes.back())->~VkCtxScope();
                self->tracyScopes.pop_back();
            }
        }
#endif
#if RHI_DEBUG
        if (auto fn = vkCmdEndDebugUtilsLabelEXT)
        {
            fn(self->commandBuffer);
        }
#endif
    }

    inline static void cmdInsertDebugMarker(ICommandList* self, TL_MAYBE_UNUSED const char* name, TL_MAYBE_UNUSED uint32_t bgra)
    {
#if RHI_DEBUG
        if (auto fn = vkCmdInsertDebugUtilsLabelEXT)
        {
            VkDebugUtilsLabelEXT info = _makeDebugLabel(name, bgra);
            fn(self->commandBuffer, &info);
        }
#endif
    }

    inline static void cmdAddPipelineBarrier(ICommandList* self, TL::Span<const BarrierInfo> barriers, TL::Span<const ImageBarrierInfo> imageBarriers, TL::Span<const BufferBarrierInfo> bufferBarriers)
    {
        if (barriers.empty() && imageBarriers.empty() && bufferBarriers.empty())
            return;

        TL_ASSERT(barriers.size() <= Limits::BarrierBatch, "Too many memory barriers in one command");
        TL_ASSERT(bufferBarriers.size() <= Limits::BarrierBatch, "Too many buffer barriers in one command");
        TL_ASSERT(imageBarriers.size() <= Limits::BarrierBatch, "Too many image barriers in one command");
        TL::InlineVector<VkMemoryBarrier2, Limits::BarrierBatch> vmemoryBarriers;
        TL::InlineVector<VkBufferMemoryBarrier2, Limits::BarrierBatch> vbufferBarriers;
        TL::InlineVector<VkImageMemoryBarrier2, Limits::BarrierBatch> vimageBarriers;

        for (auto barrier : barriers)
        {
            auto [srcStageMask, srcAccessMask, srcLayout, srcQueueFamilyIndex] = _convertBarrierState(barrier.srcState);
            auto [dstStageMask, dstAccessMask, dstLayout, dstQueueFamilyIndex] = _convertBarrierState(barrier.dstState);

            vmemoryBarriers.push_back({
                .sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER_2,
                .pNext = nullptr,
                .srcStageMask = srcStageMask,
                .srcAccessMask = srcAccessMask,
                .dstStageMask = dstStageMask,
                .dstAccessMask = dstAccessMask,
            });
        }

        for (auto imageBarrier : imageBarriers)
        {
            auto image = (IImage*)(imageBarrier.image);

            auto [srcStageMask, srcAccessMask, srcLayout, srcQueueFamilyIndex] = _convertBarrierState(imageBarrier.srcState);
            auto [dstStageMask, dstAccessMask, dstLayout, dstQueueFamilyIndex] = _convertBarrierState(imageBarrier.dstState);

            // A default subresource means "the whole image"; resolve it to the image's
            // actual range so the barrier carries real mip/array counts.
            ImageSubresourceRange subresource = imageBarrier.subresource;
            if (subresource == ImageSubresourceRange{})
                subresource = image->subresources;

            vimageBarriers.push_back({
                .sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2,
                .pNext = nullptr,
                .srcStageMask = srcStageMask,
                .srcAccessMask = srcAccessMask,
                .dstStageMask = dstStageMask,
                .dstAccessMask = dstAccessMask,
                .oldLayout = srcLayout,
                .newLayout = dstLayout,
                .srcQueueFamilyIndex = srcQueueFamilyIndex,
                .dstQueueFamilyIndex = dstQueueFamilyIndex,
                .image = image->handle,
                .subresourceRange = _convertSubresourceRange(subresource, image->format),
            });
        }

        for (auto bufferBarrier : bufferBarriers)
        {
            auto buffer = (IBuffer*)(bufferBarrier.buffer);

            auto [srcStageMask, srcAccessMask, srcLayout, srcQueueFamilyIndex] = _convertBarrierState(bufferBarrier.srcState);
            auto [dstStageMask, dstAccessMask, dstLayout, dstQueueFamilyIndex] = _convertBarrierState(bufferBarrier.dstState);

            vbufferBarriers.push_back({
                .sType = VK_STRUCTURE_TYPE_BUFFER_MEMORY_BARRIER_2,
                .pNext = nullptr,
                .srcStageMask = srcStageMask,
                .srcAccessMask = srcAccessMask,
                .dstStageMask = dstStageMask,
                .dstAccessMask = dstAccessMask,
                .srcQueueFamilyIndex = srcQueueFamilyIndex,
                .dstQueueFamilyIndex = dstQueueFamilyIndex,
                .buffer = buffer->handle,
                .offset = bufferBarrier.subregion.offset,
                .size = VK_WHOLE_SIZE, // bufferBarrier.subregion.size,
            });
        }

        VkDependencyInfo dependencyInfo =
            {
                .sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO,
                .pNext = nullptr,
                .dependencyFlags = 0,
                .memoryBarrierCount = uint32_t(vmemoryBarriers.size()),
                .pMemoryBarriers = vmemoryBarriers.data(),
                .bufferMemoryBarrierCount = uint32_t(vbufferBarriers.size()),
                .pBufferMemoryBarriers = vbufferBarriers.data(),
                .imageMemoryBarrierCount = uint32_t(vimageBarriers.size()),
                .pImageMemoryBarriers = vimageBarriers.data(),
        };
        vkCmdPipelineBarrier2(self->commandBuffer, &dependencyInfo);
    }

    inline static void cmdBeginRenderPass(ICommandList* self, const RenderPassBeginInfo& beginInfo)
    {
        TL_ASSERT(beginInfo.colorAttachments.size() <= Limits::ColorAttachments, "Too many color attachments");
        TL::InlineVector<VkRenderingAttachmentInfo, Limits::ColorAttachments> colorAttachments;
        std::optional<VkRenderingAttachmentInfo> depthAttachment{};
        std::optional<VkRenderingAttachmentInfo> stencilAttachment{};

        for (const auto& colorAttachment : beginInfo.colorAttachments)
        {
            auto colorView = (IImageView*)(colorAttachment.view);
            auto resolveView = (IImageView*)(colorAttachment.resolveView);
            colorAttachments.push_back({
                .sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO,
                .pNext = nullptr,
                .imageView = colorView->handle,
                .imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
                .resolveMode = _convertResolveMode(colorAttachment.resolveMode),
                .resolveImageView = resolveView ? resolveView->handle : VK_NULL_HANDLE,
                .resolveImageLayout = resolveView ? VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL : VK_IMAGE_LAYOUT_UNDEFINED,
                .loadOp = _convertLoadOp(colorAttachment.loadOp),
                .storeOp = _convertStoreOp(colorAttachment.storeOp),
                .clearValue = {colorAttachment.clearValue.f32.r, colorAttachment.clearValue.f32.g, colorAttachment.clearValue.f32.b, colorAttachment.clearValue.f32.a},
            });
        }

        if (beginInfo.depthStencilAttachment.view)
        {
            // The view's aspects decide what gets attached, so a depth-only view of a depth-stencil image attaches only depth.
            auto view = (IImageView*)(beginInfo.depthStencilAttachment.view);

            if (view->subresource.imageAspects & ImageAspect::Depth)
            {
                depthAttachment = VkRenderingAttachmentInfo{
                    .sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO,
                    .pNext = nullptr,
                    .imageView = view->handle,
                    .imageLayout = VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL,
                    .resolveMode = VK_RESOLVE_MODE_NONE,
                    .resolveImageView = VK_NULL_HANDLE,
                    .resolveImageLayout = VK_IMAGE_LAYOUT_UNDEFINED,
                    .loadOp = _convertLoadOp(beginInfo.depthStencilAttachment.depthLoadOp),
                    .storeOp = _convertStoreOp(beginInfo.depthStencilAttachment.depthStoreOp),
                    .clearValue = {.depthStencil = {.depth = beginInfo.depthStencilAttachment.clearValue.depthValue, .stencil = beginInfo.depthStencilAttachment.clearValue.stencilValue}},
                };
            }

            if (view->subresource.imageAspects & ImageAspect::Stencil)
            {
                stencilAttachment = VkRenderingAttachmentInfo{
                    .sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO,
                    .pNext = nullptr,
                    .imageView = view->handle,
                    .imageLayout = VK_IMAGE_LAYOUT_STENCIL_ATTACHMENT_OPTIMAL,
                    .resolveMode = VK_RESOLVE_MODE_NONE,
                    .resolveImageView = VK_NULL_HANDLE,
                    .resolveImageLayout = VK_IMAGE_LAYOUT_UNDEFINED,
                    .loadOp = _convertLoadOp(beginInfo.depthStencilAttachment.stencilLoadOp),
                    .storeOp = _convertStoreOp(beginInfo.depthStencilAttachment.stencilStoreOp),
                    .clearValue = {.depthStencil = {.depth = beginInfo.depthStencilAttachment.clearValue.depthValue, .stencil = beginInfo.depthStencilAttachment.clearValue.stencilValue}},
                };
            }
            if ((view->subresource.imageAspects & ImageAspect::DepthStencil) == ImageAspect::DepthStencil)
            {
                depthAttachment->imageLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
                stencilAttachment->imageLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
            }
        }

        auto [offsetX, offsetY] = beginInfo.offset;
        auto [width, height] = beginInfo.size;
        VkRenderingInfo renderingInfo{
            .sType = VK_STRUCTURE_TYPE_RENDERING_INFO,
            .pNext = nullptr,
            .flags = 0,
            .renderArea = {.offset = {offsetX, offsetY}, .extent = {width, height}},
            .layerCount = 1,
            .viewMask = 0,
            .colorAttachmentCount = static_cast<uint32_t>(colorAttachments.size()),
            .pColorAttachments = colorAttachments.data(),
            .pDepthAttachment = depthAttachment.has_value() ? &depthAttachment.value() : nullptr,
            .pStencilAttachment = stencilAttachment.has_value() ? &stencilAttachment.value() : nullptr,
        };
        vkCmdBeginRendering(self->commandBuffer, &renderingInfo);
    }

    inline static void cmdEndRenderPass(ICommandList* self)
    {
        vkCmdEndRendering(self->commandBuffer);
    }

    inline static void cmdBeginComputePass(ICommandList* self, TL_MAYBE_UNUSED const ComputePassBeginInfo& beginInfo)
    {
        // No-Op
    }

    inline static void cmdEndComputePass(ICommandList* self)
    {
        // No-Op
    }

    inline static void cmdBeginConditionalCommands(ICommandList* self, const BufferBindingInfo& conditionBuffer, bool inverted)
    {
        auto buffer = (IBuffer*)(conditionBuffer.buffer);

        VkConditionalRenderingBeginInfoEXT beginInfo{
            .sType = VK_STRUCTURE_TYPE_CONDITIONAL_RENDERING_BEGIN_INFO_EXT,
            .pNext = nullptr,
            .buffer = buffer->handle,
            .offset = conditionBuffer.offset,
            .flags = inverted ? VK_CONDITIONAL_RENDERING_INVERTED_BIT_EXT : 0u,
        };
        vkCmdBeginConditionalRenderingEXT(self->commandBuffer, &beginInfo);
    }

    inline static void cmdEndConditionalCommands(ICommandList* self)
    {
        vkCmdEndConditionalRenderingEXT(self->commandBuffer);
    }

    inline static void cmdExecute(ICommandList* self, TL::Span<const CommandList*> commandLists)
    {
        TL_ASSERT(commandLists.size() <= Limits::CommandBatch, "Too many secondary command buffers in one Execute call");
        TL::InlineVector<VkCommandBuffer, Limits::CommandBatch> commandBuffers;

        for (const auto* commandList : commandLists)
        {
            auto vkCmdList = (const ICommandList*)commandList;
            commandBuffers.push_back(vkCmdList->commandBuffer);
        }

        vkCmdExecuteCommands(self->commandBuffer, commandBuffers.size(), commandBuffers.data());
    }

    inline static void cmdBindPipelineLayout(ICommandList* self, BindPoint bindPoint, const PipelineLayout* pipelineLayout)
    {
        self->pipelineLayout = (PipelineLayout*)pipelineLayout;
        self->pipelineBindPoint = bindPoint == BindPoint::Graphics ? VK_PIPELINE_BIND_POINT_GRAPHICS : VK_PIPELINE_BIND_POINT_COMPUTE;
    }

    inline static void cmdSetPushConstants(ICommandList* self, TL_MAYBE_UNUSED BindPoint bindPoint, uint32_t offset, TL::Block content)
    {
        IPipelineLayout* pipelineLayout = (IPipelineLayout*)self->pipelineLayout;

        vkCmdPushConstants(self->commandBuffer, pipelineLayout->handle, pipelineLayout->pushConstantStages, offset, (uint32_t)content.size, content.ptr);
    }

    inline static void cmdPushBindGroup(ICommandList* self, BindPoint bindPoint, uint32_t firstGroup, TL::Span<const BindGroupUpdateInfo> updateInfos)
    {
        IPipelineLayout* pipelineLayout = (IPipelineLayout*)self->pipelineLayout;
        IBindGroupLayout* groupLayout = pipelineLayout->bindGroupLayouts[firstGroup];

        DescriptorWrites batch;
        for (const BindGroupUpdateInfo& updateInfo : updateInfos)
        {
            size_t cursor = 0;
            while (_collectDescriptorWrites(batch, groupLayout, VK_NULL_HANDLE, updateInfo, cursor))
            {
                const VkPushDescriptorSetInfo pushInfo{
                    .sType = VK_STRUCTURE_TYPE_PUSH_DESCRIPTOR_SET_INFO_KHR,
                    .stageFlags = VK_SHADER_STAGE_ALL,
                    .layout = pipelineLayout->handle,
                    .set = firstGroup,
                    .descriptorWriteCount = batch.count,
                    .pDescriptorWrites = batch.writes,
                };
                vkCmdPushDescriptorSet2KHR(self->commandBuffer, &pushInfo);
            }
        }
    }

    inline static void cmdSetBindGroups(ICommandList* self, BindPoint bindPoint, TL::Span<const BindGroupBindingInfo> bindGroups)
    {
        IPipelineLayout* pipelineLayout = (IPipelineLayout*)self->pipelineLayout;
        VkPipelineBindPoint vkBindPoint = _convertBindPoint(bindPoint);

        TL_ASSERT(bindGroups.size() <= Limits::DescriptorSets, "Too many descriptor sets in one bind");
        size_t dynamicOffsetCount = 0;
        for (const auto& bindingInfo : bindGroups)
            dynamicOffsetCount += bindingInfo.dynamicOffsets.size();
        TL_ASSERT(dynamicOffsetCount <= Limits::DescriptorBatch, "Too many dynamic descriptor offsets in one bind");

        TL::InlineVector<VkDescriptorSet, Limits::DescriptorSets> descriptorSets;
        TL::InlineVector<uint32_t, Limits::DescriptorBatch> dynamicOffsets;

        for (const auto& bindingInfo : bindGroups)
        {
            auto bindGroup = (IBindGroup*)bindingInfo.bindGroup;
            descriptorSets.push_back(bindGroup->descriptorSet);
            for (uint32_t offset : bindingInfo.dynamicOffsets)
            {
                dynamicOffsets.push_back(offset);
            }
        }

        vkCmdBindDescriptorSets(self->commandBuffer, vkBindPoint, pipelineLayout->handle, 0, (uint32_t)descriptorSets.size(), descriptorSets.data(), (uint32_t)dynamicOffsets.size(), dynamicOffsets.data());
    }

    inline static void cmdBindGraphicsPipeline(ICommandList* self, const GraphicsPipeline* pipelineState)
    {
        if (pipelineState == nullptr)
        {
            self->isGraphicsPipelineBound = false;
            return;
        }

        self->isGraphicsPipelineBound = true;
        IGraphicsPipeline* pipeline = (IGraphicsPipeline*)(pipelineState);
        self->pipelineLayout = pipeline->layout;
        IPipelineLayout* pipelineLayout = (IPipelineLayout*)self->pipelineLayout;
        self->pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;

        vkCmdBindPipeline(self->commandBuffer, self->pipelineBindPoint, pipeline->handle);
    }

    inline static void cmdBindComputePipeline(ICommandList* self, const ComputePipeline* pipelineState)
    {
        if (pipelineState == nullptr)
        {
            self->isComputePipelineBound = false;
            return;
        }

        self->isComputePipelineBound = true;
        IComputePipeline* pipeline = (IComputePipeline*)(pipelineState);
        self->pipelineLayout = pipeline->layout;
        IPipelineLayout* pipelineLayout = (IPipelineLayout*)self->pipelineLayout;
        self->pipelineBindPoint = VK_PIPELINE_BIND_POINT_COMPUTE;

        vkCmdBindPipeline(self->commandBuffer, self->pipelineBindPoint, pipeline->handle);
    }

    inline static void cmdBindRayTracingPipeline(ICommandList* self, const RayTracingPipeline* pipelineState)
    {
        if (pipelineState == nullptr)
            return;

        IRayTracingPipeline* pipeline = (IRayTracingPipeline*)(pipelineState);
        self->pipelineLayout = pipeline->layout;
        self->pipelineBindPoint = VK_PIPELINE_BIND_POINT_RAY_TRACING_KHR;

        vkCmdBindPipeline(self->commandBuffer, self->pipelineBindPoint, pipeline->handle);
    }

    inline static void cmdSetViewport(ICommandList* self, float offsetX, float offsetY, float width, float height, float minDepth, float maxDepth)
    {
        // Flip the viewport so Vulkan NDC is consitant with other APIs
        VkViewport vkViewport{
            .x = offsetX,
            .y = offsetY + height,
            .width = width,
            .height = -height,
            .minDepth = minDepth,
            .maxDepth = maxDepth,
        };
        vkCmdSetViewport(self->commandBuffer, 0, 1, &vkViewport);
        self->hasViewportSet = true;
    }

    inline static void cmdSetScissor(ICommandList* self, int32_t offsetX, int32_t offsetY, uint32_t width, uint32_t height)
    {
        VkRect2D vkScissor{
            .offset = {offsetX, offsetY},
            .extent = {width, height},
        };
        vkCmdSetScissor(self->commandBuffer, 0, 1, &vkScissor);
        self->hasScissorSet = true;
    }

    inline static void cmdBindVertexBuffers(ICommandList* self, uint32_t firstBinding, TL::Span<const BufferBindingInfo> vertexBuffers)
    {
        constexpr size_t MaxVertexBuffers = 16;

        VkBuffer buffers[MaxVertexBuffers];
        VkDeviceSize offsets[MaxVertexBuffers];

        size_t vertexBufferCount = vertexBuffers.size();
        TL_ASSERT(vertexBufferCount <= MaxVertexBuffers, "Vertex buffer count exceeds MaxVertexBuffers!");

        for (size_t i = 0; i < vertexBufferCount; ++i)
        {
            const auto& bindingInfo = vertexBuffers[i];
            auto buffer = (IBuffer*)(bindingInfo.buffer);

            buffers[i] = buffer->handle;
            offsets[i] = bindingInfo.offset;
        }

        vkCmdBindVertexBuffers(self->commandBuffer, firstBinding, static_cast<uint32_t>(vertexBufferCount), buffers, offsets);
        self->hasVertexBuffer = true;
    }

    inline static void cmdBindIndexBuffer(ICommandList* self, const BufferBindingInfo& indexBuffer, IndexType indexType)
    {
        auto buffer = (IBuffer*)(indexBuffer.buffer);
        vkCmdBindIndexBuffer(self->commandBuffer, buffer->handle, indexBuffer.offset, indexType == IndexType::uint32 ? VK_INDEX_TYPE_UINT32 : VK_INDEX_TYPE_UINT16);
        self->hasIndexBuffer = true;
    }

    inline static void cmdDraw(ICommandList* self, uint32_t vertexCount, uint32_t instanceCount, uint32_t firstVertex, uint32_t firstInstance)
    {
        TL_ASSERT(self->isGraphicsPipelineBound && self->hasViewportSet);
        vkCmdDraw(self->commandBuffer, vertexCount, instanceCount, firstVertex, firstInstance);
    }

    inline static void cmdDrawIndexed(ICommandList* self, uint32_t indexCount, uint32_t instanceCount, uint32_t firstIndex, int32_t vertexOffset, uint32_t firstInstance)
    {
        TL_ASSERT(self->isGraphicsPipelineBound && self->hasViewportSet && self->hasScissorSet);
        vkCmdDrawIndexed(self->commandBuffer, indexCount, instanceCount, firstIndex, vertexOffset, firstInstance);
    }

    inline static void cmdDrawMeshTasks(ICommandList* self, uint32_t x, uint32_t y, uint32_t z)
    {
        vkCmdDrawMeshTasksEXT(self->commandBuffer, x, y, z);
    }

    inline static void cmdDrawIndirect(ICommandList* self, const BufferBindingInfo& argumentBuffer, const BufferBindingInfo& countBuffer, uint32_t maxDrawCount, uint32_t stride)
    {
        TL_ASSERT(self->isGraphicsPipelineBound && self->hasViewportSet && self->hasScissorSet);
        auto cmdBuffer = (IBuffer*)(argumentBuffer.buffer);

        if (countBuffer.buffer != nullptr)
        {
            auto countBuf = (IBuffer*)(countBuffer.buffer);
            vkCmdDrawIndirectCount(self->commandBuffer, cmdBuffer->handle, argumentBuffer.offset, countBuf->handle, countBuffer.offset, maxDrawCount, stride);
        }
        else
        {
            vkCmdDrawIndirect(self->commandBuffer, cmdBuffer->handle, argumentBuffer.offset, maxDrawCount, stride);
        }
    }

    inline static void cmdDrawIndexedIndirect(ICommandList* self, const BufferBindingInfo& argumentBuffer, const BufferBindingInfo& countBuffer, uint32_t maxDrawCount, uint32_t stride)
    {
        TL_ASSERT(self->isGraphicsPipelineBound && self->hasViewportSet && self->hasScissorSet && self->hasVertexBuffer && self->hasIndexBuffer);
        auto cmdBuffer = (IBuffer*)(argumentBuffer.buffer);

        if (countBuffer.buffer != nullptr)
        {
            auto countBuf = (IBuffer*)(countBuffer.buffer);
            vkCmdDrawIndexedIndirectCount(self->commandBuffer, cmdBuffer->handle, argumentBuffer.offset, countBuf->handle, countBuffer.offset, maxDrawCount, stride);
        }
        else
        {
            vkCmdDrawIndexedIndirect(self->commandBuffer, cmdBuffer->handle, argumentBuffer.offset, maxDrawCount, stride);
        }
    }

    inline static void cmdDrawMeshTasksIndirect(ICommandList* self, const BufferBindingInfo& argumentBuffer, const BufferBindingInfo& countBuffer, uint32_t drawNum, uint32_t stride)
    {
        auto cmdBuffer = (IBuffer*)(argumentBuffer.buffer);

        if (countBuffer.buffer != nullptr)
        {
            auto countBuf = (IBuffer*)(countBuffer.buffer);

            vkCmdDrawMeshTasksIndirectCountEXT(
                self->commandBuffer,
                cmdBuffer->handle,
                argumentBuffer.offset,
                countBuf->handle,
                countBuffer.offset,
                drawNum,
                stride);
        }
        else
        {
            vkCmdDrawMeshTasksIndirectEXT(self->commandBuffer, cmdBuffer->handle, argumentBuffer.offset, drawNum, stride);
        }
    }

    inline static void cmdDispatch(ICommandList* self, uint32_t x, uint32_t y, uint32_t z)
    {
        TL_ASSERT(self->isComputePipelineBound);
        vkCmdDispatch(self->commandBuffer, x, y, z);
    }

    inline static void cmdDispatchIndirect(ICommandList* self, const BufferBindingInfo& argumentBuffer)
    {
        TL_ASSERT(self->isComputePipelineBound);
        auto cmdBuffer = (IBuffer*)(argumentBuffer.buffer);
        vkCmdDispatchIndirect(self->commandBuffer, cmdBuffer->handle, argumentBuffer.offset);
    }

    inline static void cmdDispatchRays(ICommandList* self, const DispatchRaysInfo& dispatchRaysDesc)
    {
        VkStridedDeviceAddressRegionKHR raygen = _convertStridedDeviceAddressRegion(dispatchRaysDesc.raygenShader);
        VkStridedDeviceAddressRegionKHR miss = _convertStridedDeviceAddressRegion(dispatchRaysDesc.missShaders);
        VkStridedDeviceAddressRegionKHR hit = _convertStridedDeviceAddressRegion(dispatchRaysDesc.hitShaderGroups);
        VkStridedDeviceAddressRegionKHR callable = _convertStridedDeviceAddressRegion(dispatchRaysDesc.callableShaders);
        vkCmdTraceRaysKHR(self->commandBuffer, &raygen, &miss, &hit, &callable, dispatchRaysDesc.x, dispatchRaysDesc.y, dispatchRaysDesc.z);
    }

    inline static void cmdDispatchRaysIndirect(ICommandList* self, const BufferBindingInfo& argumentBuffer)
    {
        auto cmdBuffer = (IBuffer*)(argumentBuffer.buffer);
        VkDeviceAddress indirectDeviceAddress = cmdBuffer->address + argumentBuffer.offset;
        vkCmdTraceRaysIndirect2KHR(self->commandBuffer, indirectDeviceAddress);
    }

    inline static void cmdCopyBuffer(ICommandList* self, const Buffer* srcBuffer, uint64_t srcOffset, const Buffer* dstBuffer, uint64_t dstOffset, uint64_t size)
    {
        auto src = (const IBuffer*)(srcBuffer);
        auto dst = (const IBuffer*)(dstBuffer);

        VkBufferCopy bufferCopy{
            .srcOffset = srcOffset,
            .dstOffset = dstOffset,
            .size = size,
        };
        vkCmdCopyBuffer(self->commandBuffer, src->handle, dst->handle, 1, &bufferCopy);
    }

    inline static void cmdCopyImage(ICommandList* self, const ImageCopyInfo& srcImage, const ImageCopyInfo& dstImage, const Size3D& size)
    {
        auto src = (const IImage*)(srcImage.image);
        auto dst = (const IImage*)(dstImage.image);

        VkImageCopy imageCopy{
            .srcSubresource = _convertSubresourceLayers(srcImage, src->format),
            .srcOffset = _convertOffset3D(srcImage.offset),
            .dstSubresource = _convertSubresourceLayers(dstImage, dst->format),
            .dstOffset = _convertOffset3D(dstImage.offset),
            .extent = _convertExtent3D(size),
        };
        vkCmdCopyImage(self->commandBuffer, src->handle, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, dst->handle, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &imageCopy);
    }

    inline static void cmdCopyImageToBuffer(ICommandList* self, const ImageCopyInfo& srcImage, const ImageMemoryLayout& layout, const Buffer* dstBuffer)
    {
        auto image = (const IImage*)(srcImage.image);
        auto buffer = (const IBuffer*)(dstBuffer);

        VkExtent3D mipExtent{
            .width = std::max(1u, image->size.width >> srcImage.mipLevel),
            .height = std::max(1u, image->size.height >> srcImage.mipLevel),
            .depth = std::max(1u, image->size.depth >> srcImage.mipLevel),
        };
        VkBufferImageCopy bufferImageCopy{
            .bufferOffset = layout.offset,
            .bufferRowLength = 0,   // 0 = tightly packed (rows = imageExtent.width texels)
            .bufferImageHeight = 0, // 0 = tightly packed (slices = imageExtent.height rows)
            .imageSubresource = _convertSubresourceLayers(srcImage, image->format),
            .imageOffset = _convertOffset3D(srcImage.offset),
            .imageExtent = mipExtent,
        };
        vkCmdCopyImageToBuffer(self->commandBuffer, image->handle, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, buffer->handle, 1, &bufferImageCopy);
    }

    inline static void cmdCopyBufferToImage(ICommandList* self, const Buffer* srcBuffer, const ImageCopyInfo& dstImage, const ImageMemoryLayout& layout)
    {
        auto buffer = (const IBuffer*)(srcBuffer);
        auto image = (const IImage*)(dstImage.image);

        VkExtent3D mipExtent{
            .width = std::max(1u, image->size.width >> dstImage.mipLevel),
            .height = std::max(1u, image->size.height >> dstImage.mipLevel),
            .depth = std::max(1u, image->size.depth >> dstImage.mipLevel),
        };
        VkBufferImageCopy bufferImageCopy{
            .bufferOffset = layout.offset,
            .bufferRowLength = 0,   // 0 = tightly packed (rows = imageExtent.width texels)
            .bufferImageHeight = 0, // 0 = tightly packed (slices = imageExtent.height rows)
            .imageSubresource = _convertSubresourceLayers(dstImage, image->format),
            .imageOffset = _convertOffset3D(dstImage.offset),
            .imageExtent = mipExtent,
        };
        vkCmdCopyBufferToImage(self->commandBuffer, buffer->handle, image->handle, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &bufferImageCopy);
    }

    inline static void cmdCopyAccelerationStructure(ICommandList* self, AccelerationStructure* dst, const AccelerationStructure* src, CopyMode copyMode)
    {
        TL_UNREACHABLE();
    }

    inline static void cmdCopyMicromap(ICommandList* self, Micromap* dst, const Micromap* src, CopyMode copyMode)
    {
        TL_UNREACHABLE();
    }

    inline static void cmdBuildTlas(ICommandList* self, TL::Span<const TlasBuildInfo> buildInfos)
    {
        TL_ASSERT(buildInfos.size() <= Limits::AccelerationStructures, "Too many TLAS builds in one command");
        TL::InlineVector<VkAccelerationStructureGeometryKHR, Limits::AccelerationStructures> geometries;
        TL::InlineVector<VkAccelerationStructureBuildGeometryInfoKHR, Limits::AccelerationStructures> geometryInfos;
        TL::InlineVector<VkAccelerationStructureBuildRangeInfoKHR, Limits::AccelerationStructures> rangeInfos;
        TL::InlineVector<const VkAccelerationStructureBuildRangeInfoKHR*, Limits::AccelerationStructures> pRangeInfos;

        geometries.resize(buildInfos.size());
        geometryInfos.resize(buildInfos.size());
        rangeInfos.resize(buildInfos.size());
        pRangeInfos.resize(buildInfos.size());

        for (size_t i = 0; i < buildInfos.size(); ++i)
        {
            const auto& info = buildInfos[i];
            auto* dstAS = (IAccelerationStructure*)info.dst;
            auto* srcAS = (IAccelerationStructure*)info.src;
            auto* instanceBuf = (const IBuffer*)info.instanceBuffer;
            auto* scratchBuf = (const IBuffer*)info.scratchBuffer;

            geometries[i] = VkAccelerationStructureGeometryKHR{
                .sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_KHR,
                .pNext = nullptr,
                .geometryType = VK_GEOMETRY_TYPE_INSTANCES_KHR,
                .geometry = {
                    .instances = {
                        .sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_INSTANCES_DATA_KHR,
                        .pNext = nullptr,
                        .arrayOfPointers = VK_FALSE,
                        .data = {.deviceAddress = instanceBuf->address + info.instanceBufferOffset},
                    },
                },
                .flags = {},
            };

            geometryInfos[i] = VkAccelerationStructureBuildGeometryInfoKHR{
                .sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_BUILD_GEOMETRY_INFO_KHR,
                .pNext = nullptr,
                .type = VK_ACCELERATION_STRUCTURE_TYPE_TOP_LEVEL_KHR,
                .flags = dstAS->buildFlags,
                .mode = srcAS ? VK_BUILD_ACCELERATION_STRUCTURE_MODE_UPDATE_KHR : VK_BUILD_ACCELERATION_STRUCTURE_MODE_BUILD_KHR,
                .srcAccelerationStructure = srcAS ? srcAS->handle : VK_NULL_HANDLE,
                .dstAccelerationStructure = dstAS->handle,
                .geometryCount = 1,
                .pGeometries = &geometries[i],
                .ppGeometries = nullptr,
                .scratchData = {.deviceAddress = scratchBuf->address + info.scratchBufferOffset},
            };

            rangeInfos[i] = VkAccelerationStructureBuildRangeInfoKHR{
                .primitiveCount = info.instanceCount,
                .primitiveOffset = 0,
                .firstVertex = 0,
                .transformOffset = 0,
            };
            pRangeInfos[i] = &rangeInfos[i];
        }

        vkCmdBuildAccelerationStructuresKHR(self->commandBuffer, (uint32_t)geometryInfos.size(), geometryInfos.data(), pRangeInfos.data());
    }

    inline static void cmdBuildBlas(ICommandList* self, TL::Span<const BlasBuildInfo> buildInfos)
    {
        TL_ASSERT(buildInfos.size() <= Limits::AccelerationStructures, "Too many BLAS builds in one command");
        TL::InlineVector<VkAccelerationStructureGeometryKHR, Limits::AccelerationGeometries> geometries;
        TL::InlineVector<VkAccelerationStructureBuildRangeInfoKHR, Limits::AccelerationGeometries> rangeInfos;
        TL::InlineVector<VkAccelerationStructureBuildGeometryInfoKHR, Limits::AccelerationStructures> geometryInfos;
        TL::InlineVector<const VkAccelerationStructureBuildRangeInfoKHR*, Limits::AccelerationStructures> pRangeInfos;

        uint32_t totalGeometries = 0;
        for (const auto& info : buildInfos)
            totalGeometries += (uint32_t)info.geometries.size();
        TL_ASSERT(totalGeometries <= Limits::AccelerationGeometries, "Too many BLAS geometries in one command");

        geometries.reserve(totalGeometries);
        rangeInfos.reserve(totalGeometries);
        geometryInfos.resize(buildInfos.size());
        pRangeInfos.resize(buildInfos.size());

        for (size_t i = 0; i < buildInfos.size(); ++i)
        {
            const auto& info = buildInfos[i];
            auto* dstAS = (IAccelerationStructure*)info.dst;
            auto* srcAS = (IAccelerationStructure*)info.src;
            auto* scratchBuf = (const IBuffer*)info.scratchBuffer;

            uint32_t firstGeometryIndex = (uint32_t)geometries.size();

            for (uint32_t g = 0; g < (uint32_t)info.geometries.size(); ++g)
            {
                const auto& geom = info.geometries[g];
                geometries.push_back(_convertGeometryData(geom));

                uint32_t primitiveCount = 0;
                if (geom.geometryType == GeometryType::Triangles)
                    primitiveCount = (geom.indexCount > 0 ? geom.indexCount : geom.count) / 3;
                else
                    primitiveCount = geom.count;

                rangeInfos.push_back(VkAccelerationStructureBuildRangeInfoKHR{
                    .primitiveCount = primitiveCount,
                    .primitiveOffset = 0,
                    .firstVertex = 0,
                    .transformOffset = 0,
                });
            }

            geometryInfos[i] = VkAccelerationStructureBuildGeometryInfoKHR{
                .sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_BUILD_GEOMETRY_INFO_KHR,
                .pNext = nullptr,
                .type = VK_ACCELERATION_STRUCTURE_TYPE_BOTTOM_LEVEL_KHR,
                .flags = dstAS->buildFlags,
                .mode = srcAS ? VK_BUILD_ACCELERATION_STRUCTURE_MODE_UPDATE_KHR : VK_BUILD_ACCELERATION_STRUCTURE_MODE_BUILD_KHR,
                .srcAccelerationStructure = srcAS ? srcAS->handle : VK_NULL_HANDLE,
                .dstAccelerationStructure = dstAS->handle,
                .geometryCount = (uint32_t)info.geometries.size(),
                .pGeometries = geometries.data() + firstGeometryIndex,
                .ppGeometries = nullptr,
                .scratchData = {.deviceAddress = scratchBuf->address + info.scratchBufferOffset},
            };

            pRangeInfos[i] = rangeInfos.data() + firstGeometryIndex;
        }

        vkCmdBuildAccelerationStructuresKHR(self->commandBuffer, (uint32_t)geometryInfos.size(), geometryInfos.data(), pRangeInfos.data());
    }

    inline static void cmdBuildMicromaps(ICommandList* self, TL::Span<const MicromapBuildInfo> buildInfos)
    {
        TL_UNREACHABLE();
    }

    inline static void cmdClearBuffer(ICommandList* self, const BufferBindingInfo& buffer)
    {
        vkCmdFillBuffer(self->commandBuffer, ((IBuffer*)buffer.buffer)->handle, buffer.offset, buffer.range == 0 ? VK_WHOLE_SIZE : buffer.range, 0);
    }

    inline static void cmdWriteAccelerationStructuresSizes(ICommandList* self, TL::Span<const AccelerationStructure*> accelerationStructures, QueryPool* _queryPool, uint32_t queryPoolOffset)
    {
        IQueryPool* queryPool = (IQueryPool*)_queryPool;
        TL_ASSERT(accelerationStructures.size() <= Limits::AccelerationStructures, "Too many acceleration structures in one query command");
        TL::InlineVector<VkAccelerationStructureKHR, Limits::AccelerationStructures> asHandles;
        for (const auto* as : accelerationStructures)
        {
            auto vkAS = (IAccelerationStructure*)as;
            asHandles.push_back(vkAS->handle);
        }
        vkCmdWriteAccelerationStructuresPropertiesKHR(self->commandBuffer, (uint32_t)asHandles.size(), asHandles.data(), VK_QUERY_TYPE_ACCELERATION_STRUCTURE_COMPACTED_SIZE_KHR, queryPool->handle, queryPoolOffset);
    }

    inline static void cmdWriteMicromapsSizes(ICommandList* self, TL::Span<const Micromap*> micromaps, QueryPool* _queryPool, uint32_t queryPoolOffset)
    {
        IQueryPool* queryPool = (IQueryPool*)_queryPool;
        TL_ASSERT(micromaps.size() <= Limits::AccelerationStructures, "Too many micromaps in one query command");
        TL::InlineVector<VkMicromapEXT, Limits::AccelerationStructures> micromapHandles;
        for (const auto* micromap : micromaps)
        {
            auto vkMicromap = (IMicromap*)micromap;
            micromapHandles.push_back(vkMicromap->handle);
        }
        vkCmdWriteMicromapsPropertiesEXT(self->commandBuffer, (uint32_t)micromapHandles.size(), micromapHandles.data(), VK_QUERY_TYPE_MICROMAP_COMPACTED_SIZE_EXT, queryPool->handle, queryPoolOffset);
    }

    inline static void cmdResetQueries(ICommandList* self, QueryPool* queryPool, uint32_t first, uint32_t count)
    {
        vkCmdResetQueryPool(self->commandBuffer, ((IQueryPool*)queryPool)->handle, first, count);
    }

    inline static void cmdWriteTimestamp(ICommandList* self, QueryPool* queryPool, uint32_t index)
    {
        vkCmdWriteTimestamp2(self->commandBuffer, VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, ((IQueryPool*)queryPool)->handle, index);
    }

    inline static void cmdBeginQuery(ICommandList* self, QueryPool* queryPool, uint32_t index)
    {
        TL_ASSERT(((IQueryPool*)queryPool)->type == VK_QUERY_TYPE_PIPELINE_STATISTICS && "BeginQuery needs a pipeline statistics query pool");
        vkCmdBeginQuery(self->commandBuffer, ((IQueryPool*)queryPool)->handle, index, 0);
    }

    inline static void cmdEndQuery(ICommandList* self, QueryPool* queryPool, uint32_t index)
    {
        vkCmdEndQuery(self->commandBuffer, ((IQueryPool*)queryPool)->handle, index);
    }

    inline static void cmdResolveQueries(ICommandList* self, QueryPool* _queryPool, uint32_t first, uint32_t count, Buffer* dst, uint64_t dstOffset)
    {
        auto queryPool = (IQueryPool*)_queryPool;
        uint64_t stride = queryPool->type == VK_QUERY_TYPE_PIPELINE_STATISTICS ? sizeof(PipelineStatistics) : sizeof(uint64_t);
        vkCmdCopyQueryPoolResults(self->commandBuffer, queryPool->handle, first, count, ((IBuffer*)dst)->handle, dstOffset, stride, VK_QUERY_RESULT_64_BIT | VK_QUERY_RESULT_WAIT_BIT);

        VkMemoryBarrier2 toHost{
            .sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER_2,
            .pNext = nullptr,
            .srcStageMask = VK_PIPELINE_STAGE_2_COPY_BIT,
            .srcAccessMask = VK_ACCESS_2_TRANSFER_WRITE_BIT,
            .dstStageMask = VK_PIPELINE_STAGE_2_HOST_BIT,
            .dstAccessMask = VK_ACCESS_2_HOST_READ_BIT,
        };
        VkDependencyInfo dependencyInfo{
            .sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO,
            .pNext = nullptr,
            .memoryBarrierCount = 1,
            .pMemoryBarriers = &toHost,
        };
        vkCmdPipelineBarrier2(self->commandBuffer, &dependencyInfo);
    }

    ////////////////////////////////////////////////////////////////////////////////////////////////////////////
    // IDevice
    ////////////////////////////////////////////////////////////////////////////////////////////////////////////

    inline static void deviceWaitIdle(IDevice* self)
    {
        vkDeviceWaitIdle(self->m_device);
    }

    inline static BackendType deviceGetBackend(IDevice* self)
    {
        return self->m_backend;
    }

    inline static DeviceFeatures deviceGetFeatures(IDevice* self)
    {
        return self->m_features;
    }

    inline static DeviceLimits deviceGetLimits(IDevice* self)
    {
        return self->m_limits;
    }

    inline static uint64_t deviceGarbageCollect(IDevice* self, uint64_t graphicsTimeline)
    {
        (void)graphicsTimeline;
        uint64_t completedValue = 0;
        IQueue* graphicsQueue = self->_getQueue(QueueType::Graphics);
        VK_CHECK(vkGetSemaphoreCounterValue(self->m_device, graphicsQueue->m_submissionTimeline, &completedValue));
        self->m_destroyQueue._flush(self, completedValue);
        return completedValue;
    }

    inline static uint64_t deviceGetNativeHandle(IDevice* self, NativeHandleType type, uint64_t _resource)
    {
        switch (type)
        {
        case NativeHandleType::None: return 0;
        case NativeHandleType::Device: return (uint64_t)((IDevice*)_resource)->m_device;
        case NativeHandleType::CommandList: return (uint64_t)((ICommandList*)_resource)->commandBuffer;
        case NativeHandleType::Buffer: return (uint64_t)((IBuffer*)_resource)->handle;
        case NativeHandleType::Image: return (uint64_t)((IImage*)_resource)->handle;
        case NativeHandleType::ImageView: return (uint64_t)((IImageView*)_resource)->handle;
        case NativeHandleType::Sampler: return (uint64_t)((ISampler*)_resource)->handle;
        case NativeHandleType::ShaderModule: return (uint64_t)((IShaderModule*)_resource)->m_shaderModule;
        case NativeHandleType::Pipeline: return (uint64_t)((IGraphicsPipeline*)_resource)->handle;
        case NativeHandleType::PipelineLayout: return (uint64_t)((IPipelineLayout*)_resource)->handle;
        case NativeHandleType::BindGroupLayout: return (uint64_t)((IBindGroupLayout*)_resource)->handle;
        case NativeHandleType::BindGroup: return (uint64_t)((IBindGroup*)_resource)->descriptorSet;
        case NativeHandleType::Swapchain: return (uint64_t)((ISwapchain*)_resource)->m_swapchain;
        default: TL_UNREACHABLE_MSG("Unknown NativeHandleType");
        }
        return 0;
    }

    inline static Queue* deviceGetQueue(IDevice* self, QueueType queueType)
    {
        return &self->m_queue[(int)queueType];
    }

    inline static uint64_t bufferGetDeviceAddress(IDevice* self, Buffer* _buffer)
    {
        IBuffer* buffer = (IBuffer*)_buffer;
        TL_ASSERT(buffer->address != 0, "Buffer is not shader addressable");
        return buffer->address;
    }

    inline static void bufferFlush(IDevice* self, Buffer* _buffer, uint64_t offset, uint64_t sizeBytes)
    {
        // HostMapped only requires HOST_VISIBLE; VMA skips the flush when the memory turns out coherent.
        IBuffer* buffer = (IBuffer*)_buffer;
        vmaFlushAllocation(self->m_deviceAllocator, buffer->allocation, offset, sizeBytes == 0 ? VK_WHOLE_SIZE : sizeBytes);
    }

    inline static uint64_t accelerationStructureGetDeviceAddress(IDevice* self, AccelerationStructure* handle)
    {
        return ((IAccelerationStructure*)handle)->address;
    }

    inline static AccelerationStructureSizesInfo accelerationStructureGetSizesInfo(IDevice* self, AccelerationStructure* handle)
    {
        return ((IAccelerationStructure*)handle)->sizes;
    }

    inline static uint64_t fenceGetValue(IDevice* self, Fence* _fence)
    {
        IFence* fence = (IFence*)_fence;

        uint64_t value;
        VK_CHECK(vkGetSemaphoreCounterValue(self->m_device, fence->semaphore, &value));
        return value;
    }

    ////////////////////////////////////////////////////////////////////////////////////////////////////////////
    // Platform
    ////////////////////////////////////////////////////////////////////////////////////////////////////////////

    inline static void _createSurface(IDevice& device, const SwapchainCreateInfo& createInfo, VkSurfaceKHR& outSurface)
    {
#ifdef VK_USE_PLATFORM_WIN32_KHR
        VkWin32SurfaceCreateInfoKHR win32SurfaceCI{
            .sType = VK_STRUCTURE_TYPE_WIN32_SURFACE_CREATE_INFO_KHR,
            .pNext = nullptr,
            .flags = 0,
            .hinstance = static_cast<HINSTANCE>(createInfo.win32Window.hinstance),
            .hwnd = static_cast<HWND>(createInfo.win32Window.hwnd),
        };
        VK_CHECK(vkCreateWin32SurfaceKHR(device.m_instance, &win32SurfaceCI, nullptr, &outSurface));
#endif
#ifdef VK_USE_PLATFORM_ANDROID_KHR
        VkAndroidSurfaceCreateInfoKHR androidSurfaceCI{
            .sType = VK_STRUCTURE_TYPE_ANDROID_SURFACE_CREATE_INFO_KHR,
            .pNext = nullptr,
            .flags = 0,
            .window = static_cast<ANativeWindow*>(createInfo.androidWindow.window),
        };
        VK_CHECK(vkCreateAndroidSurfaceKHR(device.m_instance, &androidSurfaceCI, nullptr, &outSurface));
#endif

        IQueue* queue = device._getQueue(QueueType::Graphics);
        VkBool32 surfaceSupportPresent = VK_FALSE;
        VK_CHECK(vkGetPhysicalDeviceSurfaceSupportKHR(device.m_physicalDevice, queue->m_familyIndex, outSurface, &surfaceSupportPresent));
        TL_ASSERT(surfaceSupportPresent == VK_TRUE, "Graphics queue family can't present to this surface");
    }
} // namespace neon::gpu::vulkan
