#pragma once

#include "neon-gpu/export.h"

#include <TL/Block.hpp>
#include <TL/Flags.hpp>
#include <TL/Containers/InlineVector.hpp>

namespace neon::gpu
{
    class Queue;
    class Device;
    class CommandPool;
    class CommandList;

    // Each backend derives its implementation from these (Buffer <- IBuffer, ...).
    struct Fence {};
    struct BindGroupLayout {};
    struct BindGroup {};
    struct Buffer {};
    struct Image {};
    struct ImageView {};
    struct Sampler {};
    struct ShaderModule {};
    struct PipelineLayout {};
    struct GraphicsPipeline {};
    struct ComputePipeline {};
    struct RayTracingPipeline {};
    struct AccelerationStructure {};
    struct Micromap {};
    struct QueryPool {};
    struct Swapchain {};

    static constexpr uint64_t RemainingSize     = UINT64_MAX;
    static constexpr uint32_t BindlessArraySize = UINT32_MAX;
    static constexpr uint8_t  AllLayers         = UINT8_MAX;
    static constexpr uint8_t  AllMipLevels      = UINT8_MAX;
    static constexpr uint32_t ShaderUnused      = UINT32_MAX;

    using DeviceMemoryPtr = void*;
    using BufferAddress   = uint64_t;
    using DeviceSize      = uint64_t;

    // Device

    enum class BackendType
    {
        Vulkan1_3,
        DirectX12_2,
        Metal3,
        WebGPU,
    };

    enum class NativeHandleType
    {
        None,
        Device,
        CommandList,
        Buffer,
        Image,
        ImageView,
        Sampler,
        ShaderModule,
        Pipeline,
        PipelineLayout,
        BindGroupLayout,
        BindGroup,
        Swapchain,
    };

    // Format

    enum class Format : uint8_t
    {
        Unknown,

        R8_UINT,
        R8_SINT,
        R8_UNORM,
        R8_SNORM,
        RG8_UINT,
        RG8_SINT,
        RG8_UNORM,
        RG8_SNORM,
        R16_UINT,
        R16_SINT,
        R16_UNORM,
        R16_SNORM,
        R16_FLOAT,
        BGRA4_UNORM,
        B5G6R5_UNORM,
        B5G5R5A1_UNORM,
        RGBA8_UINT,
        RGBA8_SINT,
        RGBA8_UNORM,
        RGBA8_SNORM,
        BGRA8_UNORM,
        SRGBA8_UNORM,
        SBGRA8_UNORM,
        R10G10B10A2_UNORM,
        R11G11B10_FLOAT,
        RG16_UINT,
        RG16_SINT,
        RG16_UNORM,
        RG16_SNORM,
        RG16_FLOAT,
        R32_UINT,
        R32_SINT,
        R32_FLOAT,
        RGBA16_UINT,
        RGBA16_SINT,
        RGBA16_FLOAT,
        RGBA16_UNORM,
        RGBA16_SNORM,
        RG32_UINT,
        RG32_SINT,
        RG32_FLOAT,
        RGB32_UINT,
        RGB32_SINT,
        RGB32_FLOAT,
        RGBA32_UINT,
        RGBA32_SINT,
        RGBA32_FLOAT,

        D16,
        D24S8,
        X24G8_UINT,
        D32,
        D32S8,
        X32G8_UINT,

        BC1_UNORM,
        BC1_UNORM_SRGB,
        BC2_UNORM,
        BC2_UNORM_SRGB,
        BC3_UNORM,
        BC3_UNORM_SRGB,
        BC4_UNORM,
        BC4_SNORM,
        BC5_UNORM,
        BC5_SNORM,
        BC6H_UFLOAT,
        BC6H_SFLOAT,
        BC7_UNORM,
        BC7_UNORM_SRGB,

        COUNT,
    };

    enum class FormatType : uint8_t
    {
        Integer,
        Normalized,
        Float,
        DepthStencil,
    };

    // Shaders

    enum class ShaderStage : uint32_t
    {
        None          = 0,
        Vertex        = 1 << 0,
        Pixel         = 1 << 1,
        Compute       = 1 << 2,
        Hull          = 1 << 3,
        Domain        = 1 << 4,
        RayGen        = 1 << 5,
        RayIntersect  = 1 << 6,
        RayAnyHit     = 1 << 7,
        RayClosestHit = 1 << 8,
        RayMiss       = 1 << 9,
        RayCallable   = 1 << 10,
        Mesh          = 1 << 11,
        Amplification = 1 << 12,
        AllGraphics   = Vertex | Pixel,
        AllStages     = AllGraphics | Compute,
    };

    TL_DEFINE_FLAG_OPERATORS(ShaderStage);

    // Bind groups & layout

    enum class BindingType
    {
        None,
        Sampler,
        SampledImage,
        StorageImage,
        RWStorageImage,
        UniformTexelBuffer,
        StorageTexelBuffer,
        RWStorageTexelBuffer,
        UniformBuffer,
        StorageBuffer,
        RWStorageBuffer,
        UniformBufferDynamic,
        StorageBufferDynamic,
        RWStorageBufferDynamic,
        InputAttachment,
        AccelerationStructure,
    };

    enum class SamplerBindingType
    {
        Filtering,
        NonFiltering,
        Comparison,
    };

    enum class BindPoint
    {
        Graphics,
        Compute,
        RayTracing,
    };

    // Buffers

    enum class BufferUsage : uint32_t
    {
        None                              = 0,
        Storage                           = 1 << 0,
        Uniform                           = 1 << 1,
        Vertex                            = 1 << 2,
        Index                             = 1 << 3,
        VertexIndex                       = Vertex | Index,
        CopySrc                           = 1 << 4,
        CopyDst                           = 1 << 5,
        Indirect                          = 1 << 6,
        HostMapped                        = 1 << 7,
        DeviceBufferAddress               = 1 << 8,
        AccelerationStructureInput        = 1 << 9,
        AccelerationStructureBuildScratch = 1 << 10,
        RayTracingShaderBindingTable      = 1 << 11,
    };

