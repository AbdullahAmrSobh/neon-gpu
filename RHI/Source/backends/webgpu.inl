#pragma once

#include <neon-gpu/neon-gpu.h>

#include <TL/Allocator/Allocator.hpp>
#include <TL/Assert.hpp>
#include <TL/Containers/InlineVector.hpp>
#include <TL/Containers/String.hpp>
#include <TL/Containers/Vector.hpp>
#include <TL/Log.hpp>

#include <webgpu/webgpu.h>

#include <algorithm>
#include <atomic>
#include <cstdint>
#include <cstdlib>
#include <cstring>

namespace neon::gpu::webgpu
{
    inline constexpr size_t MaxCommandListsPerPool = 64;
    inline constexpr size_t MaxBindingsPerGroup = 32;
    inline constexpr size_t MaxBindGroupsPerPipeline = 8;
    inline constexpr size_t MaxVertexBuffers = 16;
    inline constexpr size_t MaxVertexAttributesPerBuffer = 16;
    inline constexpr size_t MaxColorAttachments = 8;
    inline constexpr size_t MaxSubmittedCommandLists = 64;

    struct IDevice;
    struct ICommandList;

    struct IFence : Fence
    {
        std::atomic_uint64_t value = 0;
    };

    struct IBindGroupLayout : BindGroupLayout
    {
        WGPUBindGroupLayout handle = nullptr;
        TL::InlineVector<BindingType, MaxBindingsPerGroup> bindingTypes;
    };

    struct IBindGroup : BindGroup
    {
        WGPUBindGroup handle = nullptr;
        IBindGroupLayout* layout = nullptr;
        TL::Vector<WGPUBindGroupEntry> entries; // one per binding, sized to the layout
        TL::String label; // owned: Update() recreates the group long after the create info is gone
    };

    struct IShaderModule : ShaderModule
    {
        WGPUShaderModule handle = nullptr;
    };

    struct IPipelineLayout : PipelineLayout
    {
        WGPUPipelineLayout handle = nullptr;
    };

    struct IGraphicsPipeline : GraphicsPipeline
    {
        WGPURenderPipeline handle = nullptr;
        IPipelineLayout* layout = nullptr;
    };

    struct IComputePipeline : ComputePipeline
    {
        WGPUComputePipeline handle = nullptr;
        IPipelineLayout* layout = nullptr;
    };

    struct IRayTracingPipeline : RayTracingPipeline
    {
    };

    struct IQueryPool : QueryPool
    {
        WGPUQuerySet handle = nullptr;
    };

    struct IBuffer : Buffer
    {
        WGPUBuffer handle = nullptr;
        size_t size = 0;

        // WebGPU cannot map a buffer the GPU uses, so a mapping is a CPU block covering the mapped range (widened to
        // whole words, as queue writes require) that Flush/Unmap upload. One mapping at a time.
        uint8_t* mappedData = nullptr;
        uint64_t mappedOffset = 0;
        uint64_t mappedSize = 0;
        bool hostMapped = false;
    };

    struct IImage : Image
    {
        WGPUTexture handle = nullptr;
        Size3D size = {};
        ImageType type = ImageType::None;
        ImageSubresourceRange subresources = {};
        Format format = Format::Unknown;
        bool ownsTexture = false; // False for the swapchain's surface texture, which is only released.
    };

    struct IImageView : ImageView
    {
        WGPUTextureView handle = nullptr;
        Format format = Format::Unknown;
        ImageSubresourceRange subresource = {};
    };

    struct ISampler : Sampler
    {
        WGPUSampler handle = nullptr;
    };

    struct IAccelerationStructure : AccelerationStructure
    {
    };

    struct IMicromap : Micromap
    {
    };

    struct ISwapchain : Swapchain
    {
        WGPUSurface surface = nullptr;
        WGPUSurfaceTexture surfaceTexture = {};
        IImage image;
        IImageView view;
        SwapchainConfigureInfo configuration = {};
    };

    struct ICommandPool : gpu::CommandPool
    {
        IDevice* device = nullptr;
        TL::InlineVector<ICommandList*, MaxCommandListsPerPool> commandLists;
    };

    // What a command list is recording: a render pass, a compute pass, or transfer commands outside passes.
    enum class PassType : uint8_t
    {
        Transfer,
        Render,
        Compute,
    };

    // Transfer commands go to the command encoder itself, so only the passes have an encoder of their own.
    struct ICommandList : gpu::CommandList
    {
        void _reset();

        IDevice* device = nullptr;
        WGPUCommandEncoder encoder = nullptr;
        WGPUCommandBuffer commandBuffer = nullptr;
        union
        {
            WGPURenderPassEncoder renderPass = nullptr;
            WGPUComputePassEncoder computePass;
        };
        PassType pass = PassType::Transfer;
    };

    struct IQueue : gpu::Queue
    {
        WGPUQueue m_queue = nullptr;
    };

    struct IDevice : gpu::Device
    {
        DeviceFeatures m_features = {};
        DeviceLimits m_limits = {};

        WGPUInstance m_instance = nullptr;
        WGPUAdapter m_adapter = nullptr;
        WGPUDevice m_device = nullptr;
        IQueue m_queue;

        // Zeroed buffer bound to buffer entries a bind group update left empty. Vulkan tolerates unwritten
        // descriptors the shader never reads; WebGPU requires every entry.
        WGPUBuffer m_placeholderBuffer = nullptr;
        static constexpr uint64_t PlaceholderBufferSize = 64 * 1024;
    };

    inline static WGPUStringView _makeStringView(const char* value, size_t length = WGPU_STRLEN)
    {
        return WGPUStringView{
            .data = value,
            .length = length,
        };
    }

    ////////////////////////////////////////////////////////////////////////////////////////////////////////////
    // Device
    ////////////////////////////////////////////////////////////////////////////////////////////////////////////

    struct AdapterRequest
    {
        WGPUAdapter adapter = nullptr;
    };

    struct DeviceRequest
    {
        WGPUDevice device = nullptr;
    };

    inline static void _onAdapterRequested(WGPURequestAdapterStatus status, WGPUAdapter adapter, WGPUStringView message, void* userdata1, void*)
    {
        auto* request = (AdapterRequest*)userdata1;
        request->adapter = adapter;
    }

    inline static void _onDeviceRequested(WGPURequestDeviceStatus status, WGPUDevice device, WGPUStringView message, void* userdata1, void*)
    {
        auto* request = (DeviceRequest*)userdata1;
        request->device = device;
    }

    inline static void _onDeviceLost(WGPUDevice const*, WGPUDeviceLostReason, WGPUStringView message, void*, void*)
    {
    }

    inline static void _onUncapturedError(WGPUDevice const*, WGPUErrorType, WGPUStringView message, void*, void*)
    {
    }

    inline static void _waitForFuture(WGPUInstance instance, WGPUFuture future)
    {
        WGPUFutureWaitInfo waitInfo{
            .future = future,
            .completed = WGPU_FALSE,
        };
        wgpuInstanceWaitAny(instance, 1, &waitInfo, UINT64_MAX);
    }

    inline static void queueBeginAnnotation(IQueue* self, const char* name, uint32_t bgra)
    {
    }

    inline static void queueEndAnnotation(IQueue* self)
    {
    }

    inline static void queueInsertAnnotation(IQueue* self, const char* name, uint32_t bgra)
    {
    }

    inline static void queueSubmit(IQueue* self, const QueueSubmitInfo& submitInfo)
    {
        TL::InlineVector<WGPUCommandBuffer, MaxSubmittedCommandLists> commandBuffers;
        for (CommandList* commandList : submitInfo.commandLists)
        {
            auto* webGPUCommandList = (ICommandList*)commandList;
            commandBuffers.push_back(webGPUCommandList->commandBuffer);
        }
        wgpuQueueSubmit(self->m_queue, commandBuffers.size(), commandBuffers.data());

        for (Swapchain* swapchain : submitInfo.presentSwapchains)
        {
            auto* webGPUSwapchain = (ISwapchain*)swapchain;
#if !defined(__EMSCRIPTEN__)
            wgpuSurfacePresent(webGPUSwapchain->surface);
#endif
        }

        for (auto signalFence : submitInfo.signalFences)
        {
            auto* fence = (IFence*)signalFence.fence;
            fence->value.store(signalFence.value, std::memory_order_release);
        }
    }

    inline static void queueWaitIdle(IQueue* self)
    {
    }

    inline static void queueWaitFence(IQueue* self, Fence* fence, uint64_t value)
    {
    }

    inline static Device* createDevice(BackendType, const ApplicationInfo& appInfo)
    {
        TL::LogInfo("RHI: initializing WebGPU device");
        auto* device = TL::constructFrom<IDevice>(TL::Context::getDefaultAllocator());
        WGPUInstanceFeatureName instanceFeature = WGPUInstanceFeatureName_TimedWaitAny;
        WGPUInstanceLimits instanceLimits{
            .nextInChain = nullptr,
            .timedWaitAnyMaxCount = 1,
        };
        WGPUInstanceDescriptor instanceDescriptor{
            .nextInChain = nullptr,
            .requiredFeatureCount = 1,
            .requiredFeatures = &instanceFeature,
            .requiredLimits = &instanceLimits,
        };
#if !defined(__EMSCRIPTEN__)
        char const* enabledToggles[]{
            "allow_unsafe_apis",
        };
        WGPUDawnTogglesDescriptor togglesDescriptor{
            .chain = WGPUChainedStruct{
                .next = nullptr,
                .sType = WGPUSType_DawnTogglesDescriptor,
            },
            .enabledToggleCount = 1,
            .enabledToggles = enabledToggles,
            .disabledToggleCount = 0,
            .disabledToggles = nullptr,
        };
        instanceDescriptor.nextInChain = &togglesDescriptor.chain;
#endif
        device->m_instance = wgpuCreateInstance(&instanceDescriptor);
        WGPURequestAdapterOptions adapterOptions{
            .nextInChain = nullptr,
            .featureLevel = WGPUFeatureLevel_Core,
            .powerPreference = WGPUPowerPreference_Undefined,
            .forceFallbackAdapter = WGPU_FALSE,
            .backendType = WGPUBackendType_Undefined,
            .compatibleSurface = nullptr,
        };

        AdapterRequest adapterRequest{
            .adapter = nullptr,
        };
        WGPURequestAdapterCallbackInfo adapterCallback{
            .nextInChain = nullptr,
            .mode = WGPUCallbackMode_WaitAnyOnly,
            .callback = _onAdapterRequested,
            .userdata1 = &adapterRequest,
            .userdata2 = nullptr,
        };
        WGPUFuture adapterFuture = wgpuInstanceRequestAdapter(device->m_instance, &adapterOptions, adapterCallback);
        _waitForFuture(device->m_instance, adapterFuture);
        device->m_adapter = adapterRequest.adapter;

        // WebGPU devices get the spec's conservative default limits and no optional features
        // unless asked; take everything the adapter offers (e.g. >256 MB buffers, more storage
        // buffers per stage, indirect-first-instance).
        WGPULimits adapterLimits{};
        wgpuAdapterGetLimits(device->m_adapter, &adapterLimits);
        WGPUSupportedFeatures adapterFeatures{};
        wgpuAdapterGetFeatures(device->m_adapter, &adapterFeatures);

        WGPUDeviceDescriptor deviceDescriptor{
            .nextInChain = nullptr,
            .label = _makeStringView(appInfo.applicationName),
            .requiredFeatureCount = adapterFeatures.featureCount,
            .requiredFeatures = adapterFeatures.features,
            .requiredLimits = &adapterLimits,
            .defaultQueue = WGPUQueueDescriptor{
                .nextInChain = nullptr,
                .label = _makeStringView("RHI WebGPU Queue"),
            },
            .deviceLostCallbackInfo = WGPUDeviceLostCallbackInfo{
                .nextInChain = nullptr,
                .mode = WGPUCallbackMode_AllowSpontaneous,
                .callback = _onDeviceLost,
                .userdata1 = device,
                .userdata2 = nullptr,
            },
            .uncapturedErrorCallbackInfo = WGPUUncapturedErrorCallbackInfo{
                .nextInChain = nullptr,
                .callback = _onUncapturedError,
                .userdata1 = device,
                .userdata2 = nullptr,
            },
        };

        DeviceRequest deviceRequest{
            .device = nullptr,
        };
        WGPURequestDeviceCallbackInfo deviceCallback{
            .nextInChain = nullptr,
            .mode = WGPUCallbackMode_WaitAnyOnly,
            .callback = _onDeviceRequested,
            .userdata1 = &deviceRequest,
            .userdata2 = nullptr,
        };
        WGPUFuture deviceFuture = wgpuAdapterRequestDevice(device->m_adapter, &deviceDescriptor, deviceCallback);
        _waitForFuture(device->m_instance, deviceFuture);
        device->m_device = deviceRequest.device;
        wgpuSupportedFeaturesFreeMembers(adapterFeatures);

        WGPULimits webLimits{
            .nextInChain = nullptr,
        };
        wgpuDeviceGetLimits(device->m_device, &webLimits);
        device->m_limits.minUniformBufferOffsetAlignment = webLimits.minUniformBufferOffsetAlignment;
        device->m_limits.minStorageBufferOffsetAlignment = webLimits.minStorageBufferOffsetAlignment;
        device->m_limits.maxMeshWorkGroupInvocations = webLimits.maxComputeInvocationsPerWorkgroup;
        device->m_limits.maxMeshWorkGroupSize[0] = webLimits.maxComputeWorkgroupSizeX;
        device->m_limits.maxMeshWorkGroupSize[1] = webLimits.maxComputeWorkgroupSizeY;
        device->m_limits.maxMeshWorkGroupSize[2] = webLimits.maxComputeWorkgroupSizeZ;

        // No ray tracing or mesh shaders in WebGPU; storage texture bindings aren't implemented yet.
        device->m_features = {};

        device->m_queue.m_queue = wgpuDeviceGetQueue(device->m_device);
        wgpuQueueSetLabel(device->m_queue.m_queue, _makeStringView("RHI WebGPU Queue"));

        WGPUBufferDescriptor placeholderDescriptor{
            .nextInChain = nullptr,
            .label = _makeStringView("RHI placeholder buffer"),
            .usage = WGPUBufferUsage_Uniform | WGPUBufferUsage_Storage,
            .size = device->PlaceholderBufferSize,
            .mappedAtCreation = WGPU_FALSE,
        };
        device->m_placeholderBuffer = wgpuDeviceCreateBuffer(device->m_device, &placeholderDescriptor);
        return device;
    }

