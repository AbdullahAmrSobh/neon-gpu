#pragma once

#include <neon-gpu/neon-gpu.h>

#include <TL/Allocator/Allocator.hpp>
#include <TL/Assert.hpp>
#include <TL/Containers/InlineVector.hpp>
#include <TL/Containers/Vector.hpp>
#include <TL/Log.hpp>
#include <TL/OffsetAllocator/offsetAllocator.hpp>

// RHI.cpp is the one translation unit that includes a backend, so it holds metal-cpp's implementation.
#define NS_PRIVATE_IMPLEMENTATION
#define MTL_PRIVATE_IMPLEMENTATION
#define CA_PRIVATE_IMPLEMENTATION
#include <Foundation/Foundation.hpp>
#include <Metal/Metal.hpp>
#include <QuartzCore/QuartzCore.hpp>

#include <TargetConditionals.h>
#include <dispatch/dispatch.h>

#include <algorithm>
#include <atomic>
#include <cstring>
#include <iterator>
#include <mutex>
#include <string>

namespace neon::gpu::metal
{
    namespace Limits
    {
        inline constexpr size_t   ColorAttachments       = 8;
        inline constexpr size_t   BindGroupsPerPipeline  = 8;
        inline constexpr size_t   BindingsPerGroup       = 64;
        inline constexpr size_t   DynamicBuffersPerGroup = 8;
        inline constexpr size_t   VertexBuffers          = 14;
        inline constexpr size_t   VertexAttributes       = 31;
        inline constexpr size_t   CommandListsPerPool    = 64;
        inline constexpr size_t   CommandBuffersPerQueue = 256;
        inline constexpr size_t   PushConstantSize       = 256;
        inline constexpr uint32_t SwapchainImages        = 3;
        inline constexpr uint64_t ArgumentHeapSize       = 32ull << 20; // every bind group's argument buffer
        inline constexpr uint64_t TransientBlockSize     = 1ull << 20;  // per command pool, for pushed and dynamic-offset groups
    } // namespace Limits

    // Shader interface. Bind group i is a tier-2 argument buffer at [[buffer(i)]]: every array element of every binding,
    // in binding order, is one 8-byte entry (a buffer's gpuAddress, a texture's or sampler's gpuResourceID), and the
    // unbounded array must be the last binding. Push constants are at [[buffer(PushConstantBufferIndex)]] and vertex
    // buffer b at [[buffer(VertexBufferBaseIndex + b)]]; vertex attribute n, counted across bindings, is [[attribute(n)]].
    inline constexpr uint32_t ArgumentEntrySize       = 8;
    inline constexpr uint32_t ArgumentAlignment       = 256; // constant-address-space buffer offsets
    inline constexpr uint32_t VertexBufferBaseIndex   = 16;
    inline constexpr uint32_t PushConstantBufferIndex = 30;

    struct IDevice;
    struct IQueue;
    struct ICommandPool;

    // metal-cpp returns autoreleased objects from non-new/copy calls; this drains them at scope exit.
    struct AutoreleaseScope
    {
        NS::AutoreleasePool* pool = NS::AutoreleasePool::alloc()->init();

        ~AutoreleaseScope() { pool->release(); }
    };

    struct IFence : Fence
    {
        MTL::SharedEvent* event = nullptr; // null for a swapchain's acquire fence: drawables are ready when acquired
    };

    struct IBindGroupLayout : BindGroupLayout
    {
        TL::InlineVector<uint32_t, Limits::BindingsPerGroup>       bindingOffsets; // each binding's first entry
        TL::InlineVector<uint32_t, Limits::DynamicBuffersPerGroup> dynamicEntries; // in binding order, as offsets arrive
        uint32_t                                                   entryCount = 0; // excluding the unbounded array
        bool                                                       bindless   = false;
    };

    struct IBindGroup : BindGroup
    {
        IBindGroupLayout*           layout     = nullptr;
        OffsetAllocator::Allocation allocation = {}; // in ArgumentAlignment units of the argument heap
        uint32_t                    entryCount = 0;

        uint64_t _offset() const { return uint64_t(allocation.offset) * ArgumentAlignment; }
    };

    struct IShaderModule : ShaderModule
    {
        MTL::Library* library = nullptr;
    };

    struct IPipelineLayout : PipelineLayout
    {
        IBindGroupLayout* layouts[Limits::BindGroupsPerPipeline] = {};
        uint16_t          pushConstantSize                       = 0;
    };

    // The MTL enums are NS::UInteger wide, so the draw state is kept as their uint8_t values.
    struct IGraphicsPipeline : GraphicsPipeline
    {
        MTL::RenderPipelineState* pipelineState     = nullptr;
        MTL::DepthStencilState*   depthStencilState = nullptr;
        IPipelineLayout*          layout            = nullptr;
        float                     blendConstants[4] = {};
        uint16_t                  objectThreads[3]  = {1, 1, 1}; // mesh pipelines only
        uint16_t                  meshThreads[3]    = {1, 1, 1};
        uint8_t                   primitiveType     = MTL::PrimitiveTypeTriangle;
        uint8_t                   cullMode          = MTL::CullModeNone;
        uint8_t                   winding           = MTL::WindingCounterClockwise;
        uint8_t                   fillMode          = MTL::TriangleFillModeFill;
        bool                      mesh              = false;
    };

    struct IComputePipeline : ComputePipeline
    {
        MTL::ComputePipelineState* pipelineState = nullptr;
        IPipelineLayout*           layout        = nullptr;
        uint16_t                   threads[3]    = {1, 1, 1};
    };

    struct IRayTracingPipeline : RayTracingPipeline
    {
    };

    // Timestamps and statistics have no RHI commands yet, and acceleration-structure sizes need ray tracing.
    struct IQueryPool : QueryPool
    {
    };

    struct IBuffer : Buffer
    {
        MTL::Buffer* buffer  = nullptr;
        uint64_t     address = 0;
        uint64_t     size    = 0;
        uint8_t*     mapped  = nullptr; // shared storage stays mapped
    };

    struct IImage : Image
    {
        MTL::Texture*         texture      = nullptr; // a drawable's texture for swapchain images, not owned
        Size3D                size         = {};
        ImageSubresourceRange subresources = {};
        ImageType             type         = ImageType::None;
        Format                format       = Format::Unknown;
        uint8_t               sampleCount  = 1;
    };

    struct IImageView : ImageView
    {
        IImage*               image       = nullptr;
        MTL::Texture*         texture     = nullptr; // a texture view; the drawable's texture for the swapchain view
        ImageSubresourceRange subresource = {};      // Resolved counts, aspects masked to the format.
        Format                format      = Format::Unknown;
    };

    struct ISampler : Sampler
    {
        MTL::SamplerState* sampler = nullptr;
    };

    struct IAccelerationStructure : AccelerationStructure
    {
    };

    struct IMicromap : Micromap
    {
    };

    struct ISwapchain : Swapchain
    {
        CA::MetalLayer*        m_layer         = nullptr;
        CA::MetalDrawable*     m_drawable      = nullptr; // acquired, not yet presented
        IImage                 m_image;
        IImageView             m_view;         // Retargeted on every acquire.
        IFence                 m_acquireFence;
        SwapchainConfigureInfo m_configuration = {};
    };

    // What a command list is recording: a render pass, a compute pass, or transfer commands outside passes.
    enum class PassType : uint8_t
    {
        Transfer,
        Render,
        Compute,
    };

    struct RenderPassState
    {
        const IGraphicsPipeline* pipeline;
        IPipelineLayout*         layout;
        MTL::Buffer*             indexBuffer;
        uint64_t                 indexOffset;
        uint32_t                 width;     // the render target extent, which scissors must stay inside
        uint32_t                 height;
        uint8_t                  indexType; // MTL::IndexType
    };

    struct ComputePassState
    {
        const IComputePipeline* pipeline;
        IPipelineLayout*        layout;
    };

    // State goes straight to the pass's encoder and, like WebGPU's, ends with the pass. Transfer commands keep no
    // state: they go to a blit encoder opened on first use.
    struct ICommandList : gpu::CommandList
    {
        IDevice*             device                                  = nullptr;
        ICommandPool*        pool                                    = nullptr;
        IQueue*              queue                                   = nullptr;
        MTL::CommandBuffer*  commandBuffer                           = nullptr;
        MTL::CommandEncoder* encoder                                 = nullptr;
        PassType             pass                                    = PassType::Transfer;
        uint8_t              encoderMarkers                          = 0; // debug groups pushed on the pass's encoder
        uint8_t              commandBufferMarkers                    = 0;
        uint16_t             pushConstantSize                        = 0; // bytes set in this pass
        union
        {
            RenderPassState  render = {};
            ComputePassState compute;
        };
        uint8_t              pushConstants[Limits::PushConstantSize] = {}; // setBytes takes the whole block
    };

    struct ICommandPool : gpu::CommandPool
    {
        IDevice*                                                     device          = nullptr;
        IQueue*                                                      queue           = nullptr;
        TL::InlineVector<ICommandList*, Limits::CommandListsPerPool> commandLists;
        uint32_t                                                     used            = 0;
        // Pushed bind groups and dynamic-offset copies of bind groups come from these blocks, recycled on Reset.
        TL::Vector<MTL::Buffer*>                                     transientBlocks;
        uint32_t                                                     transientBlock  = 0;
        uint64_t                                                     transientOffset = 0;
    };

    enum class DeferredResourceType : uint8_t
    {
        Object,
        Resident, // also leaves the residency set
        Arguments,
    };

    struct DeferredResource
    {
        uint64_t             timeline;
        uint64_t             handle;
        DeferredResourceType type;
    };

    struct DeleteQueue
    {
        TL::Vector<DeferredResource> m_entries;
        std::mutex                   m_mutex;

        void _push(uint64_t timeline, NS::Object* object)
        {
            std::lock_guard lock(m_mutex);
            if (object)
                m_entries.push_back({.timeline = timeline, .handle = (uint64_t)object, .type = DeferredResourceType::Object});
        }

        void _pushResident(uint64_t timeline, MTL::Resource* resource)
        {
            std::lock_guard lock(m_mutex);
            if (resource)
                m_entries.push_back({.timeline = timeline, .handle = (uint64_t)resource, .type = DeferredResourceType::Resident});
        }

        void _push(uint64_t timeline, OffsetAllocator::Allocation arguments)
        {
            std::lock_guard lock(m_mutex);
            if (arguments.offset != OffsetAllocator::Allocation::NO_SPACE)
                m_entries.push_back({.timeline = timeline, .handle = arguments.offset | (uint64_t(arguments.metadata) << 32), .type = DeferredResourceType::Arguments});
        }

        void _flush(IDevice* device, uint64_t timeline);
    };

    struct IQueue : gpu::Queue
    {
        IDevice*             m_device          = nullptr;
        MTL::CommandQueue*   m_queue           = nullptr;
        MTL::Fence*          m_fence           = nullptr; // every encoder waits on it and updates it, see _endEncoder
        MTL::SharedEvent*    m_timeline        = nullptr; // signaled once per submit
        std::atomic_uint64_t m_lastSubmitValue = 0;
    };

    struct IDevice : gpu::Device
    {
        DeviceFeatures             m_features       = {};
        DeviceLimits               m_limits         = {};

        MTL::Device*               m_device         = nullptr;
        IQueue                     m_queue[uint32_t(QueueType::Transfer) + 1] = {};

        // Every allocation is in the residency set, which the queues attach, so argument buffers need no useResource.
        MTL::ResidencySet*         m_residencySet   = nullptr;
        std::mutex                 m_residencyMutex;
        bool                       m_residencyDirty = false;

        MTL::Buffer*               m_arguments      = nullptr;
        uint8_t*                   m_argumentData   = nullptr;
        OffsetAllocator::Allocator m_argumentAllocator;
        std::mutex                 m_argumentMutex;

        DeleteQueue                m_destroyQueue;

        IQueue* _getQueue(QueueType queueType) { return &m_queue[(uint32_t)queueType]; }

        uint64_t _frame() { return m_queue[(uint32_t)QueueType::Graphics].m_lastSubmitValue.load(); }
    };

    ////////////////////////////////////////////////////////////////////////////////////////////////////////////
    // Helpers
    ////////////////////////////////////////////////////////////////////////////////////////////////////////////

    // Returns a +1 string, which the caller releases.
    inline static NS::String* _makeString(const char* string)
    {
        return NS::String::alloc()->init(string ? string : "", NS::UTF8StringEncoding);
    }

    template<typename T>
    inline static void _setLabel(T* object, const char* name)
    {
        if (!object || !name || !name[0])
            return;
        NS::String* label = _makeString(name);
        object->setLabel(label);
        label->release();
    }

    inline static const char* _describe(NS::Error* error)
    {
        return error ? error->localizedDescription()->utf8String() : "unknown error";
    }

    inline static void _makeResident(IDevice* device, const MTL::Allocation* allocation)
    {
        std::lock_guard lock(device->m_residencyMutex);
        device->m_residencySet->addAllocation(allocation);
        device->m_residencyDirty = true;
    }