    TL_DEFINE_FLAG_OPERATORS(BufferUsage);

    enum class IndexType
    {
        None,
        uint8,
        uint16,
        uint32,
    };

    // Images & samplers

    enum class ImageUsage
    {
        None            = 0,
        ShaderResource  = 1 << 0,
        StorageResource = 1 << 1,
        Color           = 1 << 2,
        Depth           = 1 << 3,
        Stencil         = 1 << 4,
        DepthStencil    = Depth | Stencil,
        CopySrc         = 1 << 5,
        CopyDst         = 1 << 6,
        Resolve         = CopyDst,
        Present         = 1 << 7,
    };

    TL_DEFINE_FLAG_OPERATORS(ImageUsage);

    enum class ImageType
    {
        None,
        Image1D,
        Image2D,
        Image3D,
    };

    enum class ImageViewType
    {
        None,
        View1D,
        View1DArray,
        View2D,
        View2DArray,
        View3D,
        CubeMap,
        CubeMapArray,
    };

    enum class ImageAspect : uint8_t
    {
        None         = 0,
        Color        = 1 << 0,
        Depth        = 1 << 1,
        Stencil      = 1 << 2,
        DepthStencil = Depth | Stencil,
        All          = Color | DepthStencil,
    };

    TL_DEFINE_FLAG_OPERATORS(ImageAspect);

    enum class ComponentSwizzle
    {
        Identity = 0,
        Zero,
        One,
        R,
        G,
        B,
        A,
    };

    enum class SampleCount : uint32_t
    {
        None      = 0,
        Samples1  = 1 << 0,
        Samples2  = 1 << 1,
        Samples4  = 1 << 2,
        Samples8  = 1 << 3,
        Samples16 = 1 << 4,
        Samples32 = 1 << 5,
        Samples64 = 1 << 6,
    };

    TL_DEFINE_FLAG_OPERATORS(SampleCount);

    enum class SamplerFilter
    {
        Point,
        Linear,
    };

    enum class SamplerAddressMode
    {
        Repeat,
        Clamp,
    };

    enum class CompareOperator
    {
        Undefined,
        Never,
        Equal,
        NotEqual,
        Greater,
        GreaterOrEqual,
        Less,
        LessOrEqual,
        Always,
    };

    // Ray tracing & acceleration structures

    enum class RayTracingGroupType
    {
        General,
        TrianglesHitGroup,
        ProceduralHitGroup,
    };

    enum class AccelerationStructureType
    {
        BottomLevel,
        TopLevel,
    };

    enum class AccelerationStructureFlags : uint32_t
    {
        None            = 0,
        AllowUpdate     = 1 << 0,
        AllowCompaction = 1 << 1,
    };

    TL_DEFINE_FLAG_OPERATORS(AccelerationStructureFlags);

    enum class GeometryType
    {
        Triangles,
        Aabbs,
    };

    enum class InstanceFlags : uint32_t
    {
        None                       = 0,
        TriangleFacingCullDisable  = 1 << 0,
        TriangleFlipFacing         = 1 << 2,
        ForceOpaque                = 1 << 3,
        ForceNoOpaque              = 1 << 4,
        ForceOpacityMicromap2State = 1 << 5,
        DisableOpacityMicromaps    = 1 << 6,
    };

    TL_DEFINE_FLAG_OPERATORS(InstanceFlags);

    // Pipeline state

    enum class PipelineVertexInputRate
    {
        None,
        PerInstance,
        PerVertex,
    };

    enum class PipelineTopologyMode
    {
        Points,
        Lines,
        Triangles,
    };

    enum class PipelineRasterizerStateCullMode
    {
        None,
        FrontFace,
        BackFace,
        Discard,
    };

    enum class PipelineRasterizerStateFillMode
    {
        Point,
        Triangle,
        Line,
    };

    enum class PipelineRasterizerStateFrontFace
    {
        Clockwise,
        CounterClockwise,
    };

    enum class BlendFactor
    {
        Zero,
        One,
        SrcColor,
        OneMinusSrcColor,
        DstColor,
        OneMinusDstColor,
        SrcAlpha,
        OneMinusSrcAlpha,
        DstAlpha,
        OneMinusDstAlpha,
        ConstantColor,
        OneMinusConstantColor,
        ConstantAlpha,
        OneMinusConstantAlpha,
    };

    enum class BlendEquation
    {
        Add,
        Subtract,
        ReverseSubtract,
        Min,
        Max,
    };

    enum class ColorWriteMask : uint32_t
    {
        Red   = 0x01,
        Green = 0x02,
        Blue  = 0x04,
        Alpha = 0x08,
        All   = Red | Green | Blue | Alpha,
    };

    TL_DEFINE_FLAG_OPERATORS(ColorWriteMask);

    // Synchronization

    enum class PipelineStage
    {
        None                          = 0 << 0,
        TopOfPipe                     = 1 << 0,
        DrawIndirect                  = 1 << 1,
        VertexInput                   = 1 << 2,
        VertexShader                  = 1 << 3,
        TessellationControlShader     = 1 << 4,
        TessellationEvaluationShader  = 1 << 5,
        PixelShader                   = 1 << 6,
        EarlyFragmentTests            = 1 << 7,
        LateFragmentTests             = 1 << 8,
        ColorAttachmentOutput         = 1 << 9,
        ComputeShader                 = 1 << 10,
        Transfer                      = 1 << 12,
        BottomOfPipe                  = 1 << 13,
        Host                          = 1 << 14,
        AllGraphics                   = 1 << 15,
        AllCommands                   = 1 << 16,
        Copy                          = 1 << 17,
        Resolve                       = 1 << 18,
        Blit                          = 1 << 19,
        Clear                         = 1 << 20,
        IndexInput                    = 1 << 21,
        VertexAttributeInput          = 1 << 22,
        PreRasterizationShaders       = 1 << 23,
        TransformFeedback             = 1 << 24,
        ConditionalRendering          = 1 << 25,
        FragmentShadingRateAttachment = 1 << 26,
        AccelerationStructureBuild    = 1 << 27,
        RayTracingShader              = 1 << 28,
        TaskShader                    = 1 << 29,
        MeshShader                    = 1 << 30,
        AccelerationStructureCopy     = 1 << 31,
    };