    inline static void destroyDevice(Device* device)
    {
        auto* webGPUDevice = (IDevice*)device;
        wgpuBufferDestroy(webGPUDevice->m_placeholderBuffer);
        wgpuBufferRelease(webGPUDevice->m_placeholderBuffer);
        wgpuQueueRelease(webGPUDevice->m_queue.m_queue);
        webGPUDevice->m_queue.m_queue = nullptr;
        wgpuDeviceDestroy(webGPUDevice->m_device);
        wgpuDeviceRelease(webGPUDevice->m_device);
        wgpuAdapterRelease(webGPUDevice->m_adapter);
        wgpuInstanceRelease(webGPUDevice->m_instance);
        TL::destructFrom(TL::Context::getDefaultAllocator(), webGPUDevice);
    }

    ////////////////////////////////////////////////////////////////////////////////////////////////////////////
    // Resources
    ////////////////////////////////////////////////////////////////////////////////////////////////////////////

    inline static WGPUShaderStage _convertShaderStages(TL::Flags<ShaderStage> stages)
    {
        WGPUShaderStage result = WGPUShaderStage_None;
        if (stages & ShaderStage::Vertex) result |= WGPUShaderStage_Vertex;
        if (stages & ShaderStage::Pixel) result |= WGPUShaderStage_Fragment;
        if (stages & ShaderStage::Compute) result |= WGPUShaderStage_Compute;
        return result;
    }

    inline static WGPUBufferUsage _convertBufferUsage(TL::Flags<BufferUsage> usage)
    {
        WGPUBufferUsage result = WGPUBufferUsage_None;
        if (usage & BufferUsage::Storage) result |= WGPUBufferUsage_Storage;
        if (usage & BufferUsage::Uniform) result |= WGPUBufferUsage_Uniform;
        if (usage & BufferUsage::Vertex) result |= WGPUBufferUsage_Vertex;
        if (usage & BufferUsage::Index) result |= WGPUBufferUsage_Index;
        if (usage & BufferUsage::CopySrc) result |= WGPUBufferUsage_CopySrc;
        if (usage & BufferUsage::CopyDst) result |= WGPUBufferUsage_CopyDst;
        if (usage & BufferUsage::Indirect) result |= WGPUBufferUsage_Indirect;
        return result;
    }

    inline static WGPUTextureUsage _convertImageUsage(TL::Flags<ImageUsage> usage)
    {
        WGPUTextureUsage result = WGPUTextureUsage_None;
        if (usage & ImageUsage::ShaderResource) result |= WGPUTextureUsage_TextureBinding;
        if (usage & ImageUsage::StorageResource) result |= WGPUTextureUsage_StorageBinding;
        if (usage & ImageUsage::Color) result |= WGPUTextureUsage_RenderAttachment;
        if (usage & ImageUsage::Depth) result |= WGPUTextureUsage_RenderAttachment;
        if (usage & ImageUsage::Stencil) result |= WGPUTextureUsage_RenderAttachment;
        if (usage & ImageUsage::CopySrc) result |= WGPUTextureUsage_CopySrc;
        if (usage & ImageUsage::CopyDst) result |= WGPUTextureUsage_CopyDst;
        return result;
    }

    inline static WGPUTextureDimension _convertImageType(ImageType type)
    {
        switch (type)
        {
        case ImageType::Image1D: return WGPUTextureDimension_1D;
        case ImageType::Image2D: return WGPUTextureDimension_2D;
        case ImageType::Image3D: return WGPUTextureDimension_3D;
        default: return WGPUTextureDimension_Undefined;
        }
    }

    inline static WGPUTextureViewDimension _convertImageViewType(ImageViewType type)
    {
        switch (type)
        {
        case ImageViewType::View1D: return WGPUTextureViewDimension_1D;
        case ImageViewType::View1DArray: return WGPUTextureViewDimension_Undefined;
        case ImageViewType::View2D: return WGPUTextureViewDimension_2D;
        case ImageViewType::View2DArray: return WGPUTextureViewDimension_2DArray;
        case ImageViewType::View3D: return WGPUTextureViewDimension_3D;
        case ImageViewType::CubeMap: return WGPUTextureViewDimension_Cube;
        case ImageViewType::CubeMapArray: return WGPUTextureViewDimension_CubeArray;
        default: return WGPUTextureViewDimension_Undefined;
        }
    }

    inline static WGPUSamplerBindingType _convertSamplerBindingType(SamplerBindingType type)
    {
        switch (type)
        {
        case SamplerBindingType::Filtering: return WGPUSamplerBindingType_Filtering;
        case SamplerBindingType::NonFiltering: return WGPUSamplerBindingType_NonFiltering;
        case SamplerBindingType::Comparison: return WGPUSamplerBindingType_Comparison;
        }
        return WGPUSamplerBindingType_BindingNotUsed;
    }

    inline static uint32_t _convertSampleCount(SampleCount count)
    {
        switch (count)
        {
        case SampleCount::None:
        case SampleCount::Samples1: return 1;
        case SampleCount::Samples2: return 2;
        case SampleCount::Samples4: return 4;
        case SampleCount::Samples8: return 8;
        case SampleCount::Samples16: return 16;
        case SampleCount::Samples32: return 32;
        case SampleCount::Samples64: return 64;
        }
        return 1;
    }

    inline static WGPUTextureFormat _convertFormat(Format format)
    {
        switch (format)
        {
        case Format::R8_UINT: return WGPUTextureFormat_R8Uint;
        case Format::R8_SINT: return WGPUTextureFormat_R8Sint;
        case Format::R8_UNORM: return WGPUTextureFormat_R8Unorm;
        case Format::R8_SNORM: return WGPUTextureFormat_R8Snorm;
        case Format::RG8_UINT: return WGPUTextureFormat_RG8Uint;
        case Format::RG8_SINT: return WGPUTextureFormat_RG8Sint;
        case Format::RG8_UNORM: return WGPUTextureFormat_RG8Unorm;
        case Format::RG8_SNORM: return WGPUTextureFormat_RG8Snorm;
        case Format::R16_UINT: return WGPUTextureFormat_R16Uint;
        case Format::R16_SINT: return WGPUTextureFormat_R16Sint;
        case Format::R16_UNORM: return WGPUTextureFormat_R16Unorm;
        case Format::R16_SNORM: return WGPUTextureFormat_R16Snorm;
        case Format::R16_FLOAT: return WGPUTextureFormat_R16Float;
        case Format::RGBA8_UINT: return WGPUTextureFormat_RGBA8Uint;
        case Format::RGBA8_SINT: return WGPUTextureFormat_RGBA8Sint;
        case Format::RGBA8_UNORM: return WGPUTextureFormat_RGBA8Unorm;
        case Format::RGBA8_SNORM: return WGPUTextureFormat_RGBA8Snorm;
        case Format::BGRA8_UNORM: return WGPUTextureFormat_BGRA8Unorm;
        case Format::SRGBA8_UNORM: return WGPUTextureFormat_RGBA8UnormSrgb;
        case Format::SBGRA8_UNORM: return WGPUTextureFormat_BGRA8UnormSrgb;
        case Format::R10G10B10A2_UNORM: return WGPUTextureFormat_RGB10A2Unorm;
        case Format::R11G11B10_FLOAT: return WGPUTextureFormat_RG11B10Ufloat;
        case Format::RG16_UINT: return WGPUTextureFormat_RG16Uint;
        case Format::RG16_SINT: return WGPUTextureFormat_RG16Sint;
        case Format::RG16_UNORM: return WGPUTextureFormat_RG16Unorm;
        case Format::RG16_SNORM: return WGPUTextureFormat_RG16Snorm;
        case Format::RG16_FLOAT: return WGPUTextureFormat_RG16Float;
        case Format::R32_UINT: return WGPUTextureFormat_R32Uint;
        case Format::R32_SINT: return WGPUTextureFormat_R32Sint;
        case Format::R32_FLOAT: return WGPUTextureFormat_R32Float;
        case Format::RGBA16_UINT: return WGPUTextureFormat_RGBA16Uint;
        case Format::RGBA16_SINT: return WGPUTextureFormat_RGBA16Sint;
        case Format::RGBA16_FLOAT: return WGPUTextureFormat_RGBA16Float;
        case Format::RGBA16_UNORM: return WGPUTextureFormat_RGBA16Unorm;
        case Format::RGBA16_SNORM: return WGPUTextureFormat_RGBA16Snorm;
        case Format::RG32_UINT: return WGPUTextureFormat_RG32Uint;
        case Format::RG32_SINT: return WGPUTextureFormat_RG32Sint;
        case Format::RG32_FLOAT: return WGPUTextureFormat_RG32Float;
        case Format::RGBA32_UINT: return WGPUTextureFormat_RGBA32Uint;
        case Format::RGBA32_SINT: return WGPUTextureFormat_RGBA32Sint;
        case Format::RGBA32_FLOAT: return WGPUTextureFormat_RGBA32Float;
        case Format::D16: return WGPUTextureFormat_Depth16Unorm;
        case Format::D24S8: return WGPUTextureFormat_Depth24PlusStencil8;
        case Format::D32: return WGPUTextureFormat_Depth32Float;
        case Format::D32S8: return WGPUTextureFormat_Depth32FloatStencil8;
        case Format::BC1_UNORM: return WGPUTextureFormat_BC1RGBAUnorm;
        case Format::BC1_UNORM_SRGB: return WGPUTextureFormat_BC1RGBAUnormSrgb;
        case Format::BC2_UNORM: return WGPUTextureFormat_BC2RGBAUnorm;
        case Format::BC2_UNORM_SRGB: return WGPUTextureFormat_BC2RGBAUnormSrgb;
        case Format::BC3_UNORM: return WGPUTextureFormat_BC3RGBAUnorm;
        case Format::BC3_UNORM_SRGB: return WGPUTextureFormat_BC3RGBAUnormSrgb;
        case Format::BC4_UNORM: return WGPUTextureFormat_BC4RUnorm;
        case Format::BC4_SNORM: return WGPUTextureFormat_BC4RSnorm;
        case Format::BC5_UNORM: return WGPUTextureFormat_BC5RGUnorm;
        case Format::BC5_SNORM: return WGPUTextureFormat_BC5RGSnorm;
        case Format::BC6H_UFLOAT: return WGPUTextureFormat_BC6HRGBUfloat;
        case Format::BC6H_SFLOAT: return WGPUTextureFormat_BC6HRGBFloat;
        case Format::BC7_UNORM: return WGPUTextureFormat_BC7RGBAUnorm;
        case Format::BC7_UNORM_SRGB: return WGPUTextureFormat_BC7RGBAUnormSrgb;
        default: return WGPUTextureFormat_Undefined;
        }
    }

    inline static Format _convertFormat(WGPUTextureFormat format)
    {
        switch (format)
        {
        case WGPUTextureFormat_RGBA8Unorm: return Format::RGBA8_UNORM;
        case WGPUTextureFormat_RGBA8UnormSrgb: return Format::SRGBA8_UNORM;
        case WGPUTextureFormat_BGRA8Unorm: return Format::BGRA8_UNORM;
        case WGPUTextureFormat_BGRA8UnormSrgb: return Format::SBGRA8_UNORM;
        case WGPUTextureFormat_Depth16Unorm: return Format::D16;
        case WGPUTextureFormat_Depth24PlusStencil8: return Format::D24S8;
        case WGPUTextureFormat_Depth32Float: return Format::D32;
        case WGPUTextureFormat_Depth32FloatStencil8: return Format::D32S8;
        default: return Format::Unknown;
        }
    }

