#pragma once

#ifndef WIN32_LEAN_AND_MEAN
    #define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
    #define NOMINMAX
#endif

#include <neon-gpu/neon-gpu.h>

#include <TL/Allocator/Allocator.hpp>
#include <TL/Assert.hpp>
#include <TL/Containers/InlineVector.hpp>
#include <TL/Containers/Vector.hpp>
#include <TL/Log.hpp>
#include <TL/OffsetAllocator/offsetAllocator.hpp>

#include <D3D12MemAlloc.h>
#include <d3d12.h>
#include <dxgi1_6.h>

#include <algorithm>
#include <atomic>
#include <cstring>
#include <cwchar>
#include <iterator>
#include <mutex>
#include <string>

namespace neon::gpu::d3d12
{
    namespace Limits
    {
        inline constexpr size_t   ColorAttachments              = 8;
        inline constexpr size_t   BarrierBatch                  = 64;
        inline constexpr size_t   QueueCommandLists             = 64;
        inline constexpr size_t   CommandListsPerPool           = 64;
        inline constexpr size_t   SwapchainImages               = 4;
        inline constexpr size_t   BindingsPerGroup              = 64;
        inline constexpr size_t   DynamicBuffersPerGroup        = 8;
        inline constexpr size_t   BindGroupsPerPipeline         = 4;
        inline constexpr size_t   RootParameters                = 32;
        inline constexpr size_t   VertexBuffers                 = 16;
        inline constexpr size_t   VertexAttributes              = 32;
        inline constexpr size_t   ShaderStages                  = 16;
        inline constexpr size_t   RayTracingShaders             = 64;
        inline constexpr size_t   AccelerationStructures        = 64;
        inline constexpr size_t   AccelerationGeometries        = 64;
        inline constexpr size_t   CommandSignatures             = 32;
        inline constexpr uint32_t RenderTargetViews             = 4096;
        inline constexpr uint32_t DepthStencilViews             = 1024;
        inline constexpr uint32_t ResourceDescriptors           = 1000000; // the resource binding tier 1 and 2 maximum
        inline constexpr uint32_t SamplerDescriptors            = D3D12_MAX_SHADER_VISIBLE_SAMPLER_HEAP_SIZE;
        inline constexpr uint32_t TransientResourceDescriptors  = 4096; // per command pool, for pushed bind groups
        inline constexpr uint32_t TransientSamplerDescriptors   = 64;
        inline constexpr uint32_t RayPayloadSize                = 64; // RHI carries no payload size; shaders must stay within it
        inline constexpr uint64_t ZeroBufferSize                = 1 << 20;
    } // namespace Limits

    // Shaders declare push constants as `ConstantBuffer<T> : register(b0, space<PushConstantSpace>)`.
    inline constexpr uint32_t PushConstantSpace = 1000;

// Evaluates a D3D12/DXGI call once, asserting success and logging the HRESULT on failure.
#define D3D_CHECK(expr)                                                                      \
    do                                                                                       \
    {                                                                                        \
        HRESULT d3dCheckResult_ = (expr);                                                    \
        if (FAILED(d3dCheckResult_))                                                         \
            ::TL::LogError(#expr " failed: HRESULT 0x{:08X}", (uint32_t)d3dCheckResult_);    \
        TL_ASSERT(SUCCEEDED(d3dCheckResult_));                                               \
    } while (0)

    struct IDevice;
    struct IImage;

    enum class DescriptorHeapType : uint8_t
    {
        RenderTarget,
        DepthStencil,
        Resource,
        Sampler,
        Count,
    };

    struct DescriptorHeap
    {
        ID3D12DescriptorHeap*       heap      = nullptr;
        D3D12_CPU_DESCRIPTOR_HANDLE cpuBase   = {};
        D3D12_GPU_DESCRIPTOR_HANDLE gpuBase   = {}; // shader-visible heaps only
        uint32_t                    increment = 0;
        OffsetAllocator::Allocator  allocator;
        std::mutex                  mutex;
    };

    struct IFence : Fence
    {
        ID3D12Fence* fence = nullptr; // null for a swapchain's acquire fence, which is never waited on
    };

    // A binding's register is its index among the earlier bindings of the same class (b/t/u/s) and its space is the
    // set index, which is how Slang lays out a ParameterBlock for D3D.
    struct BindingRange
    {
        uint32_t count          = 1; // BindlessArraySize for the unbounded array
        uint32_t offset         = 0; // into the group's table, or the root-descriptor index when dynamic
        uint16_t shaderRegister = 0;
        uint16_t bufferStride   = 0; // D3D12 structures are at most 2048 bytes
        uint8_t  rangeType      = D3D12_DESCRIPTOR_RANGE_TYPE_SRV;
        bool     dynamic        = false;
    };

    // Fixed descriptors fill the resource and sampler tables in binding order; the one unbounded array goes last.
    struct IBindGroupLayout : BindGroupLayout
    {
        TL::InlineVector<BindingRange, Limits::BindingsPerGroup> bindings;
        uint32_t                                                 resourceCount = 0;
        uint32_t                                                 samplerCount  = 0;
        uint32_t                                                 dynamicCount  = 0; // root descriptors
        int32_t                                                  bindless      = -1;
    };

    struct IBindGroup : BindGroup
    {
        IBindGroupLayout*           layout                                            = nullptr;
        OffsetAllocator::Allocation resources                                         = {};
        OffsetAllocator::Allocation samplers                                          = {};
        D3D12_GPU_VIRTUAL_ADDRESS   dynamicAddresses[Limits::DynamicBuffersPerGroup] = {};
    };

    // D3D12 has no shader object; the DXIL container is kept for pipeline creation.
    struct IShaderModule : ShaderModule
    {
        TL::Vector<uint32_t> code;
    };

    inline constexpr uint8_t NoRootParameter = UINT8_MAX;

    struct RootSetLayout
    {
        IBindGroupLayout* layout        = nullptr;
        uint8_t           resourceTable = NoRootParameter; // root parameter indices
        uint8_t           samplerTable  = NoRootParameter;
        uint8_t           firstDynamic  = 0;
    };

    struct IPipelineLayout : PipelineLayout
    {
        ID3D12RootSignature* rootSignature                       = nullptr;
        RootSetLayout        sets[Limits::BindGroupsPerPipeline] = {};
        uint8_t              pushConstants                       = NoRootParameter; // root parameter index
    };

    struct IGraphicsPipeline : GraphicsPipeline
    {
        ID3D12PipelineState* pipelineState                        = nullptr;
        IPipelineLayout*     layout                               = nullptr;
        float                blendConstants[4]                    = {};
        uint16_t             vertexStrides[Limits::VertexBuffers] = {}; // D3D12 strides are at most 2048 bytes
        uint8_t              topology                             = D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST;
    };

    struct IComputePipeline : ComputePipeline
    {
        ID3D12PipelineState* pipelineState = nullptr;
        IPipelineLayout*     layout        = nullptr;
    };

    struct IRayTracingPipeline : RayTracingPipeline
    {
        ID3D12StateObject*  stateObject = nullptr;
        IPipelineLayout*    layout      = nullptr;
        TL::Vector<uint8_t> identifiers; // D3D12_SHADER_IDENTIFIER_SIZE_IN_BYTES per shader group
    };

    struct QueryBuffer
    {
        ID3D12Resource*           resource;
        D3D12MA::Allocation*      allocation;
        D3D12_GPU_VIRTUAL_ADDRESS address;
    };

    inline static bool _isQueryHeapType(QueryType type)
    {
        return type == QueryType::Timestamp || type == QueryType::PipelineStatistics || type == QueryType::Occlusion;
    }

    // Timestamp, statistics and occlusion queries use a query heap; acceleration-structure size queries land in a buffer.
    struct IQueryPool : QueryPool
    {
        QueryType        type      = QueryType::Timestamp;
        D3D12_QUERY_TYPE queryType = D3D12_QUERY_TYPE_TIMESTAMP; // query heap types only
        union
        {
            ID3D12QueryHeap* queryHeap = nullptr;
            QueryBuffer      buffer;
        };
    };

    struct IBuffer : Buffer
    {
        ID3D12Resource*           resource   = nullptr;
        D3D12MA::Allocation*      allocation = nullptr;
        D3D12_GPU_VIRTUAL_ADDRESS address    = 0;
        uint64_t                  size       = 0;
        uint8_t*                  mapped     = nullptr;
        uint32_t                  mapCount   = 0;
    };

    struct IImage : Image
    {
        ID3D12Resource*       resource     = nullptr;
        D3D12MA::Allocation*  allocation   = nullptr; // null for swapchain images
        Size3D                size         = {};
        ImageType             type         = ImageType::None;
        ImageSubresourceRange subresources = {};
        Format                format       = Format::Unknown;
        uint8_t               sampleCount  = 1;
    };

    struct IImageView : ImageView
    {
        IImage*                     image                  = nullptr;
        D3D12_CPU_DESCRIPTOR_HANDLE attachment             = {}; // RTV or DSV, when the image is an attachment
        OffsetAllocator::Allocation attachmentAllocation   = {};
        ImageViewType               viewType               = ImageViewType::None;
        UINT                        shaderComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING; // the view's swizzle, for shader-resource views
        ImageSubresourceRange       subresource            = {}; // Resolved counts, aspects masked to the format.
        Format                      format                 = Format::Unknown;
        DescriptorHeapType          attachmentHeap         = DescriptorHeapType::Count;
    };

    struct ISampler : Sampler
    {
        D3D12_SAMPLER_DESC desc = {}; // Written into bind groups; samplers have no D3D12 object.
    };

    struct IAccelerationStructure : AccelerationStructure
    {
        ID3D12Resource*                                      resource   = nullptr;
        D3D12MA::Allocation*                                 allocation = nullptr;
        D3D12_GPU_VIRTUAL_ADDRESS                            address    = 0;
        AccelerationStructureSizesInfo                       sizes      = {};
        // The size query and the build must use the same flags.
        D3D12_RAYTRACING_ACCELERATION_STRUCTURE_BUILD_FLAGS buildFlags = D3D12_RAYTRACING_ACCELERATION_STRUCTURE_BUILD_FLAG_NONE;
    };

    struct IMicromap : Micromap
    {
    };

    struct ISwapchain : Swapchain
    {
        HWND                        m_hwnd                             = nullptr;
        IDXGISwapChain3*            m_swapchain                        = nullptr;
        ID3D12Resource*             m_images[Limits::SwapchainImages]  = {};
        OffsetAllocator::Allocation m_viewAllocation                   = {}; // SwapchainImages consecutive RTVs
        uint32_t                    m_imageCount                       = 0;
        IImage                      m_image;
        IImageView                  m_view;         // Retargeted on every acquire.
        IFence                      m_acquireFence; // Presents and rendering are ordered on the graphics queue.
        SwapchainConfigureInfo      m_configuration                    = {};
    };

    struct ICommandPool;

    // What a command list is recording: a render pass, a compute pass, or transfer commands outside passes.
    enum class PassType : uint8_t
    {
        Transfer,
        Render,
        Compute,
    };

    struct RenderPassState
    {
        IPipelineLayout*         layout; // its root signature is the one set
        const IGraphicsPipeline* pipeline;
        D3D12_VERTEX_BUFFER_VIEW vertexBuffers[Limits::VertexBuffers]; // strides come from the bound pipeline
        uint32_t                 vertexBufferCount;
    };

    // Ray tracing shares the compute root.
    struct ComputePassState
    {
        IPipelineLayout* layout;
    };

    // Root state is tracked for the pass being recorded and, like WebGPU's, ends with it. Transfer commands keep none.
    struct ICommandList : gpu::CommandList
    {
        IDevice*                    device      = nullptr;
        ICommandPool*               pool        = nullptr;
        ID3D12CommandAllocator*     allocator   = nullptr;
        ID3D12GraphicsCommandList7* commandList = nullptr;
        D3D12_COMMAND_LIST_TYPE     type        = D3D12_COMMAND_LIST_TYPE_DIRECT;
        PassType                    pass        = PassType::Transfer;
        union
        {
            RenderPassState         render = {};
            ComputePassState        compute;
        };
    };

    // Each list owns an allocator: D3D12 allocators can't back two lists recording at once.
    struct ICommandPool : gpu::CommandPool
    {
        IDevice*                                                     device                = nullptr;
        D3D12_COMMAND_LIST_TYPE                                      type                  = D3D12_COMMAND_LIST_TYPE_DIRECT;
        TL::InlineVector<ICommandList*, Limits::CommandListsPerPool> commandLists;
        uint32_t                                                     used                  = 0;
        // Pushed bind groups take descriptors from these blocks, recycled on Reset.
        OffsetAllocator::Allocation                                  transientResources    = {};
        OffsetAllocator::Allocation                                  transientSamplers     = {};
        uint32_t                                                     transientResourceUsed = 0;
        uint32_t                                                     transientSamplerUsed  = 0;
    };

    struct CommandSignature
    {
        D3D12_INDIRECT_ARGUMENT_TYPE type          = D3D12_INDIRECT_ARGUMENT_TYPE_DRAW;
        uint32_t                     stride        = 0;
        ID3D12CommandSignature*      signature     = nullptr;
    };

    enum class DeferredResourceType : uint8_t
    {
        Object,
        Allocation,
        Descriptors,
    };

    struct DeferredResource
    {
        uint64_t             timeline;
        uint64_t             handle;
        DeferredResourceType type;
        DescriptorHeapType   heap;
    };

    struct DeleteQueue
    {
        TL::Vector<DeferredResource> m_entries;

        void _push(uint64_t timeline, IUnknown* object)
        {
            if (object)
                m_entries.push_back({.timeline = timeline, .handle = (uint64_t)object, .type = DeferredResourceType::Object, .heap = {}});
        }

        void _push(uint64_t timeline, D3D12MA::Allocation* allocation)
        {
            if (allocation)
                m_entries.push_back({.timeline = timeline, .handle = (uint64_t)allocation, .type = DeferredResourceType::Allocation, .heap = {}});
        }

        void _push(uint64_t timeline, DescriptorHeapType heap, OffsetAllocator::Allocation allocation)
        {
            if (allocation.offset != OffsetAllocator::Allocation::NO_SPACE)
                m_entries.push_back({.timeline = timeline, .handle = allocation.offset | (uint64_t(allocation.metadata) << 32), .type = DeferredResourceType::Descriptors, .heap = heap});
        }

        void _flush(IDevice* device, uint64_t timeline);
    };

    struct IQueue : gpu::Queue
    {
        IDevice*                m_device          = nullptr;
        ID3D12CommandQueue*     m_queue           = nullptr;
        ID3D12Fence*            m_timeline        = nullptr; // signaled once per submit
        std::atomic_uint64_t    m_lastSubmitValue = 0;
        D3D12_COMMAND_LIST_TYPE m_type            = D3D12_COMMAND_LIST_TYPE_DIRECT;
    };

    struct IDevice : gpu::Device
    {
        DeviceFeatures      m_features         = {};
        DeviceLimits        m_limits           = {};

        ID3D12DeviceFactory* m_deviceFactory   = nullptr; // the Agility SDK runtime; null on the OS runtime
        IDXGIFactory6*      m_factory          = nullptr;
        IDXGIAdapter1*      m_adapter          = nullptr;
        ID3D12Device5*      m_device           = nullptr;
        ID3D12InfoQueue1*   m_infoQueue        = nullptr;
        DWORD               m_infoQueueCookie  = 0;
        D3D12MA::Allocator* m_allocator        = nullptr;
        D3D12MA::Pool*      m_hostMappedPool   = nullptr; // CPU-cached system memory the GPU can also write
        bool                m_tearingSupported = false;

        IQueue              m_queue[uint32_t(QueueType::Transfer) + 1] = {};
        DescriptorHeap      m_heaps[uint32_t(DescriptorHeapType::Count)];
        ID3D12Resource*     m_zeroBuffer       = nullptr; // copy source for ClearBuffer
        DeleteQueue         m_destroyQueue;

        TL::InlineVector<CommandSignature, Limits::CommandSignatures> m_commandSignatures; // by (argument type, stride)
        std::mutex                                                    m_commandSignatureMutex;

        IQueue* _getQueue(QueueType queueType) { return &m_queue[(uint32_t)queueType]; }

        uint64_t _frame() { return m_queue[(uint32_t)QueueType::Graphics].m_lastSubmitValue.load(); }
    };

    ////////////////////////////////////////////////////////////////////////////////////////////////////////////
    // Helpers
    ////////////////////////////////////////////////////////////////////////////////////////////////////////////

    inline static void _setName(ID3D12Object* object, D3D12MA::Allocation* allocation, const char* name)
    {
        if (!name || !name[0])
            return;
        wchar_t wideName[256];
        int length = MultiByteToWideChar(CP_UTF8, 0, name, (int)std::min<size_t>(std::strlen(name), 255), wideName, 255);
        wideName[length] = L'\0';
        if (object)
            object->SetName(wideName);
        if (allocation)
            allocation->SetName(wideName);
    }

    inline static OffsetAllocator::Allocation _allocateDescriptors(IDevice* device, DescriptorHeapType type, uint32_t count)
    {
        DescriptorHeap& heap = device->m_heaps[(uint32_t)type];
        std::lock_guard lock(heap.mutex);
        OffsetAllocator::Allocation allocation = heap.allocator.allocate(count);
        TL_ASSERT(allocation.offset != OffsetAllocator::Allocation::NO_SPACE && "D3D12 descriptor heap is full");
        return allocation;
    }

    inline static D3D12_CPU_DESCRIPTOR_HANDLE _getCpuDescriptor(IDevice* device, DescriptorHeapType type, uint32_t index)
    {
        const DescriptorHeap& heap = device->m_heaps[(uint32_t)type];
        return {heap.cpuBase.ptr + SIZE_T(index) * heap.increment};
    }

    inline static D3D12_GPU_DESCRIPTOR_HANDLE _getGpuDescriptor(IDevice* device, DescriptorHeapType type, uint32_t index)
    {
        const DescriptorHeap& heap = device->m_heaps[(uint32_t)type];
        return {heap.gpuBase.ptr + UINT64(index) * heap.increment};
    }

    // Entries are released in submission order, so push child-first (a resource before its allocation).
    void DeleteQueue::_flush(IDevice* device, uint64_t timeline)
    {
        size_t count = 0;
        for (const DeferredResource& entry : m_entries)
        {
            if (entry.timeline > timeline)
            {
                m_entries[count++] = entry;
                continue;
            }
            switch (entry.type)
            {
            case DeferredResourceType::Object:     ((IUnknown*)entry.handle)->Release(); break;
            case DeferredResourceType::Allocation: ((D3D12MA::Allocation*)entry.handle)->Release(); break;
            case DeferredResourceType::Descriptors:
                {
                    DescriptorHeap& heap = device->m_heaps[(uint32_t)entry.heap];
                    std::lock_guard lock(heap.mutex);
                    heap.allocator.free({.offset = uint32_t(entry.handle), .metadata = uint32_t(entry.handle >> 32)});
                    break;
                }
            }
        }
        m_entries.resize(count);
    }

    inline static DXGI_FORMAT _convertFormat(Format format)
    {
        switch (format)
        {
        case Format::Unknown:           return DXGI_FORMAT_UNKNOWN;
        case Format::R8_UINT:           return DXGI_FORMAT_R8_UINT;
        case Format::R8_SINT:           return DXGI_FORMAT_R8_SINT;
        case Format::R8_UNORM:          return DXGI_FORMAT_R8_UNORM;
        case Format::R8_SNORM:          return DXGI_FORMAT_R8_SNORM;
        case Format::RG8_UINT:          return DXGI_FORMAT_R8G8_UINT;
        case Format::RG8_SINT:          return DXGI_FORMAT_R8G8_SINT;
        case Format::RG8_UNORM:         return DXGI_FORMAT_R8G8_UNORM;
        case Format::RG8_SNORM:         return DXGI_FORMAT_R8G8_SNORM;
        case Format::R16_UINT:          return DXGI_FORMAT_R16_UINT;
        case Format::R16_SINT:          return DXGI_FORMAT_R16_SINT;
        case Format::R16_UNORM:         return DXGI_FORMAT_R16_UNORM;
        case Format::R16_SNORM:         return DXGI_FORMAT_R16_SNORM;
        case Format::R16_FLOAT:         return DXGI_FORMAT_R16_FLOAT;
        case Format::BGRA4_UNORM:       return DXGI_FORMAT_B4G4R4A4_UNORM;
        case Format::B5G6R5_UNORM:      return DXGI_FORMAT_B5G6R5_UNORM;
        case Format::B5G5R5A1_UNORM:    return DXGI_FORMAT_B5G5R5A1_UNORM;
        case Format::RGBA8_UINT:        return DXGI_FORMAT_R8G8B8A8_UINT;
        case Format::RGBA8_SINT:        return DXGI_FORMAT_R8G8B8A8_SINT;
        case Format::RGBA8_UNORM:       return DXGI_FORMAT_R8G8B8A8_UNORM;
        case Format::RGBA8_SNORM:       return DXGI_FORMAT_R8G8B8A8_SNORM;
        case Format::BGRA8_UNORM:       return DXGI_FORMAT_B8G8R8A8_UNORM;
        case Format::SRGBA8_UNORM:      return DXGI_FORMAT_R8G8B8A8_UNORM_SRGB;
        case Format::SBGRA8_UNORM:      return DXGI_FORMAT_B8G8R8A8_UNORM_SRGB;
        case Format::R10G10B10A2_UNORM: return DXGI_FORMAT_R10G10B10A2_UNORM;
        case Format::R11G11B10_FLOAT:   return DXGI_FORMAT_R11G11B10_FLOAT;
        case Format::RG16_UINT:         return DXGI_FORMAT_R16G16_UINT;
        case Format::RG16_SINT:         return DXGI_FORMAT_R16G16_SINT;
        case Format::RG16_UNORM:        return DXGI_FORMAT_R16G16_UNORM;
        case Format::RG16_SNORM:        return DXGI_FORMAT_R16G16_SNORM;
        case Format::RG16_FLOAT:        return DXGI_FORMAT_R16G16_FLOAT;
        case Format::R32_UINT:          return DXGI_FORMAT_R32_UINT;
        case Format::R32_SINT:          return DXGI_FORMAT_R32_SINT;
        case Format::R32_FLOAT:         return DXGI_FORMAT_R32_FLOAT;
        case Format::RGBA16_UINT:       return DXGI_FORMAT_R16G16B16A16_UINT;
        case Format::RGBA16_SINT:       return DXGI_FORMAT_R16G16B16A16_SINT;
        case Format::RGBA16_FLOAT:      return DXGI_FORMAT_R16G16B16A16_FLOAT;
        case Format::RGBA16_UNORM:      return DXGI_FORMAT_R16G16B16A16_UNORM;
        case Format::RGBA16_SNORM:      return DXGI_FORMAT_R16G16B16A16_SNORM;
        case Format::RG32_UINT:         return DXGI_FORMAT_R32G32_UINT;
        case Format::RG32_SINT:         return DXGI_FORMAT_R32G32_SINT;
        case Format::RG32_FLOAT:        return DXGI_FORMAT_R32G32_FLOAT;
        case Format::RGB32_UINT:        return DXGI_FORMAT_R32G32B32_UINT;
        case Format::RGB32_SINT:        return DXGI_FORMAT_R32G32B32_SINT;
        case Format::RGB32_FLOAT:       return DXGI_FORMAT_R32G32B32_FLOAT;
        case Format::RGBA32_UINT:       return DXGI_FORMAT_R32G32B32A32_UINT;
        case Format::RGBA32_SINT:       return DXGI_FORMAT_R32G32B32A32_SINT;
        case Format::RGBA32_FLOAT:      return DXGI_FORMAT_R32G32B32A32_FLOAT;
        case Format::D16:               return DXGI_FORMAT_D16_UNORM;
        case Format::D24S8:             return DXGI_FORMAT_D24_UNORM_S8_UINT;
        case Format::X24G8_UINT:        return DXGI_FORMAT_X24_TYPELESS_G8_UINT;
        case Format::D32:               return DXGI_FORMAT_D32_FLOAT;
        case Format::D32S8:             return DXGI_FORMAT_D32_FLOAT_S8X24_UINT;
        case Format::X32G8_UINT:        return DXGI_FORMAT_X32_TYPELESS_G8X24_UINT;
        case Format::BC1_UNORM:         return DXGI_FORMAT_BC1_UNORM;
        case Format::BC1_UNORM_SRGB:    return DXGI_FORMAT_BC1_UNORM_SRGB;
        case Format::BC2_UNORM:         return DXGI_FORMAT_BC2_UNORM;
        case Format::BC2_UNORM_SRGB:    return DXGI_FORMAT_BC2_UNORM_SRGB;
        case Format::BC3_UNORM:         return DXGI_FORMAT_BC3_UNORM;
        case Format::BC3_UNORM_SRGB:    return DXGI_FORMAT_BC3_UNORM_SRGB;
        case Format::BC4_UNORM:         return DXGI_FORMAT_BC4_UNORM;
        case Format::BC4_SNORM:         return DXGI_FORMAT_BC4_SNORM;
        case Format::BC5_UNORM:         return DXGI_FORMAT_BC5_UNORM;
        case Format::BC5_SNORM:         return DXGI_FORMAT_BC5_SNORM;
        case Format::BC6H_UFLOAT:       return DXGI_FORMAT_BC6H_UF16;
        case Format::BC6H_SFLOAT:       return DXGI_FORMAT_BC6H_SF16;
        case Format::BC7_UNORM:         return DXGI_FORMAT_BC7_UNORM;
        case Format::BC7_UNORM_SRGB:    return DXGI_FORMAT_BC7_UNORM_SRGB;
        default:                        return DXGI_FORMAT_UNKNOWN;
        }
    }

    // Depth images are created typeless so they can have both depth-stencil and shader-resource views.
    inline static DXGI_FORMAT _getResourceFormat(Format format)
    {
        switch (format)
        {
        case Format::D16:        return DXGI_FORMAT_R16_TYPELESS;
        case Format::D24S8:
        case Format::X24G8_UINT: return DXGI_FORMAT_R24G8_TYPELESS;
        case Format::D32:        return DXGI_FORMAT_R32_TYPELESS;
        case Format::D32S8:
        case Format::X32G8_UINT: return DXGI_FORMAT_R32G8X24_TYPELESS;
        default:                 return _convertFormat(format);
        }
    }

    inline static uint32_t _convertSampleCount(SampleCount sampleCount)
    {
        switch (sampleCount)
        {
        case SampleCount::None:
        case SampleCount::Samples1:  return 1;
        case SampleCount::Samples2:  return 2;
        case SampleCount::Samples4:  return 4;
        case SampleCount::Samples8:  return 8;
        case SampleCount::Samples16: return 16;
        case SampleCount::Samples32: return 32;
        case SampleCount::Samples64: return 64;
        }
        return 1;
    }

    inline static D3D12_COMPARISON_FUNC _convertCompareOp(CompareOperator compareOperator)
    {
        switch (compareOperator)
        {
        case CompareOperator::Undefined:
        case CompareOperator::Never:          return D3D12_COMPARISON_FUNC_NEVER;
        case CompareOperator::Equal:          return D3D12_COMPARISON_FUNC_EQUAL;
        case CompareOperator::NotEqual:       return D3D12_COMPARISON_FUNC_NOT_EQUAL;
        case CompareOperator::Greater:        return D3D12_COMPARISON_FUNC_GREATER;
        case CompareOperator::GreaterOrEqual: return D3D12_COMPARISON_FUNC_GREATER_EQUAL;
        case CompareOperator::Less:           return D3D12_COMPARISON_FUNC_LESS;
        case CompareOperator::LessOrEqual:    return D3D12_COMPARISON_FUNC_LESS_EQUAL;
        case CompareOperator::Always:         return D3D12_COMPARISON_FUNC_ALWAYS;
        }
        return D3D12_COMPARISON_FUNC_NEVER;
    }

    // D3D12CalcSubresource; 3D images have one array slice.
    inline static UINT _getSubresourceIndex(const IImage* image, uint32_t mipLevel, uint32_t arrayLayer, uint32_t plane)
    {
        return mipLevel + arrayLayer * image->subresources.mipLevelCount + plane * image->subresources.mipLevelCount * image->subresources.arrayCount;
    }

    // Logs DRED breadcrumbs and page-fault allocations once, from whichever path first sees the removal.
    inline static void _logDeviceRemoval(IDevice* device)
    {
        static std::atomic<bool> logged = false;
        ID3D12DeviceRemovedExtendedData1* dred = nullptr;
        if (RHI_DEBUG && !logged.exchange(true) && SUCCEEDED(device->m_device->QueryInterface(IID_PPV_ARGS(&dred))))
        {
            auto narrow = [](const wchar_t* text)
            {
                char buffer[256] = "<unnamed>";
                if (text)
                    WideCharToMultiByte(CP_UTF8, 0, text, -1, buffer, sizeof(buffer), nullptr, nullptr);
                return std::string(buffer);
            };
            // D3D12_AUTO_BREADCRUMB_OP, in declaration order.
            static constexpr const char* opNames[] = {
                "SetMarker", "BeginEvent", "EndEvent", "DrawInstanced", "DrawIndexedInstanced", "ExecuteIndirect",
                "Dispatch", "CopyBufferRegion", "CopyTextureRegion", "CopyResource", "CopyTiles", "ResolveSubresource",
                "ClearRenderTargetView", "ClearUnorderedAccessView", "ClearDepthStencilView", "ResourceBarrier",
                "ExecuteBundle", "Present", "ResolveQueryData", "BeginSubmission", "EndSubmission", "DecodeFrame",
                "ProcessFrames", "AtomicCopyBufferUint", "AtomicCopyBufferUint64", "ResolveSubresourceRegion",
                "WriteBufferImmediate", "DecodeFrame1", "SetProtectedResourceSession", "DecodeFrame2",
                "ProcessFrames1", "BuildRaytracingAccelerationStructure",
                "EmitRaytracingAccelerationStructurePostbuildInfo", "CopyRaytracingAccelerationStructure",
                "DispatchRays", "InitializeMetaCommand", "ExecuteMetaCommand", "EstimateMotion",
                "ResolveMotionVectorHeap", "SetPipelineState1", "InitializeExtensionCommand",
                "ExecuteExtensionCommand", "DispatchMesh", "EncodeFrame", "ResolveEncoderOutputMetadata", "Barrier",
                "BeginCommandList",
            };

            D3D12_DRED_AUTO_BREADCRUMBS_OUTPUT1 breadcrumbs = {};
            if (SUCCEEDED(dred->GetAutoBreadcrumbsOutput1(&breadcrumbs)))
            {
                for (const D3D12_AUTO_BREADCRUMB_NODE1* node = breadcrumbs.pHeadAutoBreadcrumbNode; node; node = node->pNext)
                {
                    const uint32_t completed = node->pLastBreadcrumbValue ? *node->pLastBreadcrumbValue : 0;
                    if (completed >= node->BreadcrumbCount)
                        continue;
                    TL::LogError("DRED: list '{}' on queue '{}' stopped after {} of {} ops", narrow(node->pCommandListDebugNameW), narrow(node->pCommandQueueDebugNameW), completed, node->BreadcrumbCount);

                    // Event names enclosing the first unfinished op, then the ops around it.
                    TL::InlineVector<const wchar_t*, 16> events;
                    for (uint32_t i = 0; i < node->BreadcrumbCount; ++i)
                    {
                        const wchar_t* context = nullptr;
                        for (uint32_t c = 0; c < node->BreadcrumbContextsCount; ++c)
                            if (node->pBreadcrumbContexts[c].BreadcrumbIndex == i)
                                context = node->pBreadcrumbContexts[c].pContextString;

                        const D3D12_AUTO_BREADCRUMB_OP op = node->pCommandHistory[i];
                        if (i == completed)
                            for (const wchar_t* event : events)
                                TL::LogError("DRED:   in '{}'", narrow(event));
                        if (i + 16 >= completed && i < completed + 8)
                            TL::LogError("DRED:   {} [{}] {}{}", i == completed ? "->" : "  ", i, (size_t)op < std::size(opNames) ? opNames[op] : "?", context ? " '" + narrow(context) + "'" : std::string());
                        if (op == D3D12_AUTO_BREADCRUMB_OP_BEGINEVENT && events.size() < events.capacity())
                            events.push_back(context);
                        else if (op == D3D12_AUTO_BREADCRUMB_OP_ENDEVENT && !events.empty())
                            events.pop_back();
                    }
                }
            }

            D3D12_DRED_PAGE_FAULT_OUTPUT1 fault = {};
            if (SUCCEEDED(dred->GetPageFaultAllocationOutput1(&fault)) && fault.PageFaultVA)
            {
                TL::LogError("DRED: page fault at 0x{:016X}", (uint64_t)fault.PageFaultVA);
                for (const D3D12_DRED_ALLOCATION_NODE1* node = fault.pHeadExistingAllocationNode; node; node = node->pNext)
                    TL::LogError("DRED:   live allocation '{}'", narrow(node->ObjectNameW));
                for (const D3D12_DRED_ALLOCATION_NODE1* node = fault.pHeadRecentFreedAllocationNode; node; node = node->pNext)
                    TL::LogError("DRED:   freed allocation '{}'", narrow(node->ObjectNameW));
            }
            dred->Release();
        }
    }

    ////////////////////////////////////////////////////////////////////////////////////////////////////////////
    // Queue
    ////////////////////////////////////////////////////////////////////////////////////////////////////////////

    inline static void queueBeginAnnotation(IQueue* self, const char* name, uint32_t bgra)
    {
        // PIX/RenderDoc read metadata 1 as an ANSI string.
        self->m_queue->BeginEvent(1, name, UINT(std::strlen(name) + 1));
    }

    inline static void queueEndAnnotation(IQueue* self)
    {
        self->m_queue->EndEvent();
    }

    inline static void queueInsertAnnotation(IQueue* self, const char* name, uint32_t bgra)
    {
        self->m_queue->SetMarker(1, name, UINT(std::strlen(name) + 1));
    }

    inline static void queueSubmit(IQueue* self, const QueueSubmitInfo& submitInfo)
    {
        TL_ASSERT(submitInfo.commandLists.size() <= Limits::QueueCommandLists && "Too many submitted command lists");

        for (const FenceSubmitInfo& wait : submitInfo.waitFences)
        {
            auto* fence = (IFence*)wait.fence;
            if (fence->fence)
                D3D_CHECK(self->m_queue->Wait(fence->fence, wait.value));
        }

        TL::InlineVector<ID3D12CommandList*, Limits::QueueCommandLists> commandLists;
        for (CommandList* commandList : submitInfo.commandLists)
            commandLists.push_back(((ICommandList*)commandList)->commandList);
        if (!commandLists.empty())
            self->m_queue->ExecuteCommandLists((UINT)commandLists.size(), commandLists.data());

        for (const FenceSubmitInfo& signal : submitInfo.signalFences)
            D3D_CHECK(self->m_queue->Signal(((IFence*)signal.fence)->fence, signal.value));

        for (Swapchain* _swapchain : submitInfo.presentSwapchains)
        {
            auto* swapchain = (ISwapchain*)_swapchain;
            UINT syncInterval = 1;
            UINT flags = 0;
            switch (swapchain->m_configuration.presentMode)
            {
            case SwapchainPresentMode::Immediate:
                syncInterval = 0;
                flags = self->m_device->m_tearingSupported ? DXGI_PRESENT_ALLOW_TEARING : 0;
                break;
            case SwapchainPresentMode::Mailbox: syncInterval = 0; break;
            default:                            break;
            }
            if (HRESULT result = swapchain->m_swapchain->Present(syncInterval, flags); FAILED(result))
            {
                HRESULT reason = result == DXGI_ERROR_DEVICE_REMOVED ? self->m_device->m_device->GetDeviceRemovedReason() : result;
                TL::LogError("RHI: swapchain present failed: HRESULT 0x{:08X} (reason 0x{:08X})", (uint32_t)result, (uint32_t)reason);
                if (FAILED(reason))
                    _logDeviceRemoval(self->m_device);
            }
        }

        // After the presents, so a completed submission also means its presents were processed.
        const uint64_t submitValue = self->m_lastSubmitValue.fetch_add(1, std::memory_order_relaxed) + 1;
        D3D_CHECK(self->m_queue->Signal(self->m_timeline, submitValue));
    }

    inline static void queueWaitIdle(IQueue* self)
    {
        const uint64_t value = self->m_lastSubmitValue.fetch_add(1, std::memory_order_relaxed) + 1;
        D3D_CHECK(self->m_queue->Signal(self->m_timeline, value));
        D3D_CHECK(self->m_timeline->SetEventOnCompletion(value, nullptr));
    }

    inline static void queueWaitFence(IQueue* self, Fence* _fence, uint64_t value)
    {
        auto* fence = (IFence*)_fence;
        if (fence->fence)
            D3D_CHECK(fence->fence->SetEventOnCompletion(value, nullptr));
    }

    ////////////////////////////////////////////////////////////////////////////////////////////////////////////
    // Device
    ////////////////////////////////////////////////////////////////////////////////////////////////////////////

    inline static void _onDebugMessage(D3D12_MESSAGE_CATEGORY, D3D12_MESSAGE_SEVERITY severity, D3D12_MESSAGE_ID id, LPCSTR description, void* device)
    {
        switch (severity)
        {
        case D3D12_MESSAGE_SEVERITY_CORRUPTION:
        case D3D12_MESSAGE_SEVERITY_ERROR:      TL::LogError("{}", description); break;
        case D3D12_MESSAGE_SEVERITY_WARNING:    TL::LogWarn("{}", description); break;
        default:                                TL::LogInfo("{}", description); break;
        }
        if (id == D3D12_MESSAGE_ID_DEVICE_REMOVAL_PROCESS_AT_FAULT || id == D3D12_MESSAGE_ID_DEVICE_REMOVAL_PROCESS_POSSIBLY_AT_FAULT || id == D3D12_MESSAGE_ID_DEVICE_REMOVAL_PROCESS_NOT_AT_FAULT)
            _logDeviceRemoval((IDevice*)device);
    }

    inline static Device* createDevice(BackendType, const ApplicationInfo& appInfo)
    {
        TL::LogInfo("RHI: initializing D3D12 device");
        auto* device = TL::constructFrom<IDevice>(TL::Context::getDefaultAllocator());

        // The Agility SDK runtime (D3D12Core.dll) ships in a D3D12 folder next to the executable; RHI's CMake copies it
        // there. Loading it through a device factory needs no D3D12SDKVersion/D3D12SDKPath exports from the executable.
        {
            char sdkPath[MAX_PATH];
            DWORD length = GetModuleFileNameA(nullptr, sdkPath, MAX_PATH);
            while (length > 0 && sdkPath[length - 1] != '\\')
                --length;
            std::strncpy(sdkPath + length, "D3D12\\", MAX_PATH - length);
            ID3D12SDKConfiguration1* configuration = nullptr;
            if (SUCCEEDED(D3D12GetInterface(CLSID_D3D12SDKConfiguration, IID_PPV_ARGS(&configuration))))
            {
                configuration->CreateDeviceFactory(D3D12_SDK_VERSION, sdkPath, IID_PPV_ARGS(&device->m_deviceFactory));
                configuration->Release();
            }
            if (!device->m_deviceFactory)
                TL::LogWarn("RHI: no D3D12 Agility SDK {} runtime in {}; using the OS runtime", D3D12_SDK_VERSION, sdkPath);
        }
        auto getInterface = [&](REFCLSID clsid, REFIID iid, void** object)
        {
            return device->m_deviceFactory ? device->m_deviceFactory->GetConfigurationInterface(clsid, iid, object) : D3D12GetInterface(clsid, iid, object);
        };

        UINT factoryFlags = 0;
        if constexpr (RHI_DEBUG)
        {
            // The debug layer comes with the Agility SDK (d3d12SDKLayers.dll), or with the "Graphics Tools" Windows feature.
            ID3D12Debug* debug = nullptr;
            if (SUCCEEDED(getInterface(CLSID_D3D12Debug, IID_PPV_ARGS(&debug))))
            {
                debug->EnableDebugLayer();
                debug->Release();
                factoryFlags |= DXGI_CREATE_FACTORY_DEBUG;
            }
            else
            {
                TL::LogWarn("RHI: the D3D12 debug layer is not installed; running without validation");
            }

            // DRED: on device removal, present logs the breadcrumbs around the faulting command.
            ID3D12DeviceRemovedExtendedDataSettings1* dred = nullptr;
            if (SUCCEEDED(getInterface(CLSID_D3D12DeviceRemovedExtendedData, IID_PPV_ARGS(&dred))))
            {
                dred->SetAutoBreadcrumbsEnablement(D3D12_DRED_ENABLEMENT_FORCED_ON);
                dred->SetPageFaultEnablement(D3D12_DRED_ENABLEMENT_FORCED_ON);
                dred->SetBreadcrumbContextEnablement(D3D12_DRED_ENABLEMENT_FORCED_ON);
                dred->Release();
            }
        }
        if (FAILED(CreateDXGIFactory2(factoryFlags, IID_PPV_ARGS(&device->m_factory))))
            D3D_CHECK(CreateDXGIFactory2(0, IID_PPV_ARGS(&device->m_factory)));

        // The first hardware adapter, in high-performance order, with feature level 12_0, enhanced barriers and shader model
        // 6.8 (SV_StartInstanceLocation).
        DXGI_ADAPTER_DESC1 adapterDesc = {};
        IDXGIAdapter1* adapter = nullptr;
        for (UINT index = 0; device->m_factory->EnumAdapterByGpuPreference(index, DXGI_GPU_PREFERENCE_HIGH_PERFORMANCE, IID_PPV_ARGS(&adapter)) != DXGI_ERROR_NOT_FOUND; ++index)
        {
            adapter->GetDesc1(&adapterDesc);
            ID3D12Device5* candidate = nullptr;
            const HRESULT created = device->m_deviceFactory ? device->m_deviceFactory->CreateDevice(adapter, D3D_FEATURE_LEVEL_12_0, IID_PPV_ARGS(&candidate))
                                                            : D3D12CreateDevice(adapter, D3D_FEATURE_LEVEL_12_0, IID_PPV_ARGS(&candidate));
            D3D12_FEATURE_DATA_D3D12_OPTIONS12 options12 = {};
            D3D12_FEATURE_DATA_SHADER_MODEL shaderModel = {.HighestShaderModel = D3D_SHADER_MODEL_6_8};
            if (SUCCEEDED(created))
            {
                if (FAILED(candidate->CheckFeatureSupport(D3D12_FEATURE_D3D12_OPTIONS12, &options12, sizeof(options12))))
                    options12.EnhancedBarriersSupported = FALSE;
                if (FAILED(candidate->CheckFeatureSupport(D3D12_FEATURE_SHADER_MODEL, &shaderModel, sizeof(shaderModel))))
                    shaderModel.HighestShaderModel = D3D_SHADER_MODEL(0);
            }
            const bool software = adapterDesc.Flags & DXGI_ADAPTER_FLAG_SOFTWARE; // WARP is never picked
            if (!software && SUCCEEDED(created) && options12.EnhancedBarriersSupported && shaderModel.HighestShaderModel >= D3D_SHADER_MODEL_6_8)
            {
                device->m_adapter = adapter;
                device->m_device = candidate;
                break;
            }
            if (!software)
            {
                char name[128] = {};
                WideCharToMultiByte(CP_UTF8, 0, adapterDesc.Description, -1, name, sizeof(name), nullptr, nullptr);
                TL::LogWarn("RHI: skipping {}: device creation HRESULT 0x{:08X}, enhanced barriers {}, shader model {}.{}", name, (uint32_t)created,
                            options12.EnhancedBarriersSupported ? "yes" : "no", (uint32_t)shaderModel.HighestShaderModel >> 4, (uint32_t)shaderModel.HighestShaderModel & 0xF);
            }
            if (candidate)
                candidate->Release();
            adapter->Release();
        }
        if (!device->m_device)
        {
            TL::LogError("RHI: no D3D12 adapter with feature level 12_0, enhanced barriers and shader model 6.8");
            device->m_factory->Release();
            if (device->m_deviceFactory)
                device->m_deviceFactory->Release();
            TL::destructFrom(TL::Context::getDefaultAllocator(), device);
            return nullptr;
        }

        if constexpr (RHI_DEBUG)
        {
            // ID3D12InfoQueue1 (message callbacks) needs a Windows 11 runtime.
            if (SUCCEEDED(device->m_device->QueryInterface(IID_PPV_ARGS(&device->m_infoQueue))))
            {
                D3D12_MESSAGE_SEVERITY deniedSeverities[] = {D3D12_MESSAGE_SEVERITY_INFO, D3D12_MESSAGE_SEVERITY_MESSAGE};
                // Images are created without optimized clear values.
                D3D12_MESSAGE_ID deniedIds[] = {
                    D3D12_MESSAGE_ID_CLEARRENDERTARGETVIEW_MISMATCHINGCLEARVALUE,
                    D3D12_MESSAGE_ID_CLEARDEPTHSTENCILVIEW_MISMATCHINGCLEARVALUE,
                };
                D3D12_INFO_QUEUE_FILTER filter = {};
                filter.DenyList.NumSeverities = (UINT)std::size(deniedSeverities);
                filter.DenyList.pSeverityList = deniedSeverities;
                filter.DenyList.NumIDs = (UINT)std::size(deniedIds);
                filter.DenyList.pIDList = deniedIds;
                device->m_infoQueue->PushStorageFilter(&filter);
                device->m_infoQueue->RegisterMessageCallback(_onDebugMessage, D3D12_MESSAGE_CALLBACK_FLAG_NONE, device, &device->m_infoQueueCookie);
            }
        }

        D3D12MA::ALLOCATOR_DESC allocatorDesc = {};
        allocatorDesc.Flags = D3D12MA::ALLOCATOR_FLAG_NONE;
        allocatorDesc.pDevice = device->m_device;
        allocatorDesc.pAdapter = device->m_adapter;
        D3D_CHECK(D3D12MA::CreateAllocator(&allocatorDesc, &device->m_allocator));

        // HostMapped buffers are read and written by both sides, so neither the upload heap (GPU read-only) nor
        // the readback heap (copy destination only) fits.
        D3D12MA::POOL_DESC poolDesc = {};
        poolDesc.HeapProperties = {
            .Type = D3D12_HEAP_TYPE_CUSTOM,
            .CPUPageProperty = D3D12_CPU_PAGE_PROPERTY_WRITE_BACK,
            .MemoryPoolPreference = D3D12_MEMORY_POOL_L0,
            .CreationNodeMask = 0,
            .VisibleNodeMask = 0,
        };
        poolDesc.HeapFlags = D3D12_HEAP_FLAG_ALLOW_ONLY_BUFFERS;
        D3D_CHECK(device->m_allocator->CreatePool(&poolDesc, &device->m_hostMappedPool));

        const D3D12_COMMAND_LIST_TYPE queueTypes[] = {D3D12_COMMAND_LIST_TYPE_DIRECT, D3D12_COMMAND_LIST_TYPE_COMPUTE, D3D12_COMMAND_LIST_TYPE_COPY};
        const char* queueNames[] = {"Graphics", "Compute", "Transfer"};
        for (uint32_t index = 0; index < std::size(queueTypes); ++index)
        {
            IQueue& queue = device->m_queue[index];
            queue.m_device = device;
            queue.m_type = queueTypes[index];
            D3D12_COMMAND_QUEUE_DESC queueDesc{
                .Type = queueTypes[index],
                .Priority = D3D12_COMMAND_QUEUE_PRIORITY_NORMAL,
                .Flags = D3D12_COMMAND_QUEUE_FLAG_NONE,
                .NodeMask = 0,
            };
            D3D_CHECK(device->m_device->CreateCommandQueue(&queueDesc, IID_PPV_ARGS(&queue.m_queue)));
            D3D_CHECK(device->m_device->CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&queue.m_timeline)));
            _setName(queue.m_queue, nullptr, queueNames[index]);
            _setName(queue.m_timeline, nullptr, queueNames[index]);
        }