    TL_DEFINE_FLAG_OPERATORS(PipelineStage);

    enum class Access
    {
        None      = 0,
        Read      = 1 << 0,
        Write     = 1 << 1,
        ReadWrite = Read | Write,
    };

    TL_DEFINE_FLAG_OPERATORS(Access);

    // Queues

    enum class QueueType : uint8_t
    {
        Graphics,
        Compute,
        Transfer,
    };

    // Passes & clears

    enum class LoadOperation : uint8_t
    {
        DontCare,
        Load,
        Discard,
    };

    enum class StoreOperation : uint8_t
    {
        DontCare,
        Store,
    };

    enum class ResolveMode : uint8_t
    {
        None,
        Min,
        Max,
        Avg,
    };

    enum class CopyMode : uint8_t
    {
        Clone,
        Compact,
    };

    // Queries

    enum class QueryType
    {
        Timestamp,
        PipelineStatistics,
        Occlusion,
        AccelerationStructureSize,
        AccelerationStructureCompactedSize,
        MicromapSize,
    };


    // https://docs.vulkan.org/refpages/latest/refpages/source/VkQueryPipelineStatisticFlagBits.html
    // https://learn.microsoft.com/en-us/windows/win32/api/d3d12/ns-d3d12-d3d12_query_data_pipeline_statistics
    struct PipelineStatistics
    {
        uint64_t inputAssemblyVertices;
        uint64_t inputAssemblyPrimitives;
        uint64_t vertexShaderInvocations;
        uint64_t geometryShaderInvocations;
        uint64_t geometryShaderPrimitives;
        uint64_t clippingInvocations;
        uint64_t clippingPrimitives;
        uint64_t fragmentShaderInvocations;
        uint64_t tessellationControlShaderPatches;
        uint64_t tessellationEvaluationShaderInvocations;
        uint64_t computeShaderInvocations;
        // DeviceFeatures::hasMeshShaderPipelineStatistics
        uint64_t taskShaderInvocations;
        uint64_t meshShaderInvocations;
        // D3D12: meshShaderPipelineStats, pads to D3D12's layout
        uint64_t reserved;
    };

    // Swapchain

    enum class SwapchainAlphaMode : uint32_t
    {
        None           = 0 << 0,
        PreMultiplied  = 1 << 0,
        PostMultiplied = 1 << 1,
    };

    enum class SwapchainPresentMode : uint32_t
    {
        None        = 0 << 0,
        Immediate   = 1 << 0,
        Fifo        = 1 << 1,
        FifoRelaxed = 1 << 2,
        Mailbox     = 1 << 3,
    };

    // Device

    struct DeviceFeatures
    {
        bool hasRaytracing                   = false;
        bool hasMeshShaders                  = false;
        bool hasPushBindGroups               = false;
        bool hasStorageImages                = false;
        bool hasBindless                     = false;
        bool hasTimestampQueries             = false;
        bool hasPipelineStatisticsQueries    = false;
        bool hasMeshShaderPipelineStatistics = false;
    };

    struct DeviceLimits
    {
        uint32_t minUniformBufferOffsetAlignment                = 0;
        uint32_t minStorageBufferOffsetAlignment                = 0;
        uint32_t maxMeshWorkGroupInvocations                    = 0;
        uint32_t maxMeshWorkGroupSize[3]                        = {};
        uint32_t minAccelerationStructureScratchOffsetAlignment = 0;
        uint32_t rayTracingShaderGroupHandleSize                = 0;
        uint32_t rayTracingShaderGroupHandleAlignment           = 0;
        uint32_t rayTracingShaderGroupBaseAlignment             = 0;
        float    timestampPeriodNs                              = 0.0f;
        uint32_t timestampValidBits                             = 0;
    };

    // Format

    struct FormatInfo
    {
        const char* name;
        Format      format;
        uint8_t     bytesPerBlock;
        uint8_t     blockSize;
        FormatType  type;
        bool        hasRed     : 1;
        bool        hasGreen   : 1;
        bool        hasBlue    : 1;
        bool        hasAlpha   : 1;
        bool        hasDepth   : 1;
        bool        hasStencil : 1;
        bool        isSigned   : 1;
        bool        isSRGB     : 1;
    };

    // Shaders

    struct ShaderModuleCreateInfo
    {
        const char*              name = nullptr;
        TL::Span<const uint32_t> code = {};
    };

    struct PipelineShaderStage
    {
        const char*   name               = nullptr; ///< Entry point name.
        ShaderModule* module             = nullptr;
        ShaderStage   stage              = ShaderStage::None;
        uint32_t      threadGroupSize[3] = {}; ///< Compute, mesh and amplification stages; only Metal reads it, its shaders don't carry it.
    };

    // Bind groups & layout

    struct ShaderBinding
    {
        BindingType            type          = BindingType::None;
        uint32_t               arrayCount    = 1;
        TL::Flags<ShaderStage> stages        = ShaderStage::None;
        size_t                 bufferStride  = 0;
        SamplerBindingType     samplerType   = SamplerBindingType::Filtering;
        ImageViewType          imageViewType = ImageViewType::View2D;
    };

    struct BindGroupLayoutCreateInfo
    {
        const char*                   name     = nullptr;
        bool                          pushable = false;
        TL::Span<const ShaderBinding> bindings = {};
    };

    struct BindGroupCreateInfo
    {
        const char*      name               = nullptr;
        BindGroupLayout* layout             = nullptr;
        uint32_t         bindlessArrayCount = 0;
    };

    struct BufferBindingInfo
    {
        Buffer*  buffer = nullptr;
        uint32_t offset = 0;
        uint32_t range  = 0;
    };