    inline static WGPUVertexFormat _convertVertexFormat(Format format)
    {
        switch (format)
        {
        case Format::R8_UINT: return WGPUVertexFormat_Uint8;
        case Format::R8_SINT: return WGPUVertexFormat_Sint8;
        case Format::R8_UNORM: return WGPUVertexFormat_Unorm8;
        case Format::R8_SNORM: return WGPUVertexFormat_Snorm8;
        case Format::RG8_UINT: return WGPUVertexFormat_Uint8x2;
        case Format::RG8_SINT: return WGPUVertexFormat_Sint8x2;
        case Format::RG8_UNORM: return WGPUVertexFormat_Unorm8x2;
        case Format::RG8_SNORM: return WGPUVertexFormat_Snorm8x2;
        case Format::RGBA8_UINT: return WGPUVertexFormat_Uint8x4;
        case Format::RGBA8_SINT: return WGPUVertexFormat_Sint8x4;
        case Format::RGBA8_UNORM: return WGPUVertexFormat_Unorm8x4;
        case Format::RGBA8_SNORM: return WGPUVertexFormat_Snorm8x4;
        case Format::RG16_UINT: return WGPUVertexFormat_Uint16x2;
        case Format::RG16_SINT: return WGPUVertexFormat_Sint16x2;
        case Format::RG16_UNORM: return WGPUVertexFormat_Unorm16x2;
        case Format::RG16_SNORM: return WGPUVertexFormat_Snorm16x2;
        case Format::RG16_FLOAT: return WGPUVertexFormat_Float16x2;
        case Format::RGBA16_UINT: return WGPUVertexFormat_Uint16x4;
        case Format::RGBA16_SINT: return WGPUVertexFormat_Sint16x4;
        case Format::RGBA16_UNORM: return WGPUVertexFormat_Unorm16x4;
        case Format::RGBA16_SNORM: return WGPUVertexFormat_Snorm16x4;
        case Format::RGBA16_FLOAT: return WGPUVertexFormat_Float16x4;
        case Format::R32_UINT: return WGPUVertexFormat_Uint32;
        case Format::R32_SINT: return WGPUVertexFormat_Sint32;
        case Format::R32_FLOAT: return WGPUVertexFormat_Float32;
        case Format::RG32_UINT: return WGPUVertexFormat_Uint32x2;
        case Format::RG32_SINT: return WGPUVertexFormat_Sint32x2;
        case Format::RG32_FLOAT: return WGPUVertexFormat_Float32x2;
        case Format::RGB32_UINT: return WGPUVertexFormat_Uint32x3;
        case Format::RGB32_SINT: return WGPUVertexFormat_Sint32x3;
        case Format::RGB32_FLOAT: return WGPUVertexFormat_Float32x3;
        case Format::RGBA32_UINT: return WGPUVertexFormat_Uint32x4;
        case Format::RGBA32_SINT: return WGPUVertexFormat_Sint32x4;
        case Format::RGBA32_FLOAT: return WGPUVertexFormat_Float32x4;
        default: return (WGPUVertexFormat)0;
        }
    }

    inline static WGPUFilterMode _convertFilter(SamplerFilter filter)
    {
        return filter == SamplerFilter::Linear ? WGPUFilterMode_Linear : WGPUFilterMode_Nearest;
    }

    inline static WGPUMipmapFilterMode _convertMipmapFilter(SamplerFilter filter)
    {
        return filter == SamplerFilter::Linear ? WGPUMipmapFilterMode_Linear : WGPUMipmapFilterMode_Nearest;
    }

    inline static WGPUAddressMode _convertAddressMode(SamplerAddressMode mode)
    {
        return mode == SamplerAddressMode::Clamp ? WGPUAddressMode_ClampToEdge : WGPUAddressMode_Repeat;
    }

    inline static WGPUCompareFunction _convertCompare(CompareOperator compare)
    {
        switch (compare)
        {
        case CompareOperator::Never: return WGPUCompareFunction_Never;
        case CompareOperator::Equal: return WGPUCompareFunction_Equal;
        case CompareOperator::NotEqual: return WGPUCompareFunction_NotEqual;
        case CompareOperator::Greater: return WGPUCompareFunction_Greater;
        case CompareOperator::GreaterOrEqual: return WGPUCompareFunction_GreaterEqual;
        case CompareOperator::Less: return WGPUCompareFunction_Less;
        case CompareOperator::LessOrEqual: return WGPUCompareFunction_LessEqual;
        case CompareOperator::Always: return WGPUCompareFunction_Always;
        default: return WGPUCompareFunction_Undefined;
        }
    }

    inline static WGPUPrimitiveTopology _convertTopology(PipelineTopologyMode topology)
    {
        switch (topology)
        {
        case PipelineTopologyMode::Points: return WGPUPrimitiveTopology_PointList;
        case PipelineTopologyMode::Lines: return WGPUPrimitiveTopology_LineList;
        case PipelineTopologyMode::Triangles: return WGPUPrimitiveTopology_TriangleList;
        }
        return WGPUPrimitiveTopology_Undefined;
    }

    inline static WGPUCullMode _convertCullMode(PipelineRasterizerStateCullMode mode)
    {
        switch (mode)
        {
        case PipelineRasterizerStateCullMode::None: return WGPUCullMode_None;
        case PipelineRasterizerStateCullMode::FrontFace: return WGPUCullMode_Front;
        case PipelineRasterizerStateCullMode::BackFace: return WGPUCullMode_Back;
        default: return WGPUCullMode_None;
        }
    }

    inline static WGPUFrontFace _convertFrontFace(PipelineRasterizerStateFrontFace face)
    {
        return face == PipelineRasterizerStateFrontFace::Clockwise ? WGPUFrontFace_CW : WGPUFrontFace_CCW;
    }

    inline static WGPUBlendFactor _convertBlendFactor(BlendFactor factor)
    {
        switch (factor)
        {
        case BlendFactor::Zero: return WGPUBlendFactor_Zero;
        case BlendFactor::One: return WGPUBlendFactor_One;
        case BlendFactor::SrcColor: return WGPUBlendFactor_Src;
        case BlendFactor::OneMinusSrcColor: return WGPUBlendFactor_OneMinusSrc;
        case BlendFactor::DstColor: return WGPUBlendFactor_Dst;
        case BlendFactor::OneMinusDstColor: return WGPUBlendFactor_OneMinusDst;
        case BlendFactor::SrcAlpha: return WGPUBlendFactor_SrcAlpha;
        case BlendFactor::OneMinusSrcAlpha: return WGPUBlendFactor_OneMinusSrcAlpha;
        case BlendFactor::DstAlpha: return WGPUBlendFactor_DstAlpha;
        case BlendFactor::OneMinusDstAlpha: return WGPUBlendFactor_OneMinusDstAlpha;
        case BlendFactor::ConstantColor:
        case BlendFactor::ConstantAlpha: return WGPUBlendFactor_Constant;
        case BlendFactor::OneMinusConstantColor:
        case BlendFactor::OneMinusConstantAlpha: return WGPUBlendFactor_OneMinusConstant;
        }
        return WGPUBlendFactor_Undefined;
    }

    inline static WGPUBlendOperation _convertBlendOperation(BlendEquation operation)
    {
        switch (operation)
        {
        case BlendEquation::Add: return WGPUBlendOperation_Add;
        case BlendEquation::Subtract: return WGPUBlendOperation_Subtract;
        case BlendEquation::ReverseSubtract: return WGPUBlendOperation_ReverseSubtract;
        case BlendEquation::Min: return WGPUBlendOperation_Min;
        case BlendEquation::Max: return WGPUBlendOperation_Max;
        }
        return WGPUBlendOperation_Undefined;
    }

    inline static WGPUColorWriteMask _convertColorWriteMask(TL::Flags<ColorWriteMask> mask)
    {
        WGPUColorWriteMask result = WGPUColorWriteMask_None;
        if (mask & ColorWriteMask::Red) result |= WGPUColorWriteMask_Red;
        if (mask & ColorWriteMask::Green) result |= WGPUColorWriteMask_Green;
        if (mask & ColorWriteMask::Blue) result |= WGPUColorWriteMask_Blue;
        if (mask & ColorWriteMask::Alpha) result |= WGPUColorWriteMask_Alpha;
        return result;
    }

    inline static WGPUTextureAspect _convertImageAspect(TL::Flags<ImageAspect> aspects)
    {
        if ((aspects & ImageAspect::Depth) && !(aspects & ImageAspect::Stencil)) return WGPUTextureAspect_DepthOnly;
        if ((aspects & ImageAspect::Stencil) && !(aspects & ImageAspect::Depth)) return WGPUTextureAspect_StencilOnly;
        return WGPUTextureAspect_All;
    }

    inline static WGPUComponentSwizzle _convertComponentSwizzle(ComponentSwizzle swizzle)
    {
        switch (swizzle)
        {
        case ComponentSwizzle::Zero: return WGPUComponentSwizzle_Zero;
        case ComponentSwizzle::One: return WGPUComponentSwizzle_One;
        case ComponentSwizzle::R: return WGPUComponentSwizzle_R;
        case ComponentSwizzle::G: return WGPUComponentSwizzle_G;
        case ComponentSwizzle::B: return WGPUComponentSwizzle_B;
        case ComponentSwizzle::A: return WGPUComponentSwizzle_A;
        default: return WGPUComponentSwizzle_Undefined;
        }
    }

    inline static bool _isIdentityMapping(const ComponentMapping& mapping)
    {
        return mapping.r == ComponentSwizzle::Identity && mapping.g == ComponentSwizzle::Identity && mapping.b == ComponentSwizzle::Identity && mapping.a == ComponentSwizzle::Identity;
    }

    inline static Fence* createFence(IDevice* self, const FenceCreateInfo& createInfo)
    {
        auto* fence = TL::constructFrom<IFence>(TL::Context::getDefaultAllocator());
        fence->value.store(createInfo.initialValue);
        return fence;
    }

    inline static void destroyFence(IDevice* self, Fence* handle)
    {
        auto* fence = (IFence*)handle;
        TL::destructFrom(TL::Context::getDefaultAllocator(), fence);
    }

    inline static BindGroupLayout* createBindGroupLayout(IDevice* self, const BindGroupLayoutCreateInfo& createInfo)
    {
        auto* bindGroupLayout = TL::constructFrom<IBindGroupLayout>(TL::Context::getDefaultAllocator());
        TL::InlineVector<WGPUBindGroupLayoutEntry, MaxBindingsPerGroup> entries;

        for (uint32_t bindingIndex = 0; bindingIndex < createInfo.bindings.size(); ++bindingIndex)
        {
            const ShaderBinding& binding = createInfo.bindings[bindingIndex];
            bindGroupLayout->bindingTypes.push_back(binding.type);
            WGPUBindGroupLayoutEntry entry{
                .nextInChain = nullptr,
                .binding = bindingIndex,
                .visibility = _convertShaderStages(binding.stages),
                .bindingArraySize = 0,
                .buffer = WGPUBufferBindingLayout{
                    .nextInChain = nullptr,
                    .type = WGPUBufferBindingType_BindingNotUsed,
                    .hasDynamicOffset = WGPU_FALSE,
                    .minBindingSize = 0,
                },
                .sampler = WGPUSamplerBindingLayout{
                    .nextInChain = nullptr,
                    .type = WGPUSamplerBindingType_BindingNotUsed,
                },
                .texture = WGPUTextureBindingLayout{
                    .nextInChain = nullptr,
                    .sampleType = WGPUTextureSampleType_BindingNotUsed,
                    .viewDimension = WGPUTextureViewDimension_Undefined,
                    .multisampled = WGPU_FALSE,
                },
                .storageTexture = WGPUStorageTextureBindingLayout{
                    .nextInChain = nullptr,
                    .access = WGPUStorageTextureAccess_BindingNotUsed,
                    .format = WGPUTextureFormat_Undefined,
                    .viewDimension = WGPUTextureViewDimension_Undefined,
                },
            };

            switch (binding.type)
            {
            case BindingType::Sampler:
                entry.sampler.type = _convertSamplerBindingType(binding.samplerType);
                break;
            case BindingType::SampledImage:
                entry.texture.sampleType = binding.samplerType == SamplerBindingType::Comparison
                                               ? WGPUTextureSampleType_Depth
                                               : binding.samplerType == SamplerBindingType::NonFiltering
                                               ? WGPUTextureSampleType_UnfilterableFloat
                                               : WGPUTextureSampleType_Float;
                entry.texture.viewDimension = _convertImageViewType(binding.imageViewType);
                break;
            case BindingType::UniformBuffer:
            case BindingType::UniformBufferDynamic:
                entry.buffer.type = WGPUBufferBindingType_Uniform;
                entry.buffer.hasDynamicOffset = binding.type == BindingType::UniformBufferDynamic ? WGPU_TRUE : WGPU_FALSE;
                entry.buffer.minBindingSize = binding.bufferStride;
                break;
            case BindingType::StorageBuffer:
            case BindingType::StorageBufferDynamic:
            case BindingType::RWStorageBuffer:
            case BindingType::RWStorageBufferDynamic:
                entry.buffer.type = binding.type == BindingType::StorageBuffer || binding.type == BindingType::StorageBufferDynamic ? WGPUBufferBindingType_ReadOnlyStorage : WGPUBufferBindingType_Storage;
                entry.buffer.hasDynamicOffset = binding.type == BindingType::StorageBufferDynamic || binding.type == BindingType::RWStorageBufferDynamic ? WGPU_TRUE : WGPU_FALSE;
                // A storage buffer's bufferStride is its element stride (for D3D12 structured views), not a minimum
                // size; 0 leaves the check to draw time so ranges shorter than one element still bind.
                entry.buffer.minBindingSize = 0;
                break;
            default: TL_UNREACHABLE();
            }
            entries.push_back(entry);
        }

        WGPUBindGroupLayoutDescriptor descriptor{
            .nextInChain = nullptr,
            .label = _makeStringView(createInfo.name),
            .entryCount = entries.size(),
            .entries = entries.data(),
        };
        bindGroupLayout->handle = wgpuDeviceCreateBindGroupLayout(self->m_device, &descriptor);
        return bindGroupLayout;
    }

    inline static void destroyBindGroupLayout(IDevice* self, BindGroupLayout* resource)
    {
        auto* bindGroupLayout = (IBindGroupLayout*)resource;
        wgpuBindGroupLayoutRelease(bindGroupLayout->handle);
        TL::destructFrom(TL::Context::getDefaultAllocator(), bindGroupLayout);
    }

    inline static BindGroup* createBindGroup(IDevice* self, const BindGroupCreateInfo& createInfo)
    {
        auto* bindGroup = TL::constructFrom<IBindGroup>(TL::Context::getDefaultAllocator());
        bindGroup->layout = (IBindGroupLayout*)createInfo.layout;
        bindGroup->label = createInfo.name ? createInfo.name : "";
        bindGroup->entries.resize(bindGroup->layout->bindingTypes.size());
        for (uint32_t binding = 0; binding < bindGroup->entries.size(); ++binding)
        {
            bindGroup->entries[binding] = WGPUBindGroupEntry{
                .nextInChain = nullptr,
                .binding = binding,
                .buffer = nullptr,
                .offset = 0,
                .size = WGPU_WHOLE_SIZE,
                .sampler = nullptr,
                .textureView = nullptr,
            };
        }

        return bindGroup;
    }