        struct HeapConfig
        {
            D3D12_DESCRIPTOR_HEAP_TYPE type;
            uint32_t                   count;
            bool                       shaderVisible;
        };
        const HeapConfig heapConfigs[] = {
            {D3D12_DESCRIPTOR_HEAP_TYPE_RTV, Limits::RenderTargetViews, false},
            {D3D12_DESCRIPTOR_HEAP_TYPE_DSV, Limits::DepthStencilViews, false},
            {D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV, Limits::ResourceDescriptors, true},
            {D3D12_DESCRIPTOR_HEAP_TYPE_SAMPLER, Limits::SamplerDescriptors, true},
        };
        for (uint32_t index = 0; index < std::size(heapConfigs); ++index)
        {
            DescriptorHeap& heap = device->m_heaps[index];
            D3D12_DESCRIPTOR_HEAP_DESC heapDesc{
                .Type = heapConfigs[index].type,
                .NumDescriptors = heapConfigs[index].count,
                .Flags = heapConfigs[index].shaderVisible ? D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE : D3D12_DESCRIPTOR_HEAP_FLAG_NONE,
                .NodeMask = 0,
            };
            D3D_CHECK(device->m_device->CreateDescriptorHeap(&heapDesc, IID_PPV_ARGS(&heap.heap)));
            heap.cpuBase = heap.heap->GetCPUDescriptorHandleForHeapStart();
            if (heapConfigs[index].shaderVisible)
                heap.gpuBase = heap.heap->GetGPUDescriptorHandleForHeapStart();
            heap.increment = device->m_device->GetDescriptorHandleIncrementSize(heapConfigs[index].type);
            heap.allocator.init(heapConfigs[index].count);
        }

        // Committed resources are zero-initialized; placed ones (through D3D12MA) may not be.
        D3D12_HEAP_PROPERTIES defaultHeap{.Type = D3D12_HEAP_TYPE_DEFAULT, .CPUPageProperty = D3D12_CPU_PAGE_PROPERTY_UNKNOWN, .MemoryPoolPreference = D3D12_MEMORY_POOL_UNKNOWN, .CreationNodeMask = 0, .VisibleNodeMask = 0};
        D3D12_RESOURCE_DESC zeroBufferDesc{
            .Dimension = D3D12_RESOURCE_DIMENSION_BUFFER,
            .Alignment = 0,
            .Width = Limits::ZeroBufferSize,
            .Height = 1,
            .DepthOrArraySize = 1,
            .MipLevels = 1,
            .Format = DXGI_FORMAT_UNKNOWN,
            .SampleDesc = {1, 0},
            .Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR,
            .Flags = D3D12_RESOURCE_FLAG_NONE,
        };
        D3D_CHECK(device->m_device->CreateCommittedResource(&defaultHeap, D3D12_HEAP_FLAG_NONE, &zeroBufferDesc, D3D12_RESOURCE_STATE_COMMON, nullptr, IID_PPV_ARGS(&device->m_zeroBuffer)));
        _setName(device->m_zeroBuffer, nullptr, "RHI zero buffer");

        BOOL allowTearing = FALSE;
        device->m_tearingSupported = SUCCEEDED(device->m_factory->CheckFeatureSupport(DXGI_FEATURE_PRESENT_ALLOW_TEARING, &allowTearing, sizeof(allowTearing))) && allowTearing;

        D3D12_FEATURE_DATA_D3D12_OPTIONS options = {};
        D3D12_FEATURE_DATA_D3D12_OPTIONS5 options5 = {};
        D3D12_FEATURE_DATA_D3D12_OPTIONS7 options7 = {};
        D3D12_FEATURE_DATA_D3D12_OPTIONS9 options9 = {};
        device->m_device->CheckFeatureSupport(D3D12_FEATURE_D3D12_OPTIONS, &options, sizeof(options));
        device->m_device->CheckFeatureSupport(D3D12_FEATURE_D3D12_OPTIONS5, &options5, sizeof(options5));
        device->m_device->CheckFeatureSupport(D3D12_FEATURE_D3D12_OPTIONS7, &options7, sizeof(options7));
        device->m_device->CheckFeatureSupport(D3D12_FEATURE_D3D12_OPTIONS9, &options9, sizeof(options9));

        device->m_limits.minUniformBufferOffsetAlignment = D3D12_CONSTANT_BUFFER_DATA_PLACEMENT_ALIGNMENT;
        device->m_limits.minStorageBufferOffsetAlignment = D3D12_RAW_UAV_SRV_BYTE_ALIGNMENT;
        device->m_limits.maxMeshWorkGroupInvocations = 128;
        device->m_limits.maxMeshWorkGroupSize[0] = 128;
        device->m_limits.maxMeshWorkGroupSize[1] = 128;
        device->m_limits.maxMeshWorkGroupSize[2] = 128;
        device->m_limits.minAccelerationStructureScratchOffsetAlignment = D3D12_RAYTRACING_ACCELERATION_STRUCTURE_BYTE_ALIGNMENT;
        device->m_limits.rayTracingShaderGroupHandleSize = D3D12_SHADER_IDENTIFIER_SIZE_IN_BYTES;
        device->m_limits.rayTracingShaderGroupHandleAlignment = D3D12_RAYTRACING_SHADER_RECORD_BYTE_ALIGNMENT;
        device->m_limits.rayTracingShaderGroupBaseAlignment = D3D12_RAYTRACING_SHADER_TABLE_BYTE_ALIGNMENT;