    // Each update writes one descriptor at (dstBinding, dstArrayElement).
    struct BindGroupAccelerationStructureUpdate
    {
        uint32_t               dstBinding            = 0;
        uint32_t               dstArrayElement       = 0;
        AccelerationStructure* accelerationStructure = nullptr;
    };

    struct BindGroupImageUpdate
    {
        uint32_t   dstBinding      = 0;
        uint32_t   dstArrayElement = 0;
        ImageView* image           = nullptr;
    };

    struct BindGroupBufferUpdate
    {
        uint32_t          dstBinding      = 0;
        uint32_t          dstArrayElement = 0;
        BufferBindingInfo buffer          = {};
    };

    struct BindGroupSamplerUpdate
    {
        uint32_t dstBinding      = 0;
        uint32_t dstArrayElement = 0;
        Sampler* sampler         = nullptr;
    };

    struct BindGroupUpdateInfo
    {
        TL::Span<const BindGroupBufferUpdate>                buffers                = {};
        TL::Span<const BindGroupImageUpdate>                 images                 = {};
        TL::Span<const BindGroupSamplerUpdate>               samplers               = {};
        TL::Span<const BindGroupAccelerationStructureUpdate> accelerationStructures = {};
    };

    struct BindGroupBindingInfo
    {
        BindGroup*               bindGroup      = nullptr; ///< Pointer to the bind group.
        TL::Span<const uint32_t> dynamicOffsets = {};      ///< Span of dynamic offsets for the bind group.
    };

    struct PushConstantRange
    {
        TL::Flags<ShaderStage> stages = ShaderStage::None;
        uint32_t               offset = 0;
        uint32_t               size   = 0;
    };

    struct PipelineLayoutCreateInfo
    {
        const char*                      name          = nullptr;
        TL::Span<BindGroupLayout* const> layouts       = {};
        TL::Span<PushConstantRange>      pushConstants = {};
    };

    // Buffers

    struct BufferCreateInfo
    {
        const char*            name       = nullptr;
        TL::Flags<BufferUsage> usageFlags = BufferUsage::None;
        size_t                 byteSize   = 0;
    };

    struct BufferSubregion
    {
        DeviceSize offset = 0;
        DeviceSize size   = RemainingSize;
    };

    // Images & samplers

    struct Offset2D
    {
        int32_t x = 0;
        int32_t y = 0;
    };

    struct Offset3D
    {
        int32_t x = 0;
        int32_t y = 0;
        int32_t z = 0;
    };

    struct Size2D
    {
        uint32_t width  = 1;
        uint32_t height = 1;
    };

    struct Size3D
    {
        uint32_t width  = 1;
        uint32_t height = 1;
        uint32_t depth  = 1;

        bool     operator==(const Size3D& other) const = default;
    };

    struct ComponentMapping
    {
        ComponentSwizzle r = ComponentSwizzle::Identity;
        ComponentSwizzle g = ComponentSwizzle::Identity;
        ComponentSwizzle b = ComponentSwizzle::Identity;
        ComponentSwizzle a = ComponentSwizzle::Identity;
    };

    struct ImageSubresourceRange
    {
        TL::Flags<ImageAspect> imageAspects  = ImageAspect::All;
        uint8_t                mipBase       = 0;
        uint8_t                mipLevelCount = AllMipLevels;
        uint8_t                arrayBase     = 0;
        uint8_t                arrayCount    = AllLayers;

        bool                   operator==(const ImageSubresourceRange& other) const = default;
    };

    struct ImageCreateInfo
    {
        const char*           name        = nullptr;
        TL::Flags<ImageUsage> usageFlags  = ImageUsage::None;
        ImageType             type        = ImageType::None;
        Size3D                size        = {};
        Format                format      = Format::Unknown;
        SampleCount           sampleCount = SampleCount::Samples1;
        uint32_t              mipLevels   = 1;
        uint32_t              arrayCount  = 1;
    };

    struct ImageViewCreateInfo
    {
        const char*           name        = nullptr;
        Image*                image       = nullptr;
        Format                format      = Format::Unknown;     // Unknown: the image's format.
        ImageViewType         viewType    = ImageViewType::None; // None: derived from the image type and array count.
        ComponentMapping      components  = {};
        ImageSubresourceRange subresource = {};
    };

    struct SamplerCreateInfo
    {
        const char*        name       = nullptr;
        SamplerFilter      filterMin  = SamplerFilter::Linear;
        SamplerFilter      filterMag  = SamplerFilter::Linear;
        SamplerFilter      filterMip  = SamplerFilter::Linear;
        CompareOperator    compare    = CompareOperator::Undefined;
        float              mipLodBias = 0.0f;
        SamplerAddressMode addressU   = SamplerAddressMode::Repeat;
        SamplerAddressMode addressV   = SamplerAddressMode::Repeat;
        SamplerAddressMode addressW   = SamplerAddressMode::Repeat;
        float              minLod     = 0.0f;
        float              maxLod     = 1000.0f;
    };

    // Ray tracing & acceleration structures

    struct Transform
    {
        float transform[3][4]; ///< 3x4 row-major affine transformation matrix.
    };

    struct AccelerationStructureGeometry
    {
        GeometryType  geometryType = {};

        Format        vertexFormat = Format::Unknown;
        // AABB or triangle data
        BufferAddress data         = 0;
        uint32_t      stride       = 0;
        uint32_t      count        = 0;

        IndexType     indexType  = {};
        BufferAddress indexData  = 0;
        uint32_t      indexCount = 0;

        BufferAddress transformData  = 0;
        uint32_t      transformCount = 0;
    };

    struct AccelerationStructureInstance
    {
        Transform     transform;
        uint32_t      instanceCustomIndex                    : 24;
        uint32_t      mask                                   : 8;
        uint32_t      instanceShaderBindingTableRecordOffset : 24;
        InstanceFlags flags                                  : 8;
        BufferAddress accelerationStructureReference;
    };