    // Entries are released in submission order.
    void DeleteQueue::_flush(IDevice* device, uint64_t timeline)
    {
        std::lock_guard lock(m_mutex);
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
            case DeferredResourceType::Object: ((NS::Object*)entry.handle)->release(); break;
            case DeferredResourceType::Resident:
                {
                    auto* resource = (MTL::Resource*)entry.handle;
                    {
                        std::lock_guard residencyLock(device->m_residencyMutex);
                        device->m_residencySet->removeAllocation(resource);
                        device->m_residencyDirty = true;
                    }
                    resource->release();
                    break;
                }
            case DeferredResourceType::Arguments:
                {
                    std::lock_guard argumentLock(device->m_argumentMutex);
                    device->m_argumentAllocator.free({.offset = uint32_t(entry.handle), .metadata = uint32_t(entry.handle >> 32)});
                    break;
                }
            }
        }
        m_entries.resize(count);
    }

    // Apple GPUs have no 24-bit depth, so D24S8 is backed by Depth32Float_Stencil8 (a different copy layout).
    inline static MTL::PixelFormat _convertFormat(Format format)
    {
        switch (format)
        {
        case Format::Unknown:           return MTL::PixelFormatInvalid;
        case Format::R8_UINT:           return MTL::PixelFormatR8Uint;
        case Format::R8_SINT:           return MTL::PixelFormatR8Sint;
        case Format::R8_UNORM:          return MTL::PixelFormatR8Unorm;
        case Format::R8_SNORM:          return MTL::PixelFormatR8Snorm;
        case Format::RG8_UINT:          return MTL::PixelFormatRG8Uint;
        case Format::RG8_SINT:          return MTL::PixelFormatRG8Sint;
        case Format::RG8_UNORM:         return MTL::PixelFormatRG8Unorm;
        case Format::RG8_SNORM:         return MTL::PixelFormatRG8Snorm;
        case Format::R16_UINT:          return MTL::PixelFormatR16Uint;
        case Format::R16_SINT:          return MTL::PixelFormatR16Sint;
        case Format::R16_UNORM:         return MTL::PixelFormatR16Unorm;
        case Format::R16_SNORM:         return MTL::PixelFormatR16Snorm;
        case Format::R16_FLOAT:         return MTL::PixelFormatR16Float;
        case Format::BGRA4_UNORM:       return MTL::PixelFormatABGR4Unorm;
        case Format::B5G6R5_UNORM:      return MTL::PixelFormatB5G6R5Unorm;
        case Format::B5G5R5A1_UNORM:    return MTL::PixelFormatBGR5A1Unorm;
        case Format::RGBA8_UINT:        return MTL::PixelFormatRGBA8Uint;
        case Format::RGBA8_SINT:        return MTL::PixelFormatRGBA8Sint;
        case Format::RGBA8_UNORM:       return MTL::PixelFormatRGBA8Unorm;
        case Format::RGBA8_SNORM:       return MTL::PixelFormatRGBA8Snorm;
        case Format::BGRA8_UNORM:       return MTL::PixelFormatBGRA8Unorm;
        case Format::SRGBA8_UNORM:      return MTL::PixelFormatRGBA8Unorm_sRGB;
        case Format::SBGRA8_UNORM:      return MTL::PixelFormatBGRA8Unorm_sRGB;
        case Format::R10G10B10A2_UNORM: return MTL::PixelFormatRGB10A2Unorm;
        case Format::R11G11B10_FLOAT:   return MTL::PixelFormatRG11B10Float;
        case Format::RG16_UINT:         return MTL::PixelFormatRG16Uint;
        case Format::RG16_SINT:         return MTL::PixelFormatRG16Sint;
        case Format::RG16_UNORM:        return MTL::PixelFormatRG16Unorm;
        case Format::RG16_SNORM:        return MTL::PixelFormatRG16Snorm;
        case Format::RG16_FLOAT:        return MTL::PixelFormatRG16Float;
        case Format::R32_UINT:          return MTL::PixelFormatR32Uint;
        case Format::R32_SINT:          return MTL::PixelFormatR32Sint;
        case Format::R32_FLOAT:         return MTL::PixelFormatR32Float;
        case Format::RGBA16_UINT:       return MTL::PixelFormatRGBA16Uint;
        case Format::RGBA16_SINT:       return MTL::PixelFormatRGBA16Sint;
        case Format::RGBA16_FLOAT:      return MTL::PixelFormatRGBA16Float;
        case Format::RGBA16_UNORM:      return MTL::PixelFormatRGBA16Unorm;
        case Format::RGBA16_SNORM:      return MTL::PixelFormatRGBA16Snorm;
        case Format::RG32_UINT:         return MTL::PixelFormatRG32Uint;
        case Format::RG32_SINT:         return MTL::PixelFormatRG32Sint;
        case Format::RG32_FLOAT:        return MTL::PixelFormatRG32Float;
        case Format::RGBA32_UINT:       return MTL::PixelFormatRGBA32Uint;
        case Format::RGBA32_SINT:       return MTL::PixelFormatRGBA32Sint;
        case Format::RGBA32_FLOAT:      return MTL::PixelFormatRGBA32Float;
        case Format::D16:               return MTL::PixelFormatDepth16Unorm;
        case Format::D24S8:             return MTL::PixelFormatDepth32Float_Stencil8;
        case Format::X24G8_UINT:        return MTL::PixelFormatX32_Stencil8;
        case Format::D32:               return MTL::PixelFormatDepth32Float;
        case Format::D32S8:             return MTL::PixelFormatDepth32Float_Stencil8;
        case Format::X32G8_UINT:        return MTL::PixelFormatX32_Stencil8;
        case Format::BC1_UNORM:         return MTL::PixelFormatBC1_RGBA;
        case Format::BC1_UNORM_SRGB:    return MTL::PixelFormatBC1_RGBA_sRGB;
        case Format::BC2_UNORM:         return MTL::PixelFormatBC2_RGBA;
        case Format::BC2_UNORM_SRGB:    return MTL::PixelFormatBC2_RGBA_sRGB;
        case Format::BC3_UNORM:         return MTL::PixelFormatBC3_RGBA;
        case Format::BC3_UNORM_SRGB:    return MTL::PixelFormatBC3_RGBA_sRGB;
        case Format::BC4_UNORM:         return MTL::PixelFormatBC4_RUnorm;
        case Format::BC4_SNORM:         return MTL::PixelFormatBC4_RSnorm;
        case Format::BC5_UNORM:         return MTL::PixelFormatBC5_RGUnorm;
        case Format::BC5_SNORM:         return MTL::PixelFormatBC5_RGSnorm;
        case Format::BC6H_UFLOAT:       return MTL::PixelFormatBC6H_RGBUfloat;
        case Format::BC6H_SFLOAT:       return MTL::PixelFormatBC6H_RGBFloat;
        case Format::BC7_UNORM:         return MTL::PixelFormatBC7_RGBAUnorm;
        case Format::BC7_UNORM_SRGB:    return MTL::PixelFormatBC7_RGBAUnorm_sRGB;
        default:                        return MTL::PixelFormatInvalid; // no three-channel pixel formats
        }
    }

    inline static MTL::VertexFormat _convertVertexFormat(Format format)
    {
        switch (format)
        {
        case Format::R8_UINT:           return MTL::VertexFormatUChar;
        case Format::R8_SINT:           return MTL::VertexFormatChar;
        case Format::R8_UNORM:          return MTL::VertexFormatUCharNormalized;
        case Format::R8_SNORM:          return MTL::VertexFormatCharNormalized;
        case Format::RG8_UINT:          return MTL::VertexFormatUChar2;
        case Format::RG8_SINT:          return MTL::VertexFormatChar2;
        case Format::RG8_UNORM:         return MTL::VertexFormatUChar2Normalized;
        case Format::RG8_SNORM:         return MTL::VertexFormatChar2Normalized;
        case Format::R16_UINT:          return MTL::VertexFormatUShort;
        case Format::R16_SINT:          return MTL::VertexFormatShort;
        case Format::R16_UNORM:         return MTL::VertexFormatUShortNormalized;
        case Format::R16_SNORM:         return MTL::VertexFormatShortNormalized;
        case Format::R16_FLOAT:         return MTL::VertexFormatHalf;
        case Format::RGBA8_UINT:        return MTL::VertexFormatUChar4;
        case Format::RGBA8_SINT:        return MTL::VertexFormatChar4;
        case Format::RGBA8_UNORM:       return MTL::VertexFormatUChar4Normalized;
        case Format::RGBA8_SNORM:       return MTL::VertexFormatChar4Normalized;
        case Format::BGRA8_UNORM:       return MTL::VertexFormatUChar4Normalized_BGRA;
        case Format::R10G10B10A2_UNORM: return MTL::VertexFormatUInt1010102Normalized;
        case Format::R11G11B10_FLOAT:   return MTL::VertexFormatFloatRG11B10;
        case Format::RG16_UINT:         return MTL::VertexFormatUShort2;
        case Format::RG16_SINT:         return MTL::VertexFormatShort2;
        case Format::RG16_UNORM:        return MTL::VertexFormatUShort2Normalized;
        case Format::RG16_SNORM:        return MTL::VertexFormatShort2Normalized;
        case Format::RG16_FLOAT:        return MTL::VertexFormatHalf2;
        case Format::R32_UINT:          return MTL::VertexFormatUInt;
        case Format::R32_SINT:          return MTL::VertexFormatInt;
        case Format::R32_FLOAT:         return MTL::VertexFormatFloat;
        case Format::RGBA16_UINT:       return MTL::VertexFormatUShort4;
        case Format::RGBA16_SINT:       return MTL::VertexFormatShort4;
        case Format::RGBA16_FLOAT:      return MTL::VertexFormatHalf4;
        case Format::RGBA16_UNORM:      return MTL::VertexFormatUShort4Normalized;
        case Format::RGBA16_SNORM:      return MTL::VertexFormatShort4Normalized;
        case Format::RG32_UINT:         return MTL::VertexFormatUInt2;
        case Format::RG32_SINT:         return MTL::VertexFormatInt2;
        case Format::RG32_FLOAT:        return MTL::VertexFormatFloat2;
        case Format::RGB32_UINT:        return MTL::VertexFormatUInt3;
        case Format::RGB32_SINT:        return MTL::VertexFormatInt3;
        case Format::RGB32_FLOAT:       return MTL::VertexFormatFloat3;
        case Format::RGBA32_UINT:       return MTL::VertexFormatUInt4;
        case Format::RGBA32_SINT:       return MTL::VertexFormatInt4;
        case Format::RGBA32_FLOAT:      return MTL::VertexFormatFloat4;
        default:                        return MTL::VertexFormatInvalid;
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

    inline static MTL::CompareFunction _convertCompareOp(CompareOperator compareOperator)
    {
        switch (compareOperator)
        {
        case CompareOperator::Undefined:
        case CompareOperator::Never:          return MTL::CompareFunctionNever;
        case CompareOperator::Equal:          return MTL::CompareFunctionEqual;
        case CompareOperator::NotEqual:       return MTL::CompareFunctionNotEqual;
        case CompareOperator::Greater:        return MTL::CompareFunctionGreater;
        case CompareOperator::GreaterOrEqual: return MTL::CompareFunctionGreaterEqual;
        case CompareOperator::Less:           return MTL::CompareFunctionLess;
        case CompareOperator::LessOrEqual:    return MTL::CompareFunctionLessEqual;
        case CompareOperator::Always:         return MTL::CompareFunctionAlways;
        }
        return MTL::CompareFunctionNever;
    }

    ////////////////////////////////////////////////////////////////////////////////////////////////////////////
    // Queue
    ////////////////////////////////////////////////////////////////////////////////////////////////////////////

    // Metal command queues have no debug groups; command lists carry the markers.
    inline static void queueBeginAnnotation(IQueue* self, const char* name, uint32_t bgra) {}

    inline static void queueEndAnnotation(IQueue* self) {}

    inline static void queueInsertAnnotation(IQueue* self, const char* name, uint32_t bgra) {}

    inline static void queueSubmit(IQueue* self, const QueueSubmitInfo& submitInfo)
    {
        AutoreleaseScope autoreleaseScope;
        IDevice* device = self->m_device;
        {
            std::lock_guard lock(device->m_residencyMutex);
            if (device->m_residencyDirty)
            {
                device->m_residencySet->commit();
                device->m_residencyDirty = false;
            }
        }

        // Recorded command buffers already hold their encoders, so waits go in a command buffer of their own,
        // which holds back the queue's later command buffers.
        MTL::CommandBuffer* waitBuffer = nullptr;
        for (const FenceSubmitInfo& wait : submitInfo.waitFences)
        {
            auto* fence = (IFence*)wait.fence;
            if (!fence->event)
                continue;
            if (!waitBuffer)
                waitBuffer = self->m_queue->commandBuffer();
            waitBuffer->encodeWait(fence->event, wait.value);
        }
        if (waitBuffer)
            waitBuffer->commit();

        // Signals and presents go on the last command buffer, after all of the submission's work.
        MTL::CommandBuffer* last = nullptr;
        for (CommandList* commandList : submitInfo.commandLists)
        {
            if (last)
                last->commit();
            last = ((ICommandList*)commandList)->commandBuffer;
        }
        if (!last)
            last = self->m_queue->commandBuffer();

        for (const FenceSubmitInfo& signal : submitInfo.signalFences)
            last->encodeSignalEvent(((IFence*)signal.fence)->event, signal.value);

        for (Swapchain* _swapchain : submitInfo.presentSwapchains)
        {
            auto* swapchain = (ISwapchain*)_swapchain;
            if (!swapchain->m_drawable)
                continue;
            last->presentDrawable(swapchain->m_drawable);
            swapchain->m_drawable->release();
            swapchain->m_drawable = nullptr;
        }

        const uint64_t submitValue = self->m_lastSubmitValue.fetch_add(1, std::memory_order_relaxed) + 1;
        last->encodeSignalEvent(self->m_timeline, submitValue);
        last->commit();
    }

    inline static void queueWaitIdle(IQueue* self)
    {
        AutoreleaseScope autoreleaseScope;
        const uint64_t value = self->m_lastSubmitValue.fetch_add(1, std::memory_order_relaxed) + 1;
        MTL::CommandBuffer* commandBuffer = self->m_queue->commandBuffer();
        commandBuffer->encodeSignalEvent(self->m_timeline, value);
        commandBuffer->commit();
        self->m_timeline->waitUntilSignaledValue(value, UINT64_MAX);
    }

    inline static void queueWaitFence(IQueue* self, Fence* _fence, uint64_t value)
    {
        auto* fence = (IFence*)_fence;
        if (fence->event)
            fence->event->waitUntilSignaledValue(value, UINT64_MAX);
    }

    ////////////////////////////////////////////////////////////////////////////////////////////////////////////
    // Device
    ////////////////////////////////////////////////////////////////////////////////////////////////////////////

    // Validation is enabled outside the process: MTL_DEBUG_LAYER=1 (or the Xcode scheme's Metal API validation).
    inline static Device* createDevice(BackendType, const ApplicationInfo& appInfo)
    {
        TL::LogInfo("RHI: initializing Metal device");
        AutoreleaseScope autoreleaseScope;

        // Tier-2 argument buffers carry the bind groups; residency sets (macOS 15, iOS 18) make them resident.
        MTL::Device* mtlDevice = MTL::CreateSystemDefaultDevice();
        bool hasResidencySets = false;
        if (__builtin_available(macOS 15.0, iOS 18.0, *))
            hasResidencySets = true;
        if (!mtlDevice || !mtlDevice->supportsFamily(MTL::GPUFamilyMetal3) || mtlDevice->argumentBuffersSupport() != MTL::ArgumentBuffersTier2 || !hasResidencySets)
        {
            TL::LogError("RHI: no Metal 3 device with tier-2 argument buffers and residency sets (macOS 15 / iOS 18)");
            if (mtlDevice)
                mtlDevice->release();
            return nullptr;
        }

        auto* device = TL::constructFrom<IDevice>(TL::Context::getDefaultAllocator());
        device->m_device = mtlDevice;

        NS::Error* error = nullptr;
        MTL::ResidencySetDescriptor* residencyDesc = MTL::ResidencySetDescriptor::alloc()->init();
        residencyDesc->setInitialCapacity(4096);
        _setLabel(residencyDesc, "RHI residency set");
        device->m_residencySet = mtlDevice->newResidencySet(residencyDesc, &error);
        residencyDesc->release();
        TL_ASSERT(device->m_residencySet && "Failed to create the Metal residency set");

        device->m_arguments = mtlDevice->newBuffer(Limits::ArgumentHeapSize, MTL::ResourceOptions(MTL::ResourceStorageModeShared | MTL::ResourceHazardTrackingModeUntracked));
        _setLabel(device->m_arguments, "RHI argument heap");
        device->m_argumentData = (uint8_t*)device->m_arguments->contents();
        device->m_argumentAllocator.init(uint32_t(Limits::ArgumentHeapSize / ArgumentAlignment));
        device->m_residencySet->addAllocation(device->m_arguments);
        device->m_residencySet->commit();

        const char* queueNames[] = {"Graphics", "Compute", "Transfer"};
        for (uint32_t index = 0; index < std::size(device->m_queue); ++index)
        {
            IQueue& queue = device->m_queue[index];
            queue.m_device = device;
            queue.m_queue = mtlDevice->newCommandQueue(Limits::CommandBuffersPerQueue);
            queue.m_fence = mtlDevice->newFence();
            queue.m_timeline = mtlDevice->newSharedEvent();
            queue.m_queue->addResidencySet(device->m_residencySet);
            _setLabel(queue.m_queue, queueNames[index]);
            _setLabel(queue.m_fence, queueNames[index]);
            _setLabel(queue.m_timeline, queueNames[index]);
        }

        device->m_limits.minUniformBufferOffsetAlignment = ArgumentAlignment;
        device->m_limits.minStorageBufferOffsetAlignment = 16;
        device->m_limits.maxMeshWorkGroupInvocations = 1024;
        device->m_limits.maxMeshWorkGroupSize[0] = 1024;
        device->m_limits.maxMeshWorkGroupSize[1] = 1024;
        device->m_limits.maxMeshWorkGroupSize[2] = 1024;

        // Metal ray tracing has no ray-generation pipelines or shader binding tables, so RHI's model isn't mapped.
        device->m_features.hasRaytracing = false;
        device->m_features.hasMeshShaders = true; // Metal 3
        device->m_features.hasPushBindGroups = true;
        device->m_features.hasStorageImages = true;
        device->m_features.hasBindless = true;

        TL::LogInfo("RHI: {}: mesh shaders {}, unified memory {}", mtlDevice->name()->utf8String(), device->m_features.hasMeshShaders, mtlDevice->hasUnifiedMemory());
        return device;
    }

    inline static void destroyDevice(Device* _device)
    {
        auto* device = (IDevice*)_device;
        for (IQueue& queue : device->m_queue)
            queueWaitIdle(&queue);
        device->m_destroyQueue._flush(device, UINT64_MAX);
        TL_ASSERT(device->m_destroyQueue.m_entries.empty());

        for (IQueue& queue : device->m_queue)
        {
            queue.m_queue->removeResidencySet(device->m_residencySet);
            queue.m_timeline->release();
            queue.m_fence->release();
            queue.m_queue->release();
        }
        device->m_residencySet->removeAllocation(device->m_arguments);
        device->m_arguments->release();
        device->m_residencySet->release();
        device->m_device->release();
        TL::destructFrom(TL::Context::getDefaultAllocator(), device);
    }

    inline static void deviceWaitIdle(IDevice* self)
    {
        for (IQueue& queue : self->m_queue)
            queueWaitIdle(&queue);
    }

    inline static BackendType deviceGetBackend(IDevice* self)
    {
        return BackendType::Metal3;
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
        const uint64_t completedValue = self->_getQueue(QueueType::Graphics)->m_timeline->signaledValue();
        self->m_destroyQueue._flush(self, completedValue);
        return completedValue;
    }

    inline static uint64_t deviceGetNativeHandle(IDevice* self, NativeHandleType type, uint64_t handle)
    {
        switch (type)
        {
        case NativeHandleType::None:            return 0;
        case NativeHandleType::Device:          return (uint64_t)((IDevice*)handle)->m_device;
        case NativeHandleType::CommandList:     return (uint64_t)((ICommandList*)handle)->commandBuffer;
        case NativeHandleType::Buffer:          return (uint64_t)((IBuffer*)handle)->buffer;
        case NativeHandleType::Image:           return (uint64_t)((IImage*)handle)->texture;
        case NativeHandleType::ImageView:       return (uint64_t)((IImageView*)handle)->texture;
        case NativeHandleType::Sampler:         return (uint64_t)((ISampler*)handle)->sampler;
        case NativeHandleType::ShaderModule:    return (uint64_t)((IShaderModule*)handle)->library;
        case NativeHandleType::Pipeline:        return (uint64_t)((IGraphicsPipeline*)handle)->pipelineState;
        case NativeHandleType::PipelineLayout:  return 0;
        case NativeHandleType::BindGroupLayout: return 0;
        case NativeHandleType::BindGroup:       return self->m_arguments->gpuAddress() + ((IBindGroup*)handle)->_offset();
        case NativeHandleType::Swapchain:       return (uint64_t)((ISwapchain*)handle)->m_layer;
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

    // Takes a metallib (it starts with "MTLB") or MSL source, null-terminated within the code like the WebGPU
    // backend's WGSL. Entry points are looked up by name at pipeline creation.
    inline static ShaderModule* createShaderModule(IDevice* self, const ShaderModuleCreateInfo& createInfo)
    {
        TL_ASSERT(!createInfo.code.empty() && "Empty shader module");
        AutoreleaseScope autoreleaseScope;
        const auto* bytes = (const char*)createInfo.code.data();
        const size_t size = createInfo.code.size() * sizeof(uint32_t);

        NS::Error* error = nullptr;
        MTL::Library* library = nullptr;
        if (size >= 4 && std::memcmp(bytes, "MTLB", 4) == 0)
        {
            dispatch_data_t data = dispatch_data_create(bytes, size, dispatch_get_global_queue(DISPATCH_QUEUE_PRIORITY_DEFAULT, 0), DISPATCH_DATA_DESTRUCTOR_DEFAULT);
            library = self->m_device->newLibrary(data, &error);
            dispatch_release(data);
        }
        else
        {
            const std::string source(bytes, strnlen(bytes, size));
            NS::String* sourceString = _makeString(source.c_str());
            library = self->m_device->newLibrary(sourceString, nullptr, &error);
            sourceString->release();
        }
        if (!library)
        {
            TL::LogError("RHI: failed to create shader module '{}': {}", createInfo.name ? createInfo.name : "", _describe(error));
            return nullptr;
        }
        _setLabel(library, createInfo.name);

        auto* shaderModule = TL::constructFrom<IShaderModule>(TL::Context::getDefaultAllocator());
        shaderModule->library = library;
        return shaderModule;
    }

    inline static void destroyShaderModule(IDevice* self, ShaderModule* shaderModule)
    {
        auto* module = (IShaderModule*)shaderModule;
        module->library->release(); // pipelines keep their functions alive
        TL::destructFrom(TL::Context::getDefaultAllocator(), module);
    }

    inline static BindGroupLayout* createBindGroupLayout(IDevice* self, const BindGroupLayoutCreateInfo& createInfo)
    {
        auto* layout = TL::constructFrom<IBindGroupLayout>(TL::Context::getDefaultAllocator());
        TL_ASSERT(createInfo.bindings.size() <= Limits::BindingsPerGroup && "Too many bindings in one layout");

        for (uint32_t index = 0; index < createInfo.bindings.size(); ++index)
        {
            const ShaderBinding& binding = createInfo.bindings[index];
            TL_ASSERT(binding.type != BindingType::UniformTexelBuffer && binding.type != BindingType::StorageTexelBuffer && binding.type != BindingType::RWStorageTexelBuffer && "Texel buffers are not supported by the Metal backend");
            TL_ASSERT(binding.type != BindingType::InputAttachment && "Input attachments are not supported by the Metal backend");
            TL_ASSERT(binding.type != BindingType::AccelerationStructure && "Acceleration structures are not supported by the Metal backend");
            const bool dynamic = binding.type == BindingType::UniformBufferDynamic || binding.type == BindingType::StorageBufferDynamic || binding.type == BindingType::RWStorageBufferDynamic;
            layout->bindingOffsets.push_back(layout->entryCount);
            if (binding.arrayCount == BindlessArraySize)
            {
                TL_ASSERT(index + 1 == createInfo.bindings.size() && "The Metal backend needs the unbounded array to be the layout's last binding");
                TL_ASSERT(!dynamic && "An unbounded array can't hold dynamic buffers");
                layout->bindless = true;
                continue;
            }
            if (dynamic)
            {
                TL_ASSERT(binding.arrayCount == 1 && "Dynamic buffer bindings can't be arrays");
                layout->dynamicEntries.push_back(layout->entryCount);
            }
            layout->entryCount += binding.arrayCount;
        }
        TL_ASSERT((!createInfo.pushable || !layout->bindless) && "A pushable layout can't have a bindless array");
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
        bindGroup->entryCount = layout->entryCount + (layout->bindless ? createInfo.bindlessArrayCount : 0);
        if (bindGroup->entryCount != 0)
        {
            const uint64_t size = uint64_t(bindGroup->entryCount) * ArgumentEntrySize;
            {
                std::lock_guard lock(self->m_argumentMutex);
                bindGroup->allocation = self->m_argumentAllocator.allocate(uint32_t((size + ArgumentAlignment - 1) / ArgumentAlignment));
            }
            TL_ASSERT(bindGroup->allocation.offset != OffsetAllocator::Allocation::NO_SPACE && "The Metal argument heap is full");
            std::memset(self->m_argumentData + bindGroup->_offset(), 0, size);
        }
        return bindGroup;
    }

    inline static void destroyBindGroup(IDevice* self, BindGroup* handle)
    {
        auto* bindGroup = (IBindGroup*)handle;
        self->m_destroyQueue._push(self->_frame(), bindGroup->allocation);
        TL::destructFrom(TL::Context::getDefaultAllocator(), bindGroup);
    }

    // Writes the updates into a group's argument entries. A buffer's range isn't encoded: Metal pointers carry no size.
    inline static void _writeArguments(const IBindGroupLayout* layout, uint64_t* entries, const BindGroupUpdateInfo& updateInfo)
    {
        for (const BindGroupBufferUpdate& update : updateInfo.buffers)
            entries[layout->bindingOffsets[update.dstBinding] + update.dstArrayElement] = ((IBuffer*)update.buffer.buffer)->address + update.buffer.offset;
        for (const BindGroupImageUpdate& update : updateInfo.images)
            entries[layout->bindingOffsets[update.dstBinding] + update.dstArrayElement] = ((IImageView*)update.image)->texture->gpuResourceID()._impl;
        for (const BindGroupSamplerUpdate& update : updateInfo.samplers)
            entries[layout->bindingOffsets[update.dstBinding] + update.dstArrayElement] = ((ISampler*)update.sampler)->sampler->gpuResourceID()._impl;
        TL_ASSERT(updateInfo.accelerationStructures.empty() && "Acceleration structures are not supported by the Metal backend");
    }

    // Entries are written in place, like Vulkan's update-after-bind; in-flight work must not read the ones replaced.
    inline static void bindGroupUpdate(IDevice* self, BindGroup* handle, const BindGroupUpdateInfo& updateInfo)
    {
        auto* bindGroup = (IBindGroup*)handle;
        _writeArguments(bindGroup->layout, (uint64_t*)(self->m_argumentData + bindGroup->_offset()), updateInfo);
    }

    inline static PipelineLayout* createPipelineLayout(IDevice* self, const PipelineLayoutCreateInfo& createInfo)
    {
        auto* pipelineLayout = TL::constructFrom<IPipelineLayout>(TL::Context::getDefaultAllocator());
        TL_ASSERT(createInfo.layouts.size() <= Limits::BindGroupsPerPipeline && "Too many bind group layouts in one pipeline layout");
        for (uint32_t index = 0; index < createInfo.layouts.size(); ++index)
            pipelineLayout->layouts[index] = (IBindGroupLayout*)createInfo.layouts[index];
        uint32_t pushConstantSize = 0;
        for (const PushConstantRange& range : createInfo.pushConstants)
            pushConstantSize = std::max(pushConstantSize, range.offset + range.size);
        TL_ASSERT(pushConstantSize <= Limits::PushConstantSize && "Push constants exceed Limits::PushConstantSize");
        pipelineLayout->pushConstantSize = (uint16_t)pushConstantSize;
        return pipelineLayout;
    }

    inline static void destroyPipelineLayout(IDevice* self, PipelineLayout* handle)
    {
        TL::destructFrom(TL::Context::getDefaultAllocator(), (IPipelineLayout*)handle);
    }

    // Returns a +1 function, or null after logging.
    inline static MTL::Function* _getFunction(const PipelineShaderStage& stage)
    {
        NS::String* name = _makeString(stage.name);
        MTL::Function* function = ((IShaderModule*)stage.module)->library->newFunction(name);
        name->release();
        if (!function)
            TL::LogError("RHI: shader entry point '{}' not found in its library", stage.name ? stage.name : "");
        return function;
    }

    inline static void _getThreadGroupSize(const PipelineShaderStage& stage, uint16_t (&threads)[3])
    {
        TL_ASSERT(stage.threadGroupSize[0] != 0 && stage.threadGroupSize[1] != 0 && stage.threadGroupSize[2] != 0 && "Metal needs PipelineShaderStage::threadGroupSize for compute, mesh and amplification stages");
        for (int axis = 0; axis < 3; ++axis)
            threads[axis] = (uint16_t)stage.threadGroupSize[axis];
    }

    inline static MTL::Size _toSize(const uint16_t (&threads)[3])
    {
        return MTL::Size(threads[0], threads[1], threads[2]);
    }

    inline static MTL::BlendFactor _convertBlendFactor(BlendFactor factor)
    {
        switch (factor)
        {
        case BlendFactor::Zero:                  return MTL::BlendFactorZero;
        case BlendFactor::One:                   return MTL::BlendFactorOne;
        case BlendFactor::SrcColor:              return MTL::BlendFactorSourceColor;
        case BlendFactor::OneMinusSrcColor:      return MTL::BlendFactorOneMinusSourceColor;
        case BlendFactor::DstColor:              return MTL::BlendFactorDestinationColor;
        case BlendFactor::OneMinusDstColor:      return MTL::BlendFactorOneMinusDestinationColor;
        case BlendFactor::SrcAlpha:              return MTL::BlendFactorSourceAlpha;
        case BlendFactor::OneMinusSrcAlpha:      return MTL::BlendFactorOneMinusSourceAlpha;
        case BlendFactor::DstAlpha:              return MTL::BlendFactorDestinationAlpha;
        case BlendFactor::OneMinusDstAlpha:      return MTL::BlendFactorOneMinusDestinationAlpha;
        case BlendFactor::ConstantColor:         return MTL::BlendFactorBlendColor;
        case BlendFactor::OneMinusConstantColor: return MTL::BlendFactorOneMinusBlendColor;
        case BlendFactor::ConstantAlpha:         return MTL::BlendFactorBlendAlpha;
        case BlendFactor::OneMinusConstantAlpha: return MTL::BlendFactorOneMinusBlendAlpha;
        }
        return MTL::BlendFactorZero;
    }

    inline static MTL::BlendOperation _convertBlendOp(BlendEquation equation)
    {
        switch (equation)
        {
        case BlendEquation::Add:             return MTL::BlendOperationAdd;
        case BlendEquation::Subtract:        return MTL::BlendOperationSubtract;
        case BlendEquation::ReverseSubtract: return MTL::BlendOperationReverseSubtract;
        case BlendEquation::Min:             return MTL::BlendOperationMin;
        case BlendEquation::Max:             return MTL::BlendOperationMax;
        }
        return MTL::BlendOperationAdd;
    }

    // Classic and mesh pipeline descriptors share the attachment setters but no base class.
    template<typename Descriptor>
    inline static void _setRenderTargets(Descriptor* descriptor, const GraphicsPipelineCreateInfo& createInfo)
    {
        const PipelineRenderTargetLayout& targets = createInfo.renderTargetLayout;
        for (uint32_t index = 0; index < targets.colors.size(); ++index)
        {
            const ColorAttachmentBlendStateDesc blend = index < createInfo.colorBlendState.blendStates.size() ? createInfo.colorBlendState.blendStates[index] : ColorAttachmentBlendStateDesc{};
            MTL::RenderPipelineColorAttachmentDescriptor* attachment = descriptor->colorAttachments()->object(index);
            NS::UInteger writeMask = MTL::ColorWriteMaskNone;
            if (blend.writeMask & ColorWriteMask::Red) writeMask |= MTL::ColorWriteMaskRed;
            if (blend.writeMask & ColorWriteMask::Green) writeMask |= MTL::ColorWriteMaskGreen;
            if (blend.writeMask & ColorWriteMask::Blue) writeMask |= MTL::ColorWriteMaskBlue;
            if (blend.writeMask & ColorWriteMask::Alpha) writeMask |= MTL::ColorWriteMaskAlpha;
            attachment->setPixelFormat(_convertFormat(targets.colors[index]));
            attachment->setBlendingEnabled(blend.blendEnable);
            attachment->setSourceRGBBlendFactor(_convertBlendFactor(blend.srcColor));
            attachment->setDestinationRGBBlendFactor(_convertBlendFactor(blend.dstColor));
            attachment->setRgbBlendOperation(_convertBlendOp(blend.colorBlendOp));
            attachment->setSourceAlphaBlendFactor(_convertBlendFactor(blend.srcAlpha));
            attachment->setDestinationAlphaBlendFactor(_convertBlendFactor(blend.dstAlpha));
            attachment->setAlphaBlendOperation(_convertBlendOp(blend.alphaBlendOp));
            attachment->setWriteMask(MTL::ColorWriteMask(writeMask));
        }

        // A depth-stencil format always attaches both planes, matching cmdBeginRenderPass.
        const Format depthFormat = targets.depth != Format::Unknown ? targets.depth : targets.stencil;
        const FormatInfo& depthInfo = getFormatInfo(depthFormat);
        if (depthInfo.hasDepth)
            descriptor->setDepthAttachmentPixelFormat(_convertFormat(depthFormat));
        if (depthInfo.hasStencil)
            descriptor->setStencilAttachmentPixelFormat(_convertFormat(depthFormat));
        descriptor->setRasterSampleCount(_convertSampleCount(createInfo.multisampleState.sampleCount));
        descriptor->setRasterizationEnabled(createInfo.rasterizationState.cullMode != PipelineRasterizerStateCullMode::Discard);
        _setLabel(descriptor, createInfo.name);
    }

    inline static GraphicsPipeline* createGraphicsPipeline(IDevice* self, const GraphicsPipelineCreateInfo& createInfo)
    {
        TL_ASSERT(createInfo.vertexBufferBindings.size() <= Limits::VertexBuffers && "Too many vertex bindings");
        TL_ASSERT(createInfo.renderTargetLayout.colors.size() <= Limits::ColorAttachments && "Too many color attachments");
        AutoreleaseScope autoreleaseScope;
        auto* pipeline = TL::constructFrom<IGraphicsPipeline>(TL::Context::getDefaultAllocator());
        pipeline->layout = (IPipelineLayout*)createInfo.layout;

        MTL::Function* functions[4] = {}; // vertex or mesh, fragment, object
        for (const PipelineShaderStage& stage : createInfo.shaderStages)
        {
            switch (stage.stage)
            {
            case ShaderStage::Vertex: functions[0] = _getFunction(stage); break;
            case ShaderStage::Pixel:  functions[1] = _getFunction(stage); break;
            case ShaderStage::Mesh:
                functions[0] = _getFunction(stage);
                _getThreadGroupSize(stage, pipeline->meshThreads);
                pipeline->mesh = true;
                break;
            case ShaderStage::Amplification:
                functions[2] = _getFunction(stage);
                _getThreadGroupSize(stage, pipeline->objectThreads);
                break;
            default: TL_UNREACHABLE_MSG("Unsupported graphics shader stage (Metal has no hull or domain shaders)"); break;
            }
        }

        NS::Error* error = nullptr;
        if (pipeline->mesh)
        {
            MTL::MeshRenderPipelineDescriptor* descriptor = MTL::MeshRenderPipelineDescriptor::alloc()->init();
            descriptor->setObjectFunction(functions[2]);
            descriptor->setMeshFunction(functions[0]);
            descriptor->setFragmentFunction(functions[1]);
            _setRenderTargets(descriptor, createInfo);
            pipeline->pipelineState = self->m_device->newRenderPipelineState(descriptor, MTL::PipelineOptionNone, nullptr, &error);
            descriptor->release();
        }
        else
        {
            // Vertex attributes are numbered across bindings, as Vulkan locations are.
            MTL::VertexDescriptor* vertexDescriptor = MTL::VertexDescriptor::alloc()->init();
            uint32_t attributeIndex = 0;
            for (uint32_t bindingIndex = 0; bindingIndex < createInfo.vertexBufferBindings.size(); ++bindingIndex)
            {
                const PipelineVertexBindingDesc& binding = createInfo.vertexBufferBindings[bindingIndex];
                MTL::VertexBufferLayoutDescriptor* layout = vertexDescriptor->layouts()->object(VertexBufferBaseIndex + bindingIndex);
                layout->setStride(binding.stride);
                layout->setStepFunction(binding.stepRate == PipelineVertexInputRate::PerInstance ? MTL::VertexStepFunctionPerInstance : MTL::VertexStepFunctionPerVertex);
                layout->setStepRate(1);
                for (const PipelineVertexAttributeDesc& attribute : binding.attributes)
                {
                    TL_ASSERT(attributeIndex < Limits::VertexAttributes && "Too many vertex attributes");
                    MTL::VertexAttributeDescriptor* attributeDesc = vertexDescriptor->attributes()->object(attributeIndex++);
                    attributeDesc->setFormat(_convertVertexFormat(attribute.format));
                    attributeDesc->setOffset(attribute.offset);
                    attributeDesc->setBufferIndex(VertexBufferBaseIndex + bindingIndex);
                }
            }

            MTL::RenderPipelineDescriptor* descriptor = MTL::RenderPipelineDescriptor::alloc()->init();
            descriptor->setVertexFunction(functions[0]);
            descriptor->setFragmentFunction(functions[1]);
            descriptor->setVertexDescriptor(vertexDescriptor);
            switch (createInfo.topologyMode)
            {
            case PipelineTopologyMode::Points:
                descriptor->setInputPrimitiveTopology(MTL::PrimitiveTopologyClassPoint);
                pipeline->primitiveType = MTL::PrimitiveTypePoint;
                break;
            case PipelineTopologyMode::Lines:
                descriptor->setInputPrimitiveTopology(MTL::PrimitiveTopologyClassLine);
                pipeline->primitiveType = MTL::PrimitiveTypeLine;
                break;
            case PipelineTopologyMode::Triangles:
                descriptor->setInputPrimitiveTopology(MTL::PrimitiveTopologyClassTriangle);
                pipeline->primitiveType = MTL::PrimitiveTypeTriangle;
                break;
            }
            _setRenderTargets(descriptor, createInfo);
            pipeline->pipelineState = self->m_device->newRenderPipelineState(descriptor, &error);
            descriptor->release();
            vertexDescriptor->release();
        }
        for (MTL::Function* function : functions)
        {
            if (function)
                function->release();
        }
        if (!pipeline->pipelineState)
            TL::LogError("RHI: failed to create graphics pipeline '{}': {}", createInfo.name ? createInfo.name : "", _describe(error));

        const PipelineDepthStencilStateDesc& depthStencil = createInfo.depthStencilState;
        MTL::DepthStencilDescriptor* depthStencilDesc = MTL::DepthStencilDescriptor::alloc()->init();
        depthStencilDesc->setDepthCompareFunction(depthStencil.depthTestEnable ? _convertCompareOp(depthStencil.compareOperator) : MTL::CompareFunctionAlways);
        depthStencilDesc->setDepthWriteEnabled(depthStencil.depthTestEnable && depthStencil.depthWriteEnable);
        _setLabel(depthStencilDesc, createInfo.name);
        pipeline->depthStencilState = self->m_device->newDepthStencilState(depthStencilDesc);
        depthStencilDesc->release();

        // RHI follows the D3D viewport convention, which Metal shares, so the winding isn't flipped.
        const PipelineRasterizerStateDesc& rasterizer = createInfo.rasterizationState;
        if (rasterizer.cullMode == PipelineRasterizerStateCullMode::FrontFace) pipeline->cullMode = MTL::CullModeFront;
        if (rasterizer.cullMode == PipelineRasterizerStateCullMode::BackFace) pipeline->cullMode = MTL::CullModeBack;
        pipeline->winding = rasterizer.frontFace == PipelineRasterizerStateFrontFace::CounterClockwise ? MTL::WindingCounterClockwise : MTL::WindingClockwise;
        pipeline->fillMode = rasterizer.fillMode == PipelineRasterizerStateFillMode::Line ? MTL::TriangleFillModeLines : MTL::TriangleFillModeFill;
        std::memcpy(pipeline->blendConstants, createInfo.colorBlendState.blendConstants, sizeof(pipeline->blendConstants));
        return pipeline;
    }

    inline static void destroyGraphicsPipeline(IDevice* self, GraphicsPipeline* handle)
    {
        auto* pipeline = (IGraphicsPipeline*)handle;
        const uint64_t frame = self->_frame();
        self->m_destroyQueue._push(frame, pipeline->pipelineState);
        self->m_destroyQueue._push(frame, pipeline->depthStencilState);
        TL::destructFrom(TL::Context::getDefaultAllocator(), pipeline);
    }

    inline static ComputePipeline* createComputePipeline(IDevice* self, const ComputePipelineCreateInfo& createInfo)
    {
        AutoreleaseScope autoreleaseScope;
        auto* pipeline = TL::constructFrom<IComputePipeline>(TL::Context::getDefaultAllocator());
        pipeline->layout = (IPipelineLayout*)createInfo.layout;
        _getThreadGroupSize(createInfo.computeShader, pipeline->threads);

        MTL::Function* function = _getFunction(createInfo.computeShader);
        MTL::ComputePipelineDescriptor* descriptor = MTL::ComputePipelineDescriptor::alloc()->init();
        descriptor->setComputeFunction(function);
        _setLabel(descriptor, createInfo.name);
        NS::Error* error = nullptr;
        pipeline->pipelineState = self->m_device->newComputePipelineState(descriptor, MTL::PipelineOptionNone, nullptr, &error);
        descriptor->release();
        if (function)
            function->release();
        if (!pipeline->pipelineState)
            TL::LogError("RHI: failed to create compute pipeline '{}': {}", createInfo.name ? createInfo.name : "", _describe(error));
        return pipeline;
    }

    inline static void destroyComputePipeline(IDevice* self, ComputePipeline* handle)
    {
        auto* pipeline = (IComputePipeline*)handle;
        self->m_destroyQueue._push(self->_frame(), pipeline->pipelineState);
        TL::destructFrom(TL::Context::getDefaultAllocator(), pipeline);
    }

    inline static RayTracingPipeline* createRayTracingPipeline(IDevice* self, const RayTracingPipelineCreateInfo& createInfo)
    {
        TL::LogError("RHI: ray tracing pipelines are not supported by the Metal backend");
        return nullptr;
    }

    inline static void destroyRayTracingPipeline(IDevice* self, RayTracingPipeline* handle) {}

    inline static void rayTracingPipelineGetShaderBindingTableEntry(IDevice* self, RayTracingPipeline* handle, uint32_t group, size_t size, void* dstHandle)
    {
        TL_UNREACHABLE_MSG("Ray tracing pipelines are not supported by the Metal backend");
    }

    inline static QueryPool* createQueryPool(IDevice* self, const QueryPoolCreateInfo& createInfo)
    {
        return TL::constructFrom<IQueryPool>(TL::Context::getDefaultAllocator());
    }

    inline static void destroyQueryPool(IDevice* self, QueryPool* handle)
    {
        TL::destructFrom(TL::Context::getDefaultAllocator(), (IQueryPool*)handle);
    }

    ////////////////////////////////////////////////////////////////////////////////////////////////////////////
    // Fence
    ////////////////////////////////////////////////////////////////////////////////////////////////////////////

    inline static Fence* createFence(IDevice* self, const FenceCreateInfo& createInfo)
    {
        auto* fence = TL::constructFrom<IFence>(TL::Context::getDefaultAllocator());
        fence->event = self->m_device->newSharedEvent();
        fence->event->setSignaledValue(createInfo.initialValue);
        _setLabel(fence->event, createInfo.name);
        return fence;
    }

    inline static void destroyFence(IDevice* self, Fence* handle)
    {
        auto* fence = (IFence*)handle;
        self->m_destroyQueue._push(self->_frame(), fence->event);
        TL::destructFrom(TL::Context::getDefaultAllocator(), fence);
    }

    inline static uint64_t fenceGetValue(IDevice* self, Fence* handle)
    {
        auto* fence = (IFence*)handle;
        return fence->event ? fence->event->signaledValue() : 0;
    }

    ////////////////////////////////////////////////////////////////////////////////////////////////////////////
    // Buffer
    ////////////////////////////////////////////////////////////////////////////////////////////////////////////

    // Resources are untracked: the RHI's barriers and the queue fence order them, not Metal's hazard tracking.
    inline static Buffer* createBuffer(IDevice* self, const BufferCreateInfo& createInfo)
    {
        auto* buffer = TL::constructFrom<IBuffer>(TL::Context::getDefaultAllocator());
        buffer->size = createInfo.byteSize;
        const NS::UInteger storage = (createInfo.usageFlags & BufferUsage::HostMapped) ? MTL::ResourceStorageModeShared : MTL::ResourceStorageModePrivate;
        buffer->buffer = self->m_device->newBuffer(std::max<NS::UInteger>(createInfo.byteSize, 4), MTL::ResourceOptions(storage | MTL::ResourceHazardTrackingModeUntracked));
        TL_ASSERT(buffer->buffer && "Failed to create a Metal buffer");
        buffer->address = buffer->buffer->gpuAddress();
        if (storage == MTL::ResourceStorageModeShared)
            buffer->mapped = (uint8_t*)buffer->buffer->contents();
        _setLabel(buffer->buffer, createInfo.name);
        _makeResident(self, buffer->buffer);
        return buffer;
    }

    inline static void destroyBuffer(IDevice* self, Buffer* handle)
    {
        auto* buffer = (IBuffer*)handle;
        self->m_destroyQueue._pushResident(self->_frame(), buffer->buffer);
        TL::destructFrom(TL::Context::getDefaultAllocator(), buffer);
    }

    inline static uint64_t bufferGetDeviceAddress(IDevice* self, Buffer* buffer)
    {
        return ((IBuffer*)buffer)->address;
    }

    inline static DeviceMemoryPtr bufferMap(IDevice* self, Buffer* _buffer, uint64_t offset, uint64_t sizeBytes)
    {
        auto* buffer = (IBuffer*)_buffer;
        TL_ASSERT(buffer->mapped && "Only HostMapped buffers can be mapped");
        return buffer->mapped ? buffer->mapped + offset : nullptr;
    }

    inline static void bufferUnmap(IDevice* self, Buffer* _buffer)
    {
        // Shared storage stays mapped.
    }

    inline static void bufferFlush(IDevice* self, Buffer* buffer, uint64_t offset, uint64_t sizeBytes)
    {
        // Shared storage is coherent on Apple GPUs; there is nothing to flush.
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

        const bool arrayed = createInfo.type != ImageType::Image3D && createInfo.arrayCount > 1;
        MTL::TextureType textureType = MTL::TextureType2D;
        switch (createInfo.type)
        {
        case ImageType::Image1D: textureType = arrayed ? MTL::TextureType1DArray : MTL::TextureType1D; break;
        case ImageType::Image2D:
            if (image->sampleCount > 1)
                textureType = arrayed ? MTL::TextureType2DMultisampleArray : MTL::TextureType2DMultisample;
            else
                textureType = arrayed ? MTL::TextureType2DArray : MTL::TextureType2D;
            break;
        case ImageType::Image3D: textureType = MTL::TextureType3D; break;
        case ImageType::None:    TL_UNREACHABLE(); break;
        }

        // Views may change the format (sRGB, stencil) or swizzle, which needs PixelFormatView.
        NS::UInteger usage = MTL::TextureUsageUnknown;
        if (createInfo.usageFlags & ImageUsage::ShaderResource) usage |= MTL::TextureUsageShaderRead | MTL::TextureUsagePixelFormatView;
        if (createInfo.usageFlags & ImageUsage::StorageResource) usage |= MTL::TextureUsageShaderWrite | MTL::TextureUsageShaderRead | MTL::TextureUsagePixelFormatView;
        if (createInfo.usageFlags & (ImageUsage::Color | ImageUsage::DepthStencil)) usage |= MTL::TextureUsageRenderTarget;

        MTL::TextureDescriptor* descriptor = MTL::TextureDescriptor::alloc()->init();
        descriptor->setTextureType(textureType);
        descriptor->setPixelFormat(_convertFormat(createInfo.format));
        descriptor->setWidth(createInfo.size.width);
        descriptor->setHeight(createInfo.type == ImageType::Image1D ? 1 : createInfo.size.height);
        descriptor->setDepth(createInfo.type == ImageType::Image3D ? createInfo.size.depth : 1);
        descriptor->setMipmapLevelCount(createInfo.mipLevels);
        descriptor->setSampleCount(image->sampleCount);
        descriptor->setArrayLength(arrayed ? createInfo.arrayCount : 1);
        descriptor->setUsage(MTL::TextureUsage(usage));
        descriptor->setStorageMode(MTL::StorageModePrivate);
        descriptor->setHazardTrackingMode(MTL::HazardTrackingModeUntracked);
        image->texture = self->m_device->newTexture(descriptor);
        descriptor->release();
        TL_ASSERT(image->texture && "Failed to create a Metal texture");
        _setLabel(image->texture, createInfo.name);
        _makeResident(self, image->texture);
        return image;
    }

    inline static void destroyImage(IDevice* self, Image* handle)
    {
        auto* image = (IImage*)handle;
        self->m_destroyQueue._pushResident(self->_frame(), image->texture);
        TL::destructFrom(TL::Context::getDefaultAllocator(), image);
    }

    inline static MTL::TextureSwizzle _convertSwizzle(ComponentSwizzle component, MTL::TextureSwizzle identity)
    {
        switch (component)
        {
        case ComponentSwizzle::Zero: return MTL::TextureSwizzleZero;
        case ComponentSwizzle::One:  return MTL::TextureSwizzleOne;
        case ComponentSwizzle::R:    return MTL::TextureSwizzleRed;
        case ComponentSwizzle::G:    return MTL::TextureSwizzleGreen;
        case ComponentSwizzle::B:    return MTL::TextureSwizzleBlue;
        case ComponentSwizzle::A:    return MTL::TextureSwizzleAlpha;
        default:                     return identity;
        }
    }

    inline static ImageView* createImageView(IDevice* self, const ImageViewCreateInfo& createInfo)
    {
        auto* imageView = TL::constructFrom<IImageView>(TL::Context::getDefaultAllocator());
        auto* image = (IImage*)createInfo.image;
        TL_ASSERT(image && "ImageViewCreateInfo::image is null");

        imageView->image = image;
        imageView->format = createInfo.format == Format::Unknown ? image->format : createInfo.format;

        // Replace the "all" sentinels with real counts and mask the aspects to what the image has.
        imageView->subresource = createInfo.subresource;
        if (imageView->subresource.mipLevelCount == AllMipLevels)
            imageView->subresource.mipLevelCount = image->subresources.mipLevelCount - imageView->subresource.mipBase;
        if (imageView->subresource.arrayCount == AllLayers)
            imageView->subresource.arrayCount = image->subresources.arrayCount - imageView->subresource.arrayBase;
        imageView->subresource.imageAspects &= image->subresources.imageAspects;

        ImageViewType viewType = createInfo.viewType;
        if (viewType == ImageViewType::None)
        {
            switch (image->type)
            {
            case ImageType::Image1D: viewType = imageView->subresource.arrayCount == 1 ? ImageViewType::View1D : ImageViewType::View1DArray; break;
            case ImageType::Image2D: viewType = imageView->subresource.arrayCount == 1 ? ImageViewType::View2D : ImageViewType::View2DArray; break;
            case ImageType::Image3D: viewType = ImageViewType::View3D; break;
            case ImageType::None:    TL_UNREACHABLE(); break;
            }
        }

        const bool multisampled = image->sampleCount > 1;
        MTL::TextureType textureType = MTL::TextureType2D;
        switch (viewType)
        {
        case ImageViewType::View1D:       textureType = MTL::TextureType1D; break;
        case ImageViewType::View1DArray:  textureType = MTL::TextureType1DArray; break;
        case ImageViewType::View2D:       textureType = multisampled ? MTL::TextureType2DMultisample : MTL::TextureType2D; break;
        case ImageViewType::View2DArray:  textureType = multisampled ? MTL::TextureType2DMultisampleArray : MTL::TextureType2DArray; break;
        case ImageViewType::View3D:       textureType = MTL::TextureType3D; break;
        case ImageViewType::CubeMap:      textureType = MTL::TextureTypeCube; break;
        case ImageViewType::CubeMapArray: textureType = MTL::TextureTypeCubeArray; break;
        case ImageViewType::None:         TL_UNREACHABLE(); break;
        }

        // A stencil view of a depth-stencil image reads the stencil plane through the X32_Stencil8 format.
        MTL::PixelFormat pixelFormat = _convertFormat(imageView->format);
        if ((imageView->subresource.imageAspects & ImageAspect::DepthStencil) == ImageAspect::Stencil)
            pixelFormat = MTL::PixelFormatX32_Stencil8;

        const ImageSubresourceRange& range = imageView->subresource;
        const ComponentMapping& components = createInfo.components;
        const MTL::TextureSwizzleChannels swizzle(
            _convertSwizzle(components.r, MTL::TextureSwizzleRed),
            _convertSwizzle(components.g, MTL::TextureSwizzleGreen),
            _convertSwizzle(components.b, MTL::TextureSwizzleBlue),
            _convertSwizzle(components.a, MTL::TextureSwizzleAlpha));
        imageView->texture = image->texture->newTextureView(pixelFormat, textureType, NS::Range(range.mipBase, range.mipLevelCount), NS::Range(range.arrayBase, image->type == ImageType::Image3D ? 1 : range.arrayCount), swizzle);
        TL_ASSERT(imageView->texture && "Failed to create a Metal texture view");
        _setLabel(imageView->texture, createInfo.name);
        return imageView;
    }

    inline static void destroyImageView(IDevice* self, ImageView* handle)
    {
        auto* imageView = (IImageView*)handle;
        self->m_destroyQueue._push(self->_frame(), imageView->texture);
        TL::destructFrom(TL::Context::getDefaultAllocator(), imageView);
    }

    ////////////////////////////////////////////////////////////////////////////////////////////////////////////
    // Sampler
    ////////////////////////////////////////////////////////////////////////////////////////////////////////////

    // MTLSamplerDescriptor has no LOD bias, so mipLodBias is ignored.
    inline static Sampler* createSampler(IDevice* self, const SamplerCreateInfo& createInfo)
    {
        auto* sampler = TL::constructFrom<ISampler>(TL::Context::getDefaultAllocator());
        auto filter = [](SamplerFilter filter)
        {
            return filter == SamplerFilter::Linear ? MTL::SamplerMinMagFilterLinear : MTL::SamplerMinMagFilterNearest;
        };
        auto addressMode = [](SamplerAddressMode mode)
        {
            return mode == SamplerAddressMode::Clamp ? MTL::SamplerAddressModeClampToEdge : MTL::SamplerAddressModeRepeat;
        };
        MTL::SamplerDescriptor* descriptor = MTL::SamplerDescriptor::alloc()->init();
        descriptor->setMinFilter(filter(createInfo.filterMin));
        descriptor->setMagFilter(filter(createInfo.filterMag));
        descriptor->setMipFilter(createInfo.filterMip == SamplerFilter::Linear ? MTL::SamplerMipFilterLinear : MTL::SamplerMipFilterNearest);
        descriptor->setSAddressMode(addressMode(createInfo.addressU));
        descriptor->setTAddressMode(addressMode(createInfo.addressV));
        descriptor->setRAddressMode(addressMode(createInfo.addressW));
        descriptor->setLodMinClamp(createInfo.minLod);
        descriptor->setLodMaxClamp(createInfo.maxLod);
        if (createInfo.compare != CompareOperator::Undefined)
            descriptor->setCompareFunction(_convertCompareOp(createInfo.compare));
        descriptor->setSupportArgumentBuffers(true);
        _setLabel(descriptor, createInfo.name);
        sampler->sampler = self->m_device->newSamplerState(descriptor);
        descriptor->release();
        return sampler;
    }

    inline static void destroySampler(IDevice* self, Sampler* handle)
    {
        auto* sampler = (ISampler*)handle;
        self->m_destroyQueue._push(self->_frame(), sampler->sampler);
        TL::destructFrom(TL::Context::getDefaultAllocator(), sampler);
    }

    ////////////////////////////////////////////////////////////////////////////////////////////////////////////
    // Acceleration structures
    ////////////////////////////////////////////////////////////////////////////////////////////////////////////

    // TODO: Metal acceleration structures (MTLPrimitiveAccelerationStructureDescriptor and friends), usable from
    // compute shaders; RHI's geometry takes device addresses and Vulkan-layout instances, which Metal doesn't.
    inline static AccelerationStructure* createAccelerationStructure(IDevice* self, const AccelerationStructureCreateInfo& createInfo)
    {
        TL::LogError("RHI: acceleration structures are not supported by the Metal backend");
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

    ////////////////////////////////////////////////////////////////////////////////////////////////////////////
    // Swapchain
    ////////////////////////////////////////////////////////////////////////////////////////////////////////////

    inline static Swapchain* createSwapchain(IDevice* self, const SwapchainCreateInfo& createInfo)
    {
        TL_ASSERT(createInfo.metalLayer.layer && "The Metal backend presents to SwapchainCreateInfo::metalLayer");
        auto* swapchain = TL::constructFrom<ISwapchain>(TL::Context::getDefaultAllocator());
        swapchain->m_layer = ((CA::MetalLayer*)createInfo.metalLayer.layer)->retain();
        swapchain->m_layer->setDevice(self->m_device);
        swapchain->m_view.image = &swapchain->m_image;
        // The layer is configured by the first ConfigureSwapchain, which knows the size and format.
        return swapchain;
    }

    inline static void destroySwapchain(IDevice* self, Swapchain* handle)
    {
        auto* swapchain = (ISwapchain*)handle;
        const uint64_t frame = self->_frame();
        self->m_destroyQueue._push(frame, swapchain->m_drawable);
        self->m_destroyQueue._push(frame, swapchain->m_layer);
        TL::destructFrom(TL::Context::getDefaultAllocator(), swapchain);
    }

    inline static uint32_t swapchainGetImagesCount(IDevice* self, Swapchain* swapchain)
    {
        return ((ISwapchain*)swapchain)->m_configuration.imageCount;
    }

    // nextDrawable blocks until a drawable is free, so the acquire fence never needs a wait.
    inline static SwapchainAcquireResult swapchainAcquireImage(IDevice* self, Swapchain* _swapchain)
    {
        auto* swapchain = (ISwapchain*)_swapchain;
        AutoreleaseScope autoreleaseScope;
        if (swapchain->m_drawable)
            swapchain->m_drawable->release(); // acquired but never presented
        swapchain->m_drawable = swapchain->m_layer->nextDrawable();
        if (!swapchain->m_drawable)
            return {};
        swapchain->m_drawable->retain();

        MTL::Texture* texture = swapchain->m_drawable->texture();
        swapchain->m_image.texture = texture;
        swapchain->m_image.type = ImageType::Image2D;
        swapchain->m_image.size = {(uint32_t)texture->width(), (uint32_t)texture->height(), 1};
        swapchain->m_image.format = swapchain->m_configuration.format;
        swapchain->m_image.subresources = {ImageAspect::Color, 0, 1, 0, 1};
        swapchain->m_view.texture = texture;
        swapchain->m_view.format = swapchain->m_configuration.format;
        swapchain->m_view.subresource = {ImageAspect::Color, 0, 1, 0, 1};
        return {&swapchain->m_image, &swapchain->m_view, &swapchain->m_acquireFence};
    }

    // CAMetalLayer has no RGBA8 drawables: use BGRA8.
    inline static SurfaceCapabilities swapchainGetSurfaceCapabilities(IDevice* self, Swapchain* swapchain)
    {
        SurfaceCapabilities capabilities{
            .minImageSize = {1, 1},
            .maxImageSize = {16384, 16384},
            .minImageCount = 2,
            .maxImageCount = Limits::SwapchainImages,
            .usages = ImageUsage::Color | ImageUsage::ShaderResource | ImageUsage::StorageResource | ImageUsage::CopySrc | ImageUsage::CopyDst,
            .presentModes = SwapchainPresentMode::Fifo,
            .alphaModes = SwapchainAlphaMode::None,
            .formats = {},
        };
#if TARGET_OS_OSX
        capabilities.presentModes |= SwapchainPresentMode::Immediate;
#endif
        for (Format format : {Format::BGRA8_UNORM, Format::SBGRA8_UNORM, Format::R10G10B10A2_UNORM, Format::RGBA16_FLOAT})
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

        CA::MetalLayer* layer = swapchain->m_layer;
        layer->setPixelFormat(_convertFormat(configInfo.format));
        layer->setDrawableSize(CGSize{(CGFloat)width, (CGFloat)height});
        layer->setMaximumDrawableCount(imageCount);
        // Drawables that are only rendered to can skip the layout shader and copy access need.
        layer->setFramebufferOnly(!(configInfo.imageUsage & (ImageUsage::ShaderResource | ImageUsage::StorageResource | ImageUsage::CopySrc | ImageUsage::CopyDst)));
#if TARGET_OS_OSX
        layer->setDisplaySyncEnabled(configInfo.presentMode != SwapchainPresentMode::Immediate);
#endif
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
        commandPool->queue = self->_getQueue(createInfo.queue);
        return commandPool;
    }

    inline static void destroyCommandPool(IDevice* self, CommandPool* handle)
    {
        auto* commandPool = (ICommandPool*)handle;
        const uint64_t frame = self->_frame();
        for (ICommandList* commandList : commandPool->commandLists)
        {
            self->m_destroyQueue._push(frame, commandList->commandBuffer);
            TL::destructFrom(TL::Context::getDefaultAllocator(), commandList);
        }
        for (MTL::Buffer* block : commandPool->transientBlocks)
            self->m_destroyQueue._pushResident(frame, block);
        TL::destructFrom(TL::Context::getDefaultAllocator(), commandPool);
    }

    // Like Vulkan pool resets, only valid once the GPU is done with the pool's lists.
    inline static void commandPoolReset(ICommandPool* self)
    {
        self->used = 0;
        self->transientBlock = 0;
        self->transientOffset = 0;
    }

    inline static CommandList* commandPoolAllocate(ICommandPool* self)
    {
        if (self->used < self->commandLists.size())
            return self->commandLists[self->used++];

        TL_ASSERT(self->commandLists.size() + 1 <= Limits::CommandListsPerPool && "Command-pool command-list capacity exceeded");
        auto* commandList = TL::constructFrom<ICommandList>(TL::Context::getDefaultAllocator());
        commandList->device = self->device;
        commandList->pool = self;
        commandList->queue = self->queue;
        self->commandLists.push_back(commandList);
        self->used++;
        return commandList;
    }

    ////////////////////////////////////////////////////////////////////////////////////////////////////////////
    // Command list
    ////////////////////////////////////////////////////////////////////////////////////////////////////////////

    struct TransientAllocation
    {
        MTL::Buffer* buffer = nullptr;
        uint64_t     offset = 0;
        uint8_t*     data   = nullptr;
    };

    inline static TransientAllocation _allocateTransient(ICommandList* self, uint64_t size)
    {
        ICommandPool* pool = self->pool;
        size = (size + ArgumentAlignment - 1) & ~uint64_t(ArgumentAlignment - 1);
        TL_ASSERT(size <= Limits::TransientBlockSize && "Bind group too large for a transient block");
        if (pool->transientBlock < pool->transientBlocks.size() && pool->transientOffset + size > Limits::TransientBlockSize)
        {
            pool->transientBlock++;
            pool->transientOffset = 0;
        }
        if (pool->transientBlock == pool->transientBlocks.size())
        {
            // Made resident now; the residency set is committed by the submit that uses it.
            MTL::Buffer* block = self->device->m_device->newBuffer(Limits::TransientBlockSize, MTL::ResourceOptions(MTL::ResourceStorageModeShared | MTL::ResourceHazardTrackingModeUntracked));
            _setLabel(block, "RHI transient arguments");
            _makeResident(self->device, block);
            pool->transientBlocks.push_back(block);
        }
        MTL::Buffer* block = pool->transientBlocks[pool->transientBlock];
        const uint64_t offset = pool->transientOffset;
        pool->transientOffset += size;
        return {block, offset, (uint8_t*)block->contents() + offset};
    }

    // Every encoder waits on the queue fence and updates it when it ends, so encoders (across command buffers too)
    // run one after another, in submission order; RHI barriers between encoders then need nothing more.
    inline static void _endEncoder(ICommandList* self)
    {
        if (!self->encoder)
            return;
        for (; self->encoderMarkers != 0; --self->encoderMarkers)
            self->encoder->popDebugGroup();
        MTL::Fence* fence = self->queue->m_fence;
        switch (self->pass)
        {
        case PassType::Render:   ((MTL::RenderCommandEncoder*)self->encoder)->updateFence(fence, MTL::RenderStageFragment); break;
        case PassType::Compute:  ((MTL::ComputeCommandEncoder*)self->encoder)->updateFence(fence); break;
        case PassType::Transfer: ((MTL::BlitCommandEncoder*)self->encoder)->updateFence(fence); break;
        }
        self->encoder->endEncoding();
        self->encoder->release();
        self->encoder = nullptr;
        self->pass = PassType::Transfer;
    }

    inline static MTL::BlitCommandEncoder* _useBlitEncoder(ICommandList* self)
    {
        if (self->encoder)
            return (MTL::BlitCommandEncoder*)self->encoder;
        AutoreleaseScope autoreleaseScope;
        MTL::BlitCommandEncoder* encoder = self->commandBuffer->blitCommandEncoder()->retain();
        encoder->waitForFence(self->queue->m_fence);
        self->encoder = encoder;
        return encoder;
    }

    // Graphics state belongs to a render pass; compute and ray tracing state to a compute pass.
    inline static bool _matchesPass(const ICommandList* self, BindPoint bindPoint)
    {
        return self->pass == (bindPoint == BindPoint::Graphics ? PassType::Render : PassType::Compute);
    }

    inline static void _setBindGroup(ICommandList* self, uint32_t setIndex, MTL::Buffer* buffer, uint64_t offset)
    {
        TL_ASSERT(setIndex < Limits::BindGroupsPerPipeline && "Bind group index exceeds Limits::BindGroupsPerPipeline");
        if (self->pass == PassType::Render)
        {
            auto* encoder = (MTL::RenderCommandEncoder*)self->encoder;
            encoder->setVertexBuffer(buffer, offset, setIndex);
            encoder->setFragmentBuffer(buffer, offset, setIndex);
            encoder->setObjectBuffer(buffer, offset, setIndex);
            encoder->setMeshBuffer(buffer, offset, setIndex);
        }
        else
        {
            ((MTL::ComputeCommandEncoder*)self->encoder)->setBuffer(buffer, offset, setIndex);
        }
    }

    inline static void cmdBegin(ICommandList* self)
    {
        AutoreleaseScope autoreleaseScope;
        if (self->commandBuffer)
            self->commandBuffer->release();
        self->commandBuffer = self->queue->m_queue->commandBuffer()->retain();
        if constexpr (RHI_DEBUG)
        {
            self->commandBuffer->addCompletedHandler([](MTL::CommandBuffer* commandBuffer)
            {
                if (commandBuffer->status() == MTL::CommandBufferStatusError)
                    TL::LogError("RHI: Metal command buffer failed: {}", _describe(commandBuffer->error()));
            });
        }

        IDevice* device = self->device;
        ICommandPool* pool = self->pool;
        IQueue* queue = self->queue;
        MTL::CommandBuffer* commandBuffer = self->commandBuffer;
        *self = ICommandList{};
        self->device = device;
        self->pool = pool;
        self->queue = queue;
        self->commandBuffer = commandBuffer;
    }

    inline static void cmdEnd(ICommandList* self)
    {
        TL_ASSERT(self->pass == PassType::Transfer && "End with a render or compute pass still open");
        _endEncoder(self);
        for (; self->commandBufferMarkers != 0; --self->commandBufferMarkers)
            self->commandBuffer->popDebugGroup();
    }

    // Markers inside a pass go on its encoder; others go on the command buffer, closing the blit encoder first so
    // groups never straddle one.
    inline static void cmdPushDebugMarker(ICommandList* self, const char* name, uint32_t bgra)
    {
        NS::String* label = _makeString(name);
        if (self->pass != PassType::Transfer)
        {
            self->encoder->pushDebugGroup(label);
            self->encoderMarkers++;
        }
        else
        {
            _endEncoder(self);
            self->commandBuffer->pushDebugGroup(label);
            self->commandBufferMarkers++;
        }
        label->release();
    }

    inline static void cmdPopDebugMarker(ICommandList* self)
    {
        if (self->encoderMarkers != 0)
        {
            self->encoder->popDebugGroup();
            self->encoderMarkers--;
        }
        else if (self->commandBufferMarkers != 0)
        {
            TL_ASSERT(self->pass == PassType::Transfer && "PopDebugMarker inside a pass pops a marker pushed outside it");
            _endEncoder(self);
            self->commandBuffer->popDebugGroup();
            self->commandBufferMarkers--;
        }
    }

    inline static void cmdInsertDebugMarker(ICommandList* self, const char* name, uint32_t bgra)
    {
        if (!self->encoder)
            return; // command buffers have no signposts
        NS::String* label = _makeString(name);
        self->encoder->insertDebugSignpost(label);
        label->release();
    }

    // Encoders are already ordered by the queue fence (see _endEncoder), so only barriers within a pass act.
    inline static void cmdAddPipelineBarrier(ICommandList* self, TL::Span<const BarrierInfo> barriers, TL::Span<const ImageBarrierInfo> imageBarriers, TL::Span<const BufferBarrierInfo> bufferBarriers)
    {
        if (barriers.empty() && imageBarriers.empty() && bufferBarriers.empty())
            return;
        switch (self->pass)
        {
        case PassType::Transfer: _endEncoder(self); break; // blit encoders have no memory barriers
        case PassType::Compute:
            ((MTL::ComputeCommandEncoder*)self->encoder)->memoryBarrier(MTL::BarrierScope(MTL::BarrierScopeBuffers | MTL::BarrierScopeTextures));
            break;
        case PassType::Render:
            {
                const auto stages = MTL::RenderStages(MTL::RenderStageVertex | MTL::RenderStageFragment);
                ((MTL::RenderCommandEncoder*)self->encoder)->memoryBarrier(MTL::BarrierScope(MTL::BarrierScopeBuffers | MTL::BarrierScopeTextures), stages, stages);
                break;
            }
        }
    }

    inline static MTL::LoadAction _convertLoadOp(LoadOperation op)
    {
        switch (op)
        {
        case LoadOperation::DontCare: return MTL::LoadActionDontCare;
        case LoadOperation::Load:     return MTL::LoadActionLoad;
        case LoadOperation::Discard:  return MTL::LoadActionClear; // RHI's Discard clears
        }
        return MTL::LoadActionDontCare;
    }

    inline static MTL::StoreAction _convertStoreOp(StoreOperation op)
    {
        return op == StoreOperation::Store ? MTL::StoreActionStore : MTL::StoreActionDontCare;
    }

    inline static void cmdBeginRenderPass(ICommandList* self, const RenderPassBeginInfo& beginInfo)
    {
        TL_ASSERT(self->pass == PassType::Transfer && "BeginRenderPass inside another pass");
        TL_ASSERT(beginInfo.colorAttachments.size() <= Limits::ColorAttachments && "Too many color attachments");
        _endEncoder(self);
        AutoreleaseScope autoreleaseScope;
        MTL::RenderPassDescriptor* descriptor = MTL::RenderPassDescriptor::alloc()->init();
        const uint32_t width = beginInfo.offset.x + beginInfo.size.width;
        const uint32_t height = beginInfo.offset.y + beginInfo.size.height;

        for (uint32_t index = 0; index < beginInfo.colorAttachments.size(); ++index)
        {
            const ColorAttachment& attachment = beginInfo.colorAttachments[index];
            auto* view = (IImageView*)attachment.view;
            MTL::RenderPassColorAttachmentDescriptor* color = descriptor->colorAttachments()->object(index);
            color->setTexture(view->texture);
            color->setLoadAction(_convertLoadOp(attachment.loadOp));
            const FormatInfo& formatInfo = getFormatInfo(view->format);
            if (formatInfo.type == FormatType::Integer)
            {
                const ClearValue& clear = attachment.clearValue;
                color->setClearColor(formatInfo.isSigned ? MTL::ClearColor(clear.i32.r, clear.i32.g, clear.i32.b, clear.i32.a) : MTL::ClearColor(clear.u32.r, clear.u32.g, clear.u32.b, clear.u32.a));
            }
            else
            {
                const ColorF32& clear = attachment.clearValue.f32;
                color->setClearColor(MTL::ClearColor(clear.r, clear.g, clear.b, clear.a));
            }

            // Metal resolves color by averaging only.
            if (attachment.resolveMode != ResolveMode::None && attachment.resolveView)
            {
                color->setResolveTexture(((IImageView*)attachment.resolveView)->texture);
                color->setStoreAction(attachment.storeOp == StoreOperation::Store ? MTL::StoreActionStoreAndMultisampleResolve : MTL::StoreActionMultisampleResolve);
            }
            else
            {
                color->setStoreAction(_convertStoreOp(attachment.storeOp));
            }
        }

        // Depth-stencil images attach both planes, whatever the view's aspects, so they match the pipeline formats.
        // The image's own texture is attached: a stencil view's format can't be a depth attachment.
        const DepthStencilAttachment& depthAttachment = beginInfo.depthStencilAttachment;
        if (auto* depthView = (IImageView*)depthAttachment.view)
        {
            const FormatInfo& formatInfo = getFormatInfo(depthView->image->format);
            MTL::Texture* texture = depthView->image->texture;
            if (formatInfo.hasDepth)
            {
                MTL::RenderPassDepthAttachmentDescriptor* depth = descriptor->depthAttachment();
                depth->setTexture(texture);
                depth->setLevel(depthView->subresource.mipBase);
                depth->setSlice(depthView->subresource.arrayBase);
                depth->setLoadAction(_convertLoadOp(depthAttachment.depthLoadOp));
                depth->setStoreAction(_convertStoreOp(depthAttachment.depthStoreOp));
                depth->setClearDepth(depthAttachment.clearValue.depthValue);
            }
            if (formatInfo.hasStencil)
            {
                MTL::RenderPassStencilAttachmentDescriptor* stencil = descriptor->stencilAttachment();
                stencil->setTexture(texture);
                stencil->setLevel(depthView->subresource.mipBase);
                stencil->setSlice(depthView->subresource.arrayBase);
                stencil->setLoadAction(_convertLoadOp(depthAttachment.stencilLoadOp));
                stencil->setStoreAction(_convertStoreOp(depthAttachment.stencilStoreOp));
                stencil->setClearStencil(depthAttachment.clearValue.stencilValue);
            }
        }
        if (beginInfo.colorAttachments.empty() && !depthAttachment.view)
        {
            descriptor->setRenderTargetWidth(width);
            descriptor->setRenderTargetHeight(height);
        }

        MTL::RenderCommandEncoder* encoder = self->commandBuffer->renderCommandEncoder(descriptor)->retain();
        descriptor->release();
        encoder->waitForFence(self->queue->m_fence, MTL::RenderStages(MTL::RenderStageVertex | MTL::RenderStageObject | MTL::RenderStageMesh));
        self->encoder = encoder;
        self->pass = PassType::Render;
        self->render = {.width = width, .height = height};
        self->pushConstantSize = 0;
    }

    inline static void cmdEndRenderPass(ICommandList* self)
    {
        TL_ASSERT(self->pass == PassType::Render && "EndRenderPass without a render pass");
        _endEncoder(self);
    }

    inline static void cmdBeginComputePass(ICommandList* self, const ComputePassBeginInfo& beginInfo)
    {
        TL_ASSERT(self->pass == PassType::Transfer && "BeginComputePass inside another pass");
        _endEncoder(self);
        AutoreleaseScope autoreleaseScope;
        MTL::ComputeCommandEncoder* encoder = self->commandBuffer->computeCommandEncoder(MTL::DispatchTypeConcurrent)->retain();
        encoder->waitForFence(self->queue->m_fence);
        _setLabel(encoder, beginInfo.name);
        self->encoder = encoder;
        self->pass = PassType::Compute;
        self->compute = {};
        self->pushConstantSize = 0;
    }

    inline static void cmdEndComputePass(ICommandList* self)
    {
        TL_ASSERT(self->pass == PassType::Compute && "EndComputePass without a compute pass");
        _endEncoder(self);
    }

    inline static void cmdBeginConditionalCommands(ICommandList* self, const BufferBindingInfo& conditionBuffer, bool inverted)
    {
        // Metal has no predication; the commands always run.
    }

    inline static void cmdEndConditionalCommands(ICommandList* self)
    {
        // Metal has no predication; the commands always run.
    }

    inline static void cmdExecute(ICommandList* self, TL::Span<const CommandList*> commandLists)
    {
        // Indirect command buffers can't carry what a Vulkan secondary command buffer can (barriers, passes).
        TL_UNREACHABLE_MSG("CommandList::Execute is not supported by the Metal backend");
    }

    inline static void cmdBindPipelineLayout(ICommandList* self, BindPoint bindPoint, const PipelineLayout* pipelineLayout)
    {
        TL_ASSERT(_matchesPass(self, bindPoint) && "BindPipelineLayout outside a pass of its bind point");
        (self->pass == PassType::Render ? self->render.layout : self->compute.layout) = (IPipelineLayout*)pipelineLayout;
    }

    // setBytes replaces the whole block, so the block is kept here and resent at the layout's size.
    inline static void cmdSetPushConstants(ICommandList* self, BindPoint bindPoint, uint32_t offset, TL::Block content)
    {
        TL_ASSERT(_matchesPass(self, bindPoint) && "SetPushConstants outside a pass of its bind point");
        TL_ASSERT(offset + content.size <= Limits::PushConstantSize && "Push constants exceed Limits::PushConstantSize");
        std::memcpy(self->pushConstants + offset, content.ptr, content.size);
        const IPipelineLayout* layout = self->pass == PassType::Render ? self->render.layout : self->compute.layout;
        self->pushConstantSize = (uint16_t)std::max<uint64_t>({self->pushConstantSize, offset + content.size, layout ? layout->pushConstantSize : 0u});
        if (self->pass == PassType::Render)
        {
            auto* encoder = (MTL::RenderCommandEncoder*)self->encoder;
            encoder->setVertexBytes(self->pushConstants, self->pushConstantSize, PushConstantBufferIndex);
            encoder->setFragmentBytes(self->pushConstants, self->pushConstantSize, PushConstantBufferIndex);
            encoder->setObjectBytes(self->pushConstants, self->pushConstantSize, PushConstantBufferIndex);
            encoder->setMeshBytes(self->pushConstants, self->pushConstantSize, PushConstantBufferIndex);
        }
        else
        {
            ((MTL::ComputeCommandEncoder*)self->encoder)->setBytes(self->pushConstants, self->pushConstantSize, PushConstantBufferIndex);
        }
    }

    // The group's entries are written into the pool's transient blocks.
    inline static void cmdPushBindGroup(ICommandList* self, BindPoint bindPoint, uint32_t firstGroup, TL::Span<const BindGroupUpdateInfo> updateInfos)
    {
        TL_ASSERT(_matchesPass(self, bindPoint) && "PushBindGroup outside a pass of its bind point");
        const IPipelineLayout* pipelineLayout = self->pass == PassType::Render ? self->render.layout : self->compute.layout;
        TL_ASSERT(pipelineLayout && "PushBindGroup without a pipeline layout");
        const IBindGroupLayout* layout = pipelineLayout->layouts[firstGroup];
        const uint64_t size = std::max<uint64_t>(uint64_t(layout->entryCount) * ArgumentEntrySize, ArgumentEntrySize);
        const TransientAllocation allocation = _allocateTransient(self, size);
        std::memset(allocation.data, 0, size);
        for (const BindGroupUpdateInfo& updateInfo : updateInfos)
            _writeArguments(layout, (uint64_t*)allocation.data, updateInfo);
        _setBindGroup(self, firstGroup, allocation.buffer, allocation.offset);
    }

    // Argument entries hold absolute addresses, so a group bound with dynamic offsets is bound from a transient
    // copy with the offsets added to its dynamic entries.
    inline static void cmdSetBindGroups(ICommandList* self, BindPoint bindPoint, TL::Span<const BindGroupBindingInfo> bindGroups)
    {
        TL_ASSERT(_matchesPass(self, bindPoint) && "SetBindGroups outside a pass of its bind point");
        IDevice* device = self->device;
        for (uint32_t setIndex = 0; setIndex < bindGroups.size(); ++setIndex)
        {
            auto* bindGroup = (IBindGroup*)bindGroups[setIndex].bindGroup;
            if (!bindGroup || bindGroup->entryCount == 0)
                continue;
            const TL::Span<const uint32_t> dynamicOffsets = bindGroups[setIndex].dynamicOffsets;
            const auto& dynamicEntries = bindGroup->layout->dynamicEntries;
            if (dynamicOffsets.empty() || dynamicEntries.empty())
            {
                _setBindGroup(self, setIndex, device->m_arguments, bindGroup->_offset());
                continue;
            }
            const uint64_t size = uint64_t(bindGroup->entryCount) * ArgumentEntrySize;
            const TransientAllocation allocation = _allocateTransient(self, size);
            std::memcpy(allocation.data, device->m_argumentData + bindGroup->_offset(), size);
            auto* entries = (uint64_t*)allocation.data;
            for (size_t index = 0; index < dynamicEntries.size() && index < dynamicOffsets.size(); ++index)
                entries[dynamicEntries[index]] += dynamicOffsets[index];
            _setBindGroup(self, setIndex, allocation.buffer, allocation.offset);
        }
    }

    inline static void cmdBindGraphicsPipeline(ICommandList* self, const GraphicsPipeline* pipelineState)
    {
        TL_ASSERT(self->pass == PassType::Render && "BindGraphicsPipeline outside a render pass");
        auto* pipeline = (const IGraphicsPipeline*)pipelineState;
        if (!pipeline)
            return;
        auto* encoder = (MTL::RenderCommandEncoder*)self->encoder;
        encoder->setRenderPipelineState(pipeline->pipelineState);
        encoder->setDepthStencilState(pipeline->depthStencilState);
        encoder->setCullMode(MTL::CullMode(pipeline->cullMode));
        encoder->setFrontFacingWinding(MTL::Winding(pipeline->winding));
        encoder->setTriangleFillMode(MTL::TriangleFillMode(pipeline->fillMode));
        encoder->setBlendColor(pipeline->blendConstants[0], pipeline->blendConstants[1], pipeline->blendConstants[2], pipeline->blendConstants[3]);
        self->render.pipeline = pipeline;
        self->render.layout = pipeline->layout;
    }

    inline static void cmdBindComputePipeline(ICommandList* self, const ComputePipeline* pipelineState)
    {
        TL_ASSERT(self->pass == PassType::Compute && "BindComputePipeline outside a compute pass");
        auto* pipeline = (const IComputePipeline*)pipelineState;
        if (!pipeline)
            return;
        ((MTL::ComputeCommandEncoder*)self->encoder)->setComputePipelineState(pipeline->pipelineState);
        self->compute.pipeline = pipeline;
        self->compute.layout = pipeline->layout;
    }

    inline static void cmdBindRayTracingPipeline(ICommandList* self, const RayTracingPipeline* pipelineState)
    {
        TL_UNREACHABLE_MSG("Ray tracing pipelines are not supported by the Metal backend");
    }

    // RHI follows the D3D viewport convention, which Metal shares, so unlike Vulkan there is no flip.
    inline static void cmdSetViewport(ICommandList* self, float offsetX, float offsetY, float width, float height, float minDepth, float maxDepth)
    {
        TL_ASSERT(self->pass == PassType::Render && "SetViewport outside a render pass");
        ((MTL::RenderCommandEncoder*)self->encoder)->setViewport(MTL::Viewport{offsetX, offsetY, width, height, minDepth, maxDepth});
    }

    // Metal rejects scissors that leave the render target, so they are clamped to it.
    inline static void cmdSetScissor(ICommandList* self, int32_t offsetX, int32_t offsetY, uint32_t width, uint32_t height)
    {
        TL_ASSERT(self->pass == PassType::Render && "SetScissor outside a render pass");
        const NS::UInteger x = std::min<NS::UInteger>(std::max(offsetX, 0), self->render.width);
        const NS::UInteger y = std::min<NS::UInteger>(std::max(offsetY, 0), self->render.height);
        ((MTL::RenderCommandEncoder*)self->encoder)->setScissorRect(MTL::ScissorRect{x, y, std::min<NS::UInteger>(width, self->render.width - x), std::min<NS::UInteger>(height, self->render.height - y)});
    }

    inline static void cmdBindVertexBuffers(ICommandList* self, uint32_t firstBinding, TL::Span<const BufferBindingInfo> vertexBuffers)
    {
        TL_ASSERT(self->pass == PassType::Render && "BindVertexBuffers outside a render pass");
        TL_ASSERT(firstBinding + vertexBuffers.size() <= Limits::VertexBuffers && "Vertex buffer count exceeds Limits::VertexBuffers");
        auto* encoder = (MTL::RenderCommandEncoder*)self->encoder;
        for (uint32_t index = 0; index < vertexBuffers.size(); ++index)
            encoder->setVertexBuffer(((IBuffer*)vertexBuffers[index].buffer)->buffer, vertexBuffers[index].offset, VertexBufferBaseIndex + firstBinding + index);
    }

    inline static void cmdBindIndexBuffer(ICommandList* self, const BufferBindingInfo& indexBuffer, IndexType indexType)
    {
        TL_ASSERT(self->pass == PassType::Render && "BindIndexBuffer outside a render pass");
        TL_ASSERT(indexType != IndexType::uint8 && "Metal has no 8-bit index buffers");
        self->render.indexBuffer = ((IBuffer*)indexBuffer.buffer)->buffer;
        self->render.indexOffset = indexBuffer.offset;
        self->render.indexType = indexType == IndexType::uint32 ? MTL::IndexTypeUInt32 : MTL::IndexTypeUInt16;
    }

    // [[instance_id]] includes the base instance, as Vulkan's gl_InstanceIndex does.
    inline static void cmdDraw(ICommandList* self, uint32_t vertexCount, uint32_t instanceCount, uint32_t firstVertex, uint32_t firstInstance)
    {
        TL_ASSERT(self->pass == PassType::Render && self->render.pipeline && "Draw outside a render pass or without a graphics pipeline");
        if (vertexCount == 0 || instanceCount == 0)
            return;
        ((MTL::RenderCommandEncoder*)self->encoder)->drawPrimitives(MTL::PrimitiveType(self->render.pipeline->primitiveType), firstVertex, vertexCount, instanceCount, firstInstance);
    }

    inline static void cmdDrawIndexed(ICommandList* self, uint32_t indexCount, uint32_t instanceCount, uint32_t firstIndex, int32_t vertexOffset, uint32_t firstInstance)
    {
        TL_ASSERT(self->pass == PassType::Render && self->render.pipeline && "DrawIndexed outside a render pass or without a graphics pipeline");
        TL_ASSERT(self->render.indexBuffer && "DrawIndexed without an index buffer");
        if (indexCount == 0 || instanceCount == 0)
            return;
        const RenderPassState& render = self->render;
        const MTL::IndexType indexType = MTL::IndexType(render.indexType);
        const uint64_t indexSize = indexType == MTL::IndexTypeUInt32 ? 4 : 2;
        ((MTL::RenderCommandEncoder*)self->encoder)->drawIndexedPrimitives(MTL::PrimitiveType(render.pipeline->primitiveType), indexCount, indexType, render.indexBuffer, render.indexOffset + firstIndex * indexSize, instanceCount, vertexOffset, firstInstance);
    }

    inline static void cmdDrawMeshTasks(ICommandList* self, uint32_t x, uint32_t y, uint32_t z)
    {
        TL_ASSERT(self->pass == PassType::Render && self->render.pipeline && self->render.pipeline->mesh && "DrawMeshTasks outside a render pass or without a mesh pipeline");
        const IGraphicsPipeline* pipeline = self->render.pipeline;
        ((MTL::RenderCommandEncoder*)self->encoder)->drawMeshThreadgroups(MTL::Size(x, y, z), _toSize(pipeline->objectThreads), _toSize(pipeline->meshThreads));
    }

    // Metal has no draw count: like WebGPU, every record up to maxDrawCount is drawn, so records past the count
    // must draw nothing (a zero instance count). The argument layouts match Vulkan's.
    inline static void cmdDrawIndirect(ICommandList* self, const BufferBindingInfo& argumentBuffer, const BufferBindingInfo& countBuffer, uint32_t maxDrawCount, uint32_t stride)
    {
        TL_ASSERT(self->pass == PassType::Render && self->render.pipeline && "DrawIndirect outside a render pass or without a graphics pipeline");
        auto* encoder = (MTL::RenderCommandEncoder*)self->encoder;
        const MTL::PrimitiveType primitiveType = MTL::PrimitiveType(self->render.pipeline->primitiveType);
        MTL::Buffer* arguments = ((IBuffer*)argumentBuffer.buffer)->buffer;
        for (uint32_t drawIndex = 0; drawIndex < maxDrawCount; ++drawIndex)
            encoder->drawPrimitives(primitiveType, arguments, argumentBuffer.offset + uint64_t(drawIndex) * stride);
    }

    inline static void cmdDrawIndexedIndirect(ICommandList* self, const BufferBindingInfo& argumentBuffer, const BufferBindingInfo& countBuffer, uint32_t maxDrawCount, uint32_t stride)
    {
        TL_ASSERT(self->pass == PassType::Render && self->render.pipeline && "DrawIndexedIndirect outside a render pass or without a graphics pipeline");
        TL_ASSERT(self->render.indexBuffer && "DrawIndexedIndirect without an index buffer");
        auto* encoder = (MTL::RenderCommandEncoder*)self->encoder;
        const RenderPassState& render = self->render;
        MTL::Buffer* arguments = ((IBuffer*)argumentBuffer.buffer)->buffer;
        for (uint32_t drawIndex = 0; drawIndex < maxDrawCount; ++drawIndex)
            encoder->drawIndexedPrimitives(MTL::PrimitiveType(render.pipeline->primitiveType), MTL::IndexType(render.indexType), render.indexBuffer, render.indexOffset, arguments, argumentBuffer.offset + uint64_t(drawIndex) * stride);
    }

    inline static void cmdDrawMeshTasksIndirect(ICommandList* self, const BufferBindingInfo& argumentBuffer, const BufferBindingInfo& countBuffer, uint32_t drawNum, uint32_t stride)
    {
        TL_ASSERT(self->pass == PassType::Render && self->render.pipeline && self->render.pipeline->mesh && "DrawMeshTasksIndirect outside a render pass or without a mesh pipeline");
        auto* encoder = (MTL::RenderCommandEncoder*)self->encoder;
        const IGraphicsPipeline* pipeline = self->render.pipeline;
        MTL::Buffer* arguments = ((IBuffer*)argumentBuffer.buffer)->buffer;
        for (uint32_t drawIndex = 0; drawIndex < drawNum; ++drawIndex)
            encoder->drawMeshThreadgroups(arguments, argumentBuffer.offset + uint64_t(drawIndex) * stride, _toSize(pipeline->objectThreads), _toSize(pipeline->meshThreads));
    }

    inline static void cmdDispatch(ICommandList* self, uint32_t x, uint32_t y, uint32_t z)
    {
        TL_ASSERT(self->pass == PassType::Compute && self->compute.pipeline && "Dispatch outside a compute pass or without a compute pipeline");
        ((MTL::ComputeCommandEncoder*)self->encoder)->dispatchThreadgroups(MTL::Size(x, y, z), _toSize(self->compute.pipeline->threads));
    }

    inline static void cmdDispatchIndirect(ICommandList* self, const BufferBindingInfo& argumentBuffer)
    {
        TL_ASSERT(self->pass == PassType::Compute && self->compute.pipeline && "DispatchIndirect outside a compute pass or without a compute pipeline");
        ((MTL::ComputeCommandEncoder*)self->encoder)->dispatchThreadgroups(((IBuffer*)argumentBuffer.buffer)->buffer, argumentBuffer.offset, _toSize(self->compute.pipeline->threads));
    }

    inline static void cmdDispatchRays(ICommandList* self, const DispatchRaysInfo& dispatchRaysDesc)
    {
        TL_UNREACHABLE_MSG("Ray tracing is not supported by the Metal backend");
    }

    inline static void cmdDispatchRaysIndirect(ICommandList* self, const BufferBindingInfo& argumentBuffer)
    {
        TL_UNREACHABLE_MSG("Ray tracing is not supported by the Metal backend");
    }

    inline static void cmdCopyBuffer(ICommandList* self, const Buffer* srcBuffer, uint64_t srcOffset, const Buffer* dstBuffer, uint64_t dstOffset, uint64_t size)
    {
        TL_ASSERT(self->pass == PassType::Transfer && "CopyBuffer inside a render or compute pass");
        _useBlitEncoder(self)->copyFromBuffer(((const IBuffer*)srcBuffer)->buffer, srcOffset, ((const IBuffer*)dstBuffer)->buffer, dstOffset, size);
    }

    // 3D images are addressed by origin z; other images by slice.
    inline static void cmdCopyImage(ICommandList* self, const ImageCopyInfo& srcImage, const ImageCopyInfo& dstImage, const Size3D& size)
    {
        TL_ASSERT(self->pass == PassType::Transfer && "CopyImage inside a render or compute pass");
        _useBlitEncoder(self)->copyFromTexture(
            ((const IImage*)srcImage.image)->texture,
            srcImage.arrayLayer,
            srcImage.mipLevel,
            MTL::Origin(srcImage.offset.x, srcImage.offset.y, srcImage.offset.z),
            MTL::Size(size.width, size.height, size.depth),
            ((const IImage*)dstImage.image)->texture,
            dstImage.arrayLayer,
            dstImage.mipLevel,
            MTL::Origin(dstImage.offset.x, dstImage.offset.y, dstImage.offset.z));
    }

    struct BufferImageCopy
    {
        MTL::Size       size;
        NS::UInteger    bytesPerRow;
        NS::UInteger    bytesPerImage;
        MTL::BlitOption options;
    };

    // Copies the mip from the offset to its end, like the other backends. bytesPerRow 0 means tightly packed rows,
    // rowsPerImage 0 tightly packed slices; a combined depth-stencil format copies one plane, chosen by the aspect.
    inline static BufferImageCopy _getBufferImageCopy(const ImageCopyInfo& imageInfo, const ImageMemoryLayout& layout)
    {
        auto* image = (const IImage*)imageInfo.image;
        const FormatInfo& formatInfo = getFormatInfo(image->format);
        const uint32_t width = std::max(std::max(image->size.width >> imageInfo.mipLevel, 1u) - uint32_t(imageInfo.offset.x), 1u);
        const uint32_t height = std::max(std::max(image->size.height >> imageInfo.mipLevel, 1u) - uint32_t(imageInfo.offset.y), 1u);
        const uint32_t depth = image->type == ImageType::Image3D ? std::max(std::max(image->size.depth >> imageInfo.mipLevel, 1u) - uint32_t(imageInfo.offset.z), 1u) : 1u;
        const uint32_t blockSize = std::max<uint32_t>(formatInfo.blockSize, 1);
        const NS::UInteger rows = layout.rowsPerImage != 0 ? layout.rowsPerImage : (height + blockSize - 1) / blockSize;
        const NS::UInteger bytesPerRow = layout.bytesPerRow != 0 ? layout.bytesPerRow : NS::UInteger((width + blockSize - 1) / blockSize) * formatInfo.bytesPerBlock;

        MTL::BlitOption options = MTL::BlitOptionNone;
        if (formatInfo.hasDepth && formatInfo.hasStencil)
            options = imageInfo.aspect == ImageAspect::Stencil ? MTL::BlitOptionStencilFromDepthStencil : MTL::BlitOptionDepthFromDepthStencil;
        return {
            .size = MTL::Size(width, height, depth),
            .bytesPerRow = bytesPerRow,
            .bytesPerImage = image->type == ImageType::Image3D ? bytesPerRow * rows : 0,
            .options = options,
        };
    }

    inline static void cmdCopyImageToBuffer(ICommandList* self, const ImageCopyInfo& srcImage, const ImageMemoryLayout& layout, const Buffer* dstBuffer)
    {
        TL_ASSERT(self->pass == PassType::Transfer && "CopyImageToBuffer inside a render or compute pass");
        const BufferImageCopy copy = _getBufferImageCopy(srcImage, layout);
        _useBlitEncoder(self)->copyFromTexture(
            ((const IImage*)srcImage.image)->texture,
            srcImage.arrayLayer,
            srcImage.mipLevel,
            MTL::Origin(srcImage.offset.x, srcImage.offset.y, srcImage.offset.z),
            copy.size,
            ((const IBuffer*)dstBuffer)->buffer,
            layout.offset,
            copy.bytesPerRow,
            copy.bytesPerImage,
            copy.options);
    }

    inline static void cmdCopyBufferToImage(ICommandList* self, const Buffer* srcBuffer, const ImageCopyInfo& dstImage, const ImageMemoryLayout& layout)
    {
        TL_ASSERT(self->pass == PassType::Transfer && "CopyBufferToImage inside a render or compute pass");
        const BufferImageCopy copy = _getBufferImageCopy(dstImage, layout);
        _useBlitEncoder(self)->copyFromBuffer(
            ((const IBuffer*)srcBuffer)->buffer,
            layout.offset,
            copy.bytesPerRow,
            copy.bytesPerImage,
            copy.size,
            ((const IImage*)dstImage.image)->texture,
            dstImage.arrayLayer,
            dstImage.mipLevel,
            MTL::Origin(dstImage.offset.x, dstImage.offset.y, dstImage.offset.z),
            copy.options);
    }

    inline static void cmdCopyAccelerationStructure(ICommandList* self, AccelerationStructure* dst, const AccelerationStructure* src, CopyMode copyMode)
    {
        TL_UNREACHABLE_MSG("Acceleration structures are not supported by the Metal backend");
    }

    inline static void cmdCopyMicromap(ICommandList* self, Micromap* dst, const Micromap* src, CopyMode copyMode) {}

    inline static void cmdClearBuffer(ICommandList* self, const BufferBindingInfo& binding)
    {
        TL_ASSERT(self->pass == PassType::Transfer && "ClearBuffer inside a render or compute pass");
        auto* buffer = (IBuffer*)binding.buffer;
        const uint64_t end = binding.range == 0 || binding.range == RemainingSize ? buffer->size : binding.offset + binding.range;
        _useBlitEncoder(self)->fillBuffer(buffer->buffer, NS::Range(binding.offset, end - binding.offset), 0);
    }

    inline static void cmdBuildTlas(ICommandList* self, TL::Span<const TlasBuildInfo> buildInfos)
    {
        TL_UNREACHABLE_MSG("Acceleration structures are not supported by the Metal backend");
    }

    inline static void cmdBuildBlas(ICommandList* self, TL::Span<const BlasBuildInfo> buildInfos)
    {
        TL_UNREACHABLE_MSG("Acceleration structures are not supported by the Metal backend");
    }

    inline static void cmdBuildMicromaps(ICommandList* self, TL::Span<const MicromapBuildInfo> buildInfos)
    {
        TL_UNREACHABLE_MSG("Micromaps are not supported by the Metal backend");
    }

    inline static void cmdWriteAccelerationStructuresSizes(ICommandList* self, TL::Span<const AccelerationStructure*> accelerationStructures, QueryPool* queryPool, uint32_t queryPoolOffset)
    {
        TL_UNREACHABLE_MSG("Acceleration structures are not supported by the Metal backend");
    }

    inline static void cmdWriteMicromapsSizes(ICommandList* self, TL::Span<const Micromap*> micromaps, QueryPool* queryPool, uint32_t queryPoolOffset)
    {
        TL_UNREACHABLE_MSG("Micromaps are not supported by the Metal backend");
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
} // namespace neon::gpu::metal