        // Tier 1.1 adds inline ray queries, which the Vulkan backend's ray tracing includes.
        device->m_features.hasRaytracing = options5.RaytracingTier >= D3D12_RAYTRACING_TIER_1_1;
        device->m_features.hasMeshShaders = options7.MeshShaderTier >= D3D12_MESH_SHADER_TIER_1;
        device->m_features.hasPushBindGroups = true;
        device->m_features.hasStorageImages = true;
        device->m_features.hasBindless = options.ResourceBindingTier >= D3D12_RESOURCE_BINDING_TIER_2;

        UINT64 timestampFrequency = 0;
        device->m_features.hasTimestampQueries = SUCCEEDED(device->m_queue[uint32_t(QueueType::Graphics)].m_queue->GetTimestampFrequency(&timestampFrequency)) && timestampFrequency != 0;
        device->m_limits.timestampPeriodNs = timestampFrequency ? float(1.0e9 / double(timestampFrequency)) : 0.0f;
        device->m_limits.timestampValidBits = 64;
        device->m_features.hasPipelineStatisticsQueries = true;
        device->m_features.hasMeshShaderPipelineStatistics = device->m_features.hasMeshShaders && options9.MeshShaderPipelineStatsSupported;

        char adapterName[128] = {};
        WideCharToMultiByte(CP_UTF8, 0, adapterDesc.Description, -1, adapterName, sizeof(adapterName) - 1, nullptr, nullptr);
        TL::LogInfo(
            "RHI: {}: ray tracing {}, mesh shaders {}, bindless {} (binding tier {}), tearing {}",
            static_cast<const char*>(adapterName),
            device->m_features.hasRaytracing,
            device->m_features.hasMeshShaders,
            device->m_features.hasBindless,
            (int)options.ResourceBindingTier,
            device->m_tearingSupported);
        return device;
    }

    inline static void destroyDevice(Device* _device)
    {
        auto* device = (IDevice*)_device;
        for (IQueue& queue : device->m_queue)
            queueWaitIdle(&queue);
        device->m_destroyQueue._flush(device, UINT64_MAX);
        TL_ASSERT(device->m_destroyQueue.m_entries.empty());

        for (CommandSignature& commandSignature : device->m_commandSignatures)
            commandSignature.signature->Release();
        device->m_zeroBuffer->Release();
        for (DescriptorHeap& heap : device->m_heaps)
            heap.heap->Release();
        for (IQueue& queue : device->m_queue)
        {
            queue.m_timeline->Release();
            queue.m_queue->Release();
        }
        device->m_hostMappedPool->Release();
        device->m_allocator->Release();
        if (device->m_infoQueue)
        {
            device->m_infoQueue->UnregisterMessageCallback(device->m_infoQueueCookie);
            device->m_infoQueue->Release();
        }
        device->m_device->Release();
        device->m_adapter->Release();
        device->m_factory->Release();
        if (device->m_deviceFactory)
            device->m_deviceFactory->Release();
        TL::destructFrom(TL::Context::getDefaultAllocator(), device);
    }

    inline static void deviceWaitIdle(IDevice* self)
    {
        for (IQueue& queue : self->m_queue)
            queueWaitIdle(&queue);
    }

    inline static BackendType deviceGetBackend(IDevice* self)
    {
        return BackendType::DirectX12_2;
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
        const uint64_t completedValue = self->_getQueue(QueueType::Graphics)->m_timeline->GetCompletedValue();
        self->m_destroyQueue._flush(self, completedValue);
        return completedValue;
    }

    inline static uint64_t deviceGetNativeHandle(IDevice* self, NativeHandleType type, uint64_t handle)
    {
        switch (type)
        {
        case NativeHandleType::None:            return 0;
        case NativeHandleType::Device:          return (uint64_t)((IDevice*)handle)->m_device;
        case NativeHandleType::CommandList:     return (uint64_t)((ICommandList*)handle)->commandList;
        case NativeHandleType::Buffer:          return (uint64_t)((IBuffer*)handle)->resource;
        case NativeHandleType::Image:           return (uint64_t)((IImage*)handle)->resource;
        case NativeHandleType::ImageView:       return (uint64_t)((IImageView*)handle)->attachment.ptr;
        case NativeHandleType::Sampler:         return 0;
        case NativeHandleType::ShaderModule:    return (uint64_t)((IShaderModule*)handle)->code.data();
        case NativeHandleType::Pipeline:        return (uint64_t)((IGraphicsPipeline*)handle)->pipelineState;
        case NativeHandleType::PipelineLayout:  return (uint64_t)((IPipelineLayout*)handle)->rootSignature;
        case NativeHandleType::BindGroupLayout: return 0;
        case NativeHandleType::BindGroup:
            {
                auto* bindGroup = (IBindGroup*)handle;
                return bindGroup->resources.offset == OffsetAllocator::Allocation::NO_SPACE ? 0 : _getGpuDescriptor(self, DescriptorHeapType::Resource, bindGroup->resources.offset).ptr;
            }
        case NativeHandleType::Swapchain:       return (uint64_t)((ISwapchain*)handle)->m_swapchain;
        }
        TL_UNREACHABLE_MSG("Unknown NativeHandleType");
        return 0;
    }

    inline static Queue* deviceGetQueue(IDevice* self, QueueType queueType)
    {
        return self->_getQueue(queueType);
    }

    ////////////////////////////////////////////////////////////////////////////////////////////////////////////
    // Shaders, bind groups and pipelines
    ////////////////////////////////////////////////////////////////////////////////////////////////////////////

    inline static ShaderModule* createShaderModule(IDevice* self, const ShaderModuleCreateInfo& createInfo)
    {
        TL_ASSERT(!createInfo.code.empty() && createInfo.code[0] == 0x43425844 && "D3D12 shader modules take a DXIL container ('DXBC')");
        auto* shaderModule = TL::constructFrom<IShaderModule>(TL::Context::getDefaultAllocator());
        shaderModule->code.assign(createInfo.code.data(), createInfo.code.data() + createInfo.code.size());
        return shaderModule;
    }

    inline static void destroyShaderModule(IDevice* self, ShaderModule* shaderModule)
    {
        TL::destructFrom(TL::Context::getDefaultAllocator(), (IShaderModule*)shaderModule);
    }

    inline static D3D12_DESCRIPTOR_RANGE_TYPE _getDescriptorRangeType(BindingType type)
    {
        switch (type)
        {
        case BindingType::Sampler:                return D3D12_DESCRIPTOR_RANGE_TYPE_SAMPLER;
        case BindingType::UniformBuffer:
        case BindingType::UniformBufferDynamic:   return D3D12_DESCRIPTOR_RANGE_TYPE_CBV;
        case BindingType::StorageImage:
        case BindingType::RWStorageImage:
        case BindingType::RWStorageTexelBuffer:
        case BindingType::RWStorageBuffer:
        case BindingType::RWStorageBufferDynamic: return D3D12_DESCRIPTOR_RANGE_TYPE_UAV;
        default:                                  return D3D12_DESCRIPTOR_RANGE_TYPE_SRV;
        }
    }

    inline static BindGroupLayout* createBindGroupLayout(IDevice* self, const BindGroupLayoutCreateInfo& createInfo)
    {
        auto* layout = TL::constructFrom<IBindGroupLayout>(TL::Context::getDefaultAllocator());
        TL_ASSERT(createInfo.bindings.size() <= Limits::BindingsPerGroup && "Too many bindings in one layout");

        uint32_t registers[4] = {}; // next register per D3D12_DESCRIPTOR_RANGE_TYPE (t, u, b, s)
        for (uint32_t index = 0; index < createInfo.bindings.size(); ++index)
        {
            const ShaderBinding& binding = createInfo.bindings[index];
            TL_ASSERT(binding.type != BindingType::UniformTexelBuffer && binding.type != BindingType::StorageTexelBuffer && binding.type != BindingType::RWStorageTexelBuffer && "Texel buffers are not supported by the D3D12 backend");
            const bool isBindless = binding.arrayCount == BindlessArraySize;
            TL_ASSERT(binding.bufferStride <= UINT16_MAX && "Buffer stride too large for a D3D12 structured buffer");
            BindingRange range{
                .count = binding.arrayCount,
                .offset = 0,
                .shaderRegister = 0,
                .bufferStride = (uint16_t)binding.bufferStride,
                .rangeType = (uint8_t)_getDescriptorRangeType(binding.type),
                .dynamic = binding.type == BindingType::UniformBufferDynamic || binding.type == BindingType::StorageBufferDynamic || binding.type == BindingType::RWStorageBufferDynamic,
            };
            range.shaderRegister = (uint16_t)registers[range.rangeType];
            if (isBindless)
            {
                TL_ASSERT(self->m_features.hasBindless && "bindless binding on a device without DeviceFeatures::hasBindless");
                TL_ASSERT(layout->bindless < 0 && !range.dynamic && "A D3D12 bind group layout takes at most one bindless array");
                layout->bindless = (int32_t)index;
            }
            else if (range.dynamic)
            {
                TL_ASSERT(binding.arrayCount == 1 && "Dynamic buffer bindings can't be arrays");
                range.offset = layout->dynamicCount++;
            }
            else if (range.rangeType == D3D12_DESCRIPTOR_RANGE_TYPE_SAMPLER)
            {
                range.offset = layout->samplerCount;
                layout->samplerCount += binding.arrayCount;
            }
            else
            {
                range.offset = layout->resourceCount;
                layout->resourceCount += binding.arrayCount;
            }
            registers[range.rangeType] += isBindless ? 0 : binding.arrayCount;
            layout->bindings.push_back(range);
        }
        if (layout->bindless >= 0)
        {
            BindingRange& range = layout->bindings[layout->bindless];
            range.offset = range.rangeType == D3D12_DESCRIPTOR_RANGE_TYPE_SAMPLER ? layout->samplerCount : layout->resourceCount;
        }
        TL_ASSERT(layout->dynamicCount <= Limits::DynamicBuffersPerGroup && "Too many dynamic buffers in one layout");
        TL_ASSERT((!createInfo.pushable || layout->bindless < 0) && "A pushable layout can't have a bindless array");
        return layout;
    }

    inline static void destroyBindGroupLayout(IDevice* self, BindGroupLayout* handle)
    {
        TL::destructFrom(TL::Context::getDefaultAllocator(), (IBindGroupLayout*)handle);
    }

    inline static BindGroup* createBindGroup(IDevice* self, const BindGroupCreateInfo& createInfo)
    {
        auto* bindGroup = TL::constructFrom<IBindGroup>(TL::Context::getDefaultAllocator());
        auto* layout = (IBindGroupLayout*)createInfo.layout;
        bindGroup->layout = layout;

        uint32_t resourceCount = layout->resourceCount;
        uint32_t samplerCount = layout->samplerCount;
        if (layout->bindless >= 0)
            (layout->bindings[layout->bindless].rangeType == D3D12_DESCRIPTOR_RANGE_TYPE_SAMPLER ? samplerCount : resourceCount) += createInfo.bindlessArrayCount;
        if (resourceCount != 0)
            bindGroup->resources = _allocateDescriptors(self, DescriptorHeapType::Resource, resourceCount);
        if (samplerCount != 0)
            bindGroup->samplers = _allocateDescriptors(self, DescriptorHeapType::Sampler, samplerCount);
        return bindGroup;
    }

    inline static void destroyBindGroup(IDevice* self, BindGroup* handle)
    {
        auto* bindGroup = (IBindGroup*)handle;
        const uint64_t frame = self->_frame();
        self->m_destroyQueue._push(frame, DescriptorHeapType::Resource, bindGroup->resources);
        self->m_destroyQueue._push(frame, DescriptorHeapType::Sampler, bindGroup->samplers);
        TL::destructFrom(TL::Context::getDefaultAllocator(), bindGroup);
    }

    inline static DXGI_FORMAT _getShaderResourceFormat(Format format, TL::Flags<ImageAspect> aspects)
    {
        const bool stencil = (aspects & ImageAspect::DepthStencil) == ImageAspect::Stencil;
        switch (format)
        {
        case Format::D16:        return DXGI_FORMAT_R16_UNORM;
        case Format::D24S8:
        case Format::X24G8_UINT: return stencil ? DXGI_FORMAT_X24_TYPELESS_G8_UINT : DXGI_FORMAT_R24_UNORM_X8_TYPELESS;
        case Format::D32:        return DXGI_FORMAT_R32_FLOAT;
        case Format::D32S8:
        case Format::X32G8_UINT: return stencil ? DXGI_FORMAT_X32_TYPELESS_G8X24_UINT : DXGI_FORMAT_R32_FLOAT_X8X24_TYPELESS;
        default:                 return _convertFormat(format);
        }
    }

    // Writes the updates into a group's tables at resourceBase/samplerBase. Dynamic buffers are root descriptors,
    // so only their address is recorded; SetBindGroups adds the dynamic offset.
    inline static void _writeDescriptors(IDevice* device, const IBindGroupLayout* layout, uint32_t resourceBase, uint32_t samplerBase, D3D12_GPU_VIRTUAL_ADDRESS* dynamicAddresses, const BindGroupUpdateInfo& updateInfo)
    {
        ID3D12Device5* d3dDevice = device->m_device;

        for (const BindGroupBufferUpdate& update : updateInfo.buffers)
        {
            const BindingRange& binding = layout->bindings[update.dstBinding];
            auto* buffer = (IBuffer*)update.buffer.buffer;
            const uint64_t offset = update.buffer.offset;
            const uint64_t range = update.buffer.range == 0 ? buffer->size - offset : update.buffer.range;
            if (binding.dynamic)
            {
                dynamicAddresses[binding.offset] = buffer->address + offset;
                continue;
            }

            const D3D12_CPU_DESCRIPTOR_HANDLE destination = _getCpuDescriptor(device, DescriptorHeapType::Resource, resourceBase + binding.offset + update.dstArrayElement);
            // A zero stride (no element type) binds the range raw, as a ByteAddressBuffer.
            const uint64_t stride = binding.bufferStride != 0 ? binding.bufferStride : 4;
            TL_ASSERT((binding.rangeType == D3D12_DESCRIPTOR_RANGE_TYPE_CBV || offset % stride == 0) && "D3D12 buffer views start on an element boundary");
            switch (binding.rangeType)
            {
            case D3D12_DESCRIPTOR_RANGE_TYPE_CBV:
                {
                    const uint64_t size = std::min<uint64_t>((range + D3D12_CONSTANT_BUFFER_DATA_PLACEMENT_ALIGNMENT - 1) & ~uint64_t(D3D12_CONSTANT_BUFFER_DATA_PLACEMENT_ALIGNMENT - 1), D3D12_REQ_CONSTANT_BUFFER_ELEMENT_COUNT * 16);
                    D3D12_CONSTANT_BUFFER_VIEW_DESC viewDesc{.BufferLocation = buffer->address + offset, .SizeInBytes = (UINT)size};
                    d3dDevice->CreateConstantBufferView(&viewDesc, destination);
                    break;
                }
            case D3D12_DESCRIPTOR_RANGE_TYPE_SRV:
                {
                    D3D12_SHADER_RESOURCE_VIEW_DESC viewDesc = {};
                    viewDesc.Format = binding.bufferStride != 0 ? DXGI_FORMAT_UNKNOWN : DXGI_FORMAT_R32_TYPELESS;
                    viewDesc.ViewDimension = D3D12_SRV_DIMENSION_BUFFER;
                    viewDesc.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
                    viewDesc.Buffer = {
                        .FirstElement = offset / stride,
                        .NumElements = UINT(range / stride),
                        .StructureByteStride = binding.bufferStride,
                        .Flags = binding.bufferStride != 0 ? D3D12_BUFFER_SRV_FLAG_NONE : D3D12_BUFFER_SRV_FLAG_RAW,
                    };
                    d3dDevice->CreateShaderResourceView(buffer->resource, &viewDesc, destination);
                    break;
                }
            case D3D12_DESCRIPTOR_RANGE_TYPE_UAV:
                {
                    D3D12_UNORDERED_ACCESS_VIEW_DESC viewDesc = {};
                    viewDesc.Format = binding.bufferStride != 0 ? DXGI_FORMAT_UNKNOWN : DXGI_FORMAT_R32_TYPELESS;
                    viewDesc.ViewDimension = D3D12_UAV_DIMENSION_BUFFER;
                    viewDesc.Buffer = {
                        .FirstElement = offset / stride,
                        .NumElements = UINT(range / stride),
                        .StructureByteStride = binding.bufferStride,
                        .CounterOffsetInBytes = 0,
                        .Flags = binding.bufferStride != 0 ? D3D12_BUFFER_UAV_FLAG_NONE : D3D12_BUFFER_UAV_FLAG_RAW,
                    };
                    d3dDevice->CreateUnorderedAccessView(buffer->resource, nullptr, &viewDesc, destination);
                    break;
                }
            default: TL_UNREACHABLE(); break;
            }
        }

        for (const BindGroupImageUpdate& update : updateInfo.images)
        {
            const BindingRange& binding = layout->bindings[update.dstBinding];
            auto* view = (IImageView*)update.image;
            const IImage* image = view->image;
            const ImageSubresourceRange& range = view->subresource;
            const D3D12_CPU_DESCRIPTOR_HANDLE destination = _getCpuDescriptor(device, DescriptorHeapType::Resource, resourceBase + binding.offset + update.dstArrayElement);
            const UINT plane = (range.imageAspects & ImageAspect::DepthStencil) == ImageAspect::Stencil ? 1 : 0;
            // The non-array view forms can only address slice 0.
            const bool sliced = range.arrayBase != 0;

            if (binding.rangeType == D3D12_DESCRIPTOR_RANGE_TYPE_UAV)
            {
                // UAVs can't be sRGB; shaders write linear values into the same bits.
                DXGI_FORMAT format = _convertFormat(view->format);
                if (format == DXGI_FORMAT_R8G8B8A8_UNORM_SRGB) format = DXGI_FORMAT_R8G8B8A8_UNORM;
                if (format == DXGI_FORMAT_B8G8R8A8_UNORM_SRGB) format = DXGI_FORMAT_B8G8R8A8_UNORM;
                D3D12_UNORDERED_ACCESS_VIEW_DESC viewDesc = {};
                viewDesc.Format = format;
                if (view->viewType == ImageViewType::View1D && !sliced)
                {
                    viewDesc.ViewDimension = D3D12_UAV_DIMENSION_TEXTURE1D;
                    viewDesc.Texture1D = {.MipSlice = range.mipBase};
                }
                else if (view->viewType == ImageViewType::View1D || view->viewType == ImageViewType::View1DArray)
                {
                    viewDesc.ViewDimension = D3D12_UAV_DIMENSION_TEXTURE1DARRAY;
                    viewDesc.Texture1DArray = {.MipSlice = range.mipBase, .FirstArraySlice = range.arrayBase, .ArraySize = range.arrayCount};
                }
                else if (view->viewType == ImageViewType::View3D)
                {
                    viewDesc.ViewDimension = D3D12_UAV_DIMENSION_TEXTURE3D;
                    viewDesc.Texture3D = {.MipSlice = range.mipBase, .FirstWSlice = 0, .WSize = UINT(-1)};
                }
                else if (view->viewType == ImageViewType::View2D && !sliced)
                {
                    viewDesc.ViewDimension = D3D12_UAV_DIMENSION_TEXTURE2D;
                    viewDesc.Texture2D = {.MipSlice = range.mipBase, .PlaneSlice = plane};
                }
                else
                {
                    viewDesc.ViewDimension = D3D12_UAV_DIMENSION_TEXTURE2DARRAY;
                    viewDesc.Texture2DArray = {.MipSlice = range.mipBase, .FirstArraySlice = range.arrayBase, .ArraySize = range.arrayCount, .PlaneSlice = plane};
                }
                d3dDevice->CreateUnorderedAccessView(image->resource, nullptr, &viewDesc, destination);
                continue;
            }

            D3D12_SHADER_RESOURCE_VIEW_DESC viewDesc = {};
            viewDesc.Format = _getShaderResourceFormat(view->format, range.imageAspects);
            viewDesc.Shader4ComponentMapping = view->shaderComponentMapping;
            const bool multisampled = image->sampleCount > 1;
            if (view->viewType == ImageViewType::View1D && !sliced)
            {
                viewDesc.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE1D;
                viewDesc.Texture1D = {.MostDetailedMip = range.mipBase, .MipLevels = range.mipLevelCount, .ResourceMinLODClamp = 0.0f};
            }
            else if (view->viewType == ImageViewType::View1D || view->viewType == ImageViewType::View1DArray)
            {
                viewDesc.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE1DARRAY;
                viewDesc.Texture1DArray = {.MostDetailedMip = range.mipBase, .MipLevels = range.mipLevelCount, .FirstArraySlice = range.arrayBase, .ArraySize = range.arrayCount, .ResourceMinLODClamp = 0.0f};
            }
            else if (view->viewType == ImageViewType::View3D)
            {
                viewDesc.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE3D;
                viewDesc.Texture3D = {.MostDetailedMip = range.mipBase, .MipLevels = range.mipLevelCount, .ResourceMinLODClamp = 0.0f};
            }
            else if (view->viewType == ImageViewType::CubeMap && !sliced)
            {
                viewDesc.ViewDimension = D3D12_SRV_DIMENSION_TEXTURECUBE;
                viewDesc.TextureCube = {.MostDetailedMip = range.mipBase, .MipLevels = range.mipLevelCount, .ResourceMinLODClamp = 0.0f};
            }
            else if (view->viewType == ImageViewType::CubeMap || view->viewType == ImageViewType::CubeMapArray)
            {
                viewDesc.ViewDimension = D3D12_SRV_DIMENSION_TEXTURECUBEARRAY;
                viewDesc.TextureCubeArray = {.MostDetailedMip = range.mipBase, .MipLevels = range.mipLevelCount, .First2DArrayFace = range.arrayBase, .NumCubes = std::max(range.arrayCount / 6u, 1u), .ResourceMinLODClamp = 0.0f};
            }
            else if (view->viewType == ImageViewType::View2D && !sliced)
            {
                viewDesc.ViewDimension = multisampled ? D3D12_SRV_DIMENSION_TEXTURE2DMS : D3D12_SRV_DIMENSION_TEXTURE2D;
                viewDesc.Texture2D = {.MostDetailedMip = range.mipBase, .MipLevels = range.mipLevelCount, .PlaneSlice = plane, .ResourceMinLODClamp = 0.0f};
            }
            else if (multisampled)
            {
                viewDesc.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2DMSARRAY;
                viewDesc.Texture2DMSArray = {.FirstArraySlice = range.arrayBase, .ArraySize = range.arrayCount};
            }
            else
            {
                viewDesc.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2DARRAY;
                viewDesc.Texture2DArray = {.MostDetailedMip = range.mipBase, .MipLevels = range.mipLevelCount, .FirstArraySlice = range.arrayBase, .ArraySize = range.arrayCount, .PlaneSlice = plane, .ResourceMinLODClamp = 0.0f};
            }
            d3dDevice->CreateShaderResourceView(image->resource, &viewDesc, destination);
        }

        for (const BindGroupSamplerUpdate& update : updateInfo.samplers)
        {
            const BindingRange& binding = layout->bindings[update.dstBinding];
            d3dDevice->CreateSampler(&((ISampler*)update.sampler)->desc, _getCpuDescriptor(device, DescriptorHeapType::Sampler, samplerBase + binding.offset + update.dstArrayElement));
        }

        for (const BindGroupAccelerationStructureUpdate& update : updateInfo.accelerationStructures)
        {
            const BindingRange& binding = layout->bindings[update.dstBinding];
            D3D12_SHADER_RESOURCE_VIEW_DESC viewDesc = {};
            viewDesc.Format = DXGI_FORMAT_UNKNOWN;
            viewDesc.ViewDimension = D3D12_SRV_DIMENSION_RAYTRACING_ACCELERATION_STRUCTURE;
            viewDesc.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
            viewDesc.RaytracingAccelerationStructure.Location = ((IAccelerationStructure*)update.accelerationStructure)->address;
            d3dDevice->CreateShaderResourceView(nullptr, &viewDesc, _getCpuDescriptor(device, DescriptorHeapType::Resource, resourceBase + binding.offset + update.dstArrayElement));
        }
    }

    inline static void bindGroupUpdate(IDevice* self, BindGroup* handle, const BindGroupUpdateInfo& updateInfo)
    {
        auto* bindGroup = (IBindGroup*)handle;
        _writeDescriptors(self, bindGroup->layout, bindGroup->resources.offset, bindGroup->samplers.offset, bindGroup->dynamicAddresses, updateInfo);
    }

    // Root parameters per set: a resource table, a sampler table, then one root descriptor per dynamic buffer.
    // Push constants come last, as root constants.
    inline static PipelineLayout* createPipelineLayout(IDevice* self, const PipelineLayoutCreateInfo& createInfo)
    {
        auto* pipelineLayout = TL::constructFrom<IPipelineLayout>(TL::Context::getDefaultAllocator());
        TL_ASSERT(createInfo.layouts.size() <= Limits::BindGroupsPerPipeline && "Too many bind group layouts in one pipeline layout");

        TL::InlineVector<D3D12_ROOT_PARAMETER1, Limits::RootParameters> parameters;
        TL::InlineVector<D3D12_DESCRIPTOR_RANGE1, Limits::BindingsPerGroup * Limits::BindGroupsPerPipeline> ranges;

        for (uint32_t setIndex = 0; setIndex < createInfo.layouts.size(); ++setIndex)
        {
            auto* layout = (IBindGroupLayout*)createInfo.layouts[setIndex];
            RootSetLayout& set = pipelineLayout->sets[setIndex];
            set.layout = layout;
            if (!layout)
                continue;

            for (bool samplers : {false, true})
            {
                const size_t firstRange = ranges.size();
                for (const BindingRange& binding : layout->bindings)
                {
                    if (binding.dynamic || (binding.rangeType == D3D12_DESCRIPTOR_RANGE_TYPE_SAMPLER) != samplers)
                        continue;
                    // Bind groups are updated after being bound, as Vulkan's update-after-bind allows.
                    ranges.push_back({
                        .RangeType = (D3D12_DESCRIPTOR_RANGE_TYPE)binding.rangeType,
                        .NumDescriptors = binding.count == BindlessArraySize ? UINT_MAX : binding.count,
                        .BaseShaderRegister = binding.shaderRegister,
                        .RegisterSpace = setIndex,
                        .Flags = samplers ? D3D12_DESCRIPTOR_RANGE_FLAG_DESCRIPTORS_VOLATILE : D3D12_DESCRIPTOR_RANGE_FLAG_DESCRIPTORS_VOLATILE | D3D12_DESCRIPTOR_RANGE_FLAG_DATA_VOLATILE,
                        .OffsetInDescriptorsFromTableStart = binding.offset,
                    });
                }
                if (ranges.size() == firstRange)
                    continue;
                (samplers ? set.samplerTable : set.resourceTable) = (uint8_t)parameters.size();
                D3D12_ROOT_PARAMETER1 parameter = {};
                parameter.ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
                parameter.DescriptorTable = {.NumDescriptorRanges = UINT(ranges.size() - firstRange), .pDescriptorRanges = ranges.data() + firstRange};
                parameter.ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;
                parameters.push_back(parameter);
            }

            set.firstDynamic = (uint8_t)parameters.size();
            for (const BindingRange& binding : layout->bindings)
            {
                if (!binding.dynamic)
                    continue;
                D3D12_ROOT_PARAMETER1 parameter = {};
                switch (binding.rangeType)
                {
                case D3D12_DESCRIPTOR_RANGE_TYPE_CBV: parameter.ParameterType = D3D12_ROOT_PARAMETER_TYPE_CBV; break;
                case D3D12_DESCRIPTOR_RANGE_TYPE_SRV: parameter.ParameterType = D3D12_ROOT_PARAMETER_TYPE_SRV; break;
                default:                              parameter.ParameterType = D3D12_ROOT_PARAMETER_TYPE_UAV; break;
                }
                parameter.Descriptor = {.ShaderRegister = binding.shaderRegister, .RegisterSpace = setIndex, .Flags = D3D12_ROOT_DESCRIPTOR_FLAG_NONE};
                parameter.ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;
                parameters.push_back(parameter);
            }
        }

        uint32_t pushConstantSize = 0;
        for (const PushConstantRange& range : createInfo.pushConstants)
            pushConstantSize = std::max(pushConstantSize, range.offset + range.size);
        if (pushConstantSize != 0)
        {
            pipelineLayout->pushConstants = (uint8_t)parameters.size();
            D3D12_ROOT_PARAMETER1 parameter = {};
            parameter.ParameterType = D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS;
            parameter.Constants = {.ShaderRegister = 0, .RegisterSpace = PushConstantSpace, .Num32BitValues = (pushConstantSize + 3) / 4};
            parameter.ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;
            parameters.push_back(parameter);
        }

        D3D12_VERSIONED_ROOT_SIGNATURE_DESC rootSignatureDesc = {};
        rootSignatureDesc.Version = D3D_ROOT_SIGNATURE_VERSION_1_1;
        rootSignatureDesc.Desc_1_1 = {
            .NumParameters = (UINT)parameters.size(),
            .pParameters = parameters.data(),
            .NumStaticSamplers = 0,
            .pStaticSamplers = nullptr,
            .Flags = D3D12_ROOT_SIGNATURE_FLAG_ALLOW_INPUT_ASSEMBLER_INPUT_LAYOUT,
        };
        ID3DBlob* blob = nullptr;
        ID3DBlob* error = nullptr;
        if (FAILED(D3D12SerializeVersionedRootSignature(&rootSignatureDesc, &blob, &error)))
            TL::LogError("RHI: failed to serialize root signature: {}", error ? (const char*)error->GetBufferPointer() : "unknown error");
        if (blob)
        {
            D3D_CHECK(self->m_device->CreateRootSignature(0, blob->GetBufferPointer(), blob->GetBufferSize(), IID_PPV_ARGS(&pipelineLayout->rootSignature)));
            blob->Release();
        }
        if (error)
            error->Release();
        _setName(pipelineLayout->rootSignature, nullptr, createInfo.name);
        return pipelineLayout;
    }

    inline static void destroyPipelineLayout(IDevice* self, PipelineLayout* handle)
    {
        auto* pipelineLayout = (IPipelineLayout*)handle;
        self->m_destroyQueue._push(self->_frame(), pipelineLayout->rootSignature);
        TL::destructFrom(TL::Context::getDefaultAllocator(), pipelineLayout);
    }

    inline static D3D12_SHADER_BYTECODE _getBytecode(ShaderModule* module)
    {
        auto* shaderModule = (IShaderModule*)module;
        return {.pShaderBytecode = shaderModule->code.data(), .BytecodeLength = shaderModule->code.size() * sizeof(uint32_t)};
    }

    // D3D12 alpha factors can't name color channels, so color factors in the alpha slot read alpha.
    inline static D3D12_BLEND _convertBlendFactor(BlendFactor factor, bool alpha)
    {
        switch (factor)
        {
        case BlendFactor::Zero:                  return D3D12_BLEND_ZERO;
        case BlendFactor::One:                   return D3D12_BLEND_ONE;
        case BlendFactor::SrcColor:              return alpha ? D3D12_BLEND_SRC_ALPHA : D3D12_BLEND_SRC_COLOR;
        case BlendFactor::OneMinusSrcColor:      return alpha ? D3D12_BLEND_INV_SRC_ALPHA : D3D12_BLEND_INV_SRC_COLOR;
        case BlendFactor::DstColor:              return alpha ? D3D12_BLEND_DEST_ALPHA : D3D12_BLEND_DEST_COLOR;
        case BlendFactor::OneMinusDstColor:      return alpha ? D3D12_BLEND_INV_DEST_ALPHA : D3D12_BLEND_INV_DEST_COLOR;
        case BlendFactor::SrcAlpha:              return D3D12_BLEND_SRC_ALPHA;
        case BlendFactor::OneMinusSrcAlpha:      return D3D12_BLEND_INV_SRC_ALPHA;
        case BlendFactor::DstAlpha:              return D3D12_BLEND_DEST_ALPHA;
        case BlendFactor::OneMinusDstAlpha:      return D3D12_BLEND_INV_DEST_ALPHA;
        case BlendFactor::ConstantColor:
        case BlendFactor::ConstantAlpha:         return D3D12_BLEND_BLEND_FACTOR;
        case BlendFactor::OneMinusConstantColor:
        case BlendFactor::OneMinusConstantAlpha: return D3D12_BLEND_INV_BLEND_FACTOR;
        }
        return D3D12_BLEND_ONE;
    }

    inline static D3D12_BLEND_OP _convertBlendOp(BlendEquation equation)
    {
        switch (equation)
        {
        case BlendEquation::Add:             return D3D12_BLEND_OP_ADD;
        case BlendEquation::Subtract:        return D3D12_BLEND_OP_SUBTRACT;
        case BlendEquation::ReverseSubtract: return D3D12_BLEND_OP_REV_SUBTRACT;
        case BlendEquation::Min:             return D3D12_BLEND_OP_MIN;
        case BlendEquation::Max:             return D3D12_BLEND_OP_MAX;
        }
        return D3D12_BLEND_OP_ADD;
    }

    // A pipeline state stream; every subobject starts pointer-aligned.
    template<typename T>
    struct alignas(void*) PipelineSubobject
    {
        D3D12_PIPELINE_STATE_SUBOBJECT_TYPE type;
        T                                   desc;
    };

    struct PipelineStream
    {
        alignas(void*) uint8_t data[2048];
        size_t                 size = 0;

        template<typename T>
        void _push(D3D12_PIPELINE_STATE_SUBOBJECT_TYPE type, const T& desc)
        {
            const PipelineSubobject<T> subobject{type, desc};
            TL_ASSERT(size + sizeof(subobject) <= sizeof(data) && "Pipeline state stream overflow");
            std::memcpy(data + size, &subobject, sizeof(subobject));
            size += sizeof(subobject);
        }
    };

    inline static GraphicsPipeline* createGraphicsPipeline(IDevice* self, const GraphicsPipelineCreateInfo& createInfo)
    {
        auto* pipeline = TL::constructFrom<IGraphicsPipeline>(TL::Context::getDefaultAllocator());
        pipeline->layout = (IPipelineLayout*)createInfo.layout;
        TL_ASSERT(createInfo.vertexBufferBindings.size() <= Limits::VertexBuffers && "Too many vertex bindings");
        TL_ASSERT(createInfo.renderTargetLayout.colors.size() <= Limits::ColorAttachments && "Too many color attachments");

        PipelineStream stream;
        stream._push(D3D12_PIPELINE_STATE_SUBOBJECT_TYPE_ROOT_SIGNATURE, pipeline->layout->rootSignature);

        bool meshPipeline = false;
        for (const PipelineShaderStage& stage : createInfo.shaderStages)
        {
            switch (stage.stage)
            {
            case ShaderStage::Vertex:        stream._push(D3D12_PIPELINE_STATE_SUBOBJECT_TYPE_VS, _getBytecode(stage.module)); break;
            case ShaderStage::Pixel:         stream._push(D3D12_PIPELINE_STATE_SUBOBJECT_TYPE_PS, _getBytecode(stage.module)); break;
            case ShaderStage::Hull:          stream._push(D3D12_PIPELINE_STATE_SUBOBJECT_TYPE_HS, _getBytecode(stage.module)); break;
            case ShaderStage::Domain:        stream._push(D3D12_PIPELINE_STATE_SUBOBJECT_TYPE_DS, _getBytecode(stage.module)); break;
            case ShaderStage::Amplification: stream._push(D3D12_PIPELINE_STATE_SUBOBJECT_TYPE_AS, _getBytecode(stage.module)); break;
            case ShaderStage::Mesh:
                stream._push(D3D12_PIPELINE_STATE_SUBOBJECT_TYPE_MS, _getBytecode(stage.module));
                meshPipeline = true;
                break;
            default: TL_UNREACHABLE_MSG("Unsupported graphics shader stage"); break;
            }
        }

        // Vertex attributes match the shader by semantic: TEXCOORD<location>, locations numbered across bindings.
        TL::InlineVector<D3D12_INPUT_ELEMENT_DESC, Limits::VertexAttributes> inputElements;
        for (uint32_t bindingIndex = 0; bindingIndex < createInfo.vertexBufferBindings.size(); ++bindingIndex)
        {
            const PipelineVertexBindingDesc& binding = createInfo.vertexBufferBindings[bindingIndex];
            pipeline->vertexStrides[bindingIndex] = (uint16_t)binding.stride;
            const bool perInstance = binding.stepRate == PipelineVertexInputRate::PerInstance;
            for (const PipelineVertexAttributeDesc& attribute : binding.attributes)
            {
                inputElements.push_back({
                    .SemanticName = "TEXCOORD",
                    .SemanticIndex = (UINT)inputElements.size(),
                    .Format = _convertFormat(attribute.format),
                    .InputSlot = bindingIndex,
                    .AlignedByteOffset = attribute.offset,
                    .InputSlotClass = perInstance ? D3D12_INPUT_CLASSIFICATION_PER_INSTANCE_DATA : D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA,
                    .InstanceDataStepRate = perInstance ? 1u : 0u,
                });
            }
        }

        D3D12_PRIMITIVE_TOPOLOGY_TYPE topologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
        switch (createInfo.topologyMode)
        {
        case PipelineTopologyMode::Points:
            topologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_POINT;
            pipeline->topology = D3D_PRIMITIVE_TOPOLOGY_POINTLIST;
            break;
        case PipelineTopologyMode::Lines:
            topologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_LINE;
            pipeline->topology = D3D_PRIMITIVE_TOPOLOGY_LINELIST;
            break;
        case PipelineTopologyMode::Triangles:
            topologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
            pipeline->topology = D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST;
            break;
        }
        // Mesh pipelines have no input assembler.
        if (!meshPipeline)
        {
            stream._push(D3D12_PIPELINE_STATE_SUBOBJECT_TYPE_INPUT_LAYOUT, D3D12_INPUT_LAYOUT_DESC{.pInputElementDescs = inputElements.data(), .NumElements = (UINT)inputElements.size()});
            stream._push(D3D12_PIPELINE_STATE_SUBOBJECT_TYPE_PRIMITIVE_TOPOLOGY, topologyType);
        }

        D3D12_BLEND_DESC blendDesc = {};
        blendDesc.AlphaToCoverageEnable = FALSE;
        blendDesc.IndependentBlendEnable = TRUE;
        D3D12_RT_FORMAT_ARRAY renderTargetFormats = {};
        renderTargetFormats.NumRenderTargets = (UINT)createInfo.renderTargetLayout.colors.size();
        for (size_t index = 0; index < createInfo.renderTargetLayout.colors.size(); ++index)
        {
            renderTargetFormats.RTFormats[index] = _convertFormat(createInfo.renderTargetLayout.colors[index]);
            const ColorAttachmentBlendStateDesc blend = index < createInfo.colorBlendState.blendStates.size() ? createInfo.colorBlendState.blendStates[index] : ColorAttachmentBlendStateDesc{};
            UINT8 writeMask = 0;
            if (blend.writeMask & ColorWriteMask::Red) writeMask |= D3D12_COLOR_WRITE_ENABLE_RED;
            if (blend.writeMask & ColorWriteMask::Green) writeMask |= D3D12_COLOR_WRITE_ENABLE_GREEN;
            if (blend.writeMask & ColorWriteMask::Blue) writeMask |= D3D12_COLOR_WRITE_ENABLE_BLUE;
            if (blend.writeMask & ColorWriteMask::Alpha) writeMask |= D3D12_COLOR_WRITE_ENABLE_ALPHA;
            blendDesc.RenderTarget[index] = {
                .BlendEnable = blend.blendEnable,
                .LogicOpEnable = FALSE,
                .SrcBlend = _convertBlendFactor(blend.srcColor, false),
                .DestBlend = _convertBlendFactor(blend.dstColor, false),
                .BlendOp = _convertBlendOp(blend.colorBlendOp),
                .SrcBlendAlpha = _convertBlendFactor(blend.srcAlpha, true),
                .DestBlendAlpha = _convertBlendFactor(blend.dstAlpha, true),
                .BlendOpAlpha = _convertBlendOp(blend.alphaBlendOp),
                .LogicOp = D3D12_LOGIC_OP_NOOP,
                .RenderTargetWriteMask = writeMask,
            };
        }
        std::memcpy(pipeline->blendConstants, createInfo.colorBlendState.blendConstants, sizeof(pipeline->blendConstants));
        stream._push(D3D12_PIPELINE_STATE_SUBOBJECT_TYPE_BLEND, blendDesc);
        stream._push(D3D12_PIPELINE_STATE_SUBOBJECT_TYPE_SAMPLE_MASK, UINT(UINT_MAX));
        stream._push(D3D12_PIPELINE_STATE_SUBOBJECT_TYPE_RENDER_TARGET_FORMATS, renderTargetFormats);

        const uint32_t sampleCount = _convertSampleCount(createInfo.multisampleState.sampleCount);
        const PipelineRasterizerStateDesc& rasterizer = createInfo.rasterizationState;
        D3D12_CULL_MODE cullMode = D3D12_CULL_MODE_NONE;
        if (rasterizer.cullMode == PipelineRasterizerStateCullMode::FrontFace) cullMode = D3D12_CULL_MODE_FRONT;
        if (rasterizer.cullMode == PipelineRasterizerStateCullMode::BackFace) cullMode = D3D12_CULL_MODE_BACK;
        stream._push(D3D12_PIPELINE_STATE_SUBOBJECT_TYPE_RASTERIZER, D3D12_RASTERIZER_DESC{
            .FillMode = rasterizer.fillMode == PipelineRasterizerStateFillMode::Line ? D3D12_FILL_MODE_WIREFRAME : D3D12_FILL_MODE_SOLID,
            .CullMode = cullMode,
            .FrontCounterClockwise = rasterizer.frontFace == PipelineRasterizerStateFrontFace::CounterClockwise,
            .DepthBias = 0,
            .DepthBiasClamp = 0.0f,
            .SlopeScaledDepthBias = 0.0f,
            .DepthClipEnable = TRUE,
            .MultisampleEnable = sampleCount > 1,
            .AntialiasedLineEnable = FALSE,
            .ForcedSampleCount = 0,
            .ConservativeRaster = D3D12_CONSERVATIVE_RASTERIZATION_MODE_OFF,
        });

        const Format depthFormat = createInfo.renderTargetLayout.depth != Format::Unknown ? createInfo.renderTargetLayout.depth : createInfo.renderTargetLayout.stencil;
        const PipelineDepthStencilStateDesc& depthStencil = createInfo.depthStencilState;
        const D3D12_DEPTH_STENCILOP_DESC keep{
            .StencilFailOp = D3D12_STENCIL_OP_KEEP,
            .StencilDepthFailOp = D3D12_STENCIL_OP_KEEP,
            .StencilPassOp = D3D12_STENCIL_OP_KEEP,
            .StencilFunc = D3D12_COMPARISON_FUNC_ALWAYS,
        };
        stream._push(D3D12_PIPELINE_STATE_SUBOBJECT_TYPE_DEPTH_STENCIL, D3D12_DEPTH_STENCIL_DESC{
            .DepthEnable = depthFormat != Format::Unknown && depthStencil.depthTestEnable,
            .DepthWriteMask = depthStencil.depthWriteEnable ? D3D12_DEPTH_WRITE_MASK_ALL : D3D12_DEPTH_WRITE_MASK_ZERO,
            .DepthFunc = _convertCompareOp(depthStencil.compareOperator),
            .StencilEnable = depthFormat != Format::Unknown && depthStencil.stencilTestEnable,
            .StencilReadMask = D3D12_DEFAULT_STENCIL_READ_MASK,
            .StencilWriteMask = D3D12_DEFAULT_STENCIL_WRITE_MASK,
            .FrontFace = keep,
            .BackFace = keep,
        });
        stream._push(D3D12_PIPELINE_STATE_SUBOBJECT_TYPE_DEPTH_STENCIL_FORMAT, _convertFormat(depthFormat));
        stream._push(D3D12_PIPELINE_STATE_SUBOBJECT_TYPE_SAMPLE_DESC, DXGI_SAMPLE_DESC{.Count = sampleCount, .Quality = 0});

        D3D12_PIPELINE_STATE_STREAM_DESC streamDesc{.SizeInBytes = stream.size, .pPipelineStateSubobjectStream = stream.data};
        D3D_CHECK(self->m_device->CreatePipelineState(&streamDesc, IID_PPV_ARGS(&pipeline->pipelineState)));
        _setName(pipeline->pipelineState, nullptr, createInfo.name);
        return pipeline;
    }

    inline static void destroyGraphicsPipeline(IDevice* self, GraphicsPipeline* handle)
    {
        auto* pipeline = (IGraphicsPipeline*)handle;
        self->m_destroyQueue._push(self->_frame(), pipeline->pipelineState);
        TL::destructFrom(TL::Context::getDefaultAllocator(), pipeline);
    }

    inline static ComputePipeline* createComputePipeline(IDevice* self, const ComputePipelineCreateInfo& createInfo)
    {
        auto* pipeline = TL::constructFrom<IComputePipeline>(TL::Context::getDefaultAllocator());
        pipeline->layout = (IPipelineLayout*)createInfo.layout;
        D3D12_COMPUTE_PIPELINE_STATE_DESC pipelineDesc{
            .pRootSignature = pipeline->layout->rootSignature,
            .CS = _getBytecode(createInfo.computeShader.module),
            .NodeMask = 0,
            .CachedPSO = {},
            .Flags = D3D12_PIPELINE_STATE_FLAG_NONE,
        };
        D3D_CHECK(self->m_device->CreateComputePipelineState(&pipelineDesc, IID_PPV_ARGS(&pipeline->pipelineState)));
        _setName(pipeline->pipelineState, nullptr, createInfo.name);
        return pipeline;
    }

    inline static void destroyComputePipeline(IDevice* self, ComputePipeline* handle)
    {
        auto* pipeline = (IComputePipeline*)handle;
        self->m_destroyQueue._push(self->_frame(), pipeline->pipelineState);
        TL::destructFrom(TL::Context::getDefaultAllocator(), pipeline);
    }

    // Each stage is a DXIL library exporting its entry point renamed to "Stage<i>", so modules may reuse entry
    // names; hit groups are exported as "HitGroup<i>". Group handles are read back once, at creation.
    inline static RayTracingPipeline* createRayTracingPipeline(IDevice* self, const RayTracingPipelineCreateInfo& createInfo)
    {
        auto* pipeline = TL::constructFrom<IRayTracingPipeline>(TL::Context::getDefaultAllocator());
        pipeline->layout = (IPipelineLayout*)createInfo.layout;
        TL_ASSERT(createInfo.shaderStages.size() <= Limits::RayTracingShaders && createInfo.shaderGroups.size() <= Limits::RayTracingShaders && "Too many ray tracing shaders");

        struct ExportName
        {
            wchar_t name[128];
        };
        TL::InlineVector<ExportName, Limits::RayTracingShaders> entryNames;
        TL::InlineVector<ExportName, Limits::RayTracingShaders> stageNames;
        TL::InlineVector<ExportName, Limits::RayTracingShaders> groupNames;
        TL::InlineVector<D3D12_EXPORT_DESC, Limits::RayTracingShaders> exports;
        TL::InlineVector<D3D12_DXIL_LIBRARY_DESC, Limits::RayTracingShaders> libraries;
        TL::InlineVector<D3D12_HIT_GROUP_DESC, Limits::RayTracingShaders> hitGroups;
        TL::InlineVector<D3D12_STATE_SUBOBJECT, Limits::RayTracingShaders * 2 + 3> subobjects;
        entryNames.resize(createInfo.shaderStages.size());
        stageNames.resize(createInfo.shaderStages.size());
        groupNames.resize(createInfo.shaderGroups.size());

        for (uint32_t index = 0; index < createInfo.shaderStages.size(); ++index)
        {
            const PipelineShaderStage& stage = createInfo.shaderStages[index];
            int length = MultiByteToWideChar(CP_UTF8, 0, stage.name, -1, entryNames[index].name, (int)std::size(entryNames[index].name));
            TL_ASSERT(length > 0 && "Ray tracing entry point name is too long");
            swprintf(stageNames[index].name, std::size(stageNames[index].name), L"Stage%u", index);
            exports.push_back({.Name = stageNames[index].name, .ExportToRename = entryNames[index].name, .Flags = D3D12_EXPORT_FLAG_NONE});
            libraries.push_back({.DXILLibrary = _getBytecode(stage.module), .NumExports = 1, .pExports = &exports.back()});
            subobjects.push_back({.Type = D3D12_STATE_SUBOBJECT_TYPE_DXIL_LIBRARY, .pDesc = &libraries.back()});
        }

        auto stageName = [&](uint32_t shader) -> LPCWSTR
        {
            return shader == ShaderUnused ? nullptr : stageNames[shader].name;
        };
        for (uint32_t index = 0; index < createInfo.shaderGroups.size(); ++index)
        {
            const RayTracingShaderGroupCreateInfo& group = createInfo.shaderGroups[index];
            if (group.type == RayTracingGroupType::General)
                continue;
            swprintf(groupNames[index].name, std::size(groupNames[index].name), L"HitGroup%u", index);
            hitGroups.push_back({
                .HitGroupExport = groupNames[index].name,
                .Type = group.type == RayTracingGroupType::TrianglesHitGroup ? D3D12_HIT_GROUP_TYPE_TRIANGLES : D3D12_HIT_GROUP_TYPE_PROCEDURAL_PRIMITIVE,
                .AnyHitShaderImport = stageName(group.anyHitShader),
                .ClosestHitShaderImport = stageName(group.closestHitShader),
                .IntersectionShaderImport = stageName(group.intersectionShader),
            });
            subobjects.push_back({.Type = D3D12_STATE_SUBOBJECT_TYPE_HIT_GROUP, .pDesc = &hitGroups.back()});
        }

        const D3D12_RAYTRACING_SHADER_CONFIG shaderConfig{.MaxPayloadSizeInBytes = Limits::RayPayloadSize, .MaxAttributeSizeInBytes = D3D12_RAYTRACING_MAX_ATTRIBUTE_SIZE_IN_BYTES};
        const D3D12_RAYTRACING_PIPELINE_CONFIG pipelineConfig{.MaxTraceRecursionDepth = std::max(createInfo.maxRecursionDepth, 1u)};
        const D3D12_GLOBAL_ROOT_SIGNATURE globalRootSignature{.pGlobalRootSignature = pipeline->layout->rootSignature};
        subobjects.push_back({.Type = D3D12_STATE_SUBOBJECT_TYPE_RAYTRACING_SHADER_CONFIG, .pDesc = &shaderConfig});
        subobjects.push_back({.Type = D3D12_STATE_SUBOBJECT_TYPE_RAYTRACING_PIPELINE_CONFIG, .pDesc = &pipelineConfig});
        subobjects.push_back({.Type = D3D12_STATE_SUBOBJECT_TYPE_GLOBAL_ROOT_SIGNATURE, .pDesc = &globalRootSignature});

        const D3D12_STATE_OBJECT_DESC stateObjectDesc{.Type = D3D12_STATE_OBJECT_TYPE_RAYTRACING_PIPELINE, .NumSubobjects = (UINT)subobjects.size(), .pSubobjects = subobjects.data()};
        D3D_CHECK(self->m_device->CreateStateObject(&stateObjectDesc, IID_PPV_ARGS(&pipeline->stateObject)));
        _setName(pipeline->stateObject, nullptr, createInfo.name);

        ID3D12StateObjectProperties* properties = nullptr;
        D3D_CHECK(pipeline->stateObject->QueryInterface(IID_PPV_ARGS(&properties)));
        pipeline->identifiers.resize(createInfo.shaderGroups.size() * D3D12_SHADER_IDENTIFIER_SIZE_IN_BYTES);
        for (uint32_t index = 0; index < createInfo.shaderGroups.size(); ++index)
        {
            const RayTracingShaderGroupCreateInfo& group = createInfo.shaderGroups[index];
            const void* identifier = properties->GetShaderIdentifier(group.type == RayTracingGroupType::General ? stageName(group.generalShader) : groupNames[index].name);
            TL_ASSERT(identifier && "Ray tracing shader group has no identifier");
            if (identifier)
                std::memcpy(pipeline->identifiers.data() + index * D3D12_SHADER_IDENTIFIER_SIZE_IN_BYTES, identifier, D3D12_SHADER_IDENTIFIER_SIZE_IN_BYTES);
        }
        properties->Release();
        return pipeline;
    }

    inline static void destroyRayTracingPipeline(IDevice* self, RayTracingPipeline* handle)
    {
        auto* pipeline = (IRayTracingPipeline*)handle;
        self->m_destroyQueue._push(self->_frame(), pipeline->stateObject);
        TL::destructFrom(TL::Context::getDefaultAllocator(), pipeline);
    }

    inline static void rayTracingPipelineGetShaderBindingTableEntry(IDevice* self, RayTracingPipeline* handle, uint32_t group, size_t size, void* dstHandle)
    {
        auto* pipeline = (IRayTracingPipeline*)handle;
        TL_ASSERT((group + 1) * D3D12_SHADER_IDENTIFIER_SIZE_IN_BYTES <= pipeline->identifiers.size() && "Shader group index out of range");
        std::memcpy(dstHandle, pipeline->identifiers.data() + group * D3D12_SHADER_IDENTIFIER_SIZE_IN_BYTES, std::min<size_t>(size, D3D12_SHADER_IDENTIFIER_SIZE_IN_BYTES));
    }

    inline static QueryPool* createQueryPool(IDevice* self, const QueryPoolCreateInfo& createInfo)
    {
        auto* queryPool = TL::constructFrom<IQueryPool>(TL::Context::getDefaultAllocator());
        queryPool->type = createInfo.type;
        switch (createInfo.type)
        {
        case QueryType::Timestamp:
        case QueryType::PipelineStatistics:
        case QueryType::Occlusion:
            {
                D3D12_QUERY_HEAP_DESC heapDesc{.Type = D3D12_QUERY_HEAP_TYPE_TIMESTAMP, .Count = createInfo.count, .NodeMask = 0};
                if (createInfo.type == QueryType::PipelineStatistics)
                {
                    // STATISTICS1 adds the task and mesh shader counters PipelineStatistics carries.
                    const bool withMeshShaders = self->m_features.hasMeshShaderPipelineStatistics;
                    heapDesc.Type = withMeshShaders ? D3D12_QUERY_HEAP_TYPE_PIPELINE_STATISTICS1 : D3D12_QUERY_HEAP_TYPE_PIPELINE_STATISTICS;
                    queryPool->queryType = withMeshShaders ? D3D12_QUERY_TYPE_PIPELINE_STATISTICS1 : D3D12_QUERY_TYPE_PIPELINE_STATISTICS;
                }
                if (createInfo.type == QueryType::Occlusion)
                {
                    heapDesc.Type = D3D12_QUERY_HEAP_TYPE_OCCLUSION;
                    queryPool->queryType = D3D12_QUERY_TYPE_OCCLUSION;
                }
                D3D_CHECK(self->m_device->CreateQueryHeap(&heapDesc, IID_PPV_ARGS(&queryPool->queryHeap)));
                _setName(queryPool->queryHeap, nullptr, createInfo.name);
                break;
            }
        default:
            {
                // D3D12 writes acceleration-structure post-build info (8 bytes per query) straight into a buffer.
                D3D12_RESOURCE_DESC resourceDesc{
                    .Dimension = D3D12_RESOURCE_DIMENSION_BUFFER,
                    .Alignment = 0,
                    .Width = std::max<uint64_t>(uint64_t(createInfo.count) * 8, 8),
                    .Height = 1,
                    .DepthOrArraySize = 1,
                    .MipLevels = 1,
                    .Format = DXGI_FORMAT_UNKNOWN,
                    .SampleDesc = {1, 0},
                    .Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR,
                    .Flags = D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS,
                };
                D3D12MA::ALLOCATION_DESC allocationDesc = {};
                allocationDesc.HeapType = D3D12_HEAP_TYPE_DEFAULT;
                D3D_CHECK(self->m_allocator->CreateResource(&allocationDesc, &resourceDesc, D3D12_RESOURCE_STATE_COMMON, nullptr, &queryPool->buffer.allocation, IID_PPV_ARGS(&queryPool->buffer.resource)));
                queryPool->buffer.address = queryPool->buffer.resource->GetGPUVirtualAddress();
                _setName(queryPool->buffer.resource, queryPool->buffer.allocation, createInfo.name);
                break;
            }
        }
        return queryPool;
    }

    inline static void destroyQueryPool(IDevice* self, QueryPool* handle)
    {
        auto* queryPool = (IQueryPool*)handle;
        const uint64_t frame = self->_frame();
        if (_isQueryHeapType(queryPool->type))
        {
            self->m_destroyQueue._push(frame, queryPool->queryHeap);
        }
        else
        {
            self->m_destroyQueue._push(frame, queryPool->buffer.resource);
            self->m_destroyQueue._push(frame, queryPool->buffer.allocation);
        }
        TL::destructFrom(TL::Context::getDefaultAllocator(), queryPool);
    }

    ////////////////////////////////////////////////////////////////////////////////////////////////////////////
    // Fence
    ////////////////////////////////////////////////////////////////////////////////////////////////////////////

    inline static Fence* createFence(IDevice* self, const FenceCreateInfo& createInfo)
    {
        auto* fence = TL::constructFrom<IFence>(TL::Context::getDefaultAllocator());
        D3D_CHECK(self->m_device->CreateFence(createInfo.initialValue, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&fence->fence)));
        _setName(fence->fence, nullptr, createInfo.name);
        return fence;
    }

    inline static void destroyFence(IDevice* self, Fence* handle)
    {
        auto* fence = (IFence*)handle;
        self->m_destroyQueue._push(self->_frame(), fence->fence);
        TL::destructFrom(TL::Context::getDefaultAllocator(), fence);
    }

    inline static uint64_t fenceGetValue(IDevice* self, Fence* handle)
    {
        auto* fence = (IFence*)handle;
        return fence->fence ? fence->fence->GetCompletedValue() : 0;
    }

    ////////////////////////////////////////////////////////////////////////////////////////////////////////////
    // Buffer
    ////////////////////////////////////////////////////////////////////////////////////////////////////////////

    inline static Buffer* createBuffer(IDevice* self, const BufferCreateInfo& createInfo)
    {
        auto* buffer = TL::constructFrom<IBuffer>(TL::Context::getDefaultAllocator());
        buffer->size = createInfo.byteSize;

        // A constant buffer view spans whole 256-byte blocks, so round up to keep a view of the tail in bounds.
        uint64_t width = createInfo.byteSize;
        if (createInfo.usageFlags & BufferUsage::Uniform)
            width = (width + D3D12_CONSTANT_BUFFER_DATA_PLACEMENT_ALIGNMENT - 1) & ~uint64_t(D3D12_CONSTANT_BUFFER_DATA_PLACEMENT_ALIGNMENT - 1);

        D3D12_RESOURCE_FLAGS flags = D3D12_RESOURCE_FLAG_NONE;
        if (createInfo.usageFlags & (BufferUsage::Storage | BufferUsage::AccelerationStructureBuildScratch))
            flags |= D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS;

        D3D12_RESOURCE_DESC resourceDesc{
            .Dimension = D3D12_RESOURCE_DIMENSION_BUFFER,
            .Alignment = 0,
            .Width = width,
            .Height = 1,
            .DepthOrArraySize = 1,
            .MipLevels = 1,
            .Format = DXGI_FORMAT_UNKNOWN,
            .SampleDesc = {1, 0},
            .Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR,
            .Flags = flags,
        };
        D3D12MA::ALLOCATION_DESC allocationDesc = {};
        allocationDesc.HeapType = D3D12_HEAP_TYPE_DEFAULT;
        if (createInfo.usageFlags & BufferUsage::HostMapped)
            allocationDesc.CustomPool = self->m_hostMappedPool;
        D3D_CHECK(self->m_allocator->CreateResource(&allocationDesc, &resourceDesc, D3D12_RESOURCE_STATE_COMMON, nullptr, &buffer->allocation, IID_PPV_ARGS(&buffer->resource)));
        buffer->address = buffer->resource->GetGPUVirtualAddress();
        _setName(buffer->resource, buffer->allocation, createInfo.name);
        return buffer;
    }

    inline static void destroyBuffer(IDevice* self, Buffer* handle)
    {
        auto* buffer = (IBuffer*)handle;
        const uint64_t frame = self->_frame();
        self->m_destroyQueue._push(frame, buffer->resource);
        self->m_destroyQueue._push(frame, buffer->allocation);
        TL::destructFrom(TL::Context::getDefaultAllocator(), buffer);
    }

    inline static uint64_t bufferGetDeviceAddress(IDevice* self, Buffer* buffer)
    {
        return ((IBuffer*)buffer)->address;
    }

    // Map/Unmap nest (D3D12 counts them too); the pointer stays valid until the last Unmap.
    inline static DeviceMemoryPtr bufferMap(IDevice* self, Buffer* _buffer, uint64_t offset, uint64_t sizeBytes)
    {
        (void)sizeBytes;
        auto* buffer = (IBuffer*)_buffer;
        void* data = nullptr;
        D3D_CHECK(buffer->resource->Map(0, nullptr, &data));
        buffer->mapped = (uint8_t*)data;
        buffer->mapCount++;
        return buffer->mapped ? buffer->mapped + offset : nullptr;
    }

    inline static void bufferUnmap(IDevice* self, Buffer* _buffer)
    {
        auto* buffer = (IBuffer*)_buffer;
        TL_ASSERT(buffer->mapCount > 0 && "UnmapBuffer on a buffer that is not mapped");
        buffer->resource->Unmap(0, nullptr);
        if (--buffer->mapCount == 0)
            buffer->mapped = nullptr;
    }

    inline static void bufferFlush(IDevice* self, Buffer* buffer, uint64_t offset, uint64_t sizeBytes)
    {
        // Write-back custom heaps are coherent; there is nothing to flush.
    }

    inline static void bufferWriteMapped(IDevice* self, Buffer* _buffer, uint64_t offset, const void* src, size_t size)
    {
        auto* buffer = (IBuffer*)_buffer;
        TL_ASSERT(buffer->mapped && offset + size <= buffer->size && "WriteMappedBuffer on a buffer that is not mapped");
        std::memcpy(buffer->mapped + offset, src, size);
    }

    inline static void bufferReadMapped(IDevice* self, Buffer* _buffer, uint64_t offset, void* dst, size_t size)
    {
        auto* buffer = (IBuffer*)_buffer;
        TL_ASSERT(buffer->mapped && offset + size <= buffer->size && "ReadMappedBuffer on a buffer that is not mapped");
        std::memcpy(dst, buffer->mapped + offset, size);
    }

    ////////////////////////////////////////////////////////////////////////////////////////////////////////////
    // Image
    ////////////////////////////////////////////////////////////////////////////////////////////////////////////

    inline static Image* createImage(IDevice* self, const ImageCreateInfo& createInfo)
    {
        auto* image = TL::constructFrom<IImage>(TL::Context::getDefaultAllocator());
        const FormatInfo& formatInfo = getFormatInfo(createInfo.format);

        TL::Flags<ImageAspect> aspects = ImageAspect::None;
        if (formatInfo.hasDepth) aspects |= ImageAspect::Depth;
        if (formatInfo.hasStencil) aspects |= ImageAspect::Stencil;
        if (formatInfo.hasRed || formatInfo.hasGreen || formatInfo.hasBlue || formatInfo.hasAlpha) aspects |= ImageAspect::Color;

        image->type = createInfo.type;
        image->size = createInfo.size;
        image->format = createInfo.format;
        image->sampleCount = (uint8_t)_convertSampleCount(createInfo.sampleCount);
        image->subresources = {
            .imageAspects = aspects,
            .mipBase = 0,
            .mipLevelCount = (uint8_t)createInfo.mipLevels,
            .arrayBase = 0,
            .arrayCount = (uint8_t)(createInfo.type == ImageType::Image3D ? 1 : createInfo.arrayCount),
        };

        D3D12_RESOURCE_FLAGS flags = D3D12_RESOURCE_FLAG_NONE;
        if (createInfo.usageFlags & ImageUsage::Color)
            flags |= D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET;
        if (createInfo.usageFlags & ImageUsage::DepthStencil)
        {
            flags |= D3D12_RESOURCE_FLAG_ALLOW_DEPTH_STENCIL;
            if (!(createInfo.usageFlags & ImageUsage::ShaderResource))
                flags |= D3D12_RESOURCE_FLAG_DENY_SHADER_RESOURCE;
        }
        if (createInfo.usageFlags & ImageUsage::StorageResource)
            flags |= D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS;

        D3D12_RESOURCE_DIMENSION dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
        if (createInfo.type == ImageType::Image1D) dimension = D3D12_RESOURCE_DIMENSION_TEXTURE1D;
        if (createInfo.type == ImageType::Image3D) dimension = D3D12_RESOURCE_DIMENSION_TEXTURE3D;

        D3D12_RESOURCE_DESC resourceDesc{
            .Dimension = dimension,
            .Alignment = 0,
            .Width = createInfo.size.width,
            .Height = createInfo.type == ImageType::Image1D ? 1 : createInfo.size.height,
            .DepthOrArraySize = (UINT16)(createInfo.type == ImageType::Image3D ? createInfo.size.depth : createInfo.arrayCount),
            .MipLevels = (UINT16)createInfo.mipLevels,
            .Format = _getResourceFormat(createInfo.format),
            .SampleDesc = {image->sampleCount, 0},
            .Layout = D3D12_TEXTURE_LAYOUT_UNKNOWN,
            .Flags = flags,
        };
        D3D12MA::ALLOCATION_DESC allocationDesc = {};
        allocationDesc.HeapType = D3D12_HEAP_TYPE_DEFAULT;
        // Legacy COMMON maps to D3D12_BARRIER_LAYOUT_COMMON; the first barrier starts from UNDEFINED anyway.
        D3D_CHECK(self->m_allocator->CreateResource(&allocationDesc, &resourceDesc, D3D12_RESOURCE_STATE_COMMON, nullptr, &image->allocation, IID_PPV_ARGS(&image->resource)));
        _setName(image->resource, image->allocation, createInfo.name);
        return image;
    }

    inline static void destroyImage(IDevice* self, Image* handle)
    {
        auto* image = (IImage*)handle;
        const uint64_t frame = self->_frame();
        self->m_destroyQueue._push(frame, image->resource);
        self->m_destroyQueue._push(frame, image->allocation);
        TL::destructFrom(TL::Context::getDefaultAllocator(), image);
    }

    inline static ImageView* createImageView(IDevice* self, const ImageViewCreateInfo& createInfo)
    {
        auto* imageView = TL::constructFrom<IImageView>(TL::Context::getDefaultAllocator());
        auto* image = (IImage*)createInfo.image;
        TL_ASSERT(image && "ImageViewCreateInfo::image is null");

        imageView->image = image;
        imageView->format = createInfo.format == Format::Unknown ? image->format : createInfo.format;
        auto swizzle = [](ComponentSwizzle component, UINT identity) -> UINT
        {
            switch (component)
            {
            case ComponentSwizzle::Zero: return D3D12_SHADER_COMPONENT_MAPPING_FORCE_VALUE_0;
            case ComponentSwizzle::One:  return D3D12_SHADER_COMPONENT_MAPPING_FORCE_VALUE_1;
            case ComponentSwizzle::R:    return D3D12_SHADER_COMPONENT_MAPPING_FROM_MEMORY_COMPONENT_0;
            case ComponentSwizzle::G:    return D3D12_SHADER_COMPONENT_MAPPING_FROM_MEMORY_COMPONENT_1;
            case ComponentSwizzle::B:    return D3D12_SHADER_COMPONENT_MAPPING_FROM_MEMORY_COMPONENT_2;
            case ComponentSwizzle::A:    return D3D12_SHADER_COMPONENT_MAPPING_FROM_MEMORY_COMPONENT_3;
            default:                     return identity;
            }
        };
        const ComponentMapping& components = createInfo.components;
        imageView->shaderComponentMapping = D3D12_ENCODE_SHADER_4_COMPONENT_MAPPING(swizzle(components.r, 0), swizzle(components.g, 1), swizzle(components.b, 2), swizzle(components.a, 3));

        // Replace the "all" sentinels with real counts and mask the aspects to what the image has.
        imageView->subresource = createInfo.subresource;
        if (imageView->subresource.mipLevelCount == AllMipLevels)
            imageView->subresource.mipLevelCount = image->subresources.mipLevelCount - imageView->subresource.mipBase;
        if (imageView->subresource.arrayCount == AllLayers)
            imageView->subresource.arrayCount = image->subresources.arrayCount - imageView->subresource.arrayBase;
        imageView->subresource.imageAspects &= image->subresources.imageAspects;

        imageView->viewType = createInfo.viewType;
        if (imageView->viewType == ImageViewType::None)
        {
            switch (image->type)
            {
            case ImageType::Image1D: imageView->viewType = imageView->subresource.arrayCount == 1 ? ImageViewType::View1D : ImageViewType::View1DArray; break;
            case ImageType::Image2D: imageView->viewType = imageView->subresource.arrayCount == 1 ? ImageViewType::View2D : ImageViewType::View2DArray; break;
            case ImageType::Image3D: imageView->viewType = ImageViewType::View3D; break;
            case ImageType::None:    TL_UNREACHABLE(); break;
            }
        }

        // Attachment descriptors live in CPU heaps; shader-visible ones are written per bind group.
        // An arrayed image always takes the array view form: the non-array form can only address slice 0.
        const D3D12_RESOURCE_DESC resourceDesc = image->resource->GetDesc();
        const bool arrayed = image->type != ImageType::Image3D && image->subresources.arrayCount > 1;
        const bool multisampled = image->sampleCount > 1;
        const ImageSubresourceRange& range = imageView->subresource;
        if (resourceDesc.Flags & D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET)
        {
            D3D12_RENDER_TARGET_VIEW_DESC viewDesc = {};
            viewDesc.Format = _convertFormat(imageView->format);
            if (image->type == ImageType::Image1D)
            {
                viewDesc.ViewDimension = arrayed ? D3D12_RTV_DIMENSION_TEXTURE1DARRAY : D3D12_RTV_DIMENSION_TEXTURE1D;
                viewDesc.Texture1DArray = {.MipSlice = range.mipBase, .FirstArraySlice = range.arrayBase, .ArraySize = range.arrayCount};
            }
            else if (image->type == ImageType::Image3D)
            {
                viewDesc.ViewDimension = D3D12_RTV_DIMENSION_TEXTURE3D;
                viewDesc.Texture3D = {.MipSlice = range.mipBase, .FirstWSlice = 0, .WSize = UINT(-1)};
            }
            else if (multisampled)
            {
                viewDesc.ViewDimension = arrayed ? D3D12_RTV_DIMENSION_TEXTURE2DMSARRAY : D3D12_RTV_DIMENSION_TEXTURE2DMS;
                viewDesc.Texture2DMSArray = {.FirstArraySlice = range.arrayBase, .ArraySize = range.arrayCount};
            }
            else
            {
                viewDesc.ViewDimension = arrayed ? D3D12_RTV_DIMENSION_TEXTURE2DARRAY : D3D12_RTV_DIMENSION_TEXTURE2D;
                viewDesc.Texture2DArray = {.MipSlice = range.mipBase, .FirstArraySlice = range.arrayBase, .ArraySize = range.arrayCount, .PlaneSlice = 0};
            }
            imageView->attachmentHeap = DescriptorHeapType::RenderTarget;
            imageView->attachmentAllocation = _allocateDescriptors(self, DescriptorHeapType::RenderTarget, 1);
            imageView->attachment = _getCpuDescriptor(self, DescriptorHeapType::RenderTarget, imageView->attachmentAllocation.offset);
            self->m_device->CreateRenderTargetView(image->resource, &viewDesc, imageView->attachment);
        }
        else if (resourceDesc.Flags & D3D12_RESOURCE_FLAG_ALLOW_DEPTH_STENCIL)
        {
            D3D12_DEPTH_STENCIL_VIEW_DESC viewDesc = {};
            viewDesc.Format = _convertFormat(image->format);
            viewDesc.Flags = D3D12_DSV_FLAG_NONE;
            if (image->type == ImageType::Image1D)
            {
                viewDesc.ViewDimension = arrayed ? D3D12_DSV_DIMENSION_TEXTURE1DARRAY : D3D12_DSV_DIMENSION_TEXTURE1D;
                viewDesc.Texture1DArray = {.MipSlice = range.mipBase, .FirstArraySlice = range.arrayBase, .ArraySize = range.arrayCount};
            }
            else if (multisampled)
            {
                viewDesc.ViewDimension = arrayed ? D3D12_DSV_DIMENSION_TEXTURE2DMSARRAY : D3D12_DSV_DIMENSION_TEXTURE2DMS;
                viewDesc.Texture2DMSArray = {.FirstArraySlice = range.arrayBase, .ArraySize = range.arrayCount};
            }
            else
            {
                viewDesc.ViewDimension = arrayed ? D3D12_DSV_DIMENSION_TEXTURE2DARRAY : D3D12_DSV_DIMENSION_TEXTURE2D;
                viewDesc.Texture2DArray = {.MipSlice = range.mipBase, .FirstArraySlice = range.arrayBase, .ArraySize = range.arrayCount};
            }
            imageView->attachmentHeap = DescriptorHeapType::DepthStencil;
            imageView->attachmentAllocation = _allocateDescriptors(self, DescriptorHeapType::DepthStencil, 1);
            imageView->attachment = _getCpuDescriptor(self, DescriptorHeapType::DepthStencil, imageView->attachmentAllocation.offset);
            self->m_device->CreateDepthStencilView(image->resource, &viewDesc, imageView->attachment);
        }
        return imageView;
    }

    inline static void destroyImageView(IDevice* self, ImageView* handle)
    {
        auto* imageView = (IImageView*)handle;
        self->m_destroyQueue._push(self->_frame(), imageView->attachmentHeap, imageView->attachmentAllocation);
        TL::destructFrom(TL::Context::getDefaultAllocator(), imageView);
    }

    ////////////////////////////////////////////////////////////////////////////////////////////////////////////
    // Sampler
    ////////////////////////////////////////////////////////////////////////////////////////////////////////////

    inline static Sampler* createSampler(IDevice* self, const SamplerCreateInfo& createInfo)
    {
        auto* sampler = TL::constructFrom<ISampler>(TL::Context::getDefaultAllocator());
        auto filterType = [](SamplerFilter filter)
        {
            return filter == SamplerFilter::Linear ? D3D12_FILTER_TYPE_LINEAR : D3D12_FILTER_TYPE_POINT;
        };
        auto addressMode = [](SamplerAddressMode mode)
        {
            return mode == SamplerAddressMode::Clamp ? D3D12_TEXTURE_ADDRESS_MODE_CLAMP : D3D12_TEXTURE_ADDRESS_MODE_WRAP;
        };
        const bool comparison = createInfo.compare != CompareOperator::Undefined;
        sampler->desc = {
            .Filter = D3D12_ENCODE_BASIC_FILTER(filterType(createInfo.filterMin), filterType(createInfo.filterMag), filterType(createInfo.filterMip), comparison ? D3D12_FILTER_REDUCTION_TYPE_COMPARISON : D3D12_FILTER_REDUCTION_TYPE_STANDARD),
            .AddressU = addressMode(createInfo.addressU),
            .AddressV = addressMode(createInfo.addressV),
            .AddressW = addressMode(createInfo.addressW),
            .MipLODBias = createInfo.mipLodBias,
            .MaxAnisotropy = 1,
            .ComparisonFunc = _convertCompareOp(createInfo.compare),
            .BorderColor = {1.0f, 1.0f, 1.0f, 1.0f},
            .MinLOD = createInfo.minLod,
            .MaxLOD = createInfo.maxLod,
        };
        return sampler;
    }

    inline static void destroySampler(IDevice* self, Sampler* handle)
    {
        TL::destructFrom(TL::Context::getDefaultAllocator(), (ISampler*)handle);
    }

    ////////////////////////////////////////////////////////////////////////////////////////////////////////////
    // Acceleration structures
    ////////////////////////////////////////////////////////////////////////////////////////////////////////////

    inline static D3D12_RAYTRACING_GEOMETRY_DESC _convertGeometry(const AccelerationStructureGeometry& geometry)
    {
        D3D12_RAYTRACING_GEOMETRY_DESC geometryDesc = {};
        geometryDesc.Flags = D3D12_RAYTRACING_GEOMETRY_FLAG_NONE;
        if (geometry.geometryType == GeometryType::Aabbs)
        {
            geometryDesc.Type = D3D12_RAYTRACING_GEOMETRY_TYPE_PROCEDURAL_PRIMITIVE_AABBS;
            geometryDesc.AABBs = {.AABBCount = geometry.count, .AABBs = {.StartAddress = geometry.data, .StrideInBytes = geometry.stride}};
            return geometryDesc;
        }
        DXGI_FORMAT indexFormat = DXGI_FORMAT_UNKNOWN;
        if (geometry.indexType == IndexType::uint16) indexFormat = DXGI_FORMAT_R16_UINT;
        if (geometry.indexType == IndexType::uint32) indexFormat = DXGI_FORMAT_R32_UINT;
        geometryDesc.Type = D3D12_RAYTRACING_GEOMETRY_TYPE_TRIANGLES;
        geometryDesc.Triangles = {
            .Transform3x4 = geometry.transformData,
            .IndexFormat = indexFormat,
            .VertexFormat = _convertFormat(geometry.vertexFormat),
            .IndexCount = indexFormat == DXGI_FORMAT_UNKNOWN ? 0 : geometry.indexCount,
            .VertexCount = geometry.count,
            .IndexBuffer = indexFormat == DXGI_FORMAT_UNKNOWN ? 0 : geometry.indexData,
            .VertexBuffer = {.StartAddress = geometry.data, .StrideInBytes = geometry.stride},
        };
        return geometryDesc;
    }

    inline static AccelerationStructure* createAccelerationStructure(IDevice* self, const AccelerationStructureCreateInfo& createInfo)
    {
        auto* accelerationStructure = TL::constructFrom<IAccelerationStructure>(TL::Context::getDefaultAllocator());
        const bool bottomLevel = createInfo.type == AccelerationStructureType::BottomLevel;
        TL_ASSERT((!bottomLevel || createInfo.geometries.size() <= Limits::AccelerationGeometries) && "Too many acceleration-structure geometries");

        // PREFER_FAST_TRACE matches the Vulkan backend.
        accelerationStructure->buildFlags = D3D12_RAYTRACING_ACCELERATION_STRUCTURE_BUILD_FLAG_PREFER_FAST_TRACE;
        if (createInfo.flags & AccelerationStructureFlags::AllowUpdate) accelerationStructure->buildFlags |= D3D12_RAYTRACING_ACCELERATION_STRUCTURE_BUILD_FLAG_ALLOW_UPDATE;
        if (createInfo.flags & AccelerationStructureFlags::AllowCompaction) accelerationStructure->buildFlags |= D3D12_RAYTRACING_ACCELERATION_STRUCTURE_BUILD_FLAG_ALLOW_COMPACTION;

        // Only the counts and formats matter for sizing; the addresses are given at build time.
        TL::InlineVector<D3D12_RAYTRACING_GEOMETRY_DESC, Limits::AccelerationGeometries> geometries;
        D3D12_BUILD_RAYTRACING_ACCELERATION_STRUCTURE_INPUTS inputs = {};
        inputs.Flags = accelerationStructure->buildFlags;
        inputs.DescsLayout = D3D12_ELEMENTS_LAYOUT_ARRAY;
        if (bottomLevel)
        {
            for (const AccelerationStructureGeometry& geometry : createInfo.geometries)
                geometries.push_back(_convertGeometry(geometry));
            inputs.Type = D3D12_RAYTRACING_ACCELERATION_STRUCTURE_TYPE_BOTTOM_LEVEL;
            inputs.NumDescs = (UINT)geometries.size();
            inputs.pGeometryDescs = geometries.data();
        }
        else
        {
            inputs.Type = D3D12_RAYTRACING_ACCELERATION_STRUCTURE_TYPE_TOP_LEVEL;
            inputs.NumDescs = (UINT)createInfo.instances.size();
            inputs.InstanceDescs = 0;
        }
        D3D12_RAYTRACING_ACCELERATION_STRUCTURE_PREBUILD_INFO prebuildInfo = {};
        self->m_device->GetRaytracingAccelerationStructurePrebuildInfo(&inputs, &prebuildInfo);
        accelerationStructure->sizes = {
            .size = prebuildInfo.ResultDataMaxSizeInBytes,
            .buildScratchSize = prebuildInfo.ScratchDataSizeInBytes,
            .updateScratchSize = prebuildInfo.UpdateScratchDataSizeInBytes,
        };

        // TODO: instead of having a buffer per AS, we should suballocate from a buffer pool
        D3D12_RESOURCE_DESC resourceDesc{
            .Dimension = D3D12_RESOURCE_DIMENSION_BUFFER,
            .Alignment = 0,
            .Width = std::max<uint64_t>(prebuildInfo.ResultDataMaxSizeInBytes, D3D12_RAYTRACING_ACCELERATION_STRUCTURE_BYTE_ALIGNMENT),
            .Height = 1,
            .DepthOrArraySize = 1,
            .MipLevels = 1,
            .Format = DXGI_FORMAT_UNKNOWN,
            .SampleDesc = {1, 0},
            .Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR,
            .Flags = D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS,
        };
        D3D12MA::ALLOCATION_DESC allocationDesc = {};
        allocationDesc.HeapType = D3D12_HEAP_TYPE_DEFAULT;
        // This initial state is what marks a buffer as acceleration-structure storage.
        D3D_CHECK(self->m_allocator->CreateResource(&allocationDesc, &resourceDesc, D3D12_RESOURCE_STATE_RAYTRACING_ACCELERATION_STRUCTURE, nullptr, &accelerationStructure->allocation, IID_PPV_ARGS(&accelerationStructure->resource)));
        accelerationStructure->address = accelerationStructure->resource->GetGPUVirtualAddress();
        _setName(accelerationStructure->resource, accelerationStructure->allocation, createInfo.name);
        return accelerationStructure;
    }

    inline static void destroyAccelerationStructure(IDevice* self, AccelerationStructure* handle)
    {
        auto* accelerationStructure = (IAccelerationStructure*)handle;
        const uint64_t frame = self->_frame();
        self->m_destroyQueue._push(frame, accelerationStructure->resource);
        self->m_destroyQueue._push(frame, accelerationStructure->allocation);
        TL::destructFrom(TL::Context::getDefaultAllocator(), accelerationStructure);
    }

    inline static uint64_t accelerationStructureGetDeviceAddress(IDevice* self, AccelerationStructure* handle)
    {
        return ((IAccelerationStructure*)handle)->address;
    }

    inline static AccelerationStructureSizesInfo accelerationStructureGetSizesInfo(IDevice* self, AccelerationStructure* accelerationStructure)
    {
        return ((IAccelerationStructure*)accelerationStructure)->sizes;
    }

    inline static Micromap* createMicromap(IDevice* self, const MicromapCreateInfo& createInfo)
    {
        return nullptr;
    }

    inline static void destroyMicromap(IDevice* self, Micromap* handle) {}

    ////////////////////////////////////////////////////////////////////////////////////////////////////////////
    // Swapchain
    ////////////////////////////////////////////////////////////////////////////////////////////////////////////

    inline static Swapchain* createSwapchain(IDevice* self, const SwapchainCreateInfo& createInfo)
    {
        auto* swapchain = TL::constructFrom<ISwapchain>(TL::Context::getDefaultAllocator());
        swapchain->m_hwnd = (HWND)createInfo.win32Window.hwnd;
        swapchain->m_viewAllocation = _allocateDescriptors(self, DescriptorHeapType::RenderTarget, Limits::SwapchainImages);
        swapchain->m_view.image = &swapchain->m_image;
        D3D_CHECK(self->m_factory->MakeWindowAssociation(swapchain->m_hwnd, DXGI_MWA_NO_ALT_ENTER));
        // The DXGI swapchain is created by the first ConfigureSwapchain, which knows the size and format.
        return swapchain;
    }

    inline static void destroySwapchain(IDevice* self, Swapchain* handle)
    {
        auto* swapchain = (ISwapchain*)handle;
        const uint64_t frame = self->_frame();
        for (ID3D12Resource*& image : swapchain->m_images)
            self->m_destroyQueue._push(frame, image);
        self->m_destroyQueue._push(frame, swapchain->m_swapchain);
        self->m_destroyQueue._push(frame, DescriptorHeapType::RenderTarget, swapchain->m_viewAllocation);
        TL::destructFrom(TL::Context::getDefaultAllocator(), swapchain);
    }

    inline static uint32_t swapchainGetImagesCount(IDevice* self, Swapchain* swapchain)
    {
        return ((ISwapchain*)swapchain)->m_imageCount;
    }

    inline static SwapchainAcquireResult swapchainAcquireImage(IDevice* self, Swapchain* _swapchain)
    {
        auto* swapchain = (ISwapchain*)_swapchain;
        if (!swapchain->m_swapchain)
            return {};
        const uint32_t index = swapchain->m_swapchain->GetCurrentBackBufferIndex();
        swapchain->m_image.resource = swapchain->m_images[index];
        swapchain->m_image.type = ImageType::Image2D;
        swapchain->m_image.size = {swapchain->m_configuration.size.width, swapchain->m_configuration.size.height, 1};
        swapchain->m_image.format = swapchain->m_configuration.format;
        swapchain->m_image.subresources = {ImageAspect::Color, 0, 1, 0, 1};
        swapchain->m_view.format = swapchain->m_configuration.format;
        swapchain->m_view.viewType = ImageViewType::View2D;
        swapchain->m_view.subresource = {ImageAspect::Color, 0, 1, 0, 1};
        swapchain->m_view.attachment = _getCpuDescriptor(self, DescriptorHeapType::RenderTarget, swapchain->m_viewAllocation.offset + index);
        return {&swapchain->m_image, &swapchain->m_view, &swapchain->m_acquireFence};
    }

    inline static SurfaceCapabilities swapchainGetSurfaceCapabilities(IDevice* self, Swapchain* swapchain)
    {
        SurfaceCapabilities capabilities{
            .minImageSize = {1, 1},
            .maxImageSize = {D3D12_REQ_TEXTURE2D_U_OR_V_DIMENSION, D3D12_REQ_TEXTURE2D_U_OR_V_DIMENSION},
            .minImageCount = 2,
            .maxImageCount = (uint32_t)Limits::SwapchainImages,
            .usages = ImageUsage::Color | ImageUsage::ShaderResource | ImageUsage::CopySrc | ImageUsage::CopyDst,
            .presentModes = SwapchainPresentMode::Fifo,
            .alphaModes = SwapchainAlphaMode::None,
            .formats = {},
        };
        capabilities.presentModes |= SwapchainPresentMode::Mailbox;
        if (self->m_tearingSupported)
            capabilities.presentModes |= SwapchainPresentMode::Immediate;
        for (Format format : {Format::BGRA8_UNORM, Format::SBGRA8_UNORM, Format::RGBA8_UNORM, Format::SRGBA8_UNORM, Format::R10G10B10A2_UNORM, Format::RGBA16_FLOAT})
            capabilities.formats.push_back(format);
        return capabilities;
    }

    inline static SwapchainResult swapchainConfigure(IDevice* self, Swapchain* _swapchain, const SwapchainConfigureInfo& configInfo)
    {
        auto* swapchain = (ISwapchain*)_swapchain;
        const uint32_t imageCount = std::clamp<uint32_t>(configInfo.imageCount, 2, Limits::SwapchainImages);
        const uint32_t width = std::max(configInfo.size.width, 1u);
        const uint32_t height = std::max(configInfo.size.height, 1u);
        if (imageCount != configInfo.imageCount)
            TL::LogWarn("Swapchain image count clamped from requested ({}) to supported ({})", configInfo.imageCount, imageCount);

        // Flip-model buffers can't be sRGB; sRGB is applied by the render target view instead.
        DXGI_FORMAT bufferFormat = _convertFormat(configInfo.format);
        if (bufferFormat == DXGI_FORMAT_R8G8B8A8_UNORM_SRGB) bufferFormat = DXGI_FORMAT_R8G8B8A8_UNORM;
        if (bufferFormat == DXGI_FORMAT_B8G8R8A8_UNORM_SRGB) bufferFormat = DXGI_FORMAT_B8G8R8A8_UNORM;
        const UINT flags = self->m_tearingSupported ? DXGI_SWAP_CHAIN_FLAG_ALLOW_TEARING : 0;

        // Resizing needs every reference to the old buffers gone, including in-flight GPU work.
        IQueue* queue = self->_getQueue(QueueType::Graphics);
        queueWaitIdle(queue);
        for (ID3D12Resource*& image : swapchain->m_images)
        {
            if (image)
                image->Release();
            image = nullptr;
        }

        HRESULT result = S_OK;
        if (swapchain->m_swapchain)
        {
            result = swapchain->m_swapchain->ResizeBuffers(imageCount, width, height, bufferFormat, flags);
        }
        else
        {
            DXGI_SWAP_CHAIN_DESC1 swapchainDesc{
                .Width = width,
                .Height = height,
                .Format = bufferFormat,
                .Stereo = FALSE,
                .SampleDesc = {1, 0},
                .BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT | ((configInfo.imageUsage & ImageUsage::ShaderResource) ? DXGI_USAGE_SHADER_INPUT : 0u),
                .BufferCount = imageCount,
                .Scaling = DXGI_SCALING_STRETCH,
                .SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD,
                .AlphaMode = DXGI_ALPHA_MODE_IGNORE,
                .Flags = flags,
            };
            IDXGISwapChain1* swapchain1 = nullptr;
            result = self->m_factory->CreateSwapChainForHwnd(queue->m_queue, swapchain->m_hwnd, &swapchainDesc, nullptr, nullptr, &swapchain1);
            if (SUCCEEDED(result))
            {
                result = swapchain1->QueryInterface(IID_PPV_ARGS(&swapchain->m_swapchain));
                swapchain1->Release();
            }
        }
        if (FAILED(result))
        {
            TL::LogError("Failed to configure swapchain: HRESULT 0x{:08X}", (uint32_t)result);
            switch (result)
            {
            case DXGI_ERROR_DEVICE_REMOVED:
            case DXGI_ERROR_DEVICE_RESET: return SwapchainResult::ErrorDeviceLost;
            case E_OUTOFMEMORY:           return SwapchainResult::ErrorOutOfMemory;
            default:                      return SwapchainResult::ErrorUnknown;
            }
        }

        D3D12_RENDER_TARGET_VIEW_DESC viewDesc = {};
        viewDesc.Format = _convertFormat(configInfo.format);
        viewDesc.ViewDimension = D3D12_RTV_DIMENSION_TEXTURE2D;
        for (uint32_t index = 0; index < imageCount; ++index)
        {
            D3D_CHECK(swapchain->m_swapchain->GetBuffer(index, IID_PPV_ARGS(&swapchain->m_images[index])));
            self->m_device->CreateRenderTargetView(swapchain->m_images[index], &viewDesc, _getCpuDescriptor(self, DescriptorHeapType::RenderTarget, swapchain->m_viewAllocation.offset + index));
        }
        swapchain->m_imageCount = imageCount;
        swapchain->m_configuration = configInfo;
        swapchain->m_configuration.imageCount = imageCount;
        swapchain->m_configuration.size = {width, height};
        return SwapchainResult::Success;
    }

    inline static SwapchainResult swapchainResize(IDevice* self, Swapchain* _swapchain, const Size2D& size)
    {
        auto* swapchain = (ISwapchain*)_swapchain;
        SwapchainConfigureInfo resized = swapchain->m_configuration;
        resized.size = size;
        return swapchainConfigure(self, swapchain, resized);
    }

    ////////////////////////////////////////////////////////////////////////////////////////////////////////////
    // Command pool
    ////////////////////////////////////////////////////////////////////////////////////////////////////////////

    inline static CommandPool* createCommandPool(IDevice* self, const CommandPoolCreateInfo& createInfo)
    {
        auto* commandPool = TL::constructFrom<ICommandPool>(TL::Context::getDefaultAllocator());
        commandPool->device = self;
        commandPool->type = self->_getQueue(createInfo.queue)->m_type;
        return commandPool;
    }

    inline static void destroyCommandPool(IDevice* self, CommandPool* handle)
    {
        auto* commandPool = (ICommandPool*)handle;
        const uint64_t frame = self->_frame();
        for (ICommandList* commandList : commandPool->commandLists)
        {
            self->m_destroyQueue._push(frame, commandList->commandList);
            self->m_destroyQueue._push(frame, commandList->allocator);
            TL::destructFrom(TL::Context::getDefaultAllocator(), commandList);
        }
        self->m_destroyQueue._push(frame, DescriptorHeapType::Resource, commandPool->transientResources);
        self->m_destroyQueue._push(frame, DescriptorHeapType::Sampler, commandPool->transientSamplers);
        TL::destructFrom(TL::Context::getDefaultAllocator(), commandPool);
    }

    // Like Vulkan pool resets, only valid once the GPU is done with the pool's lists.
    inline static void commandPoolReset(ICommandPool* self)
    {
        for (uint32_t index = 0; index < self->used; ++index)
            D3D_CHECK(self->commandLists[index]->allocator->Reset());
        self->used = 0;
        self->transientResourceUsed = 0;
        self->transientSamplerUsed = 0;
    }

    inline static CommandList* commandPoolAllocate(ICommandPool* self)
    {
        if (self->used < self->commandLists.size())
            return self->commandLists[self->used++];

        TL_ASSERT(self->commandLists.size() + 1 <= Limits::CommandListsPerPool && "Command-pool command-list capacity exceeded");
        auto* commandList = TL::constructFrom<ICommandList>(TL::Context::getDefaultAllocator());
        commandList->device = self->device;
        commandList->pool = self;
        commandList->type = self->type;
        D3D_CHECK(self->device->m_device->CreateCommandAllocator(self->type, IID_PPV_ARGS(&commandList->allocator)));
        // Created closed; Begin resets it onto the allocator.
        D3D_CHECK(self->device->m_device->CreateCommandList1(0, self->type, D3D12_COMMAND_LIST_FLAG_NONE, IID_PPV_ARGS(&commandList->commandList)));
        self->commandLists.push_back(commandList);
        self->used++;
        return commandList;
    }

    ////////////////////////////////////////////////////////////////////////////////////////////////////////////
    // Command list
    ////////////////////////////////////////////////////////////////////////////////////////////////////////////

    inline static D3D12_BARRIER_SYNC _convertSync(TL::Flags<PipelineStage> stages, D3D12_COMMAND_LIST_TYPE type)
    {
        D3D12_BARRIER_SYNC sync = D3D12_BARRIER_SYNC_NONE;
        if (stages & (PipelineStage::TopOfPipe | PipelineStage::BottomOfPipe | PipelineStage::AllCommands)) sync |= D3D12_BARRIER_SYNC_ALL;
        if (stages & PipelineStage::AllGraphics) sync |= D3D12_BARRIER_SYNC_DRAW;
        if (stages & PipelineStage::DrawIndirect) sync |= D3D12_BARRIER_SYNC_EXECUTE_INDIRECT;
        if (stages & (PipelineStage::VertexInput | PipelineStage::IndexInput)) sync |= D3D12_BARRIER_SYNC_INDEX_INPUT;
        if (stages & (PipelineStage::VertexInput | PipelineStage::VertexAttributeInput | PipelineStage::VertexShader | PipelineStage::TessellationControlShader |
                      PipelineStage::TessellationEvaluationShader | PipelineStage::PreRasterizationShaders | PipelineStage::TaskShader | PipelineStage::MeshShader))
            sync |= D3D12_BARRIER_SYNC_VERTEX_SHADING;
        if (stages & PipelineStage::PixelShader) sync |= D3D12_BARRIER_SYNC_PIXEL_SHADING;
        if (stages & (PipelineStage::EarlyFragmentTests | PipelineStage::LateFragmentTests)) sync |= D3D12_BARRIER_SYNC_DEPTH_STENCIL;
        if (stages & PipelineStage::ColorAttachmentOutput) sync |= D3D12_BARRIER_SYNC_RENDER_TARGET;
        if (stages & PipelineStage::ComputeShader) sync |= D3D12_BARRIER_SYNC_COMPUTE_SHADING;
        if (stages & (PipelineStage::Transfer | PipelineStage::Copy | PipelineStage::Blit | PipelineStage::Clear)) sync |= D3D12_BARRIER_SYNC_COPY;
        if (stages & PipelineStage::Resolve) sync |= D3D12_BARRIER_SYNC_RESOLVE;
        if (stages & PipelineStage::ConditionalRendering) sync |= D3D12_BARRIER_SYNC_PREDICATION;
        if (stages & PipelineStage::AccelerationStructureBuild) sync |= D3D12_BARRIER_SYNC_BUILD_RAYTRACING_ACCELERATION_STRUCTURE;
        if (stages & PipelineStage::AccelerationStructureCopy) sync |= D3D12_BARRIER_SYNC_COPY_RAYTRACING_ACCELERATION_STRUCTURE;
        if (stages & PipelineStage::RayTracingShader) sync |= D3D12_BARRIER_SYNC_RAYTRACING;

        // Copy and compute queues only take their own scopes; widen anything else to ALL.
        D3D12_BARRIER_SYNC allowed = ~D3D12_BARRIER_SYNC_NONE;
        if (type == D3D12_COMMAND_LIST_TYPE_COPY)
            allowed = D3D12_BARRIER_SYNC_ALL | D3D12_BARRIER_SYNC_COPY;
        else if (type == D3D12_COMMAND_LIST_TYPE_COMPUTE)
            allowed = D3D12_BARRIER_SYNC_ALL | D3D12_BARRIER_SYNC_ALL_SHADING | D3D12_BARRIER_SYNC_COMPUTE_SHADING | D3D12_BARRIER_SYNC_COPY | D3D12_BARRIER_SYNC_EXECUTE_INDIRECT |
                      D3D12_BARRIER_SYNC_RAYTRACING | D3D12_BARRIER_SYNC_BUILD_RAYTRACING_ACCELERATION_STRUCTURE | D3D12_BARRIER_SYNC_COPY_RAYTRACING_ACCELERATION_STRUCTURE;
        if (sync & ~allowed)
            sync = D3D12_BARRIER_SYNC_ALL;
        return (sync & D3D12_BARRIER_SYNC_ALL) ? D3D12_BARRIER_SYNC_ALL : sync;
    }

    inline static D3D12_BARRIER_ACCESS _convertImageAccess(ImageUsage usage, TL::Flags<Access> access)
    {
        if (access == Access::None)
            return D3D12_BARRIER_ACCESS_NO_ACCESS;
        switch (usage)
        {
        case ImageUsage::None:            return D3D12_BARRIER_ACCESS_NO_ACCESS;
        case ImageUsage::ShaderResource:  return (access & Access::Write) ? D3D12_BARRIER_ACCESS_UNORDERED_ACCESS : D3D12_BARRIER_ACCESS_SHADER_RESOURCE;
        case ImageUsage::StorageResource: return D3D12_BARRIER_ACCESS_UNORDERED_ACCESS;
        case ImageUsage::Color:           return D3D12_BARRIER_ACCESS_RENDER_TARGET;
        case ImageUsage::Depth:
        case ImageUsage::Stencil:
        case ImageUsage::DepthStencil:    return (access & Access::Write) ? D3D12_BARRIER_ACCESS_DEPTH_STENCIL_WRITE : D3D12_BARRIER_ACCESS_DEPTH_STENCIL_READ;
        case ImageUsage::CopySrc:         return D3D12_BARRIER_ACCESS_COPY_SOURCE;
        case ImageUsage::CopyDst:         return D3D12_BARRIER_ACCESS_COPY_DEST;
        default:                          return D3D12_BARRIER_ACCESS_COMMON;
        }
    }

    inline static D3D12_BARRIER_LAYOUT _convertImageLayout(ImageUsage usage, TL::Flags<Access> access)
    {
        switch (usage)
        {
        case ImageUsage::None:            return D3D12_BARRIER_LAYOUT_UNDEFINED;
        case ImageUsage::ShaderResource:  return (access & Access::Write) ? D3D12_BARRIER_LAYOUT_UNORDERED_ACCESS : D3D12_BARRIER_LAYOUT_SHADER_RESOURCE;
        case ImageUsage::StorageResource: return D3D12_BARRIER_LAYOUT_UNORDERED_ACCESS;
        case ImageUsage::Color:           return D3D12_BARRIER_LAYOUT_RENDER_TARGET;
        case ImageUsage::Depth:
        case ImageUsage::Stencil:
        case ImageUsage::DepthStencil:    return (access & Access::Write) ? D3D12_BARRIER_LAYOUT_DEPTH_STENCIL_WRITE : D3D12_BARRIER_LAYOUT_DEPTH_STENCIL_READ;
        case ImageUsage::CopySrc:         return D3D12_BARRIER_LAYOUT_COPY_SOURCE;
        case ImageUsage::CopyDst:         return D3D12_BARRIER_LAYOUT_COPY_DEST;
        case ImageUsage::Present:         return D3D12_BARRIER_LAYOUT_PRESENT;
        default:                          return D3D12_BARRIER_LAYOUT_COMMON;
        }
    }

    inline static D3D12_BARRIER_ACCESS _convertBufferAccess(BufferUsage usage, TL::Flags<Access> access)
    {
        if (access == Access::None)
            return D3D12_BARRIER_ACCESS_NO_ACCESS;
        switch (usage)
        {
        case BufferUsage::Vertex:                            return D3D12_BARRIER_ACCESS_VERTEX_BUFFER;
        case BufferUsage::Index:                             return D3D12_BARRIER_ACCESS_INDEX_BUFFER;
        case BufferUsage::VertexIndex:                       return D3D12_BARRIER_ACCESS_VERTEX_BUFFER | D3D12_BARRIER_ACCESS_INDEX_BUFFER;
        case BufferUsage::Uniform:                           return D3D12_BARRIER_ACCESS_CONSTANT_BUFFER;
        case BufferUsage::Storage:                           return (access & Access::Write) ? D3D12_BARRIER_ACCESS_UNORDERED_ACCESS : D3D12_BARRIER_ACCESS_SHADER_RESOURCE;
        case BufferUsage::CopySrc:                           return D3D12_BARRIER_ACCESS_COPY_SOURCE;
        case BufferUsage::CopyDst:                           return D3D12_BARRIER_ACCESS_COPY_DEST;
        case BufferUsage::Indirect:                          return D3D12_BARRIER_ACCESS_INDIRECT_ARGUMENT;
        case BufferUsage::AccelerationStructureInput:        return D3D12_BARRIER_ACCESS_SHADER_RESOURCE;
        case BufferUsage::AccelerationStructureBuildScratch: return D3D12_BARRIER_ACCESS_UNORDERED_ACCESS;
        case BufferUsage::RayTracingShaderBindingTable:      return D3D12_BARRIER_ACCESS_SHADER_RESOURCE;
        default:                                             return D3D12_BARRIER_ACCESS_COMMON;
        }
    }

    // NONE sync and NO_ACCESS only come as a pair.
    inline static void _pairNoAccess(D3D12_BARRIER_SYNC& sync, D3D12_BARRIER_ACCESS& access)
    {
        if (sync == D3D12_BARRIER_SYNC_NONE || access == D3D12_BARRIER_ACCESS_NO_ACCESS)
        {
            sync = D3D12_BARRIER_SYNC_NONE;
            access = D3D12_BARRIER_ACCESS_NO_ACCESS;
        }
    }

    // Copy queues only access textures in the COMMON layout, which also allows shader-resource reads elsewhere:
    // images streamed through the transfer queue end up sampled from COMMON.
    inline static void _restrictToCopyQueue(D3D12_BARRIER_ACCESS& access, D3D12_BARRIER_LAYOUT* layout)
    {
        if (access != D3D12_BARRIER_ACCESS_NO_ACCESS && access != D3D12_BARRIER_ACCESS_COPY_SOURCE && access != D3D12_BARRIER_ACCESS_COPY_DEST)
            access = D3D12_BARRIER_ACCESS_COMMON;
        if (layout && *layout != D3D12_BARRIER_LAYOUT_UNDEFINED)
            *layout = D3D12_BARRIER_LAYOUT_COMMON;
    }

    // ExecuteIndirect needs a signature per argument layout and stride; they are created on first use and shared.
    inline static ID3D12CommandSignature* _getCommandSignature(IDevice* device, D3D12_INDIRECT_ARGUMENT_TYPE type, uint32_t stride)
    {
        uint32_t argumentSize = 0;
        switch (type)
        {
        case D3D12_INDIRECT_ARGUMENT_TYPE_DRAW:          argumentSize = sizeof(D3D12_DRAW_ARGUMENTS); break;
        case D3D12_INDIRECT_ARGUMENT_TYPE_DRAW_INDEXED:  argumentSize = sizeof(D3D12_DRAW_INDEXED_ARGUMENTS); break;
        case D3D12_INDIRECT_ARGUMENT_TYPE_DISPATCH:      argumentSize = sizeof(D3D12_DISPATCH_ARGUMENTS); break;
        case D3D12_INDIRECT_ARGUMENT_TYPE_DISPATCH_MESH: argumentSize = sizeof(D3D12_DISPATCH_MESH_ARGUMENTS); break;
        case D3D12_INDIRECT_ARGUMENT_TYPE_DISPATCH_RAYS: argumentSize = sizeof(D3D12_DISPATCH_RAYS_DESC); break;
        default:                                         TL_UNREACHABLE(); break;
        }
        stride = std::max(stride, argumentSize);

        std::lock_guard lock(device->m_commandSignatureMutex);
        for (const CommandSignature& commandSignature : device->m_commandSignatures)
        {
            if (commandSignature.type == type && commandSignature.stride == stride)
                return commandSignature.signature;
        }
        TL_ASSERT(device->m_commandSignatures.size() < Limits::CommandSignatures && "Too many indirect argument strides");
        D3D12_INDIRECT_ARGUMENT_DESC argument{.Type = type};
        D3D12_COMMAND_SIGNATURE_DESC signatureDesc{.ByteStride = stride, .NumArgumentDescs = 1, .pArgumentDescs = &argument, .NodeMask = 0};
        ID3D12CommandSignature* signature = nullptr;
        D3D_CHECK(device->m_device->CreateCommandSignature(&signatureDesc, nullptr, IID_PPV_ARGS(&signature)));
        device->m_commandSignatures.push_back({.type = type, .stride = stride, .signature = signature});
        return signature;
    }

    // Graphics state belongs to a render pass; compute and ray tracing state to a compute pass.
    inline static bool _matchesPass(const ICommandList* self, BindPoint bindPoint)
    {
        return self->pass == (bindPoint == BindPoint::Graphics ? PassType::Render : PassType::Compute);
    }

    // The layout bound in the pass being recorded; null outside passes.
    inline static IPipelineLayout* _getPassLayout(const ICommandList* self)
    {
        switch (self->pass)
        {
        case PassType::Render:   return self->render.layout;
        case PassType::Compute:  return self->compute.layout;
        case PassType::Transfer: return nullptr;
        }
        return nullptr;
    }

    // Setting a root signature drops every root argument, so it is only set when it changes.
    inline static void _bindRootSignature(ICommandList* self, IPipelineLayout* layout)
    {
        IPipelineLayout*& bound = self->pass == PassType::Render ? self->render.layout : self->compute.layout;
        if (bound == layout)
            return;
        bound = layout;
        if (self->pass == PassType::Render)
            self->commandList->SetGraphicsRootSignature(layout->rootSignature);
        else
            self->commandList->SetComputeRootSignature(layout->rootSignature);
    }

    // Binds descriptor tables at resourceBase/samplerBase and the set's dynamic buffers as root descriptors.
    inline static void _setBindGroup(ICommandList* self, uint32_t setIndex, uint32_t resourceBase, uint32_t samplerBase, const D3D12_GPU_VIRTUAL_ADDRESS* dynamicAddresses, TL::Span<const uint32_t> dynamicOffsets)
    {
        const RootSetLayout& set = _getPassLayout(self)->sets[setIndex];
        ID3D12GraphicsCommandList7* commandList = self->commandList;
        const bool graphics = self->pass == PassType::Render;
        if (set.resourceTable != NoRootParameter)
        {
            const D3D12_GPU_DESCRIPTOR_HANDLE table = _getGpuDescriptor(self->device, DescriptorHeapType::Resource, resourceBase);
            graphics ? commandList->SetGraphicsRootDescriptorTable(set.resourceTable, table) : commandList->SetComputeRootDescriptorTable(set.resourceTable, table);
        }
        if (set.samplerTable != NoRootParameter)
        {
            const D3D12_GPU_DESCRIPTOR_HANDLE table = _getGpuDescriptor(self->device, DescriptorHeapType::Sampler, samplerBase);
            graphics ? commandList->SetGraphicsRootDescriptorTable(set.samplerTable, table) : commandList->SetComputeRootDescriptorTable(set.samplerTable, table);
        }

        // Dynamic offsets come in binding order, which is also the root-descriptor order.
        uint32_t dynamicIndex = 0;
        for (const BindingRange& binding : set.layout->bindings)
        {
            if (!binding.dynamic)
                continue;
            const D3D12_GPU_VIRTUAL_ADDRESS address = dynamicAddresses[binding.offset] + (dynamicIndex < dynamicOffsets.size() ? dynamicOffsets[dynamicIndex] : 0);
            const UINT parameter = set.firstDynamic + binding.offset;
            dynamicIndex++;
            switch (binding.rangeType)
            {
            case D3D12_DESCRIPTOR_RANGE_TYPE_CBV: graphics ? commandList->SetGraphicsRootConstantBufferView(parameter, address) : commandList->SetComputeRootConstantBufferView(parameter, address); break;
            case D3D12_DESCRIPTOR_RANGE_TYPE_SRV: graphics ? commandList->SetGraphicsRootShaderResourceView(parameter, address) : commandList->SetComputeRootShaderResourceView(parameter, address); break;
            default:                              graphics ? commandList->SetGraphicsRootUnorderedAccessView(parameter, address) : commandList->SetComputeRootUnorderedAccessView(parameter, address); break;
            }
        }
    }

    inline static void cmdBegin(ICommandList* self)
    {
        D3D_CHECK(self->commandList->Reset(self->allocator, nullptr));
        self->pass = PassType::Transfer;
        self->render = {};
        if (self->type != D3D12_COMMAND_LIST_TYPE_COPY)
        {
            ID3D12DescriptorHeap* heaps[] = {
                self->device->m_heaps[(uint32_t)DescriptorHeapType::Resource].heap,
                self->device->m_heaps[(uint32_t)DescriptorHeapType::Sampler].heap,
            };
            self->commandList->SetDescriptorHeaps((UINT)std::size(heaps), heaps);
        }
    }

    inline static void cmdEnd(ICommandList* self)
    {
        TL_ASSERT(self->pass == PassType::Transfer && "End with a render or compute pass still open");
        D3D_CHECK(self->commandList->Close());
    }

    inline static void cmdPushDebugMarker(ICommandList* self, const char* name, uint32_t bgra)
    {
        // PIX/RenderDoc read metadata 1 as an ANSI string.
        self->commandList->BeginEvent(1, name, UINT(std::strlen(name) + 1));
    }

    inline static void cmdPopDebugMarker(ICommandList* self)
    {
        self->commandList->EndEvent();
    }

    inline static void cmdInsertDebugMarker(ICommandList* self, const char* name, uint32_t bgra)
    {
        self->commandList->SetMarker(1, name, UINT(std::strlen(name) + 1));
    }

    inline static void cmdAddPipelineBarrier(ICommandList* self, TL::Span<const BarrierInfo> barriers, TL::Span<const ImageBarrierInfo> imageBarriers, TL::Span<const BufferBarrierInfo> bufferBarriers)
    {
        TL_ASSERT(self->pass != PassType::Render && "D3D12 has no barriers inside a render pass");
        TL_ASSERT(barriers.size() <= Limits::BarrierBatch && "Too many memory barriers in one command");
        TL_ASSERT(imageBarriers.size() <= Limits::BarrierBatch && "Too many image barriers in one command");
        TL_ASSERT(bufferBarriers.size() <= Limits::BarrierBatch && "Too many buffer barriers in one command");
        const bool copyQueue = self->type == D3D12_COMMAND_LIST_TYPE_COPY;

        TL::InlineVector<D3D12_GLOBAL_BARRIER, Limits::BarrierBatch> globalBarriers;
        for (const BarrierInfo& barrier : barriers)
        {
            // No resource usage is known here, so any access the stages may perform is covered.
            D3D12_GLOBAL_BARRIER globalBarrier{
                .SyncBefore = _convertSync(barrier.srcState.stage, self->type),
                .SyncAfter = _convertSync(barrier.dstState.stage, self->type),
                .AccessBefore = barrier.srcState.access == Access::None ? D3D12_BARRIER_ACCESS_NO_ACCESS : D3D12_BARRIER_ACCESS_COMMON,
                .AccessAfter = barrier.dstState.access == Access::None ? D3D12_BARRIER_ACCESS_NO_ACCESS : D3D12_BARRIER_ACCESS_COMMON,
            };
            _pairNoAccess(globalBarrier.SyncBefore, globalBarrier.AccessBefore);
            _pairNoAccess(globalBarrier.SyncAfter, globalBarrier.AccessAfter);
            globalBarriers.push_back(globalBarrier);
        }

        TL::InlineVector<D3D12_TEXTURE_BARRIER, Limits::BarrierBatch> textureBarriers;
        for (const ImageBarrierInfo& imageBarrier : imageBarriers)
        {
            auto* image = (IImage*)imageBarrier.image;

            // A default subresource means "the whole image".
            ImageSubresourceRange subresource = imageBarrier.subresource;
            if (subresource == ImageSubresourceRange{})
                subresource = image->subresources;
            if (subresource.mipLevelCount == AllMipLevels)
                subresource.mipLevelCount = image->subresources.mipLevelCount - subresource.mipBase;
            if (subresource.arrayCount == AllLayers)
                subresource.arrayCount = image->subresources.arrayCount - subresource.arrayBase;
            subresource.imageAspects &= image->subresources.imageAspects;
            // Depth is plane 0 and stencil plane 1 of a depth-stencil format; color formats have one plane.
            const bool stencilOnly = (subresource.imageAspects & ImageAspect::DepthStencil) == ImageAspect::Stencil;
            const bool bothPlanes = (subresource.imageAspects & ImageAspect::DepthStencil) == ImageAspect::DepthStencil;

            D3D12_TEXTURE_BARRIER textureBarrier{
                .SyncBefore = _convertSync(imageBarrier.srcState.stage, self->type),
                .SyncAfter = _convertSync(imageBarrier.dstState.stage, self->type),
                .AccessBefore = _convertImageAccess(imageBarrier.srcState.usage, imageBarrier.srcState.access),
                .AccessAfter = _convertImageAccess(imageBarrier.dstState.usage, imageBarrier.dstState.access),
                .LayoutBefore = _convertImageLayout(imageBarrier.srcState.usage, imageBarrier.srcState.access),
                .LayoutAfter = _convertImageLayout(imageBarrier.dstState.usage, imageBarrier.dstState.access),
                .pResource = image->resource,
                .Subresources = {
                    .IndexOrFirstMipLevel = subresource.mipBase,
                    .NumMipLevels = subresource.mipLevelCount,
                    .FirstArraySlice = subresource.arrayBase,
                    .NumArraySlices = subresource.arrayCount,
                    .FirstPlane = stencilOnly ? 1u : 0u,
                    .NumPlanes = bothPlanes ? 2u : 1u,
                },
                .Flags = D3D12_TEXTURE_BARRIER_FLAG_NONE,
            };
            if (copyQueue)
            {
                _restrictToCopyQueue(textureBarrier.AccessBefore, &textureBarrier.LayoutBefore);
                _restrictToCopyQueue(textureBarrier.AccessAfter, &textureBarrier.LayoutAfter);
            }
            // Nothing before an UNDEFINED layout is preserved, so there is nothing to wait for.
            if (textureBarrier.LayoutBefore == D3D12_BARRIER_LAYOUT_UNDEFINED)
                textureBarrier.AccessBefore = D3D12_BARRIER_ACCESS_NO_ACCESS;
            _pairNoAccess(textureBarrier.SyncBefore, textureBarrier.AccessBefore);
            _pairNoAccess(textureBarrier.SyncAfter, textureBarrier.AccessAfter);
            textureBarriers.push_back(textureBarrier);
        }

        TL::InlineVector<D3D12_BUFFER_BARRIER, Limits::BarrierBatch> bufferBarriersD3D;
        for (const BufferBarrierInfo& bufferBarrier : bufferBarriers)
        {
            // Buffer barriers always cover the whole buffer.
            D3D12_BUFFER_BARRIER barrier{
                .SyncBefore = _convertSync(bufferBarrier.srcState.stage, self->type),
                .SyncAfter = _convertSync(bufferBarrier.dstState.stage, self->type),
                .AccessBefore = _convertBufferAccess(bufferBarrier.srcState.usage, bufferBarrier.srcState.access),
                .AccessAfter = _convertBufferAccess(bufferBarrier.dstState.usage, bufferBarrier.dstState.access),
                .pResource = ((IBuffer*)bufferBarrier.buffer)->resource,
                .Offset = 0,
                .Size = UINT64_MAX,
            };
            if (copyQueue)
            {
                _restrictToCopyQueue(barrier.AccessBefore, nullptr);
                _restrictToCopyQueue(barrier.AccessAfter, nullptr);
            }
            _pairNoAccess(barrier.SyncBefore, barrier.AccessBefore);
            _pairNoAccess(barrier.SyncAfter, barrier.AccessAfter);
            bufferBarriersD3D.push_back(barrier);
        }

        D3D12_BARRIER_GROUP groups[3];
        UINT groupCount = 0;
        if (!globalBarriers.empty())
        {
            groups[groupCount].Type = D3D12_BARRIER_TYPE_GLOBAL;
            groups[groupCount].NumBarriers = (UINT32)globalBarriers.size();
            groups[groupCount++].pGlobalBarriers = globalBarriers.data();
        }
        if (!textureBarriers.empty())
        {
            groups[groupCount].Type = D3D12_BARRIER_TYPE_TEXTURE;
            groups[groupCount].NumBarriers = (UINT32)textureBarriers.size();
            groups[groupCount++].pTextureBarriers = textureBarriers.data();
        }
        if (!bufferBarriersD3D.empty())
        {
            groups[groupCount].Type = D3D12_BARRIER_TYPE_BUFFER;
            groups[groupCount].NumBarriers = (UINT32)bufferBarriersD3D.size();
            groups[groupCount++].pBufferBarriers = bufferBarriersD3D.data();
        }
        if (groupCount != 0)
            self->commandList->Barrier(groupCount, groups);
    }

    inline static D3D12_RENDER_PASS_BEGINNING_ACCESS_TYPE _convertLoadOp(LoadOperation op)
    {
        switch (op)
        {
        case LoadOperation::DontCare: return D3D12_RENDER_PASS_BEGINNING_ACCESS_TYPE_DISCARD;
        case LoadOperation::Load:     return D3D12_RENDER_PASS_BEGINNING_ACCESS_TYPE_PRESERVE;
        case LoadOperation::Discard:  return D3D12_RENDER_PASS_BEGINNING_ACCESS_TYPE_CLEAR; // RHI's Discard clears
        }
        return D3D12_RENDER_PASS_BEGINNING_ACCESS_TYPE_DISCARD;
    }

    inline static D3D12_RENDER_PASS_ENDING_ACCESS_TYPE _convertStoreOp(StoreOperation op)
    {
        return op == StoreOperation::Store ? D3D12_RENDER_PASS_ENDING_ACCESS_TYPE_PRESERVE : D3D12_RENDER_PASS_ENDING_ACCESS_TYPE_DISCARD;
    }

    inline static void cmdBeginRenderPass(ICommandList* self, const RenderPassBeginInfo& beginInfo)
    {
        TL_ASSERT(self->pass == PassType::Transfer && "BeginRenderPass inside another pass");
        TL_ASSERT(self->type == D3D12_COMMAND_LIST_TYPE_DIRECT && "BeginRenderPass on a compute or copy command list");
        TL_ASSERT(beginInfo.colorAttachments.size() <= Limits::ColorAttachments && "Too many color attachments");
        D3D12_RENDER_PASS_RENDER_TARGET_DESC renderTargets[Limits::ColorAttachments] = {};
        D3D12_RENDER_PASS_ENDING_ACCESS_RESOLVE_SUBRESOURCE_PARAMETERS resolveSubresources[Limits::ColorAttachments] = {};
        const auto [offsetX, offsetY] = beginInfo.offset;
        const auto [width, height] = beginInfo.size;

        for (size_t index = 0; index < beginInfo.colorAttachments.size(); ++index)
        {
            const ColorAttachment& attachment = beginInfo.colorAttachments[index];
            auto* view = (IImageView*)attachment.view;
            D3D12_RENDER_PASS_RENDER_TARGET_DESC& renderTarget = renderTargets[index];
            renderTarget.cpuDescriptor = view->attachment;

            renderTarget.BeginningAccess.Type = _convertLoadOp(attachment.loadOp);
            if (renderTarget.BeginningAccess.Type == D3D12_RENDER_PASS_BEGINNING_ACCESS_TYPE_CLEAR)
            {
                const FormatInfo& formatInfo = getFormatInfo(view->format);
                D3D12_CLEAR_VALUE& clearValue = renderTarget.BeginningAccess.Clear.ClearValue;
                clearValue.Format = _convertFormat(view->format);
                for (int channel = 0; channel < 4; ++channel)
                {
                    if (formatInfo.type == FormatType::Integer)
                        clearValue.Color[channel] = formatInfo.isSigned ? float((&attachment.clearValue.i32.r)[channel]) : float((&attachment.clearValue.u32.r)[channel]);
                    else
                        clearValue.Color[channel] = (&attachment.clearValue.f32.r)[channel];
                }
            }

            if (attachment.resolveMode != ResolveMode::None && attachment.resolveView)
            {
                // The resolve destination must be in the RESOLVE_DEST layout.
                auto* resolveView = (IImageView*)attachment.resolveView;
                resolveSubresources[index] = {
                    .SrcSubresource = _getSubresourceIndex(view->image, view->subresource.mipBase, view->subresource.arrayBase, 0),
                    .DstSubresource = _getSubresourceIndex(resolveView->image, resolveView->subresource.mipBase, resolveView->subresource.arrayBase, 0),
                    .DstX = UINT(offsetX),
                    .DstY = UINT(offsetY),
                    .SrcRect = {offsetX, offsetY, LONG(offsetX + width), LONG(offsetY + height)},
                };
                D3D12_RESOLVE_MODE resolveMode = D3D12_RESOLVE_MODE_AVERAGE;
                if (attachment.resolveMode == ResolveMode::Min) resolveMode = D3D12_RESOLVE_MODE_MIN;
                if (attachment.resolveMode == ResolveMode::Max) resolveMode = D3D12_RESOLVE_MODE_MAX;
                renderTarget.EndingAccess.Type = D3D12_RENDER_PASS_ENDING_ACCESS_TYPE_RESOLVE;
                renderTarget.EndingAccess.Resolve = {
                    .pSrcResource = view->image->resource,
                    .pDstResource = resolveView->image->resource,
                    .SubresourceCount = 1,
                    .pSubresourceParameters = &resolveSubresources[index],
                    .Format = _convertFormat(resolveView->format),
                    .ResolveMode = resolveMode,
                    .PreserveResolveSource = attachment.storeOp == StoreOperation::Store,
                };
            }
            else
            {
                renderTarget.EndingAccess.Type = _convertStoreOp(attachment.storeOp);
            }
        }

        // The view's aspects decide what gets attached, so a depth-only view of a depth-stencil image attaches only depth.
        D3D12_RENDER_PASS_DEPTH_STENCIL_DESC depthStencil = {};
        const DepthStencilAttachment& depthAttachment = beginInfo.depthStencilAttachment;
        auto* depthView = (IImageView*)depthAttachment.view;
        if (depthView)
        {
            D3D12_CLEAR_VALUE clearValue = {};
            clearValue.Format = _convertFormat(depthView->image->format);
            clearValue.DepthStencil = {.Depth = depthAttachment.clearValue.depthValue, .Stencil = depthAttachment.clearValue.stencilValue};

            depthStencil.cpuDescriptor = depthView->attachment;
            depthStencil.DepthBeginningAccess.Type = D3D12_RENDER_PASS_BEGINNING_ACCESS_TYPE_NO_ACCESS;
            depthStencil.DepthEndingAccess.Type = D3D12_RENDER_PASS_ENDING_ACCESS_TYPE_NO_ACCESS;
            depthStencil.StencilBeginningAccess.Type = D3D12_RENDER_PASS_BEGINNING_ACCESS_TYPE_NO_ACCESS;
            depthStencil.StencilEndingAccess.Type = D3D12_RENDER_PASS_ENDING_ACCESS_TYPE_NO_ACCESS;
            if (depthView->subresource.imageAspects & ImageAspect::Depth)
            {
                depthStencil.DepthBeginningAccess.Type = _convertLoadOp(depthAttachment.depthLoadOp);
                depthStencil.DepthBeginningAccess.Clear.ClearValue = clearValue;
                depthStencil.DepthEndingAccess.Type = _convertStoreOp(depthAttachment.depthStoreOp);
            }
            if (depthView->subresource.imageAspects & ImageAspect::Stencil)
            {
                depthStencil.StencilBeginningAccess.Type = _convertLoadOp(depthAttachment.stencilLoadOp);
                depthStencil.StencilBeginningAccess.Clear.ClearValue = clearValue;
                depthStencil.StencilEndingAccess.Type = _convertStoreOp(depthAttachment.stencilStoreOp);
            }
        }

        self->commandList->BeginRenderPass((UINT)beginInfo.colorAttachments.size(), renderTargets, depthView ? &depthStencil : nullptr, D3D12_RENDER_PASS_FLAG_NONE);
        self->pass = PassType::Render;
        self->render = {};
    }

    inline static void cmdEndRenderPass(ICommandList* self)
    {
        TL_ASSERT(self->pass == PassType::Render && "EndRenderPass without a render pass");
        self->commandList->EndRenderPass();
        self->pass = PassType::Transfer;
    }

    // D3D12 has no compute passes; the pass only scopes the compute root state.
    inline static void cmdBeginComputePass(ICommandList* self, const ComputePassBeginInfo& beginInfo)
    {
        TL_ASSERT(self->pass == PassType::Transfer && "BeginComputePass inside another pass");
        TL_ASSERT(self->type != D3D12_COMMAND_LIST_TYPE_COPY && "BeginComputePass on a copy command list");
        self->pass = PassType::Compute;
        self->compute = {};
    }

    inline static void cmdEndComputePass(ICommandList* self)
    {
        TL_ASSERT(self->pass == PassType::Compute && "EndComputePass without a compute pass");
        self->pass = PassType::Transfer;
    }

    // Vulkan runs the commands when the 32-bit value is non-zero; D3D12 predication skips them when its 64-bit
    // value matches, so the condition buffer must hold 64-bit values. Its barrier state needs ConditionalRendering.
    inline static void cmdBeginConditionalCommands(ICommandList* self, const BufferBindingInfo& conditionBuffer, bool inverted)
    {
        auto* buffer = (IBuffer*)conditionBuffer.buffer;
        self->commandList->SetPredication(buffer->resource, conditionBuffer.offset, inverted ? D3D12_PREDICATION_OP_NOT_EQUAL_ZERO : D3D12_PREDICATION_OP_EQUAL_ZERO);
    }

    inline static void cmdEndConditionalCommands(ICommandList* self)
    {
        self->commandList->SetPredication(nullptr, 0, D3D12_PREDICATION_OP_EQUAL_ZERO);
    }

    inline static void cmdExecute(ICommandList* self, TL::Span<const CommandList*> commandLists)
    {
        // D3D12 bundles can't carry what a Vulkan secondary command buffer can (barriers, render passes).
        TL_UNREACHABLE_MSG("CommandList::Execute is not supported by the D3D12 backend");
    }

    inline static void cmdBindPipelineLayout(ICommandList* self, BindPoint bindPoint, const PipelineLayout* pipelineLayout)
    {
        TL_ASSERT(_matchesPass(self, bindPoint) && "BindPipelineLayout outside a pass of its bind point");
        _bindRootSignature(self, (IPipelineLayout*)pipelineLayout);
    }

    inline static void cmdSetPushConstants(ICommandList* self, BindPoint bindPoint, uint32_t offset, TL::Block content)
    {
        TL_ASSERT(_matchesPass(self, bindPoint) && "SetPushConstants outside a pass of its bind point");
        const IPipelineLayout* layout = _getPassLayout(self);
        TL_ASSERT(layout && layout->pushConstants != NoRootParameter && "SetPushConstants without a pipeline layout that has push constants");
        if (self->pass == PassType::Render)
            self->commandList->SetGraphicsRoot32BitConstants(layout->pushConstants, UINT(content.size / 4), content.ptr, offset / 4);
        else
            self->commandList->SetComputeRoot32BitConstants(layout->pushConstants, UINT(content.size / 4), content.ptr, offset / 4);
    }

    // D3D12 has no push descriptors: the group's tables are written into the pool's transient blocks.
    inline static void cmdPushBindGroup(ICommandList* self, BindPoint bindPoint, uint32_t firstGroup, TL::Span<const BindGroupUpdateInfo> updateInfos)
    {
        TL_ASSERT(_matchesPass(self, bindPoint) && "PushBindGroup outside a pass of its bind point");
        TL_ASSERT(_getPassLayout(self) && "PushBindGroup without a pipeline layout");
        const IBindGroupLayout* layout = _getPassLayout(self)->sets[firstGroup].layout;
        ICommandPool* pool = self->pool;
        if (layout->resourceCount != 0 && pool->transientResources.offset == OffsetAllocator::Allocation::NO_SPACE)
            pool->transientResources = _allocateDescriptors(self->device, DescriptorHeapType::Resource, Limits::TransientResourceDescriptors);
        if (layout->samplerCount != 0 && pool->transientSamplers.offset == OffsetAllocator::Allocation::NO_SPACE)
            pool->transientSamplers = _allocateDescriptors(self->device, DescriptorHeapType::Sampler, Limits::TransientSamplerDescriptors);
        TL_ASSERT(pool->transientResourceUsed + layout->resourceCount <= Limits::TransientResourceDescriptors && "Command pool ran out of pushed resource descriptors");
        TL_ASSERT(pool->transientSamplerUsed + layout->samplerCount <= Limits::TransientSamplerDescriptors && "Command pool ran out of pushed sampler descriptors");

        const uint32_t resourceBase = pool->transientResources.offset + pool->transientResourceUsed;
        const uint32_t samplerBase = pool->transientSamplers.offset + pool->transientSamplerUsed;
        pool->transientResourceUsed += layout->resourceCount;
        pool->transientSamplerUsed += layout->samplerCount;
        D3D12_GPU_VIRTUAL_ADDRESS dynamicAddresses[Limits::DynamicBuffersPerGroup] = {};
        for (const BindGroupUpdateInfo& updateInfo : updateInfos)
            _writeDescriptors(self->device, layout, resourceBase, samplerBase, dynamicAddresses, updateInfo);
        _setBindGroup(self, firstGroup, resourceBase, samplerBase, dynamicAddresses, {});
    }

    inline static void cmdSetBindGroups(ICommandList* self, BindPoint bindPoint, TL::Span<const BindGroupBindingInfo> bindGroups)
    {
        TL_ASSERT(_matchesPass(self, bindPoint) && "SetBindGroups outside a pass of its bind point");
        TL_ASSERT(_getPassLayout(self) && "SetBindGroups without a pipeline layout");
        TL_ASSERT(bindGroups.size() <= Limits::BindGroupsPerPipeline && "Too many bind groups in one bind");
        for (uint32_t setIndex = 0; setIndex < bindGroups.size(); ++setIndex)
        {
            auto* bindGroup = (IBindGroup*)bindGroups[setIndex].bindGroup;
            if (bindGroup)
                _setBindGroup(self, setIndex, bindGroup->resources.offset, bindGroup->samplers.offset, bindGroup->dynamicAddresses, bindGroups[setIndex].dynamicOffsets);
        }
    }

    inline static void cmdBindGraphicsPipeline(ICommandList* self, const GraphicsPipeline* pipelineState)
    {
        TL_ASSERT(self->pass == PassType::Render && "BindGraphicsPipeline outside a render pass");
        auto* pipeline = (const IGraphicsPipeline*)pipelineState;
        self->render.pipeline = pipeline;
        if (!pipeline)
            return;
        self->commandList->SetPipelineState(pipeline->pipelineState);
        _bindRootSignature(self, pipeline->layout);
        self->commandList->IASetPrimitiveTopology((D3D_PRIMITIVE_TOPOLOGY)pipeline->topology);
        self->commandList->OMSetBlendFactor(pipeline->blendConstants);
        // Vertex buffer views carry the stride, which belongs to the pipeline.
        RenderPassState& render = self->render;
        if (render.vertexBufferCount != 0)
        {
            for (uint32_t index = 0; index < render.vertexBufferCount; ++index)
                render.vertexBuffers[index].StrideInBytes = pipeline->vertexStrides[index];
            self->commandList->IASetVertexBuffers(0, render.vertexBufferCount, render.vertexBuffers);
        }
    }

    inline static void cmdBindComputePipeline(ICommandList* self, const ComputePipeline* pipelineState)
    {
        TL_ASSERT(self->pass == PassType::Compute && "BindComputePipeline outside a compute pass");
        auto* pipeline = (const IComputePipeline*)pipelineState;
        if (!pipeline)
            return;
        self->commandList->SetPipelineState(pipeline->pipelineState);
        _bindRootSignature(self, pipeline->layout);
    }

    inline static void cmdBindRayTracingPipeline(ICommandList* self, const RayTracingPipeline* pipelineState)
    {
        TL_ASSERT(self->pass == PassType::Compute && "BindRayTracingPipeline outside a compute pass");
        auto* pipeline = (const IRayTracingPipeline*)pipelineState;
        if (!pipeline)
            return;
        self->commandList->SetPipelineState1(pipeline->stateObject);
        _bindRootSignature(self, pipeline->layout);
    }

    inline static void cmdSetViewport(ICommandList* self, float offsetX, float offsetY, float width, float height, float minDepth, float maxDepth)
    {
        TL_ASSERT(self->pass == PassType::Render && "SetViewport outside a render pass");
        // RHI follows the D3D viewport convention, so unlike Vulkan there is no flip.
        D3D12_VIEWPORT viewport{
            .TopLeftX = offsetX,
            .TopLeftY = offsetY,
            .Width = width,
            .Height = height,
            .MinDepth = minDepth,
            .MaxDepth = maxDepth,
        };
        self->commandList->RSSetViewports(1, &viewport);
    }

    inline static void cmdSetScissor(ICommandList* self, int32_t offsetX, int32_t offsetY, uint32_t width, uint32_t height)
    {
        TL_ASSERT(self->pass == PassType::Render && "SetScissor outside a render pass");
        D3D12_RECT scissor{
            .left = offsetX,
            .top = offsetY,
            .right = LONG(offsetX + width),
            .bottom = LONG(offsetY + height),
        };
        self->commandList->RSSetScissorRects(1, &scissor);
    }

    inline static void cmdBindVertexBuffers(ICommandList* self, uint32_t firstBinding, TL::Span<const BufferBindingInfo> vertexBuffers)
    {
        TL_ASSERT(self->pass == PassType::Render && "BindVertexBuffers outside a render pass");
        TL_ASSERT(firstBinding + vertexBuffers.size() <= Limits::VertexBuffers && "Vertex buffer count exceeds Limits::VertexBuffers");
        RenderPassState& render = self->render;
        for (uint32_t index = 0; index < vertexBuffers.size(); ++index)
        {
            const BufferBindingInfo& binding = vertexBuffers[index];
            auto* buffer = (IBuffer*)binding.buffer;
            const uint32_t slot = firstBinding + index;
            render.vertexBuffers[slot] = {
                .BufferLocation = buffer->address + binding.offset,
                .SizeInBytes = UINT(binding.range == 0 ? buffer->size - binding.offset : binding.range),
                .StrideInBytes = render.pipeline ? render.pipeline->vertexStrides[slot] : 0u,
            };
        }
        render.vertexBufferCount = std::max(render.vertexBufferCount, firstBinding + (uint32_t)vertexBuffers.size());
        self->commandList->IASetVertexBuffers(firstBinding, (UINT)vertexBuffers.size(), render.vertexBuffers + firstBinding);
    }

    inline static void cmdBindIndexBuffer(ICommandList* self, const BufferBindingInfo& indexBuffer, IndexType indexType)
    {
        TL_ASSERT(self->pass == PassType::Render && "BindIndexBuffer outside a render pass");
        TL_ASSERT(indexType != IndexType::uint8 && "D3D12 has no 8-bit index buffers");
        auto* buffer = (IBuffer*)indexBuffer.buffer;
        D3D12_INDEX_BUFFER_VIEW view{
            .BufferLocation = buffer->address + indexBuffer.offset,
            .SizeInBytes = UINT(indexBuffer.range == 0 ? buffer->size - indexBuffer.offset : indexBuffer.range),
            .Format = indexType == IndexType::uint32 ? DXGI_FORMAT_R32_UINT : DXGI_FORMAT_R16_UINT,
        };
        self->commandList->IASetIndexBuffer(&view);
    }

    // SV_InstanceID does not include firstInstance on D3D12 (unlike Vulkan's gl_InstanceIndex); shaders that need it
    // read SV_StartInstanceLocation (shader model 6.8, which createDevice requires).
    inline static void cmdDraw(ICommandList* self, uint32_t vertexCount, uint32_t instanceCount, uint32_t firstVertex, uint32_t firstInstance)
    {
        TL_ASSERT(self->pass == PassType::Render && self->render.pipeline && "Draw outside a render pass or without a graphics pipeline");
        self->commandList->DrawInstanced(vertexCount, instanceCount, firstVertex, firstInstance);
    }

    inline static void cmdDrawIndexed(ICommandList* self, uint32_t indexCount, uint32_t instanceCount, uint32_t firstIndex, int32_t vertexOffset, uint32_t firstInstance)
    {
        TL_ASSERT(self->pass == PassType::Render && self->render.pipeline && "DrawIndexed outside a render pass or without a graphics pipeline");
        self->commandList->DrawIndexedInstanced(indexCount, instanceCount, firstIndex, vertexOffset, firstInstance);
    }

    inline static void cmdDrawMeshTasks(ICommandList* self, uint32_t x, uint32_t y, uint32_t z)
    {
        TL_ASSERT(self->pass == PassType::Render && self->render.pipeline && "DrawMeshTasks outside a render pass or without a graphics pipeline");
        self->commandList->DispatchMesh(x, y, z);
    }

    // The D3D12 indirect argument layouts match Vulkan's, so argument buffers are shared between backends.
    inline static void _executeIndirect(ICommandList* self, D3D12_INDIRECT_ARGUMENT_TYPE type, const BufferBindingInfo& argumentBuffer, const BufferBindingInfo& countBuffer, uint32_t maxCount, uint32_t stride)
    {
        auto* arguments = (IBuffer*)argumentBuffer.buffer;
        auto* count = (IBuffer*)countBuffer.buffer;
        self->commandList->ExecuteIndirect(_getCommandSignature(self->device, type, stride), maxCount, arguments->resource, argumentBuffer.offset, count ? count->resource : nullptr, count ? countBuffer.offset : 0);
    }

    inline static void cmdDrawIndirect(ICommandList* self, const BufferBindingInfo& argumentBuffer, const BufferBindingInfo& countBuffer, uint32_t maxDrawCount, uint32_t stride)
    {
        TL_ASSERT(self->pass == PassType::Render && self->render.pipeline && "DrawIndirect outside a render pass or without a graphics pipeline");
        _executeIndirect(self, D3D12_INDIRECT_ARGUMENT_TYPE_DRAW, argumentBuffer, countBuffer, maxDrawCount, stride);
    }

    inline static void cmdDrawIndexedIndirect(ICommandList* self, const BufferBindingInfo& argumentBuffer, const BufferBindingInfo& countBuffer, uint32_t maxDrawCount, uint32_t stride)
    {
        TL_ASSERT(self->pass == PassType::Render && self->render.pipeline && "DrawIndexedIndirect outside a render pass or without a graphics pipeline");
        _executeIndirect(self, D3D12_INDIRECT_ARGUMENT_TYPE_DRAW_INDEXED, argumentBuffer, countBuffer, maxDrawCount, stride);
    }

    inline static void cmdDrawMeshTasksIndirect(ICommandList* self, const BufferBindingInfo& argumentBuffer, const BufferBindingInfo& countBuffer, uint32_t drawNum, uint32_t stride)
    {
        TL_ASSERT(self->pass == PassType::Render && self->render.pipeline && "DrawMeshTasksIndirect outside a render pass or without a graphics pipeline");
        _executeIndirect(self, D3D12_INDIRECT_ARGUMENT_TYPE_DISPATCH_MESH, argumentBuffer, countBuffer, drawNum, stride);
    }

    inline static void cmdDispatch(ICommandList* self, uint32_t x, uint32_t y, uint32_t z)
    {
        TL_ASSERT(self->pass == PassType::Compute && "Dispatch outside a compute pass");
        self->commandList->Dispatch(x, y, z);
    }

    inline static void cmdDispatchIndirect(ICommandList* self, const BufferBindingInfo& argumentBuffer)
    {
        TL_ASSERT(self->pass == PassType::Compute && "DispatchIndirect outside a compute pass");
        _executeIndirect(self, D3D12_INDIRECT_ARGUMENT_TYPE_DISPATCH, argumentBuffer, {}, 1, 0);
    }

    // Region offsets are absolute GPU addresses (the SBT buffer's address plus the offset), as with Vulkan.
    inline static void cmdDispatchRays(ICommandList* self, const DispatchRaysInfo& dispatchRaysDesc)
    {
        TL_ASSERT(self->pass == PassType::Compute && "DispatchRays outside a compute pass");
        D3D12_DISPATCH_RAYS_DESC desc{
            .RayGenerationShaderRecord = {.StartAddress = dispatchRaysDesc.raygenShader.offset, .SizeInBytes = dispatchRaysDesc.raygenShader.size},
            .MissShaderTable = {.StartAddress = dispatchRaysDesc.missShaders.offset, .SizeInBytes = dispatchRaysDesc.missShaders.size, .StrideInBytes = dispatchRaysDesc.missShaders.stride},
            .HitGroupTable = {.StartAddress = dispatchRaysDesc.hitShaderGroups.offset, .SizeInBytes = dispatchRaysDesc.hitShaderGroups.size, .StrideInBytes = dispatchRaysDesc.hitShaderGroups.stride},
            .CallableShaderTable = {.StartAddress = dispatchRaysDesc.callableShaders.offset, .SizeInBytes = dispatchRaysDesc.callableShaders.size, .StrideInBytes = dispatchRaysDesc.callableShaders.stride},
            .Width = dispatchRaysDesc.x,
            .Height = dispatchRaysDesc.y,
            .Depth = dispatchRaysDesc.z,
        };
        self->commandList->DispatchRays(&desc);
    }

    // D3D12_DISPATCH_RAYS_DESC has the layout of VkTraceRaysIndirectCommand2KHR.
    inline static void cmdDispatchRaysIndirect(ICommandList* self, const BufferBindingInfo& argumentBuffer)
    {
        TL_ASSERT(self->pass == PassType::Compute && "DispatchRaysIndirect outside a compute pass");
        _executeIndirect(self, D3D12_INDIRECT_ARGUMENT_TYPE_DISPATCH_RAYS, argumentBuffer, {}, 1, 0);
    }

    inline static void cmdCopyBuffer(ICommandList* self, const Buffer* srcBuffer, uint64_t srcOffset, const Buffer* dstBuffer, uint64_t dstOffset, uint64_t size)
    {
        TL_ASSERT(self->pass == PassType::Transfer && "CopyBuffer inside a render or compute pass");
        self->commandList->CopyBufferRegion(((const IBuffer*)dstBuffer)->resource, dstOffset, ((const IBuffer*)srcBuffer)->resource, srcOffset, size);
    }

    inline static void cmdCopyImage(ICommandList* self, const ImageCopyInfo& srcImage, const ImageCopyInfo& dstImage, const Size3D& size)
    {
        TL_ASSERT(self->pass == PassType::Transfer && "CopyImage inside a render or compute pass");
        auto* src = (const IImage*)srcImage.image;
        auto* dst = (const IImage*)dstImage.image;
        D3D12_TEXTURE_COPY_LOCATION source = {};
        source.pResource = src->resource;
        source.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
        source.SubresourceIndex = _getSubresourceIndex(src, srcImage.mipLevel, srcImage.arrayLayer, srcImage.aspect == ImageAspect::Stencil ? 1 : 0);
        D3D12_TEXTURE_COPY_LOCATION destination = {};
        destination.pResource = dst->resource;
        destination.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
        destination.SubresourceIndex = _getSubresourceIndex(dst, dstImage.mipLevel, dstImage.arrayLayer, dstImage.aspect == ImageAspect::Stencil ? 1 : 0);
        D3D12_BOX box{
            .left = UINT(srcImage.offset.x),
            .top = UINT(srcImage.offset.y),
            .front = UINT(srcImage.offset.z),
            .right = UINT(srcImage.offset.x) + size.width,
            .bottom = UINT(srcImage.offset.y) + size.height,
            .back = UINT(srcImage.offset.z) + size.depth,
        };
        self->commandList->CopyTextureRegion(&destination, UINT(dstImage.offset.x), UINT(dstImage.offset.y), UINT(dstImage.offset.z), &source, &box);
    }

    // Copies a whole mip like the other backends. D3D12 needs rows 256-byte aligned (bytesPerRow 0 takes the
    // aligned pitch) and the offset 512-byte aligned; slices are one row pitch times the mip height apart.
    inline static void _copyBufferImage(ICommandList* self, const IBuffer* buffer, const ImageCopyInfo& imageInfo, const ImageMemoryLayout& layout, bool toImage)
    {
        auto* image = (const IImage*)imageInfo.image;
        const UINT subresource = _getSubresourceIndex(image, imageInfo.mipLevel, imageInfo.arrayLayer, imageInfo.aspect == ImageAspect::Stencil ? 1 : 0);
        const D3D12_RESOURCE_DESC resourceDesc = image->resource->GetDesc();
        D3D12_TEXTURE_COPY_LOCATION bufferLocation = {};
        bufferLocation.pResource = buffer->resource;
        bufferLocation.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
        self->device->m_device->GetCopyableFootprints(&resourceDesc, subresource, 1, 0, &bufferLocation.PlacedFootprint, nullptr, nullptr, nullptr);
        bufferLocation.PlacedFootprint.Offset = layout.offset;
        if (layout.bytesPerRow != 0)
            bufferLocation.PlacedFootprint.Footprint.RowPitch = layout.bytesPerRow;
        TL_ASSERT(layout.offset % D3D12_TEXTURE_DATA_PLACEMENT_ALIGNMENT == 0 && "D3D12 image copies need a 512-byte aligned buffer offset");
        TL_ASSERT(bufferLocation.PlacedFootprint.Footprint.RowPitch % D3D12_TEXTURE_DATA_PITCH_ALIGNMENT == 0 && "D3D12 image copies need 256-byte aligned rows");

        D3D12_TEXTURE_COPY_LOCATION imageLocation = {};
        imageLocation.pResource = image->resource;
        imageLocation.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
        imageLocation.SubresourceIndex = subresource;
        if (toImage)
            self->commandList->CopyTextureRegion(&imageLocation, UINT(imageInfo.offset.x), UINT(imageInfo.offset.y), UINT(imageInfo.offset.z), &bufferLocation, nullptr);
        else
            self->commandList->CopyTextureRegion(&bufferLocation, 0, 0, 0, &imageLocation, nullptr);
    }

    inline static void cmdCopyImageToBuffer(ICommandList* self, const ImageCopyInfo& srcImage, const ImageMemoryLayout& layout, const Buffer* dstBuffer)
    {
        TL_ASSERT(self->pass == PassType::Transfer && "CopyImageToBuffer inside a render or compute pass");
        _copyBufferImage(self, (const IBuffer*)dstBuffer, srcImage, layout, false);
    }

    inline static void cmdCopyBufferToImage(ICommandList* self, const Buffer* srcBuffer, const ImageCopyInfo& dstImage, const ImageMemoryLayout& layout)
    {
        TL_ASSERT(self->pass == PassType::Transfer && "CopyBufferToImage inside a render or compute pass");
        _copyBufferImage(self, (const IBuffer*)srcBuffer, dstImage, layout, true);
    }

    inline static void cmdCopyAccelerationStructure(ICommandList* self, AccelerationStructure* dst, const AccelerationStructure* src, CopyMode copyMode)
    {
        TL_ASSERT(self->pass == PassType::Transfer && self->type != D3D12_COMMAND_LIST_TYPE_COPY && "CopyAccelerationStructure inside a pass or on a copy command list");
        self->commandList->CopyRaytracingAccelerationStructure(
            ((IAccelerationStructure*)dst)->address,
            ((const IAccelerationStructure*)src)->address,
            copyMode == CopyMode::Compact ? D3D12_RAYTRACING_ACCELERATION_STRUCTURE_COPY_MODE_COMPACT : D3D12_RAYTRACING_ACCELERATION_STRUCTURE_COPY_MODE_CLONE);
    }

    inline static void cmdCopyMicromap(ICommandList* self, Micromap* dst, const Micromap* src, CopyMode copyMode) {}

    // A copy from the zero buffer, so it runs on every queue type and matches a CopyDst barrier state.
    inline static void cmdClearBuffer(ICommandList* self, const BufferBindingInfo& binding)
    {
        TL_ASSERT(self->pass == PassType::Transfer && "ClearBuffer inside a render or compute pass");
        auto* buffer = (IBuffer*)binding.buffer;
        const uint64_t end = binding.range == 0 || binding.range == RemainingSize ? buffer->size : binding.offset + binding.range;
        for (uint64_t offset = binding.offset; offset < end; offset += Limits::ZeroBufferSize)
            self->commandList->CopyBufferRegion(buffer->resource, offset, self->device->m_zeroBuffer, 0, std::min(Limits::ZeroBufferSize, end - offset));
    }

    // A source acceleration structure turns the build into an update of it, as with Vulkan.
    inline static void cmdBuildTlas(ICommandList* self, TL::Span<const TlasBuildInfo> buildInfos)
    {
        TL_ASSERT(self->pass == PassType::Transfer && self->type != D3D12_COMMAND_LIST_TYPE_COPY && "BuildTlas inside a pass or on a copy command list");
        for (const TlasBuildInfo& info : buildInfos)
        {
            auto* dst = (IAccelerationStructure*)info.dst;
            auto* src = (IAccelerationStructure*)info.src;
            D3D12_BUILD_RAYTRACING_ACCELERATION_STRUCTURE_DESC buildDesc = {};
            buildDesc.DestAccelerationStructureData = dst->address;
            buildDesc.Inputs.Type = D3D12_RAYTRACING_ACCELERATION_STRUCTURE_TYPE_TOP_LEVEL;
            buildDesc.Inputs.Flags = dst->buildFlags | (src ? D3D12_RAYTRACING_ACCELERATION_STRUCTURE_BUILD_FLAG_PERFORM_UPDATE : D3D12_RAYTRACING_ACCELERATION_STRUCTURE_BUILD_FLAG_NONE);
            buildDesc.Inputs.NumDescs = info.instanceCount;
            buildDesc.Inputs.DescsLayout = D3D12_ELEMENTS_LAYOUT_ARRAY;
            // AccelerationStructureInstance has the layout of D3D12_RAYTRACING_INSTANCE_DESC.
            buildDesc.Inputs.InstanceDescs = ((IBuffer*)info.instanceBuffer)->address + info.instanceBufferOffset;
            buildDesc.SourceAccelerationStructureData = src ? src->address : 0;
            buildDesc.ScratchAccelerationStructureData = ((IBuffer*)info.scratchBuffer)->address + info.scratchBufferOffset;
            self->commandList->BuildRaytracingAccelerationStructure(&buildDesc, 0, nullptr);
        }
    }

    inline static void cmdBuildBlas(ICommandList* self, TL::Span<const BlasBuildInfo> buildInfos)
    {
        TL_ASSERT(self->pass == PassType::Transfer && self->type != D3D12_COMMAND_LIST_TYPE_COPY && "BuildBlas inside a pass or on a copy command list");
        for (const BlasBuildInfo& info : buildInfos)
        {
            TL_ASSERT(info.geometries.size() <= Limits::AccelerationGeometries && "Too many BLAS geometries in one build");
            auto* dst = (IAccelerationStructure*)info.dst;
            auto* src = (IAccelerationStructure*)info.src;
            TL::InlineVector<D3D12_RAYTRACING_GEOMETRY_DESC, Limits::AccelerationGeometries> geometries;
            for (const AccelerationStructureGeometry& geometry : info.geometries)
                geometries.push_back(_convertGeometry(geometry));

            D3D12_BUILD_RAYTRACING_ACCELERATION_STRUCTURE_DESC buildDesc = {};
            buildDesc.DestAccelerationStructureData = dst->address;
            buildDesc.Inputs.Type = D3D12_RAYTRACING_ACCELERATION_STRUCTURE_TYPE_BOTTOM_LEVEL;
            buildDesc.Inputs.Flags = dst->buildFlags | (src ? D3D12_RAYTRACING_ACCELERATION_STRUCTURE_BUILD_FLAG_PERFORM_UPDATE : D3D12_RAYTRACING_ACCELERATION_STRUCTURE_BUILD_FLAG_NONE);
            buildDesc.Inputs.NumDescs = (UINT)geometries.size();
            buildDesc.Inputs.DescsLayout = D3D12_ELEMENTS_LAYOUT_ARRAY;
            buildDesc.Inputs.pGeometryDescs = geometries.data();
            buildDesc.SourceAccelerationStructureData = src ? src->address : 0;
            buildDesc.ScratchAccelerationStructureData = ((IBuffer*)info.scratchBuffer)->address + info.scratchBufferOffset;
            self->commandList->BuildRaytracingAccelerationStructure(&buildDesc, 0, nullptr);
        }
    }

    inline static void cmdBuildMicromaps(ICommandList* self, TL::Span<const MicromapBuildInfo> buildInfos)
    {
        TL_UNREACHABLE_MSG("Micromaps are not supported by the D3D12 backend");
    }

    // Compacted sizes land in the query pool's buffer, 8 bytes per query.
    inline static void cmdWriteAccelerationStructuresSizes(ICommandList* self, TL::Span<const AccelerationStructure*> accelerationStructures, QueryPool* _queryPool, uint32_t queryPoolOffset)
    {
        TL_ASSERT(self->pass == PassType::Transfer && self->type != D3D12_COMMAND_LIST_TYPE_COPY && "WriteAccelerationStructuresSizes inside a pass or on a copy command list");
        auto* queryPool = (IQueryPool*)_queryPool;
        TL_ASSERT(!_isQueryHeapType(queryPool->type) && accelerationStructures.size() <= Limits::AccelerationStructures && "WriteAccelerationStructuresSizes needs an acceleration-structure size query pool");
        TL::InlineVector<D3D12_GPU_VIRTUAL_ADDRESS, Limits::AccelerationStructures> addresses;
        for (const AccelerationStructure* accelerationStructure : accelerationStructures)
            addresses.push_back(((const IAccelerationStructure*)accelerationStructure)->address);
        D3D12_RAYTRACING_ACCELERATION_STRUCTURE_POSTBUILD_INFO_DESC postbuildDesc{
            .DestBuffer = queryPool->buffer.address + uint64_t(queryPoolOffset) * 8,
            .InfoType = D3D12_RAYTRACING_ACCELERATION_STRUCTURE_POSTBUILD_INFO_COMPACTED_SIZE,
        };
        self->commandList->EmitRaytracingAccelerationStructurePostbuildInfo(&postbuildDesc, (UINT)addresses.size(), addresses.data());
    }

    inline static void cmdWriteMicromapsSizes(ICommandList* self, TL::Span<const Micromap*> micromaps, QueryPool* queryPool, uint32_t queryPoolOffset)
    {
        TL_UNREACHABLE_MSG("Micromaps are not supported by the D3D12 backend");
    }

    // Query heaps need no reset.
    inline static void cmdResetQueries(ICommandList* self, QueryPool* queryPool, uint32_t first, uint32_t count)
    {
        TL_ASSERT(_isQueryHeapType(((IQueryPool*)queryPool)->type) && "ResetQueries needs a timestamp, statistics or occlusion query pool");
    }

    inline static void cmdWriteTimestamp(ICommandList* self, QueryPool* queryPool, uint32_t index)
    {
        TL_ASSERT(self->type != D3D12_COMMAND_LIST_TYPE_COPY && ((IQueryPool*)queryPool)->type == QueryType::Timestamp && "WriteTimestamp needs a timestamp query pool on a graphics or compute list");
        self->commandList->EndQuery(((IQueryPool*)queryPool)->queryHeap, D3D12_QUERY_TYPE_TIMESTAMP, index);
    }

    inline static void cmdBeginQuery(ICommandList* self, QueryPool* _queryPool, uint32_t index)
    {
        auto* queryPool = (IQueryPool*)_queryPool;
        TL_ASSERT(self->pass == PassType::Transfer && self->type != D3D12_COMMAND_LIST_TYPE_COPY && queryPool->type == QueryType::PipelineStatistics && "BeginQuery inside a pass, on a copy list or on a non-statistics pool");
        self->commandList->BeginQuery(queryPool->queryHeap, queryPool->queryType, index);
    }

    inline static void cmdEndQuery(ICommandList* self, QueryPool* _queryPool, uint32_t index)
    {
        auto* queryPool = (IQueryPool*)_queryPool;
        TL_ASSERT(self->pass == PassType::Transfer && "EndQuery inside a pass");
        self->commandList->EndQuery(queryPool->queryHeap, queryPool->queryType, index);
    }

    // Host-mapped buffers live in a write-back L0 custom heap the GPU can write, so the results resolve straight in.
    inline static void cmdResolveQueries(ICommandList* self, QueryPool* _queryPool, uint32_t first, uint32_t count, Buffer* dst, uint64_t dstOffset)
    {
        auto* queryPool = (IQueryPool*)_queryPool;
        TL_ASSERT(self->pass == PassType::Transfer && _isQueryHeapType(queryPool->type) && "ResolveQueries inside a pass or on a size query pool");
        ID3D12Resource* resource = ((IBuffer*)dst)->resource;
        if (queryPool->queryType == D3D12_QUERY_TYPE_PIPELINE_STATISTICS)
        {
            // Without the mesh shader counters a result is shorter than PipelineStatistics; resolve each at its stride.
            for (uint32_t i = 0; i < count; i++)
                self->commandList->ResolveQueryData(queryPool->queryHeap, queryPool->queryType, first + i, 1, resource, dstOffset + uint64_t(i) * sizeof(PipelineStatistics));
        }
        else
        {
            self->commandList->ResolveQueryData(queryPool->queryHeap, queryPool->queryType, first, count, resource, dstOffset);
        }
    }
} // namespace neon::gpu::d3d12