    struct AccelerationStructureCreateInfo
    {
        const char*                           name  = nullptr;
        TL::Flags<AccelerationStructureFlags> flags = AccelerationStructureFlags::None;
        AccelerationStructureType             type  = AccelerationStructureType::BottomLevel;

        union
        {
            TL::Span<const AccelerationStructureGeometry> geometries;
            TL::Span<const AccelerationStructureInstance> instances;
        };
    };

    struct AccelerationStructureSizesInfo
    {
        uint64_t size              = 0;
        uint64_t buildScratchSize  = 0;
        uint64_t updateScratchSize = 0;
    };

    struct MicromapCreateInfo
    {
        const char* name = nullptr;
        // TODO: micromap build inputs
    };

    struct MicromapBuildInfo
    {
        const char* name = nullptr;
    };

    struct TlasBuildInfo
    {
        AccelerationStructure* src                  = nullptr;
        AccelerationStructure* dst                  = nullptr;
        uint32_t               instanceCount        = 0;
        Buffer*                instanceBuffer       = nullptr;
        uint32_t               instanceBufferOffset = 0;
        Buffer*                scratchBuffer        = nullptr;
        uint32_t               scratchBufferOffset  = 0;
    };

    struct BlasBuildInfo
    {
        AccelerationStructure*                        src                 = nullptr;
        AccelerationStructure*                        dst                 = nullptr;
        TL::Span<const AccelerationStructureGeometry> geometries          = {};
        Buffer*                                       scratchBuffer       = nullptr;
        uint32_t                                      scratchBufferOffset = 0;
    };

    struct StridedDeviceAddressRegion
    {
        size_t offset = 0;
        size_t stride = 0;
        size_t size   = 0;
    };

    struct DispatchRaysInfo
    {
        StridedDeviceAddressRegion raygenShader;
        StridedDeviceAddressRegion missShaders;
        StridedDeviceAddressRegion hitShaderGroups;
        StridedDeviceAddressRegion callableShaders;
        uint32_t                   x = 0;
        uint32_t                   y = 0;
        uint32_t                   z = 0;
    };

    // Pipeline state

    struct ColorAttachmentBlendStateDesc
    {
        bool                      blendEnable  = false;
        BlendEquation             colorBlendOp = BlendEquation::Add;
        BlendFactor               srcColor     = BlendFactor::One;
        BlendFactor               dstColor     = BlendFactor::Zero;
        BlendEquation             alphaBlendOp = BlendEquation::Add;
        BlendFactor               srcAlpha     = BlendFactor::One;
        BlendFactor               dstAlpha     = BlendFactor::Zero;
        TL::Flags<ColorWriteMask> writeMask    = ColorWriteMask::All;
    };

    struct PipelineRenderTargetLayout
    {
        TL::Span<const Format> colors  = {};
        Format                 depth   = Format::Unknown;
        Format                 stencil = Format::Unknown;
    };

    struct PipelineVertexAttributeDesc
    {
        uint32_t offset = 0;
        Format   format = Format::Unknown;
    };

    struct PipelineVertexBindingDesc
    {
        uint32_t                                    stride     = 0;
        PipelineVertexInputRate                     stepRate   = PipelineVertexInputRate::PerVertex;
        TL::Span<const PipelineVertexAttributeDesc> attributes = {};
    };

    struct PipelineRasterizerStateDesc
    {
        PipelineRasterizerStateCullMode  cullMode  = PipelineRasterizerStateCullMode::BackFace;
        PipelineRasterizerStateFillMode  fillMode  = PipelineRasterizerStateFillMode::Triangle;
        PipelineRasterizerStateFrontFace frontFace = PipelineRasterizerStateFrontFace::CounterClockwise;
        float                            lineWidth = 1.0f;
    };

    struct PipelineMultisampleStateDesc
    {
        SampleCount sampleCount   = SampleCount::Samples1;
        bool        sampleShading = false;
    };

    struct PipelineDepthStencilStateDesc
    {
        bool            depthTestEnable   = false;
        bool            depthWriteEnable  = false;
        CompareOperator compareOperator   = CompareOperator::Less;
        bool            stencilTestEnable = false;
    };

    struct PipelineColorBlendStateDesc
    {
        TL::Span<const ColorAttachmentBlendStateDesc> blendStates       = {};
        float                                         blendConstants[4] = {0.0f, 0.0f, 0.0f, 0.0f};
    };

    struct GraphicsPipelineCreateInfo
    {
        const char*                               name                 = nullptr;
        TL::Span<const PipelineShaderStage>       shaderStages         = {};
        PipelineLayout*                           layout               = nullptr;
        TL::Span<const PipelineVertexBindingDesc> vertexBufferBindings = {};
        PipelineRenderTargetLayout                renderTargetLayout   = {};
        PipelineColorBlendStateDesc               colorBlendState      = {};
        PipelineTopologyMode                      topologyMode         = PipelineTopologyMode::Triangles;
        PipelineRasterizerStateDesc               rasterizationState   = {};
        PipelineMultisampleStateDesc              multisampleState     = {};
        PipelineDepthStencilStateDesc             depthStencilState    = {};
    };

    struct ComputePipelineCreateInfo
    {
        const char*         name          = nullptr;
        PipelineShaderStage computeShader = {};
        PipelineLayout*     layout        = nullptr;
    };

    struct RayTracingShaderGroupCreateInfo
    {
        RayTracingGroupType type               = RayTracingGroupType::General;
        uint32_t            generalShader      = ShaderUnused;
        uint32_t            closestHitShader   = ShaderUnused;
        uint32_t            anyHitShader       = ShaderUnused;
        uint32_t            intersectionShader = ShaderUnused;
    };

    struct RayTracingPipelineCreateInfo
    {
        const char*                                     name              = nullptr;
        TL::Span<const PipelineShaderStage>             shaderStages      = {};
        PipelineLayout*                                 layout            = nullptr;
        TL::Span<const RayTracingShaderGroupCreateInfo> shaderGroups      = {};
        uint32_t                                        maxRecursionDepth = 0;
    };

    // Synchronization