    inline static void destroyBindGroup(IDevice* self, BindGroup* resource)
    {
        auto* bindGroup = (IBindGroup*)resource;
        if (bindGroup->handle)
            wgpuBindGroupRelease(bindGroup->handle);
        TL::destructFrom(TL::Context::getDefaultAllocator(), bindGroup);
    }

    inline static void bindGroupUpdate(IDevice* self, BindGroup* _bindGroup, const BindGroupUpdateInfo& updateInfo)
    {
        auto* bindGroup = (IBindGroup*)_bindGroup;
        for (const BindGroupBufferUpdate& update : updateInfo.buffers)
        {
            auto* buffer = (IBuffer*)update.buffer.buffer;
            bindGroup->entries[update.dstBinding].buffer = buffer->handle;
            bindGroup->entries[update.dstBinding].offset = update.buffer.offset;
            bindGroup->entries[update.dstBinding].size = update.buffer.range == 0 ? WGPU_WHOLE_SIZE : update.buffer.range;
        }

        for (const BindGroupImageUpdate& update : updateInfo.images)
        {
            auto* view = (IImageView*)update.image;
            bindGroup->entries[update.dstBinding].textureView = view->handle;
        }

        for (const BindGroupSamplerUpdate& update : updateInfo.samplers)
        {
            auto* sampler = (ISampler*)update.sampler;
            bindGroup->entries[update.dstBinding].sampler = sampler->handle;
        }

        // WebGPU bind groups are immutable and must be complete at creation, unlike Vulkan
        // descriptor sets, so rebuild on each update. Buffers left unset get the placeholder (the
        // shader cannot be reading them yet); groups missing images or samplers wait until filled.
        TL::InlineVector<WGPUBindGroupEntry, MaxBindingsPerGroup> resolved;
        for (const WGPUBindGroupEntry& entry : bindGroup->entries)
            resolved.push_back(entry);
        for (WGPUBindGroupEntry& entry : resolved)
        {
            if (entry.buffer || entry.sampler || entry.textureView)
                continue;
            switch (bindGroup->layout->bindingTypes[entry.binding])
            {
            case BindingType::UniformBuffer:
            case BindingType::UniformBufferDynamic:
            case BindingType::StorageBuffer:
            case BindingType::StorageBufferDynamic:
            case BindingType::RWStorageBuffer:
            case BindingType::RWStorageBufferDynamic:
                entry.buffer = self->m_placeholderBuffer;
                entry.offset = 0;
                entry.size = WGPU_WHOLE_SIZE;
                break;
            default:
                return;
            }
        }

        WGPUBindGroupDescriptor descriptor{
            .nextInChain = nullptr,
            .label = _makeStringView(bindGroup->label.c_str()),
            .layout = bindGroup->layout->handle,
            .entryCount = resolved.size(),
            .entries = resolved.data(),
        };
        if (bindGroup->handle)
            wgpuBindGroupRelease(bindGroup->handle);
        bindGroup->handle = wgpuDeviceCreateBindGroup(self->m_device, &descriptor);
    }

    inline static ShaderModule* createShaderModule(IDevice* self, const ShaderModuleCreateInfo& createInfo)
    {
        auto* shaderModule = TL::constructFrom<IShaderModule>(TL::Context::getDefaultAllocator());
        WGPUShaderModuleDescriptor descriptor{
            .nextInChain = nullptr,
            .label = _makeStringView(createInfo.name),
        };

        if (createInfo.code[0] == 0x07230203)
        {
            WGPUShaderSourceSPIRV source{
                .chain = WGPUChainedStruct{
                    .next = nullptr,
                    .sType = WGPUSType_ShaderSourceSPIRV,
                },
                .codeSize = (uint32_t)createInfo.code.size(),
                .code = createInfo.code.data(),
            };
            descriptor.nextInChain = &source.chain;
            shaderModule->handle = wgpuDeviceCreateShaderModule(self->m_device, &descriptor);
        }
        else
        {
            auto* code = (const char*)createInfo.code.data();
            size_t codeSize = std::strlen(code);
            WGPUShaderSourceWGSL source{
                .chain = WGPUChainedStruct{
                    .next = nullptr,
                    .sType = WGPUSType_ShaderSourceWGSL,
                },
                .code = _makeStringView(code, codeSize),
            };
            descriptor.nextInChain = &source.chain;
            shaderModule->handle = wgpuDeviceCreateShaderModule(self->m_device, &descriptor);
        }
        return shaderModule;
    }

    inline static void destroyShaderModule(IDevice* self, ShaderModule* resource)
    {
        auto* shaderModule = (IShaderModule*)resource;
        wgpuShaderModuleRelease(shaderModule->handle);
        TL::destructFrom(TL::Context::getDefaultAllocator(), shaderModule);
    }

    inline static PipelineLayout* createPipelineLayout(IDevice* self, const PipelineLayoutCreateInfo& createInfo)
    {
        auto* pipelineLayout = TL::constructFrom<IPipelineLayout>(TL::Context::getDefaultAllocator());
        TL::InlineVector<WGPUBindGroupLayout, MaxBindGroupsPerPipeline> layouts;
        for (BindGroupLayout* layout : createInfo.layouts)
        {
            auto* webGPULayout = (IBindGroupLayout*)layout;
            layouts.push_back(webGPULayout->handle);
        }

        uint32_t immediateSize = 0;
        for (auto pushConstant : createInfo.pushConstants)
            immediateSize = std::max(immediateSize, pushConstant.offset + pushConstant.size);

        WGPUPipelineLayoutDescriptor descriptor{
            .nextInChain = nullptr,
            .label = _makeStringView(createInfo.name),
            .bindGroupLayoutCount = layouts.size(),
            .bindGroupLayouts = layouts.data(),
            .immediateSize = immediateSize,
        };
        pipelineLayout->handle = wgpuDeviceCreatePipelineLayout(self->m_device, &descriptor);
        return pipelineLayout;
    }

    inline static void destroyPipelineLayout(IDevice* self, PipelineLayout* resource)
    {
        auto* pipelineLayout = (IPipelineLayout*)resource;
        wgpuPipelineLayoutRelease(pipelineLayout->handle);
        TL::destructFrom(TL::Context::getDefaultAllocator(), pipelineLayout);
    }

    inline static GraphicsPipeline* createGraphicsPipeline(IDevice* self, const GraphicsPipelineCreateInfo& createInfo)
    {
        auto* graphicsPipeline = TL::constructFrom<IGraphicsPipeline>(TL::Context::getDefaultAllocator());
        graphicsPipeline->layout = (IPipelineLayout*)createInfo.layout;

        PipelineShaderStage vertexStage{};
        PipelineShaderStage fragmentStage{};
        for (auto stage : createInfo.shaderStages)
        {
            if (stage.stage == ShaderStage::Vertex)
            {
                vertexStage = stage;
            }
            if (stage.stage == ShaderStage::Pixel)
            {
                fragmentStage = stage;
            }
        }
        TL::InlineVector<TL::InlineVector<WGPUVertexAttribute, MaxVertexAttributesPerBuffer>, MaxVertexBuffers> attributeStorage;
        TL::InlineVector<WGPUVertexBufferLayout, MaxVertexBuffers> vertexBuffers;
        attributeStorage.resize(createInfo.vertexBufferBindings.size());
        vertexBuffers.resize(createInfo.vertexBufferBindings.size());
        uint32_t shaderLocation = 0;
        for (size_t bindingIndex = 0; bindingIndex < createInfo.vertexBufferBindings.size(); ++bindingIndex)
        {
            auto binding = createInfo.vertexBufferBindings[bindingIndex];
            auto& attributes = attributeStorage[bindingIndex];
            for (auto attribute : binding.attributes)
            {
                attributes.push_back(WGPUVertexAttribute{
                    .nextInChain = nullptr,
                    .format = _convertVertexFormat(attribute.format),
                    .offset = attribute.offset,
                    .shaderLocation = shaderLocation++,
                });
            }
            vertexBuffers[bindingIndex] = WGPUVertexBufferLayout{
                .nextInChain = nullptr,
                .stepMode = binding.stepRate == PipelineVertexInputRate::PerInstance ? WGPUVertexStepMode_Instance : WGPUVertexStepMode_Vertex,
                .arrayStride = binding.stride,
                .attributeCount = attributes.size(),
                .attributes = attributes.data(),
            };
        }

        TL::InlineVector<WGPUBlendState, MaxColorAttachments> blendStates;
        TL::InlineVector<WGPUColorTargetState, MaxColorAttachments> colorTargets;
        blendStates.resize(createInfo.renderTargetLayout.colors.size());
        colorTargets.resize(createInfo.renderTargetLayout.colors.size());
        for (size_t index = 0; index < colorTargets.size(); ++index)
        {
            ColorAttachmentBlendStateDesc blend = createInfo.colorBlendState.blendStates[index];
            blendStates[index] = WGPUBlendState{
                .color = WGPUBlendComponent{
                    .operation = _convertBlendOperation(blend.colorBlendOp),
                    .srcFactor = _convertBlendFactor(blend.srcColor),
                    .dstFactor = _convertBlendFactor(blend.dstColor),
                },
                .alpha = WGPUBlendComponent{
                    .operation = _convertBlendOperation(blend.alphaBlendOp),
                    .srcFactor = _convertBlendFactor(blend.srcAlpha),
                    .dstFactor = _convertBlendFactor(blend.dstAlpha),
                },
            };
            colorTargets[index] = WGPUColorTargetState{
                .nextInChain = nullptr,
                .format = _convertFormat(createInfo.renderTargetLayout.colors[index]),
                .blend = blend.blendEnable ? &blendStates[index] : nullptr,
                .writeMask = _convertColorWriteMask(blend.writeMask),
            };
        }

        WGPUFragmentState fragment{
            .nextInChain = nullptr,
            .module = ((IShaderModule*)fragmentStage.module)->handle,
            .entryPoint = _makeStringView(fragmentStage.name),
            .constantCount = 0,
            .constants = nullptr,
            .targetCount = colorTargets.size(),
            .targets = colorTargets.data(),
        };

        Format depthFormat = createInfo.renderTargetLayout.depth != Format::Unknown
                                 ? createInfo.renderTargetLayout.depth
                                 : createInfo.renderTargetLayout.stencil;
        WGPUDepthStencilState depthStencil{
            .nextInChain = nullptr,
            .format = _convertFormat(depthFormat),
            .depthWriteEnabled = createInfo.depthStencilState.depthWriteEnable ? WGPUOptionalBool_True : WGPUOptionalBool_False,
            .depthCompare = createInfo.depthStencilState.depthTestEnable ? _convertCompare(createInfo.depthStencilState.compareOperator) : WGPUCompareFunction_Always,
            .stencilFront = WGPUStencilFaceState{
                .compare = WGPUCompareFunction_Always,
                .failOp = WGPUStencilOperation_Keep,
                .depthFailOp = WGPUStencilOperation_Keep,
                .passOp = WGPUStencilOperation_Keep,
            },
            .stencilBack = WGPUStencilFaceState{
                .compare = WGPUCompareFunction_Always,
                .failOp = WGPUStencilOperation_Keep,
                .depthFailOp = WGPUStencilOperation_Keep,
                .passOp = WGPUStencilOperation_Keep,
            },
            .stencilReadMask = 0xFFFFFFFF,
            .stencilWriteMask = 0xFFFFFFFF,
            .depthBias = 0,
            .depthBiasSlopeScale = 0.0f,
            .depthBiasClamp = 0.0f,
        };

        WGPURenderPipelineDescriptor descriptor{
            .nextInChain = nullptr,
            .label = _makeStringView(createInfo.name),
            .layout = graphicsPipeline->layout->handle,
            .vertex = WGPUVertexState{
                .nextInChain = nullptr,
                .module = ((IShaderModule*)vertexStage.module)->handle,
                .entryPoint = _makeStringView(vertexStage.name),
                .constantCount = 0,
                .constants = nullptr,
                .bufferCount = vertexBuffers.size(),
                .buffers = vertexBuffers.data(),
            },
            .primitive = WGPUPrimitiveState{
                .nextInChain = nullptr,
                .topology = _convertTopology(createInfo.topologyMode),
                .stripIndexFormat = WGPUIndexFormat_Undefined,
                .frontFace = _convertFrontFace(createInfo.rasterizationState.frontFace),
                .cullMode = _convertCullMode(createInfo.rasterizationState.cullMode),
                .unclippedDepth = WGPU_FALSE,
            },
            .depthStencil = depthFormat != Format::Unknown ? &depthStencil : nullptr,
            .multisample = WGPUMultisampleState{
                .nextInChain = nullptr,
                .count = _convertSampleCount(createInfo.multisampleState.sampleCount),
                .mask = 0xFFFFFFFF,
                .alphaToCoverageEnabled = WGPU_FALSE,
            },
            .fragment = &fragment,
        };
        graphicsPipeline->handle = wgpuDeviceCreateRenderPipeline(self->m_device, &descriptor);
        return graphicsPipeline;
    }

    inline static void destroyGraphicsPipeline(IDevice* self, GraphicsPipeline* resource)
    {
        auto* graphicsPipeline = (IGraphicsPipeline*)resource;
        wgpuRenderPipelineRelease(graphicsPipeline->handle);
        TL::destructFrom(TL::Context::getDefaultAllocator(), graphicsPipeline);
    }

