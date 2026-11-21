#pragma once

#ifndef WIN32_LEAN_AND_MEAN
    #define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
    #define NOMINMAX
#endif

#include <RHI/RHI.h>

#include <TL/Log.hpp>

#include <D3D12MemAlloc.h>
#include <d3d12.h>
#include <dxgi1_6.h>

#include <atomic>

namespace RHI::D3D12
{
    inline constexpr uint32_t MaxCommandListsPerPool = 64;
    inline constexpr uint32_t MaxBindingsPerGroup = 64;

    struct IDevice;

    struct IFence : Fence
    {
        ID3D12Fence* m_fence = nullptr;
        std::atomic_uint64_t m_value = 0;
    };

    struct IBindGroupLayout : BindGroupLayout
    {
    };

    struct IBindGroup : BindGroup
    {
        IBindGroupLayout* m_layout = nullptr;
        D3D12_CPU_DESCRIPTOR_HANDLE m_resourceCpuHandle = {};
        D3D12_GPU_DESCRIPTOR_HANDLE m_resourceGpuHandle = {};
        D3D12_CPU_DESCRIPTOR_HANDLE m_samplerCpuHandle = {};
        D3D12_GPU_DESCRIPTOR_HANDLE m_samplerGpuHandle = {};
    };

    struct IShaderModule : ShaderModule
    {
    };

    struct IPipelineLayout : PipelineLayout
    {
        ID3D12RootSignature* m_rootSignature = nullptr;
    };

    struct IGraphicsPipeline : GraphicsPipeline
    {
        ID3D12PipelineState* m_pipelineState = nullptr;
        IPipelineLayout* m_layout = nullptr;
    };

    struct IComputePipeline : ComputePipeline
    {
        ID3D12PipelineState* m_pipelineState = nullptr;
        IPipelineLayout* m_layout = nullptr;
    };

    struct IRayTracingPipeline : RayTracingPipeline
    {
        ID3D12StateObject* m_stateObject = nullptr;
        IPipelineLayout* m_layout = nullptr;
    };

    struct IQueryPool : QueryPool
    {
        ID3D12QueryHeap* m_queryHeap = nullptr;
    };

    struct IBuffer : Buffer
    {
        ID3D12Resource* m_resource = nullptr;
        D3D12MA::Allocation* m_allocation = nullptr;
        D3D12_GPU_VIRTUAL_ADDRESS m_address = 0;
    };

    struct IImage : Image
    {
        ID3D12Resource* m_resource = nullptr;
        D3D12MA::Allocation* m_allocation = nullptr;
        bool m_ownsResource = false;
    };

    struct IImageView : ImageView
    {
        D3D12_CPU_DESCRIPTOR_HANDLE m_rtv = {};
        D3D12_CPU_DESCRIPTOR_HANDLE m_dsv = {};
        D3D12_CPU_DESCRIPTOR_HANDLE m_srv = {};
        D3D12_CPU_DESCRIPTOR_HANDLE m_uav = {};
    };

    struct ISampler : Sampler
    {
        D3D12_CPU_DESCRIPTOR_HANDLE m_cpuHandle = {};
        D3D12_GPU_DESCRIPTOR_HANDLE m_gpuHandle = {};
    };

    struct IAccelerationStructure : AccelerationStructure
    {
        ID3D12Resource* m_resource = nullptr;
        D3D12MA::Allocation* m_allocation = nullptr;
        D3D12_GPU_VIRTUAL_ADDRESS m_address = 0;
        AccelerationStructureSizesInfo m_sizes = {};
    };

    struct IMicromap : Micromap
    {
    };

    struct ISwapchain : Swapchain
    {
        IDXGISwapChain4* m_swapchain = nullptr;
        SwapchainConfigureInfo m_configuration = {};
    };

    struct ICommandPool : RHI::CommandPool
    {
        IDevice* m_device = nullptr;
        ID3D12CommandAllocator* m_allocator = nullptr;
        QueueType m_queueType = QueueType::Graphics;
    };

    struct ICommandList : RHI::CommandList
    {
        IDevice* m_device = nullptr;
        ICommandPool* m_commandPool = nullptr;
        ID3D12GraphicsCommandList* m_commandList = nullptr;
    };

    struct IQueue : RHI::Queue
    {
        IDevice* m_device = nullptr;
        ID3D12CommandQueue* m_queue = nullptr;
        ID3D12Fence* m_fence = nullptr;
        HANDLE m_fenceEvent = nullptr;
        uint64_t m_fenceValue = 0;
        QueueType m_queueType = QueueType::Graphics;
    };

    struct IDevice : RHI::Device
    {
        BackendType m_backend = BackendType::DirectX12_2;
        DeviceFeatures m_features = {};
        DeviceLimits m_limits = {};