    struct FenceCreateInfo
    {
        const char* name         = nullptr;
        uint64_t    initialValue = 0;
    };

    struct FenceSubmitInfo
    {
        Fence*        fence = nullptr;
        uint64_t      value = 0;
        PipelineStage stage = PipelineStage::None;
    };

    struct BarrierState
    {
        TL::Flags<PipelineStage> stage  = PipelineStage::None;
        TL::Flags<Access>        access = Access::None;
    };

    struct ImageBarrierState
    {
        ImageUsage               usage  = ImageUsage::None;
        TL::Flags<PipelineStage> stage  = PipelineStage::None;
        TL::Flags<Access>        access = Access::None;

        bool                     operator==(const ImageBarrierState& self) const = default;
    };

    struct BufferBarrierState
    {
        BufferUsage              usage  = BufferUsage::None;
        TL::Flags<PipelineStage> stage  = PipelineStage::None;
        TL::Flags<Access>        access = Access::None;

        bool                     operator==(const BufferBarrierState& self) const = default;
    };

    struct BarrierInfo
    {
        BarrierState srcState = {};
        BarrierState dstState = {};
    };

    struct ImageBarrierInfo
    {
        Image*                image       = nullptr;
        ImageBarrierState     srcState    = {};
        ImageBarrierState     dstState    = {};
        ImageSubresourceRange subresource = {};
    };

    struct BufferBarrierInfo
    {
        Buffer*            buffer    = nullptr;
        BufferBarrierState srcState  = {};
        BufferBarrierState dstState  = {};
        BufferSubregion    subregion = {};
    };

    // Queues

    struct QueueSubmitInfo
    {
        TL::Span<const FenceSubmitInfo> waitFences        = {};
        TL::Span<CommandList* const>    commandLists      = {};
        TL::Span<const FenceSubmitInfo> signalFences      = {};
        TL::Span<Swapchain*>            presentSwapchains = {};
    };

    // Passes & clears

    struct ColorF32
    {
        float r = 0.0, g = 0.0, b = 0.0, a = 0.0;
    };

    struct ColorU32
    {
        uint32_t r = 0, g = 0, b = 0, a = 0;
    };

    struct ColorI32
    {
        int32_t r = 0, g = 0, b = 0, a = 0;
    };

    // Rename those
    struct DepthStencilValue
    {
        float   depthValue   = 1.0f;
        uint8_t stencilValue = 0u;
    };

    union ClearValue
    {
        ColorF32          f32;
        ColorU32          u32;
        ColorI32          i32;
        DepthStencilValue ds;
    };

    struct ComputePassBeginInfo
    {
        const char* name = nullptr;
    };

    struct ColorAttachment
    {
        ImageView*     view        = nullptr;
        LoadOperation  loadOp      = LoadOperation::Discard;
        StoreOperation storeOp     = StoreOperation::Store;
        ClearValue     clearValue  = {0.0f, 0.0f, 0.0f, 1.0f};
        ResolveMode    resolveMode = ResolveMode::None;
        ImageView*     resolveView = nullptr;
    };

    struct DepthStencilAttachment
    {
        ImageView*        view           = nullptr;
        LoadOperation     depthLoadOp    = LoadOperation::Discard;
        StoreOperation    depthStoreOp   = StoreOperation::Store;
        LoadOperation     stencilLoadOp  = LoadOperation::Discard;
        StoreOperation    stencilStoreOp = StoreOperation::Store;
        DepthStencilValue clearValue     = {0.0f, 0};
    };

    struct RenderPassBeginInfo
    {
        Size2D                          size                   = {};
        Offset2D                        offset                 = {};
        TL::Span<const ColorAttachment> colorAttachments       = {};
        DepthStencilAttachment          depthStencilAttachment = {};
    };

    struct ImageMemoryLayout
    {
        uint64_t offset;
        uint32_t bytesPerRow;
        uint32_t rowsPerImage;
    };

    struct ImageCopyInfo
    {
        Image*      image      = nullptr;
        uint32_t    mipLevel   = 0;
        uint32_t    arrayLayer = 0;
        Offset3D    offset     = {};
        ImageAspect aspect     = ImageAspect::All;
    };

    // Commands

    struct CommandListCreateInfo
    {
        const char* name      = nullptr;
        QueueType   queueType = QueueType::Graphics;
    };

    struct CommandPoolCreateInfo
    {
        const char* name  = nullptr;
        QueueType   queue = QueueType::Graphics;
    };

    // Queries

    struct QueryPoolCreateInfo
    {
        const char* name  = nullptr;
        QueryType   type  = QueryType::Timestamp;
        uint32_t    count = 0;
    };

    // Swapchain

    struct Win32WindowDesc
    {
        void* hwnd;
        void* hinstance;
    };

    struct AndroidWindowDesc
    {
        void* window; // ANativeWindow*
    };

    struct MetalLayerDesc
    {
        void* layer; // CAMetalLayer*
    };

    struct SwapchainCreateInfo
    {
        const char* name = nullptr;

        union
        {
            Win32WindowDesc   win32Window = {};
            AndroidWindowDesc androidWindow;
            MetalLayerDesc    metalLayer;
            const char*       htmlCanvasSelector;
        };
    };

    struct SwapchainConfigureInfo
    {
        Size2D                size        = {};
        uint32_t              imageCount  = 0;
        TL::Flags<ImageUsage> imageUsage  = {};
        Format                format      = Format::Unknown;
        SwapchainPresentMode  presentMode = {};
        SwapchainAlphaMode    alphaMode   = {};
    };

    struct SurfaceCapabilities
    {
        Size2D                          minImageSize;
        Size2D                          maxImageSize;
        uint32_t                        minImageCount;
        uint32_t                        maxImageCount;
        TL::Flags<ImageUsage>           usages;
        TL::Flags<SwapchainPresentMode> presentModes;
        TL::Flags<SwapchainAlphaMode>   alphaModes;
        TL::InlineVector<Format, 256>   formats;
    };