    inline static ComputePipeline* createComputePipeline(IDevice* self, const ComputePipelineCreateInfo& createInfo)
    {
        auto* computePipeline = TL::constructFrom<IComputePipeline>(TL::Context::getDefaultAllocator());
        computePipeline->layout = (IPipelineLayout*)createInfo.layout;
        auto* shader = (IShaderModule*)createInfo.computeShader.module;
        WGPUComputePipelineDescriptor descriptor{
            .nextInChain = nullptr,
            .label = _makeStringView(createInfo.name),
            .layout = computePipeline->layout->handle,
            .compute = WGPUComputeState{
                .nextInChain = nullptr,
                .module = shader->handle,
                .entryPoint = _makeStringView(createInfo.computeShader.name),
                .constantCount = 0,
                .constants = nullptr,
            },
        };
        computePipeline->handle = wgpuDeviceCreateComputePipeline(self->m_device, &descriptor);
        return computePipeline;
    }

    inline static void destroyComputePipeline(IDevice* self, ComputePipeline* resource)
    {
        auto* computePipeline = (IComputePipeline*)resource;
        wgpuComputePipelineRelease(computePipeline->handle);
        TL::destructFrom(TL::Context::getDefaultAllocator(), computePipeline);
    }

    inline static RayTracingPipeline* createRayTracingPipeline(IDevice* self, const RayTracingPipelineCreateInfo& createInfo)
    {
        auto* rayTracingPipeline = TL::constructFrom<IRayTracingPipeline>(TL::Context::getDefaultAllocator());
        // WebGPU does not expose ray tracing pipelines.
        return rayTracingPipeline;
    }

    inline static void destroyRayTracingPipeline(IDevice* self, RayTracingPipeline* handle)
    {
        auto* rayTracingPipeline = (IRayTracingPipeline*)handle;
        TL::destructFrom(TL::Context::getDefaultAllocator(), rayTracingPipeline);
    }

    inline static void rayTracingPipelineGetShaderBindingTableEntry(IDevice* self, RayTracingPipeline* _rayTracingPipeline, uint32_t group, size_t size, void* dstHandle)
    {
        auto* rayTracingPipeline = (IRayTracingPipeline*)_rayTracingPipeline;
    }

    inline static QueryPool* createQueryPool(IDevice* self, const QueryPoolCreateInfo& createInfo)
    {
        auto* queryPool = TL::constructFrom<IQueryPool>(TL::Context::getDefaultAllocator());
        WGPUQueryType type;
        switch (createInfo.type)
        {
        case QueryType::Timestamp: type = WGPUQueryType_Timestamp; break;
        case QueryType::Occlusion: type = WGPUQueryType_Occlusion; break;
        default: TL_UNREACHABLE();
        }

        WGPUQuerySetDescriptor descriptor{
            .nextInChain = nullptr,
            .label = _makeStringView(createInfo.name),
            .type = type,
            .count = createInfo.count,
        };
        queryPool->handle = wgpuDeviceCreateQuerySet(self->m_device, &descriptor);
        return queryPool;
    }

    inline static void destroyQueryPool(IDevice* self, QueryPool* handle)
    {
        auto* queryPool = (IQueryPool*)handle;
        wgpuQuerySetDestroy(queryPool->handle);
        wgpuQuerySetRelease(queryPool->handle);
        TL::destructFrom(TL::Context::getDefaultAllocator(), queryPool);
    }

    inline static Buffer* createBuffer(IDevice* self, const BufferCreateInfo& createInfo)
    {
        auto* buffer = TL::constructFrom<IBuffer>(TL::Context::getDefaultAllocator());
        WGPUBufferUsage usage = _convertBufferUsage(createInfo.usageFlags);
        buffer->size = createInfo.byteSize;
        buffer->hostMapped = (bool)(createInfo.usageFlags & BufferUsage::HostMapped);
        if (buffer->hostMapped)
            usage |= WGPUBufferUsage_CopyDst; // host writes arrive through queue writes, see Map
        WGPUBufferDescriptor descriptor{
            .nextInChain = nullptr,
            .label = _makeStringView(createInfo.name),
            .usage = usage,
            .size = createInfo.byteSize,
            .mappedAtCreation = WGPU_FALSE,
        };
        buffer->handle = wgpuDeviceCreateBuffer(self->m_device, &descriptor);
        return buffer;
    }

    inline static void destroyBuffer(IDevice* self, Buffer* handle)
    {
        auto* buffer = (IBuffer*)handle;
        std::free(buffer->mappedData);
        wgpuBufferDestroy(buffer->handle);
        wgpuBufferRelease(buffer->handle);
        TL::destructFrom(TL::Context::getDefaultAllocator(), buffer);
    }

    inline static void* bufferMap(IDevice* self, Buffer* _buffer, uint64_t offset, uint64_t mapSize)
    {
        auto* buffer = (IBuffer*)_buffer;
        if (mapSize == 0 || mapSize == RemainingSize)
            mapSize = buffer->size - offset;
        TL_ASSERT(buffer->hostMapped && !buffer->mappedData && "WebGPU buffers support one host mapping at a time");
        buffer->mappedOffset = offset & ~uint64_t(3);
        buffer->mappedSize   = std::min<uint64_t>((offset + mapSize + 3) & ~uint64_t(3), buffer->size) - buffer->mappedOffset;
        buffer->mappedData   = (uint8_t*)std::calloc(1, buffer->mappedSize);
        return buffer->mappedData + (offset - buffer->mappedOffset);
    }

    inline static void bufferFlush(IDevice* self, Buffer* _buffer, uint64_t offset, uint64_t flushSize)
    {
        auto* buffer = (IBuffer*)_buffer;
        if (!buffer->mappedData || flushSize == 0)
            return;
        // Widen to whole words within the mapping; the extra bytes are the mapping's own contents.
        uint64_t begin = std::max(offset & ~uint64_t(3), buffer->mappedOffset);
        uint64_t end   = std::min((offset + flushSize + 3) & ~uint64_t(3), buffer->mappedOffset + buffer->mappedSize);
        if (end <= begin)
            return;
        wgpuQueueWriteBuffer(self->m_queue.m_queue, buffer->handle, begin, buffer->mappedData + (begin - buffer->mappedOffset), end - begin);
    }

    inline static void bufferUnmap(IDevice* self, Buffer* _buffer)
    {
        auto* buffer = (IBuffer*)_buffer;
        if (!buffer->mappedData)
            return;
        bufferFlush(self, buffer, buffer->mappedOffset, buffer->mappedSize);
        std::free(buffer->mappedData);
        buffer->mappedData = nullptr;
        buffer->mappedOffset = buffer->mappedSize = 0;
    }

    inline static void bufferWriteMapped(IDevice* self, Buffer* _buffer, uint64_t offset, const void* src, size_t size)
    {
        auto* buffer = (IBuffer*)_buffer;
        TL_ASSERT(buffer->mappedData && offset >= buffer->mappedOffset && offset + size <= buffer->mappedOffset + buffer->mappedSize && "WriteMappedBuffer outside the mapped range");
        std::memcpy(buffer->mappedData + (offset - buffer->mappedOffset), src, size);
    }

    inline static void bufferReadMapped(IDevice* self, Buffer* _buffer, uint64_t offset, void* dst, size_t size)
    {
        auto* buffer = (IBuffer*)_buffer;
        TL_ASSERT(buffer->mappedData && offset >= buffer->mappedOffset && offset + size <= buffer->mappedOffset + buffer->mappedSize && "ReadMappedBuffer outside the mapped range");
        std::memcpy(dst, buffer->mappedData + (offset - buffer->mappedOffset), size);
    }

    inline static Image* createImage(IDevice* self, const ImageCreateInfo& createInfo)
    {
        auto* image = TL::constructFrom<IImage>(TL::Context::getDefaultAllocator());
        WGPUTextureFormat webGPUFormat = _convertFormat(createInfo.format);
        WGPUTextureDimension dimension = _convertImageType(createInfo.type);
        WGPUTextureUsage usage = _convertImageUsage(createInfo.usageFlags);
        uint32_t sampleCount = _convertSampleCount(createInfo.sampleCount);
        WGPUTextureDescriptor descriptor{
            .nextInChain = nullptr,
            .label = _makeStringView(createInfo.name),
            .usage = usage,
            .dimension = dimension,
            .size = WGPUExtent3D{
                .width = createInfo.size.width,
                .height = createInfo.size.height,
                .depthOrArrayLayers = dimension == WGPUTextureDimension_3D ? createInfo.size.depth : createInfo.arrayCount,
            },
            .format = webGPUFormat,
            .mipLevelCount = createInfo.mipLevels,
            .sampleCount = sampleCount,
            .viewFormatCount = 0,
            .viewFormats = nullptr,
        };
        image->handle = wgpuDeviceCreateTexture(self->m_device, &descriptor);
        image->ownsTexture = true;
        image->size = createInfo.size;
        image->format = createInfo.format;
        image->type = createInfo.type;
        FormatInfo formatInfo = getFormatInfo(image->format);
        image->subresources = ImageSubresourceRange{
            .imageAspects = formatInfo.hasDepth || formatInfo.hasStencil
                                ? (formatInfo.hasDepth && formatInfo.hasStencil ? ImageAspect::DepthStencil : formatInfo.hasDepth ? ImageAspect::Depth
                                                                                                                                  : ImageAspect::Stencil)
                                : ImageAspect::Color,
            .mipBase = 0,
            .mipLevelCount = (uint8_t)std::min(createInfo.mipLevels, (uint32_t)UINT8_MAX),
            .arrayBase = 0,
            .arrayCount = (uint8_t)std::min(createInfo.arrayCount, (uint32_t)UINT8_MAX),
        };
        return image;
    }

    inline static void _imageShutdown(IDevice* device, IImage* self)
    {
        if (self->handle)
        {
            if (self->ownsTexture)
                wgpuTextureDestroy(self->handle);
            wgpuTextureRelease(self->handle);
        }
        self->handle = nullptr;
        self->ownsTexture = false;
        self->type = ImageType::None;
    }

    inline static void destroyImage(IDevice* self, Image* handle)
    {
        auto* image = (IImage*)handle;
        _imageShutdown(self, image);
        TL::destructFrom(TL::Context::getDefaultAllocator(), image);
    }

    inline static ImageView* createImageView(IDevice* self, const ImageViewCreateInfo& createInfo)
    {
        auto* imageView = TL::constructFrom<IImageView>(TL::Context::getDefaultAllocator());
        auto* image = (IImage*)createInfo.image;
        imageView->format = createInfo.format == Format::Unknown ? image->format : createInfo.format;

        // Replace the "all" sentinels with real counts and mask the aspects to what the image has.
        imageView->subresource = createInfo.subresource;
        if (imageView->subresource.mipLevelCount == AllMipLevels)
            imageView->subresource.mipLevelCount = image->subresources.mipLevelCount - imageView->subresource.mipBase;
        if (imageView->subresource.arrayCount == AllLayers)
            imageView->subresource.arrayCount = image->subresources.arrayCount - imageView->subresource.arrayBase;
        imageView->subresource.imageAspects &= image->subresources.imageAspects;

        WGPUTextureFormat webGPUFormat = _convertFormat(imageView->format);
        WGPUTextureViewDimension dimension = _convertImageViewType(createInfo.viewType);
        WGPUTextureComponentSwizzleDescriptor swizzle{
            .chain = WGPUChainedStruct{
                .next = nullptr,
                .sType = WGPUSType_TextureComponentSwizzleDescriptor,
            },
            .swizzle = WGPUTextureComponentSwizzle{
                .r = _convertComponentSwizzle(createInfo.components.r),
                .g = _convertComponentSwizzle(createInfo.components.g),
                .b = _convertComponentSwizzle(createInfo.components.b),
                .a = _convertComponentSwizzle(createInfo.components.a),
            },
        };
        WGPUTextureViewDescriptor descriptor{
            .nextInChain = _isIdentityMapping(createInfo.components) ? nullptr : &swizzle.chain,
            .label = _makeStringView(createInfo.name),
            .format = webGPUFormat,
            .dimension = dimension,
            .baseMipLevel = imageView->subresource.mipBase,
            .mipLevelCount = imageView->subresource.mipLevelCount,
            .baseArrayLayer = imageView->subresource.arrayBase,
            .arrayLayerCount = imageView->subresource.arrayCount,
            .aspect = _convertImageAspect(imageView->subresource.imageAspects),
            .usage = WGPUTextureUsage_None,
        };
        imageView->handle = wgpuTextureCreateView(image->handle, &descriptor);
        return imageView;
    }

    inline static void destroyImageView(IDevice* self, ImageView* handle)
    {
        auto* imageView = (IImageView*)handle;
        if (imageView->handle)
            wgpuTextureViewRelease(imageView->handle);
        TL::destructFrom(TL::Context::getDefaultAllocator(), imageView);
    }

    inline static Sampler* createSampler(IDevice* self, const SamplerCreateInfo& createInfo)
    {
        auto* sampler = TL::constructFrom<ISampler>(TL::Context::getDefaultAllocator());
        WGPUSamplerDescriptor descriptor{
            .nextInChain = nullptr,
            .label = _makeStringView(createInfo.name),
            .addressModeU = _convertAddressMode(createInfo.addressU),
            .addressModeV = _convertAddressMode(createInfo.addressV),
            .addressModeW = _convertAddressMode(createInfo.addressW),
            .magFilter = _convertFilter(createInfo.filterMag),
            .minFilter = _convertFilter(createInfo.filterMin),
            .mipmapFilter = _convertMipmapFilter(createInfo.filterMip),
            .lodMinClamp = createInfo.minLod,
            .lodMaxClamp = createInfo.maxLod,
            .compare = _convertCompare(createInfo.compare),
            .maxAnisotropy = 1,
        };
        sampler->handle = wgpuDeviceCreateSampler(self->m_device, &descriptor);
        return sampler;
    }