        IDXGIFactory6* m_dxgiFactory = nullptr;
        IDXGIAdapter1* m_dxgiAdapter = nullptr;
        ID3D12Device* m_device = nullptr;
        D3D12MA::Allocator* m_allocator = nullptr;

        IQueue m_queue[uint32_t(QueueType::Transfer) + 1] = {};

        ID3D12DescriptorHeap* m_rtvHeap = nullptr;
        ID3D12DescriptorHeap* m_dsvHeap = nullptr;
        ID3D12DescriptorHeap* m_resourceHeap = nullptr;
        ID3D12DescriptorHeap* m_samplerHeap = nullptr;
    };

    ////////////////////////////////////////////////////////////////////////////////////////////////////////////
    // Device
    ////////////////////////////////////////////////////////////////////////////////////////////////////////////

    inline static void queueBeginAnnotation(IQueue* self, const char* name, uint32_t bgra) {}

    inline static void queueEndAnnotation(IQueue* self) {}

    inline static void queueInsertAnnotation(IQueue* self, const char* name, uint32_t bgra) {}

    inline static void queueSubmit(IQueue* self, const QueueSubmitInfo& submitInfo) {}

    inline static void queueWaitIdle(IQueue* self) {}

    inline static void queueWaitFence(IQueue* self, Fence* fence, uint64_t value) {}

    inline static Device* createDevice(BackendType, const ApplicationInfo& appInfo)
    {
        TL::LogInfo("RHI: initializing D3D12 device");
        return nullptr;
    }

    inline static void destroyDevice(Device* device) {}

    inline static void deviceWaitIdle(IDevice* self) {}

    inline static BackendType deviceGetBackend(IDevice* self)
    {
        return BackendType::DirectX12_2;
    }

    inline static DeviceFeatures deviceGetFeatures(IDevice* self)
    {
        return {};
    }

    inline static DeviceLimits deviceGetLimits(IDevice* self)
    {
        return {};
    }

    inline static uint64_t deviceGarbageCollect(IDevice* self, uint64_t graphicsTimeline)
    {
        return 0;
    }

    inline static uint64_t deviceGetNativeHandle(IDevice* self, NativeHandleType type, uint64_t handle)
    {
        return 0;
    }

    inline static Queue* deviceGetQueue(IDevice* self, QueueType queueType)
    {
        return nullptr;
    }

    inline static ShaderModule* createShaderModule(IDevice* self, const ShaderModuleCreateInfo& createInfo)
    {
        return nullptr;
    }

    inline static void destroyShaderModule(IDevice* self, ShaderModule* shaderModule) {}

    inline static BindGroupLayout* createBindGroupLayout(IDevice* self, const BindGroupLayoutCreateInfo& createInfo)
    {
        return nullptr;
    }

    inline static void destroyBindGroupLayout(IDevice* self, BindGroupLayout* handle) {}

    inline static BindGroup* createBindGroup(IDevice* self, const BindGroupCreateInfo& createInfo)
    {
        return nullptr;
    }

    inline static void destroyBindGroup(IDevice* self, BindGroup* handle) {}

    inline static void bindGroupUpdate(IDevice* self, BindGroup* handle, const BindGroupUpdateInfo& updateInfo) {}

    inline static PipelineLayout* createPipelineLayout(IDevice* self, const PipelineLayoutCreateInfo& createInfo)
    {
        return nullptr;
    }

    inline static void destroyPipelineLayout(IDevice* self, PipelineLayout* handle) {}

    inline static GraphicsPipeline* createGraphicsPipeline(IDevice* self, const GraphicsPipelineCreateInfo& createInfo)
    {
        return nullptr;
    }

    inline static void destroyGraphicsPipeline(IDevice* self, GraphicsPipeline* handle) {}

    inline static ComputePipeline* createComputePipeline(IDevice* self, const ComputePipelineCreateInfo& createInfo)
    {
        return nullptr;
    }

    inline static void destroyComputePipeline(IDevice* self, ComputePipeline* handle) {}

    inline static RayTracingPipeline* createRayTracingPipeline(IDevice* self, const RayTracingPipelineCreateInfo& createInfo)
    {
        return nullptr;
    }

    inline static void destroyRayTracingPipeline(IDevice* self, RayTracingPipeline* handle) {}

    inline static void rayTracingPipelineGetShaderBindingTableEntry(IDevice* self, RayTracingPipeline* handle, uint32_t group, size_t size, void* dstHandle) {}

    inline static Buffer* createBuffer(IDevice* self, const BufferCreateInfo& createInfo)
    {
        return nullptr;
    }

    inline static void destroyBuffer(IDevice* self, Buffer* handle) {}

    inline static uint64_t bufferGetDeviceAddress(IDevice* self, Buffer* buffer)
    {
        return 0;
    }