    struct SwapchainAcquireResult
    {
        Image*     image = nullptr;
        ImageView* view  = nullptr; // Owned by the swapchain; retargeted on every acquire.
        Fence*     fence = nullptr;
    };

    enum class TL_NODISCARD SwapchainResult
    {
        Success,
        ErrorOutOfDate,
        ErrorSurfaceLost,
        ErrorDeviceLost,
        ErrorOutOfMemory,
        ErrorUnknown,
    };

    class RHI_EXPORT Queue
    {
    public:
        void beginAnnotation(const char* name, uint32_t bgra);
        void endAnnotation();
        void insertAnnotation(const char* name, uint32_t bgra);

        void submit(const QueueSubmitInfo& submitInfo);

        void waitIdle();
        void waitFence(Fence* fence, uint64_t value);
    };

    class RHI_EXPORT Device
    {
    public:
        BackendType                    getBackend() const;

        DeviceFeatures                 getFeatures() const;

        DeviceLimits                   getLimits() const;

        uint64_t                       garbageCollect();
        uint64_t                       getNativeHandle(NativeHandleType type, uint64_t handle);

        void                           waitIdle();

        Queue*                         getQueue(QueueType queueType);

        // ShaderModule
        ShaderModule*                  createShaderModule(const ShaderModuleCreateInfo& createInfo);
        void                           destroyShaderModule(ShaderModule* shaderModule);

        // BindGroupLayout
        BindGroupLayout*               createBindGroupLayout(const BindGroupLayoutCreateInfo& createInfo);
        void                           destroyBindGroupLayout(BindGroupLayout* handle);

        // BindGroup
        BindGroup*                     createBindGroup(const BindGroupCreateInfo& createInfo);
        void                           destroyBindGroup(BindGroup* handle);
        void                           updateBindGroup(BindGroup* handle, const BindGroupUpdateInfo& updateInfo);

        // PipelineLayout
        PipelineLayout*                createPipelineLayout(const PipelineLayoutCreateInfo& createInfo);
        void                           destroyPipelineLayout(PipelineLayout* handle);

        // Pipelines
        GraphicsPipeline*              createGraphicsPipeline(const GraphicsPipelineCreateInfo& createInfo);
        void                           destroyGraphicsPipeline(GraphicsPipeline* handle);
        ComputePipeline*               createComputePipeline(const ComputePipelineCreateInfo& createInfo);
        void                           destroyComputePipeline(ComputePipeline* handle);
        RayTracingPipeline*            createRayTracingPipeline(const RayTracingPipelineCreateInfo& createInfo);
        void                           destroyRayTracingPipeline(RayTracingPipeline* handle);
        void                           getShaderBindingTableEntry(RayTracingPipeline* handle, uint32_t group, size_t size, void* dstHandle);

        // Buffer
        Buffer*                        createBuffer(const BufferCreateInfo& createInfo);
        void                           destroyBuffer(Buffer* handle);
        uint64_t                       getBufferDeviceAddress(Buffer* buffer);
        DeviceMemoryPtr                mapBuffer(Buffer* buffer, uint64_t offset, uint64_t sizeBytes);
        void                           unmapBuffer(Buffer* buffer);

        void                           flushMappedBuffer(Buffer* buffer, uint64_t offset, uint64_t sizeBytes);

        // Copy into/out of a range of `buffer` mapped by mapBuffer; `offset` is from the buffer start. Prefer these over
        // writing through the mapped pointer: WebGPU copies straight into the mapping instead of a CPU-side copy.
        void                           writeMappedBuffer(Buffer* buffer, uint64_t offset, const void* src, size_t size);
        void                           readMappedBuffer(Buffer* buffer, uint64_t offset, void* dst, size_t size);

        // Image
        Image*                         createImage(const ImageCreateInfo& createInfo);
        void                           destroyImage(Image* handle); // All views of the image must be destroyed first.

        // ImageView
        ImageView*                     createImageView(const ImageViewCreateInfo& createInfo);
        void                           destroyImageView(ImageView* handle);

        // Sampler
        Sampler*                       createSampler(const SamplerCreateInfo& createInfo);
        void                           destroySampler(Sampler* handle);

        // Acceleration structures
        AccelerationStructure*         createAccelerationStructure(const AccelerationStructureCreateInfo& createInfo);
        void                           destroyAccelerationStructure(AccelerationStructure* handle);
        uint64_t                       getAccelerationStructureDeviceAddress(AccelerationStructure* handle);
        AccelerationStructureSizesInfo getAccelerationStructureSizesInfo(AccelerationStructure* as);
        Micromap*                      createMicromap(const MicromapCreateInfo& createInfo);
        void                           destroyMicromap(Micromap* handle);

        // CommandPool
        CommandPool*                   createCommandPool(const CommandPoolCreateInfo& createInfo);
        void                           destroyCommandPool(CommandPool* handle);

        // Fence
        Fence*                         createFence(const FenceCreateInfo& createInfo);
        void                           destroyFence(Fence* handle);
        uint64_t                       getFenceValue(Fence* handle);

        // QueryPool
        QueryPool*                     createQueryPool(const QueryPoolCreateInfo& createInfo);
        void                           destroyQueryPool(QueryPool* handle);

        // Swapchain
        Swapchain*                     createSwapchain(const SwapchainCreateInfo& createInfo);
        void                           destroySwapchain(Swapchain* swapchain);
        uint32_t                       getSwapchainImagesCount(Swapchain* swapchain);
        SwapchainAcquireResult         acquireSwapchainImage(Swapchain* swapchain);
        SurfaceCapabilities            getSwapchainSurfaceCapabilities(Swapchain* swapchain);
        SwapchainResult                resizeSwapchain(Swapchain* swapchain, const Size2D& size);
        SwapchainResult                configureSwapchain(Swapchain* swapchain, const SwapchainConfigureInfo& configInfo);
    };

    class RHI_EXPORT CommandPool
    {
    public:
        void         reset();
        CommandList* allocate();
    };

    class RHI_EXPORT CommandList
    {
    public:
        // state
        void begin();
        void end();