    inline static void destroySampler(IDevice* self, Sampler* handle)
    {
        auto* sampler = (ISampler*)handle;
        wgpuSamplerRelease(sampler->handle);
        TL::destructFrom(TL::Context::getDefaultAllocator(), sampler);
    }

    inline static AccelerationStructure* createAccelerationStructure(IDevice* self, const AccelerationStructureCreateInfo& createInfo)
    {
        auto* accelerationStructure = TL::constructFrom<IAccelerationStructure>(TL::Context::getDefaultAllocator());
        // WebGPU does not expose acceleration structures.
        return accelerationStructure;
    }

    inline static void destroyAccelerationStructure(IDevice* self, AccelerationStructure* handle)
    {
        auto* accelerationStructure = (IAccelerationStructure*)handle;
        TL::destructFrom(TL::Context::getDefaultAllocator(), accelerationStructure);
    }

    inline static Micromap* createMicromap(IDevice* self, const MicromapCreateInfo& createInfo)
    {
        auto* micromap = TL::constructFrom<IMicromap>(TL::Context::getDefaultAllocator());
        // WebGPU does not expose micromaps.
        return micromap;
    }

    inline static void destroyMicromap(IDevice* self, Micromap* handle)
    {
        auto* micromap = (IMicromap*)handle;
        TL::destructFrom(TL::Context::getDefaultAllocator(), micromap);
    }

    // Defined at the end of the file, with the rest of the platform code.
    inline static WGPUSurface _createSurface(IDevice* device, const SwapchainCreateInfo& createInfo);

    inline static Swapchain* createSwapchain(IDevice* self, const SwapchainCreateInfo& createInfo)
    {
        auto* swapchain = TL::constructFrom<ISwapchain>(TL::Context::getDefaultAllocator());
        swapchain->surface = _createSurface(self, createInfo);
        return swapchain;
    }

    inline static void destroySwapchain(IDevice* self, Swapchain* handle)
    {
        auto* swapchain = (ISwapchain*)handle;
        if (swapchain->view.handle)
            wgpuTextureViewRelease(swapchain->view.handle);
        _imageShutdown(self, &swapchain->image);
        wgpuSurfaceUnconfigure(swapchain->surface);
        wgpuSurfaceRelease(swapchain->surface);
        TL::destructFrom(TL::Context::getDefaultAllocator(), swapchain);
    }

    inline static uint32_t swapchainGetImagesCount(IDevice* self, Swapchain* _swapchain)
    {
        auto* swapchain = (ISwapchain*)_swapchain;
        return swapchain->configuration.imageCount;
    }

    inline static SwapchainAcquireResult swapchainAcquireImage(IDevice* self, Swapchain* _swapchain)
    {
        auto* swapchain = (ISwapchain*)_swapchain;
        if (swapchain->view.handle)
        {
            wgpuTextureViewRelease(swapchain->view.handle);
            swapchain->view.handle = nullptr;
            _imageShutdown(nullptr, &swapchain->image);
        }
        swapchain->surfaceTexture = WGPUSurfaceTexture{
            .nextInChain = nullptr,
            .texture = nullptr,
            .status = WGPUSurfaceGetCurrentTextureStatus_Error,
        };
        wgpuSurfaceGetCurrentTexture(swapchain->surface, &swapchain->surfaceTexture);
        swapchain->image.handle = swapchain->surfaceTexture.texture;
        swapchain->image.ownsTexture = false;
        swapchain->image.size = Size3D{swapchain->configuration.size.width, swapchain->configuration.size.height, 1};
        swapchain->image.format = swapchain->configuration.format;
        swapchain->image.type = ImageType::Image2D;
        swapchain->image.subresources = ImageSubresourceRange{ImageAspect::Color, 0, 1, 0, 1};
        swapchain->view.handle = wgpuTextureCreateView(swapchain->image.handle, nullptr);
        swapchain->view.format = swapchain->image.format;
        swapchain->view.subresource = swapchain->image.subresources;
        return SwapchainAcquireResult{
            .image = &swapchain->image,
            .view = &swapchain->view,
            .fence = nullptr,
        };
    }

    inline static SurfaceCapabilities swapchainGetSurfaceCapabilities(IDevice* self, Swapchain* _swapchain)
    {
        auto* swapchain = (ISwapchain*)_swapchain;
        SurfaceCapabilities result{
            .minImageSize = {1, 1},
            .maxImageSize = {UINT32_MAX, UINT32_MAX},
            .minImageCount = 1,
            .maxImageCount = 3,
            .usages = ImageUsage::None,
            .presentModes = SwapchainPresentMode::None,
            .alphaModes = SwapchainAlphaMode::None,
            .formats = {},
        };
        WGPUSurfaceCapabilities capabilities{
            .nextInChain = nullptr,
            .usages = WGPUTextureUsage_None,
            .formatCount = 0,
            .formats = nullptr,
            .presentModeCount = 0,
            .presentModes = nullptr,
            .alphaModeCount = 0,
            .alphaModes = nullptr,
        };
        wgpuSurfaceGetCapabilities(swapchain->surface, self->m_adapter, &capabilities);

        if (capabilities.usages & WGPUTextureUsage_TextureBinding) result.usages |= ImageUsage::ShaderResource;
        if (capabilities.usages & WGPUTextureUsage_StorageBinding) result.usages |= ImageUsage::StorageResource;
        if (capabilities.usages & WGPUTextureUsage_RenderAttachment) result.usages |= ImageUsage::Color;
        if (capabilities.usages & WGPUTextureUsage_CopySrc) result.usages |= ImageUsage::CopySrc;
        if (capabilities.usages & WGPUTextureUsage_CopyDst) result.usages |= ImageUsage::CopyDst;
        for (size_t index = 0; index < capabilities.formatCount; ++index)
        {
            Format format = _convertFormat(capabilities.formats[index]);
            result.formats.push_back(format);
        }
        for (size_t index = 0; index < capabilities.presentModeCount; ++index)
        {
            switch (capabilities.presentModes[index])
            {
            case WGPUPresentMode_Immediate: result.presentModes |= SwapchainPresentMode::Immediate; break;
            case WGPUPresentMode_Fifo: result.presentModes |= SwapchainPresentMode::Fifo; break;
            case WGPUPresentMode_FifoRelaxed: result.presentModes |= SwapchainPresentMode::FifoRelaxed; break;
            case WGPUPresentMode_Mailbox: result.presentModes |= SwapchainPresentMode::Mailbox; break;
            default: break;
            }
        }
        for (size_t index = 0; index < capabilities.alphaModeCount; ++index)
        {
            switch (capabilities.alphaModes[index])
            {
            case WGPUCompositeAlphaMode_Premultiplied: result.alphaModes |= SwapchainAlphaMode::PreMultiplied; break;
            case WGPUCompositeAlphaMode_Unpremultiplied: result.alphaModes |= SwapchainAlphaMode::PostMultiplied; break;
            default: break;
            }
        }
        wgpuSurfaceCapabilitiesFreeMembers(capabilities);
        return result;
    }

    inline static SwapchainResult swapchainConfigure(IDevice* self, Swapchain* _swapchain, const SwapchainConfigureInfo& configInfo)
    {
        auto* swapchain = (ISwapchain*)_swapchain;
        WGPUTextureFormat format = _convertFormat(configInfo.format);
        WGPUTextureUsage usage = _convertImageUsage(configInfo.imageUsage);
        WGPUPresentMode presentMode = WGPUPresentMode_Fifo;
        switch (configInfo.presentMode)
        {
        case SwapchainPresentMode::Immediate: presentMode = WGPUPresentMode_Immediate; break;
        case SwapchainPresentMode::FifoRelaxed: presentMode = WGPUPresentMode_FifoRelaxed; break;
        case SwapchainPresentMode::Mailbox: presentMode = WGPUPresentMode_Mailbox; break;
        default: break;
        }
        WGPUCompositeAlphaMode alphaMode = WGPUCompositeAlphaMode_Auto;
        if (configInfo.alphaMode == SwapchainAlphaMode::PreMultiplied) alphaMode = WGPUCompositeAlphaMode_Premultiplied;
        if (configInfo.alphaMode == SwapchainAlphaMode::PostMultiplied) alphaMode = WGPUCompositeAlphaMode_Unpremultiplied;

        WGPUSurfaceConfiguration surfaceConfig{
            .nextInChain = nullptr,
            .device = self->m_device,
            .format = format,
            .usage = usage,
            .width = configInfo.size.width,
            .height = configInfo.size.height,
            .viewFormatCount = 0,
            .viewFormats = nullptr,
            .alphaMode = alphaMode,
            .presentMode = presentMode,
        };
        wgpuSurfaceConfigure(swapchain->surface, &surfaceConfig);
        swapchain->configuration = configInfo;
        return SwapchainResult::Success;
    }

    inline static SwapchainResult swapchainResize(IDevice* self, Swapchain* _swapchain, const Size2D& size)
    {
        auto* swapchain = (ISwapchain*)_swapchain;
        SwapchainConfigureInfo resized = swapchain->configuration;
        resized.size = size;
        return swapchainConfigure(self, swapchain, resized);
    }

    ////////////////////////////////////////////////////////////////////////////////////////////////////////////
    // Command list
    ////////////////////////////////////////////////////////////////////////////////////////////////////////////

    inline static WGPULoadOp _convertLoadOperation(LoadOperation operation)
    {
        return operation == LoadOperation::Load ? WGPULoadOp_Load : WGPULoadOp_Clear;
    }

    inline static WGPUStoreOp _convertStoreOperation(StoreOperation operation)
    {
        return operation == StoreOperation::Store ? WGPUStoreOp_Store : WGPUStoreOp_Discard;
    }

    inline static uint64_t _resolveBufferRange(const IBuffer* buffer, uint64_t offset, uint64_t range)
    {
        if (range == 0 || range == RemainingSize)
            return buffer->size - offset;
        return range;
    }

    inline static WGPUColor _makeClearColor(Format format, const ClearValue& value)
    {
        FormatInfo formatInfo = getFormatInfo(format);
        if (formatInfo.type == FormatType::Integer && !formatInfo.isSigned)
        {
            return WGPUColor{
                .r = (double)value.u32.r,
                .g = (double)value.u32.g,
                .b = (double)value.u32.b,
                .a = (double)value.u32.a,
            };
        }
        if (formatInfo.type == FormatType::Integer && formatInfo.isSigned)
        {
            return WGPUColor{
                .r = (double)value.i32.r,
                .g = (double)value.i32.g,
                .b = (double)value.i32.b,
                .a = (double)value.i32.a,
            };
        }
        return WGPUColor{
            .r = value.f32.r,
            .g = value.f32.g,
            .b = value.f32.b,
            .a = value.f32.a,
        };
    }

    inline static WGPUTexelCopyTextureInfo _makeTextureCopy(const ImageCopyInfo& copyInfo)
    {
        auto* image = (IImage*)copyInfo.image;
        return WGPUTexelCopyTextureInfo{
            .texture = image->handle,
            .mipLevel = copyInfo.mipLevel,
            .origin = WGPUOrigin3D{
                .x = (uint32_t)std::max(copyInfo.offset.x, 0),
                .y = (uint32_t)std::max(copyInfo.offset.y, 0),
                .z = image->type == ImageType::Image3D ? (uint32_t)copyInfo.offset.z : copyInfo.arrayLayer,
            },
            .aspect = _convertImageAspect(copyInfo.aspect),
        };
    }

    inline static WGPUExtent3D _getMipExtent(const IImage* image, uint32_t mipLevel)
    {
        return WGPUExtent3D{
            .width = std::max(1u, image->size.width >> mipLevel),
            .height = std::max(1u, image->size.height >> mipLevel),
            .depthOrArrayLayers = image->type == ImageType::Image3D ? std::max(1u, image->size.depth >> mipLevel) : 1u,
        };
    }

    void ICommandList::_reset()
    {
        wgpuCommandBufferRelease(commandBuffer);
        commandBuffer = nullptr;
    }

    inline static CommandPool* createCommandPool(IDevice* self, const CommandPoolCreateInfo& createInfo)
    {
        auto* commandPool = TL::constructFrom<ICommandPool>(TL::Context::getDefaultAllocator());
        commandPool->device = self;
        return commandPool;
    }

    inline static void commandPoolReset(ICommandPool* self)
    {
        for (ICommandList* commandList : self->commandLists)
        {
            commandList->_reset();
            TL::destructFrom(TL::Context::getDefaultAllocator(), commandList);
        }
        self->commandLists.clear();
    }

    inline static void destroyCommandPool(IDevice* self, CommandPool* handle)
    {
        auto* commandPool = (ICommandPool*)handle;
        commandPoolReset(commandPool);
        TL::destructFrom(TL::Context::getDefaultAllocator(), commandPool);
    }

    inline static CommandList* commandPoolAllocate(ICommandPool* self)
    {
        auto* commandList = TL::constructFrom<ICommandList>(TL::Context::getDefaultAllocator());
        commandList->device = self->device;
        self->commandLists.push_back(commandList);
        return commandList;
    }

    // Graphics state belongs to a render pass; compute and ray tracing state to a compute pass.
    inline static bool _matchesPass(const ICommandList* self, BindPoint bindPoint)
    {
        return self->pass == (bindPoint == BindPoint::Graphics ? PassType::Render : PassType::Compute);
    }

    inline static void cmdBegin(ICommandList* self)
    {
        WGPUCommandEncoderDescriptor descriptor{
            .nextInChain = nullptr,
            .label = {},
        };
        self->encoder = wgpuDeviceCreateCommandEncoder(self->device->m_device, &descriptor);
        self->pass = PassType::Transfer;
    }