    inline static DeviceMemoryPtr bufferMap(IDevice* self, Buffer* buffer, uint64_t offset, uint64_t sizeBytes)
    {
        return nullptr;
    }

    inline static void bufferUnmap(IDevice* self, Buffer* buffer) {}

    inline static void bufferFlush(IDevice* self, Buffer* buffer, uint64_t offset, uint64_t sizeBytes) {}

    inline static void bufferWriteMapped(IDevice* self, Buffer* buffer, uint64_t offset, const void* src, size_t size) {}

    inline static void bufferReadMapped(IDevice* self, Buffer* buffer, uint64_t offset, void* dst, size_t size) {}

    inline static Image* createImage(IDevice* self, const ImageCreateInfo& createInfo)
    {
        return nullptr;
    }

    inline static void destroyImage(IDevice* self, Image* handle) {}

    inline static ImageView* createImageView(IDevice* self, const ImageViewCreateInfo& createInfo)
    {
        return nullptr;
    }

    inline static void destroyImageView(IDevice* self, ImageView* handle) {}

    inline static Sampler* createSampler(IDevice* self, const SamplerCreateInfo& createInfo)
    {
        return nullptr;
    }

    inline static void destroySampler(IDevice* self, Sampler* handle) {}

    inline static AccelerationStructure* createAccelerationStructure(IDevice* self, const AccelerationStructureCreateInfo& createInfo)
    {
        return nullptr;
    }

    inline static void destroyAccelerationStructure(IDevice* self, AccelerationStructure* handle) {}

    inline static uint64_t accelerationStructureGetDeviceAddress(IDevice* self, AccelerationStructure* handle)
    {
        return 0;
    }

    inline static AccelerationStructureSizesInfo accelerationStructureGetSizesInfo(IDevice* self, AccelerationStructure* accelerationStructure)
    {
        return {};
    }

    inline static Micromap* createMicromap(IDevice* self, const MicromapCreateInfo& createInfo)
    {
        return nullptr;
    }

    inline static void destroyMicromap(IDevice* self, Micromap* handle) {}

    inline static CommandPool* createCommandPool(IDevice* self, const CommandPoolCreateInfo& createInfo)
    {
        return nullptr;
    }

    inline static void destroyCommandPool(IDevice* self, CommandPool* handle) {}

    inline static Fence* createFence(IDevice* self, const FenceCreateInfo& createInfo)
    {
        return nullptr;
    }

    inline static void destroyFence(IDevice* self, Fence* handle) {}

    inline static uint64_t fenceGetValue(IDevice* self, Fence* handle)
    {
        return 0;
    }

    inline static QueryPool* createQueryPool(IDevice* self, const QueryPoolCreateInfo& createInfo)
    {
        return nullptr;
    }

    inline static void destroyQueryPool(IDevice* self, QueryPool* handle) {}

    inline static Swapchain* createSwapchain(IDevice* self, const SwapchainCreateInfo& createInfo)
    {
        return nullptr;
    }

    inline static void destroySwapchain(IDevice* self, Swapchain* swapchain) {}

    inline static uint32_t swapchainGetImagesCount(IDevice* self, Swapchain* swapchain)
    {
        return 0;
    }

    inline static SwapchainAcquireResult swapchainAcquireImage(IDevice* self, Swapchain* swapchain)
    {
        return {};
    }

    inline static SurfaceCapabilities swapchainGetSurfaceCapabilities(IDevice* self, Swapchain* swapchain)
    {
        return {};
    }

    inline static SwapchainResult swapchainResize(IDevice* self, Swapchain* swapchain, const Size2D& size)
    {
        return SwapchainResult::ErrorUnknown;
    }

    inline static SwapchainResult swapchainConfigure(IDevice* self, Swapchain* swapchain, const SwapchainConfigureInfo& configInfo)
    {
        return SwapchainResult::ErrorUnknown;
    }

    ////////////////////////////////////////////////////////////////////////////////////////////////////////////
    // Command list
    ////////////////////////////////////////////////////////////////////////////////////////////////////////////

    inline static void commandPoolReset(ICommandPool*) {}

    inline static CommandList* commandPoolAllocate(ICommandPool*)
    {
        return nullptr;
    }

    inline static void cmdBegin(ICommandList*) {}

    inline static void cmdEnd(ICommandList*) {}

    inline static void cmdPushDebugMarker(ICommandList*, const char*, uint32_t) {}

    inline static void cmdPopDebugMarker(ICommandList*) {}

    inline static void cmdInsertDebugMarker(ICommandList*, const char*, uint32_t) {}

    inline static void cmdAddPipelineBarrier(ICommandList*, TL::Span<const BarrierInfo>, TL::Span<const ImageBarrierInfo>, TL::Span<const BufferBarrierInfo>) {}