        // Debug markers
        void pushDebugMarker(const char* name, uint32_t bgra);
        void popDebugMarker();
        void insertDebugMarker(const char* name, uint32_t bgra);

        // Synchronization
        void addPipelineBarrier(TL::Span<const BarrierInfo> barriers, TL::Span<const ImageBarrierInfo> imageBarriers, TL::Span<const BufferBarrierInfo> bufferBarriers);

        // Pass setup
        void beginRenderPass(const RenderPassBeginInfo& beginInfo);
        void endRenderPass();
        void beginComputePass(const ComputePassBeginInfo& beginInfo);
        void endComputePass();

        // Conditional & device generated commands
        void beginConditionalCommands(const BufferBindingInfo& conditionBuffer, bool inverted);
        void endConditionalCommands();
        void execute(TL::Span<const CommandList*> commandLists);

        // Pipeline state binding
        void bindPipelineLayout(BindPoint bindPoint, const PipelineLayout* pipelineLayout);
        void setPushConstants(BindPoint bindPoint, uint32_t offset, TL::Block content);
        void pushBindGroup(BindPoint bindPoint, uint32_t firstGroup, TL::Span<const BindGroupUpdateInfo> updateInfos);
        void setBindGroups(BindPoint bindPoint, TL::Span<const BindGroupBindingInfo> bindGroups);
        void bindGraphicsPipeline(const GraphicsPipeline* pipelineState);
        void bindComputePipeline(const ComputePipeline* pipelineState);
        void bindRayTracingPipeline(const RayTracingPipeline* pipelineState);

        // Dynamic state
        void setViewport(float offsetX, float offsetY, float width, float height, float minDepth, float maxDepth);
        void setScissor(int32_t offsetX, int32_t offsetY, uint32_t width, uint32_t height);

        // Vertex input
        void bindVertexBuffers(uint32_t firstBinding, TL::Span<const BufferBindingInfo> vertexBuffers);
        void bindIndexBuffer(const BufferBindingInfo& indexBuffer, IndexType indexType);

        // draw
        void draw(uint32_t vertexCount, uint32_t instanceCount = 1, uint32_t firstVertex = 0, uint32_t firstInstance = 0);
        void drawIndexed(uint32_t indexCount, uint32_t instanceCount = 1, uint32_t firstIndex = 0, int32_t vertexOffset = 0, uint32_t firstInstance = 0);
        void drawMeshTasks(uint32_t x = 1, uint32_t y = 1, uint32_t z = 1);

        // draw Indirect
        void drawIndirect(const BufferBindingInfo& argumentBuffer, const BufferBindingInfo& countBuffer, uint32_t maxDrawCount, uint32_t stride);
        void drawIndexedIndirect(const BufferBindingInfo& argumentBuffer, const BufferBindingInfo& countBuffer, uint32_t maxDrawCount, uint32_t stride);
        void drawMeshTasksIndirect(const BufferBindingInfo& argumentBuffer, const BufferBindingInfo& countBuffer, uint32_t drawNum, uint32_t stride);

        // dispatch
        void dispatch(uint32_t x = 1, uint32_t y = 1, uint32_t z = 1);
        void dispatchIndirect(const BufferBindingInfo& argumentBuffer);

        // Ray Tracing dispatch
        void dispatchRays(const DispatchRaysInfo& dispatchRaysDesc);
        void dispatchRaysIndirect(const BufferBindingInfo& argumentBuffer);

        // Copy
        void copyBuffer(const Buffer* srcBuffer, uint64_t srcOffset, const Buffer* dstBuffer, uint64_t dstOffset, uint64_t size);
        void copyImage(const ImageCopyInfo& srcImage, const ImageCopyInfo& dstImage, const Size3D& size);
        void copyImageToBuffer(const ImageCopyInfo& srcImage, const ImageMemoryLayout& layout, const Buffer* dstBuffer);
        void copyBufferToImage(const Buffer* srcBuffer, const ImageCopyInfo& dstImage, const ImageMemoryLayout& layout);
        void copyAccelerationStructure(AccelerationStructure* dst, const AccelerationStructure* src, CopyMode copyMode);
        void copyMicromap(Micromap* dst, const Micromap* src, CopyMode copyMode);

        // Misc
        void clearBuffer(const BufferBindingInfo& buffer);

        // Acceleration structure & micromap builds
        void buildTlas(TL::Span<const TlasBuildInfo> buildInfos);
        void buildBlas(TL::Span<const BlasBuildInfo> buildInfos);
        void buildMicromaps(TL::Span<const MicromapBuildInfo> buildInfos);
        void writeAccelerationStructuresSizes(TL::Span<const AccelerationStructure*> accelerationStructures, QueryPool* queryPool, uint32_t queryPoolOffset);
        void writeMicromapsSizes(TL::Span<const Micromap*> micromaps, QueryPool* queryPool, uint32_t queryPoolOffset);

        // Query and timestamps
        void resetQueries(QueryPool* queryPool, uint32_t first, uint32_t count);
        void writeTimestamp(QueryPool* queryPool, uint32_t index);
        void beginQuery(QueryPool* queryPool, uint32_t index);
        void endQuery(QueryPool* queryPool, uint32_t index);
        void resolveQueries(QueryPool* queryPool, uint32_t first, uint32_t count, Buffer* dst, uint64_t dstOffset);
    };

    RHI_EXPORT const FormatInfo& getFormatInfo(Format format);

    struct Version
    {
        uint16_t major = 0;
        uint16_t minor = 0;
        uint32_t patch = 0;
    };

    struct ApplicationInfo
    {
        const char* applicationName        = nullptr;
        Version     applicationVersion     = {};
        const char* engineName             = nullptr;
        Version     engineVersion          = {};
        bool        enableVulkanRobustness = false;
    };

    RHI_EXPORT Device* createDevice(BackendType backend, const ApplicationInfo& appInfo);
    RHI_EXPORT void    destroyDevice(Device* device);
} // namespace neon::gpu