    inline static void cmdEnd(ICommandList* self)
    {
        TL_ASSERT(self->pass == PassType::Transfer && "End with a render or compute pass still open");
        WGPUCommandBufferDescriptor descriptor{
            .nextInChain = nullptr,
            .label = {},
        };
        self->commandBuffer = wgpuCommandEncoderFinish(self->encoder, &descriptor);
        wgpuCommandEncoderRelease(self->encoder);
        self->encoder = nullptr;
    }

    // The command encoder is locked while a pass is open, so markers inside a pass go on the pass's encoder.
    inline static void cmdPushDebugMarker(ICommandList* self, const char* name, uint32_t bgra)
    {
        switch (self->pass)
        {
        case PassType::Transfer: wgpuCommandEncoderPushDebugGroup(self->encoder, _makeStringView(name)); break;
        case PassType::Render:   wgpuRenderPassEncoderPushDebugGroup(self->renderPass, _makeStringView(name)); break;
        case PassType::Compute:  wgpuComputePassEncoderPushDebugGroup(self->computePass, _makeStringView(name)); break;
        }
    }

    inline static void cmdPopDebugMarker(ICommandList* self)
    {
        switch (self->pass)
        {
        case PassType::Transfer: wgpuCommandEncoderPopDebugGroup(self->encoder); break;
        case PassType::Render:   wgpuRenderPassEncoderPopDebugGroup(self->renderPass); break;
        case PassType::Compute:  wgpuComputePassEncoderPopDebugGroup(self->computePass); break;
        }
    }

    inline static void cmdInsertDebugMarker(ICommandList* self, const char* name, uint32_t bgra)
    {
        switch (self->pass)
        {
        case PassType::Transfer: wgpuCommandEncoderInsertDebugMarker(self->encoder, _makeStringView(name)); break;
        case PassType::Render:   wgpuRenderPassEncoderInsertDebugMarker(self->renderPass, _makeStringView(name)); break;
        case PassType::Compute:  wgpuComputePassEncoderInsertDebugMarker(self->computePass, _makeStringView(name)); break;
        }
    }

    inline static void cmdAddPipelineBarrier(ICommandList* self, TL::Span<const BarrierInfo> barriers, TL::Span<const ImageBarrierInfo> imageBarriers, TL::Span<const BufferBarrierInfo> bufferBarriers)
    {
        // WebGPU performs resource-state transitions implicitly.
    }

    inline static void cmdBeginRenderPass(ICommandList* self, const RenderPassBeginInfo& beginInfo)
    {
        TL_ASSERT(self->pass == PassType::Transfer && "BeginRenderPass inside another pass");
        TL::InlineVector<WGPURenderPassColorAttachment, MaxColorAttachments> colorAttachments;
        for (auto attachment : beginInfo.colorAttachments)
        {
            auto* view = (IImageView*)attachment.view;
            auto* resolveView = (IImageView*)attachment.resolveView;
            colorAttachments.push_back(WGPURenderPassColorAttachment{
                .nextInChain = nullptr,
                .view = view->handle,
                .depthSlice = WGPU_DEPTH_SLICE_UNDEFINED,
                .resolveTarget = attachment.resolveMode == ResolveMode::Avg ? resolveView->handle : nullptr,
                .loadOp = _convertLoadOperation(attachment.loadOp),
                .storeOp = _convertStoreOperation(attachment.storeOp),
                .clearValue = _makeClearColor(view->format, attachment.clearValue),
            });
        }

        // Color-only passes have no depth view; hand WebGPU no attachment rather than an empty one.
        auto* depthView = (IImageView*)beginInfo.depthStencilAttachment.view;
        FormatInfo formatInfo = depthView ? getFormatInfo(depthView->format) : FormatInfo{};
        WGPURenderPassDepthStencilAttachment depthAttachment{
            .nextInChain = nullptr,
            .view = depthView ? depthView->handle : nullptr,
            .depthLoadOp = formatInfo.hasDepth ? _convertLoadOperation(beginInfo.depthStencilAttachment.depthLoadOp) : WGPULoadOp_Undefined,
            .depthStoreOp = formatInfo.hasDepth ? _convertStoreOperation(beginInfo.depthStencilAttachment.depthStoreOp) : WGPUStoreOp_Undefined,
            .depthClearValue = beginInfo.depthStencilAttachment.clearValue.depthValue,
            .depthReadOnly = WGPU_FALSE,
            .stencilLoadOp = formatInfo.hasStencil ? _convertLoadOperation(beginInfo.depthStencilAttachment.stencilLoadOp) : WGPULoadOp_Undefined,
            .stencilStoreOp = formatInfo.hasStencil ? _convertStoreOperation(beginInfo.depthStencilAttachment.stencilStoreOp) : WGPUStoreOp_Undefined,
            .stencilClearValue = beginInfo.depthStencilAttachment.clearValue.stencilValue,
            .stencilReadOnly = WGPU_FALSE,
        };

        WGPURenderPassDescriptor descriptor{
            .nextInChain = nullptr,
            .label = {},
            .colorAttachmentCount = colorAttachments.size(),
            .colorAttachments = colorAttachments.data(),
            .depthStencilAttachment = depthView ? &depthAttachment : nullptr,
            .occlusionQuerySet = nullptr,
            .timestampWrites = nullptr,
        };
        self->renderPass = wgpuCommandEncoderBeginRenderPass(self->encoder, &descriptor);
        self->pass = PassType::Render;
    }

    inline static void cmdEndRenderPass(ICommandList* self)
    {
        TL_ASSERT(self->pass == PassType::Render && "EndRenderPass without a render pass");
        wgpuRenderPassEncoderEnd(self->renderPass);
        wgpuRenderPassEncoderRelease(self->renderPass);
        self->renderPass = nullptr;
        self->pass = PassType::Transfer;
    }

    inline static void cmdBeginComputePass(ICommandList* self, const ComputePassBeginInfo& beginInfo)
    {
        TL_ASSERT(self->pass == PassType::Transfer && "BeginComputePass inside another pass");
        WGPUComputePassDescriptor descriptor{
            .nextInChain = nullptr,
            .label = _makeStringView(beginInfo.name),
            .timestampWrites = nullptr,
        };
        self->computePass = wgpuCommandEncoderBeginComputePass(self->encoder, &descriptor);
        self->pass = PassType::Compute;
    }

    inline static void cmdEndComputePass(ICommandList* self)
    {
        TL_ASSERT(self->pass == PassType::Compute && "EndComputePass without a compute pass");
        wgpuComputePassEncoderEnd(self->computePass);
        wgpuComputePassEncoderRelease(self->computePass);
        self->computePass = nullptr;
        self->pass = PassType::Transfer;
    }

    inline static void cmdBeginConditionalCommands(ICommandList* self, const BufferBindingInfo& conditionBuffer, bool inverted)
    {
        // Conditional rendering is not exposed by WebGPU.
    }

    inline static void cmdEndConditionalCommands(ICommandList* self)
    {
        // Conditional rendering is not exposed by WebGPU.
    }

    inline static void cmdExecute(ICommandList* self, TL::Span<const CommandList*> commandLists)
    {
        // WebGPU does not expose secondary command buffers.
    }

    inline static void cmdBindPipelineLayout(ICommandList* self, BindPoint bindPoint, const PipelineLayout* pipelineLayout)
    {
        TL_ASSERT(_matchesPass(self, bindPoint) && "BindPipelineLayout outside a pass of its bind point");
    }

    inline static void cmdSetPushConstants(ICommandList* self, BindPoint bindPoint, uint32_t offset, TL::Block content)
    {
        TL_ASSERT(_matchesPass(self, bindPoint) && "SetPushConstants outside a pass of its bind point");
        if (self->pass == PassType::Render)
        {
            wgpuRenderPassEncoderSetImmediates(self->renderPass, offset, content.ptr, content.size);
        }
        else
        {
            wgpuComputePassEncoderSetImmediates(self->computePass, offset, content.ptr, content.size);
        }
    }

    inline static void cmdPushBindGroup(ICommandList* self, BindPoint bindPoint, uint32_t firstGroup, TL::Span<const BindGroupUpdateInfo> updateInfos)
    {
        TL_ASSERT(_matchesPass(self, bindPoint) && "PushBindGroup outside a pass of its bind point");
        // WebGPU bind groups are immutable and cannot be pushed.
    }

    inline static void cmdSetBindGroups(ICommandList* self, BindPoint bindPoint, TL::Span<const BindGroupBindingInfo> bindGroups)
    {
        TL_ASSERT(_matchesPass(self, bindPoint) && "SetBindGroups outside a pass of its bind point");
        for (uint32_t groupIndex = 0; groupIndex < bindGroups.size(); ++groupIndex)
        {
            auto bindingInfo = bindGroups[groupIndex];
            auto* bindGroup = (IBindGroup*)bindingInfo.bindGroup;
            if (self->pass == PassType::Render)
            {
                wgpuRenderPassEncoderSetBindGroup(
                    self->renderPass,
                    groupIndex,
                    bindGroup ? bindGroup->handle : nullptr, // null unbinds; incomplete groups have no handle yet
                    bindingInfo.dynamicOffsets.size(),
                    bindingInfo.dynamicOffsets.data());
            }
            else
            {
                wgpuComputePassEncoderSetBindGroup(
                    self->computePass,
                    groupIndex,
                    bindGroup ? bindGroup->handle : nullptr,
                    bindingInfo.dynamicOffsets.size(),
                    bindingInfo.dynamicOffsets.data());
            }
        }
    }

    inline static void cmdBindGraphicsPipeline(ICommandList* self, const GraphicsPipeline* pipelineState)
    {
        TL_ASSERT(self->pass == PassType::Render && "BindGraphicsPipeline outside a render pass");
        auto* pipeline = (const IGraphicsPipeline*)pipelineState;
        wgpuRenderPassEncoderSetPipeline(self->renderPass, pipeline->handle);
    }

    inline static void cmdBindComputePipeline(ICommandList* self, const ComputePipeline* pipelineState)
    {
        TL_ASSERT(self->pass == PassType::Compute && "BindComputePipeline outside a compute pass");
        auto* pipeline = (const IComputePipeline*)pipelineState;
        wgpuComputePassEncoderSetPipeline(self->computePass, pipeline->handle);
    }

    inline static void cmdBindRayTracingPipeline(ICommandList* self, const RayTracingPipeline* pipelineState)
    {
        TL_ASSERT(self->pass == PassType::Compute && "BindRayTracingPipeline outside a compute pass");
        // Ray tracing is not exposed by WebGPU.
    }

    inline static void cmdSetViewport(ICommandList* self, float offsetX, float offsetY, float width, float height, float minDepth, float maxDepth)
    {
        TL_ASSERT(self->pass == PassType::Render && "SetViewport outside a render pass");
        wgpuRenderPassEncoderSetViewport(self->renderPass, offsetX, offsetY, width, height, minDepth, maxDepth);
    }

    inline static void cmdSetScissor(ICommandList* self, int32_t offsetX, int32_t offsetY, uint32_t width, uint32_t height)
    {
        TL_ASSERT(self->pass == PassType::Render && "SetScissor outside a render pass");
        wgpuRenderPassEncoderSetScissorRect(self->renderPass, (uint32_t)offsetX, (uint32_t)offsetY, width, height);
    }

    inline static void cmdBindVertexBuffers(ICommandList* self, uint32_t firstBinding, TL::Span<const BufferBindingInfo> vertexBuffers)
    {
        TL_ASSERT(self->pass == PassType::Render && "BindVertexBuffers outside a render pass");
        for (uint32_t index = 0; index < vertexBuffers.size(); ++index)
        {
            auto binding = vertexBuffers[index];
            auto* buffer = (IBuffer*)binding.buffer;
            wgpuRenderPassEncoderSetVertexBuffer(
                self->renderPass,
                firstBinding + index,
                buffer->handle,
                binding.offset,
                _resolveBufferRange(buffer, binding.offset, binding.range));
        }
    }

    inline static void cmdBindIndexBuffer(ICommandList* self, const BufferBindingInfo& indexBuffer, IndexType indexType)
    {
        TL_ASSERT(self->pass == PassType::Render && "BindIndexBuffer outside a render pass");
        auto* buffer = (IBuffer*)indexBuffer.buffer;
        WGPUIndexFormat format = indexType == IndexType::uint32 ? WGPUIndexFormat_Uint32 : WGPUIndexFormat_Uint16;
        wgpuRenderPassEncoderSetIndexBuffer(
            self->renderPass,
            buffer->handle,
            format,
            indexBuffer.offset,
            _resolveBufferRange(buffer, indexBuffer.offset, indexBuffer.range));
    }

    inline static void cmdDraw(ICommandList* self, uint32_t vertexCount, uint32_t instanceCount, uint32_t firstVertex, uint32_t firstInstance)
    {
        TL_ASSERT(self->pass == PassType::Render && "Draw outside a render pass");
        wgpuRenderPassEncoderDraw(self->renderPass, vertexCount, instanceCount, firstVertex, firstInstance);
    }

    inline static void cmdDrawIndexed(ICommandList* self, uint32_t indexCount, uint32_t instanceCount, uint32_t firstIndex, int32_t vertexOffset, uint32_t firstInstance)
    {
        TL_ASSERT(self->pass == PassType::Render && "DrawIndexed outside a render pass");
        wgpuRenderPassEncoderDrawIndexed(self->renderPass, indexCount, instanceCount, firstIndex, vertexOffset, firstInstance);
    }

    inline static void cmdDrawMeshTasks(ICommandList* self, uint32_t x, uint32_t y, uint32_t z)
    {
        TL_ASSERT(self->pass == PassType::Render && "DrawMeshTasks outside a render pass");
        // Mesh shading is not exposed by WebGPU.
    }