    inline static void cmdBeginRenderPass(ICommandList*, const RenderPassBeginInfo&) {}

    inline static void cmdEndRenderPass(ICommandList*) {}

    inline static void cmdBeginComputePass(ICommandList*, const ComputePassBeginInfo&) {}

    inline static void cmdEndComputePass(ICommandList*) {}

    inline static void cmdBeginConditionalCommands(ICommandList*, const BufferBindingInfo&, bool) {}

    inline static void cmdEndConditionalCommands(ICommandList*) {}

    inline static void cmdExecute(ICommandList*, TL::Span<const CommandList*>) {}

    inline static void cmdBindPipelineLayout(ICommandList*, BindPoint, const PipelineLayout*) {}

    inline static void cmdSetPushConstants(ICommandList*, BindPoint, uint32_t, TL::Block) {}

    inline static void cmdPushBindGroup(ICommandList*, BindPoint, uint32_t, TL::Span<const BindGroupUpdateInfo>) {}

    inline static void cmdSetBindGroups(ICommandList*, BindPoint, TL::Span<const BindGroupBindingInfo>) {}

    inline static void cmdBindGraphicsPipeline(ICommandList*, const GraphicsPipeline*) {}

    inline static void cmdBindComputePipeline(ICommandList*, const ComputePipeline*) {}

    inline static void cmdBindRayTracingPipeline(ICommandList*, const RayTracingPipeline*) {}

    inline static void cmdSetViewport(ICommandList*, float, float, float, float, float, float) {}

    inline static void cmdSetScissor(ICommandList*, int32_t, int32_t, uint32_t, uint32_t) {}

    inline static void cmdBindVertexBuffers(ICommandList*, uint32_t, TL::Span<const BufferBindingInfo>) {}

    inline static void cmdBindIndexBuffer(ICommandList*, const BufferBindingInfo&, IndexType) {}

    inline static void cmdDraw(ICommandList*, uint32_t, uint32_t, uint32_t, uint32_t) {}

    inline static void cmdDrawIndexed(ICommandList*, uint32_t, uint32_t, uint32_t, int32_t, uint32_t) {}

    inline static void cmdDrawMeshTasks(ICommandList*, uint32_t, uint32_t, uint32_t) {}

    inline static void cmdDrawIndirect(ICommandList*, const BufferBindingInfo&, const BufferBindingInfo&, uint32_t, uint32_t) {}

    inline static void cmdDrawIndexedIndirect(ICommandList*, const BufferBindingInfo&, const BufferBindingInfo&, uint32_t, uint32_t) {}

    inline static void cmdDrawMeshTasksIndirect(ICommandList*, const BufferBindingInfo&, const BufferBindingInfo&, uint32_t, uint32_t) {}

    inline static void cmdDispatch(ICommandList*, uint32_t, uint32_t, uint32_t) {}

    inline static void cmdDispatchIndirect(ICommandList*, const BufferBindingInfo&) {}

    inline static void cmdDispatchRays(ICommandList*, const DispatchRaysInfo&) {}

    inline static void cmdDispatchRaysIndirect(ICommandList*, const BufferBindingInfo&) {}

    inline static void cmdCopyBuffer(ICommandList*, const Buffer*, uint64_t, const Buffer*, uint64_t, uint64_t) {}

    inline static void cmdCopyImage(ICommandList*, const ImageCopyInfo&, const ImageCopyInfo&, const Size3D&) {}

    inline static void cmdCopyImageToBuffer(ICommandList*, const ImageCopyInfo&, const ImageMemoryLayout&, const Buffer*) {}

    inline static void cmdCopyBufferToImage(ICommandList*, const Buffer*, const ImageCopyInfo&, const ImageMemoryLayout&) {}

    inline static void cmdCopyAccelerationStructure(ICommandList*, AccelerationStructure*, const AccelerationStructure*, CopyMode) {}

    inline static void cmdCopyMicromap(ICommandList*, Micromap*, const Micromap*, CopyMode) {}

    inline static void cmdClearBuffer(ICommandList*, const BufferBindingInfo&) {}

    inline static void cmdBuildTlas(ICommandList*, TL::Span<const TlasBuildInfo>) {}

    inline static void cmdBuildBlas(ICommandList*, TL::Span<const BlasBuildInfo>) {}

    inline static void cmdBuildMicromaps(ICommandList*, TL::Span<const MicromapBuildInfo>) {}

    inline static void cmdWriteAccelerationStructuresSizes(ICommandList*, TL::Span<const AccelerationStructure*>, QueryPool*, uint32_t) {}

    inline static void cmdWriteMicromapsSizes(ICommandList*, TL::Span<const Micromap*>, QueryPool*, uint32_t) {}
} // namespace RHI::D3D12