    inline static void cmdDrawIndirect(ICommandList* self, const BufferBindingInfo& argumentBuffer, const BufferBindingInfo& countBuffer, uint32_t maxDrawCount, uint32_t stride)
    {
        TL_ASSERT(self->pass == PassType::Render && "DrawIndirect outside a render pass");
        auto* arguments = (IBuffer*)argumentBuffer.buffer;
        for (uint32_t drawIndex = 0; drawIndex < maxDrawCount; ++drawIndex)
            wgpuRenderPassEncoderDrawIndirect(self->renderPass, arguments->handle, argumentBuffer.offset + (uint64_t)drawIndex * stride);
    }

    inline static void cmdDrawIndexedIndirect(ICommandList* self, const BufferBindingInfo& argumentBuffer, const BufferBindingInfo& countBuffer, uint32_t maxDrawCount, uint32_t stride)
    {
        TL_ASSERT(self->pass == PassType::Render && "DrawIndexedIndirect outside a render pass");
        auto* arguments = (IBuffer*)argumentBuffer.buffer;
        for (uint32_t drawIndex = 0; drawIndex < maxDrawCount; ++drawIndex)
            wgpuRenderPassEncoderDrawIndexedIndirect(self->renderPass, arguments->handle, argumentBuffer.offset + (uint64_t)drawIndex * stride);
    }

    inline static void cmdDrawMeshTasksIndirect(ICommandList* self, const BufferBindingInfo& argumentBuffer, const BufferBindingInfo& countBuffer, uint32_t drawNum, uint32_t stride)
    {
        TL_ASSERT(self->pass == PassType::Render && "DrawMeshTasksIndirect outside a render pass");
        // Mesh shading is not exposed by WebGPU.
    }

    inline static void cmdDispatch(ICommandList* self, uint32_t x, uint32_t y, uint32_t z)
    {
        TL_ASSERT(self->pass == PassType::Compute && "Dispatch outside a compute pass");
        wgpuComputePassEncoderDispatchWorkgroups(self->computePass, x, y, z);
    }

    inline static void cmdDispatchIndirect(ICommandList* self, const BufferBindingInfo& argumentBuffer)
    {
        TL_ASSERT(self->pass == PassType::Compute && "DispatchIndirect outside a compute pass");
        auto* buffer = (IBuffer*)argumentBuffer.buffer;
        wgpuComputePassEncoderDispatchWorkgroupsIndirect(self->computePass, buffer->handle, argumentBuffer.offset);
    }

    inline static void cmdDispatchRays(ICommandList* self, const DispatchRaysInfo& dispatchRaysDesc)
    {
        TL_ASSERT(self->pass == PassType::Compute && "DispatchRays outside a compute pass");
        // Ray tracing is not exposed by WebGPU.
    }

    inline static void cmdDispatchRaysIndirect(ICommandList* self, const BufferBindingInfo& argumentBuffer)
    {
        TL_ASSERT(self->pass == PassType::Compute && "DispatchRaysIndirect outside a compute pass");
        // Ray tracing is not exposed by WebGPU.
    }

    inline static void cmdCopyBuffer(ICommandList* self, const Buffer* srcBuffer, uint64_t srcOffset, const Buffer* dstBuffer, uint64_t dstOffset, uint64_t size)
    {
        TL_ASSERT(self->pass == PassType::Transfer && "CopyBuffer inside a render or compute pass");
        auto* source = (const IBuffer*)srcBuffer;
        auto* destination = (const IBuffer*)dstBuffer;
        wgpuCommandEncoderCopyBufferToBuffer(self->encoder, source->handle, srcOffset, destination->handle, dstOffset, size);
    }

    inline static void cmdCopyImage(ICommandList* self, const ImageCopyInfo& srcImage, const ImageCopyInfo& dstImage, const Size3D& size)
    {
        TL_ASSERT(self->pass == PassType::Transfer && "CopyImage inside a render or compute pass");
        WGPUTexelCopyTextureInfo source = _makeTextureCopy(srcImage);
        WGPUTexelCopyTextureInfo destination = _makeTextureCopy(dstImage);
        WGPUExtent3D extent{
            .width = size.width,
            .height = size.height,
            .depthOrArrayLayers = size.depth,
        };
        wgpuCommandEncoderCopyTextureToTexture(self->encoder, &source, &destination, &extent);
    }

    inline static void cmdCopyImageToBuffer(ICommandList* self, const ImageCopyInfo& srcImage, const ImageMemoryLayout& layout, const Buffer* dstBuffer)
    {
        TL_ASSERT(self->pass == PassType::Transfer && "CopyImageToBuffer inside a render or compute pass");
        auto* image = (IImage*)srcImage.image;
        auto* buffer = (const IBuffer*)dstBuffer;
        WGPUTexelCopyTextureInfo source = _makeTextureCopy(srcImage);
        WGPUTexelCopyBufferInfo destination{
            .layout = WGPUTexelCopyBufferLayout{
                .offset = layout.offset,
                .bytesPerRow = layout.bytesPerRow ? layout.bytesPerRow : WGPU_COPY_STRIDE_UNDEFINED,
                .rowsPerImage = layout.rowsPerImage ? layout.rowsPerImage : WGPU_COPY_STRIDE_UNDEFINED,
            },
            .buffer = buffer->handle,
        };
        WGPUExtent3D extent = _getMipExtent(image, srcImage.mipLevel);
        wgpuCommandEncoderCopyTextureToBuffer(self->encoder, &source, &destination, &extent);
    }

    inline static void cmdCopyBufferToImage(ICommandList* self, const Buffer* srcBuffer, const ImageCopyInfo& dstImage, const ImageMemoryLayout& layout)
    {
        TL_ASSERT(self->pass == PassType::Transfer && "CopyBufferToImage inside a render or compute pass");
        auto* buffer = (const IBuffer*)srcBuffer;
        auto* image = (IImage*)dstImage.image;
        WGPUTexelCopyBufferInfo source{
            .layout = WGPUTexelCopyBufferLayout{
                .offset = layout.offset,
                .bytesPerRow = layout.bytesPerRow ? layout.bytesPerRow : WGPU_COPY_STRIDE_UNDEFINED,
                .rowsPerImage = layout.rowsPerImage ? layout.rowsPerImage : WGPU_COPY_STRIDE_UNDEFINED,
            },
            .buffer = buffer->handle,
        };
        WGPUTexelCopyTextureInfo destination = _makeTextureCopy(dstImage);
        WGPUExtent3D extent = _getMipExtent(image, dstImage.mipLevel);
        wgpuCommandEncoderCopyBufferToTexture(self->encoder, &source, &destination, &extent);
    }

    inline static void cmdCopyAccelerationStructure(ICommandList* self, AccelerationStructure* dst, const AccelerationStructure* src, CopyMode copyMode)
    {
        TL_ASSERT(self->pass == PassType::Transfer && "CopyAccelerationStructure inside a render or compute pass");
        // Acceleration structures are not exposed by WebGPU.
    }

    inline static void cmdCopyMicromap(ICommandList* self, Micromap* dst, const Micromap* src, CopyMode copyMode)
    {
        TL_ASSERT(self->pass == PassType::Transfer && "CopyMicromap inside a render or compute pass");
        // Micromaps are not exposed by WebGPU.
    }

    inline static void cmdClearBuffer(ICommandList* self, const BufferBindingInfo& binding)
    {
        TL_ASSERT(self->pass == PassType::Transfer && "ClearBuffer inside a render or compute pass");
        auto* buffer = (IBuffer*)binding.buffer;
        wgpuCommandEncoderClearBuffer(self->encoder, buffer->handle, binding.offset, _resolveBufferRange(buffer, binding.offset, binding.range));
    }

    inline static void cmdBuildTlas(ICommandList* self, TL::Span<const TlasBuildInfo> buildInfos)
    {
        TL_ASSERT(self->pass == PassType::Transfer && "BuildTlas inside a render or compute pass");
        // Acceleration structures are not exposed by WebGPU.
    }

    inline static void cmdBuildBlas(ICommandList* self, TL::Span<const BlasBuildInfo> buildInfos)
    {
        TL_ASSERT(self->pass == PassType::Transfer && "BuildBlas inside a render or compute pass");
        // Acceleration structures are not exposed by WebGPU.
    }

    inline static void cmdBuildMicromaps(ICommandList* self, TL::Span<const MicromapBuildInfo> buildInfos)
    {
        TL_ASSERT(self->pass == PassType::Transfer && "BuildMicromaps inside a render or compute pass");
        // Micromaps are not exposed by WebGPU.
    }

    inline static void cmdWriteAccelerationStructuresSizes(ICommandList* self, TL::Span<const AccelerationStructure*> accelerationStructures, QueryPool* queryPool, uint32_t queryPoolOffset)
    {
        TL_ASSERT(self->pass == PassType::Transfer && "WriteAccelerationStructuresSizes inside a render or compute pass");
        // Acceleration structures are not exposed by WebGPU.
    }

    inline static void cmdWriteMicromapsSizes(ICommandList* self, TL::Span<const Micromap*> micromaps, QueryPool* queryPool, uint32_t queryPoolOffset)
    {
        TL_ASSERT(self->pass == PassType::Transfer && "WriteMicromapsSizes inside a render or compute pass");
        // Micromaps are not exposed by WebGPU.
    }

    inline static void cmdResetQueries(ICommandList* self, QueryPool* queryPool, uint32_t first, uint32_t count)
    {
    }

    inline static void cmdWriteTimestamp(ICommandList* self, QueryPool* queryPool, uint32_t index)
    {
    }

    inline static void cmdBeginQuery(ICommandList* self, QueryPool* queryPool, uint32_t index)
    {
    }

    inline static void cmdEndQuery(ICommandList* self, QueryPool* queryPool, uint32_t index)
    {
    }

    inline static void cmdResolveQueries(ICommandList* self, QueryPool* queryPool, uint32_t first, uint32_t count, Buffer* dst, uint64_t dstOffset)
    {
    }

    ////////////////////////////////////////////////////////////////////////////////////////////////////////////
    // Device interface
    ////////////////////////////////////////////////////////////////////////////////////////////////////////////

    inline static void deviceWaitIdle(IDevice* self) {}

    inline static BackendType deviceGetBackend(IDevice* self)
    {
        return BackendType::WebGPU;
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
        return graphicsTimeline;
    }

    inline static uint64_t deviceGetNativeHandle(IDevice* self, NativeHandleType type, uint64_t handle)
    {
        switch (type)
        {
        case NativeHandleType::Device: return (uint64_t)(uintptr_t)self->m_device;
        case NativeHandleType::CommandList: return (uint64_t)(uintptr_t)((ICommandList*)(CommandList*)handle)->commandBuffer;
        case NativeHandleType::Buffer: return (uint64_t)(uintptr_t)((IBuffer*)(Buffer*)handle)->handle;
        case NativeHandleType::Image: return (uint64_t)(uintptr_t)((IImage*)(Image*)handle)->handle;
        case NativeHandleType::ImageView: return (uint64_t)(uintptr_t)((IImageView*)(ImageView*)handle)->handle;
        case NativeHandleType::Sampler: return (uint64_t)(uintptr_t)((ISampler*)(Sampler*)handle)->handle;
        case NativeHandleType::ShaderModule: return (uint64_t)(uintptr_t)((IShaderModule*)(ShaderModule*)handle)->handle;
        case NativeHandleType::Pipeline: return (uint64_t)(uintptr_t)((IGraphicsPipeline*)(GraphicsPipeline*)handle)->handle;
        case NativeHandleType::PipelineLayout: return (uint64_t)(uintptr_t)((IPipelineLayout*)(PipelineLayout*)handle)->handle;
        case NativeHandleType::BindGroupLayout: return (uint64_t)(uintptr_t)((IBindGroupLayout*)(BindGroupLayout*)handle)->handle;
        case NativeHandleType::BindGroup: return (uint64_t)(uintptr_t)((IBindGroup*)(BindGroup*)handle)->handle;
        case NativeHandleType::Swapchain: return (uint64_t)(uintptr_t)((ISwapchain*)(Swapchain*)handle)->surface;
        default: std::abort();
        }
    }

    inline static Queue* deviceGetQueue(IDevice* self, QueueType queueType)
    {
        return &self->m_queue;
    }

    inline static uint64_t bufferGetDeviceAddress(IDevice* self, Buffer* buffer)
    {
        return 0;
    }

    inline static uint64_t accelerationStructureGetDeviceAddress(IDevice* self, AccelerationStructure* handle)
    {
        return 0;
    }

    inline static AccelerationStructureSizesInfo accelerationStructureGetSizesInfo(IDevice* self, AccelerationStructure* as)
    {
        return {};
    }

    inline static uint64_t fenceGetValue(IDevice* self, Fence* handle)
    {
        return ((IFence*)handle)->value.load();
    }

    ////////////////////////////////////////////////////////////////////////////////////////////////////////////
    // Platform
    ////////////////////////////////////////////////////////////////////////////////////////////////////////////

    inline static WGPUSurface _createSurface(IDevice* device, const SwapchainCreateInfo& createInfo)
    {
#if defined(__EMSCRIPTEN__)
        WGPUEmscriptenSurfaceSourceCanvasHTMLSelector source{
            .chain = WGPUChainedStruct{
                .next = nullptr,
                .sType = WGPUSType_EmscriptenSurfaceSourceCanvasHTMLSelector,
            },
            .selector = _makeStringView(createInfo.htmlCanvasSelector),
        };
        WGPUSurfaceDescriptor descriptor{
            .nextInChain = &source.chain,
            .label = _makeStringView(createInfo.name),
        };
        return wgpuInstanceCreateSurface(device->m_instance, &descriptor);
#else
        // TODO: Create the surface from the desktop platform descriptor.
        std::abort();
#endif
    }
} // namespace neon::gpu::webgpu
