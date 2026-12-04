#pragma once

#if RHI_BACKEND_VULKAN
    #include "vulkan.inl"
#endif

#if RHI_BACKEND_D3D12
    #include "d3d12.inl"
#endif

#if RHI_BACKEND_WEBGPU
    #include "webgpu.inl"
#endif

#if RHI_BACKEND_METAL
    #include "metal.inl"
#endif

#if !(RHI_BACKEND_VULKAN || RHI_BACKEND_D3D12 || RHI_BACKEND_WEBGPU || RHI_BACKEND_METAL)
    #error "The dynamic RHI backend needs at least one backend enabled"
#endif

#include <TL/Log.hpp>

namespace RHI::Dynamic
{
    using IDevice      = Device;
    using IQueue       = Queue;
    using ICommandPool = CommandPool;
    using ICommandList = CommandList;
#define define_rhi_pfn(funcName, returnType, ...) inline static returnType (*funcName)(__VA_ARGS__) = nullptr
    define_rhi_pfn(destroyDevice, void, Device*);
    define_rhi_pfn(deviceWaitIdle, void, Device*);
    define_rhi_pfn(queueBeginAnnotation, void, Queue*, const char*, uint32_t);
    define_rhi_pfn(queueEndAnnotation, void, Queue*);
    define_rhi_pfn(queueInsertAnnotation, void, Queue*, const char*, uint32_t);
    define_rhi_pfn(queueSubmit, void, Queue*, const QueueSubmitInfo&);
    define_rhi_pfn(queueWaitIdle, void, Queue*);
    define_rhi_pfn(queueWaitFence, void, Queue*, Fence*, uint64_t);
    define_rhi_pfn(deviceGetBackend, BackendType, const Device*);
    define_rhi_pfn(deviceGetFeatures, DeviceFeatures, const Device*);
    define_rhi_pfn(deviceGetLimits, DeviceLimits, const Device*);
    define_rhi_pfn(deviceGarbageCollect, uint64_t, Device*, uint64_t);
    define_rhi_pfn(deviceGetNativeHandle, uint64_t, Device*, NativeHandleType, uint64_t);
    define_rhi_pfn(deviceGetQueue, Queue*, Device*, QueueType);
    define_rhi_pfn(createShaderModule, ShaderModule*, Device*, const ShaderModuleCreateInfo&);
    define_rhi_pfn(destroyShaderModule, void, Device*, ShaderModule*);
    define_rhi_pfn(createBindGroupLayout, BindGroupLayout*, Device*, const BindGroupLayoutCreateInfo&);
    define_rhi_pfn(destroyBindGroupLayout, void, Device*, BindGroupLayout*);
    define_rhi_pfn(createBindGroup, BindGroup*, Device*, const BindGroupCreateInfo&);
    define_rhi_pfn(destroyBindGroup, void, Device*, BindGroup*);
    define_rhi_pfn(bindGroupUpdate, void, Device*, BindGroup*, const BindGroupUpdateInfo&);
    define_rhi_pfn(createPipelineLayout, PipelineLayout*, Device*, const PipelineLayoutCreateInfo&);
    define_rhi_pfn(destroyPipelineLayout, void, Device*, PipelineLayout*);
    define_rhi_pfn(createGraphicsPipeline, GraphicsPipeline*, Device*, const GraphicsPipelineCreateInfo&);
    define_rhi_pfn(destroyGraphicsPipeline, void, Device*, GraphicsPipeline*);
    define_rhi_pfn(createComputePipeline, ComputePipeline*, Device*, const ComputePipelineCreateInfo&);
    define_rhi_pfn(destroyComputePipeline, void, Device*, ComputePipeline*);
    define_rhi_pfn(createRayTracingPipeline, RayTracingPipeline*, Device*, const RayTracingPipelineCreateInfo&);
    define_rhi_pfn(destroyRayTracingPipeline, void, Device*, RayTracingPipeline*);
    define_rhi_pfn(rayTracingPipelineGetShaderBindingTableEntry, void, Device*, RayTracingPipeline*, uint32_t, size_t, void*);
    define_rhi_pfn(createBuffer, Buffer*, Device*, const BufferCreateInfo&);
    define_rhi_pfn(destroyBuffer, void, Device*, Buffer*);
    define_rhi_pfn(bufferGetDeviceAddress, uint64_t, Device*, Buffer*);
    define_rhi_pfn(bufferMap, DeviceMemoryPtr, Device*, Buffer*, uint64_t, uint64_t);
    define_rhi_pfn(bufferUnmap, void, Device*, Buffer*);
    define_rhi_pfn(bufferFlush, void, Device*, Buffer*, uint64_t, uint64_t);
    define_rhi_pfn(bufferWriteMapped, void, Device*, Buffer*, uint64_t, const void*, size_t);
    define_rhi_pfn(bufferReadMapped, void, Device*, Buffer*, uint64_t, void*, size_t);
    define_rhi_pfn(createImage, Image*, Device*, const ImageCreateInfo&);
    define_rhi_pfn(destroyImage, void, Device*, Image*);
    define_rhi_pfn(createImageView, ImageView*, Device*, const ImageViewCreateInfo&);
    define_rhi_pfn(destroyImageView, void, Device*, ImageView*);
    define_rhi_pfn(createSampler, Sampler*, Device*, const SamplerCreateInfo&);
    define_rhi_pfn(destroySampler, void, Device*, Sampler*);
    define_rhi_pfn(createAccelerationStructure, AccelerationStructure*, Device*, const AccelerationStructureCreateInfo&);
    define_rhi_pfn(destroyAccelerationStructure, void, Device*, AccelerationStructure*);
    define_rhi_pfn(accelerationStructureGetDeviceAddress, uint64_t, Device*, AccelerationStructure*);
    define_rhi_pfn(accelerationStructureGetSizesInfo, AccelerationStructureSizesInfo, Device*, AccelerationStructure*);
    define_rhi_pfn(createMicromap, Micromap*, Device*, const MicromapCreateInfo&);
    define_rhi_pfn(destroyMicromap, void, Device*, Micromap*);
    define_rhi_pfn(createCommandPool, CommandPool*, Device*, const CommandPoolCreateInfo&);
    define_rhi_pfn(destroyCommandPool, void, Device*, CommandPool*);
    define_rhi_pfn(createFence, Fence*, Device*, const FenceCreateInfo&);
    define_rhi_pfn(destroyFence, void, Device*, Fence*);
    define_rhi_pfn(fenceGetValue, uint64_t, Device*, Fence*);
    define_rhi_pfn(createQueryPool, QueryPool*, Device*, const QueryPoolCreateInfo&);
    define_rhi_pfn(destroyQueryPool, void, Device*, QueryPool*);
    define_rhi_pfn(createSwapchain, Swapchain*, Device*, const SwapchainCreateInfo&);
    define_rhi_pfn(destroySwapchain, void, Device*, Swapchain*);
    define_rhi_pfn(swapchainGetImagesCount, uint32_t, Device*, Swapchain*);
    define_rhi_pfn(swapchainAcquireImage, SwapchainAcquireResult, Device*, Swapchain*);
    define_rhi_pfn(swapchainGetSurfaceCapabilities, SurfaceCapabilities, Device*, Swapchain*);
    define_rhi_pfn(swapchainResize, SwapchainResult, Device*, Swapchain*, const Size2D&);
    define_rhi_pfn(swapchainConfigure, SwapchainResult, Device*, Swapchain*, const SwapchainConfigureInfo&);
    define_rhi_pfn(commandPoolReset, void, CommandPool*);
    define_rhi_pfn(commandPoolAllocate, CommandList*, CommandPool*);
    define_rhi_pfn(cmdBegin, void, CommandList*);
    define_rhi_pfn(cmdEnd, void, CommandList*);
    define_rhi_pfn(cmdPushDebugMarker, void, CommandList*, const char*, uint32_t);
    define_rhi_pfn(cmdPopDebugMarker, void, CommandList*);
    define_rhi_pfn(cmdInsertDebugMarker, void, CommandList*, const char*, uint32_t);
    define_rhi_pfn(cmdAddPipelineBarrier, void, CommandList*, TL::Span<const BarrierInfo>, TL::Span<const ImageBarrierInfo>, TL::Span<const BufferBarrierInfo>);
    define_rhi_pfn(cmdBeginRenderPass, void, CommandList*, const RenderPassBeginInfo&);
    define_rhi_pfn(cmdEndRenderPass, void, CommandList*);
    define_rhi_pfn(cmdBeginComputePass, void, CommandList*, const ComputePassBeginInfo&);
    define_rhi_pfn(cmdEndComputePass, void, CommandList*);
    define_rhi_pfn(cmdBeginConditionalCommands, void, CommandList*, const BufferBindingInfo&, bool);
    define_rhi_pfn(cmdEndConditionalCommands, void, CommandList*);
    define_rhi_pfn(cmdExecute, void, CommandList*, TL::Span<const CommandList*>);
    define_rhi_pfn(cmdBindPipelineLayout, void, CommandList*, BindPoint, const PipelineLayout*);
    define_rhi_pfn(cmdSetPushConstants, void, CommandList*, BindPoint, uint32_t, TL::Block);
    define_rhi_pfn(cmdPushBindGroup, void, CommandList*, BindPoint, uint32_t, TL::Span<const BindGroupUpdateInfo>);
    define_rhi_pfn(cmdSetBindGroups, void, CommandList*, BindPoint, TL::Span<const BindGroupBindingInfo>);
    define_rhi_pfn(cmdBindGraphicsPipeline, void, CommandList*, const GraphicsPipeline*);
    define_rhi_pfn(cmdBindComputePipeline, void, CommandList*, const ComputePipeline*);
    define_rhi_pfn(cmdBindRayTracingPipeline, void, CommandList*, const RayTracingPipeline*);
    define_rhi_pfn(cmdSetViewport, void, CommandList*, float, float, float, float, float, float);
    define_rhi_pfn(cmdSetScissor, void, CommandList*, int32_t, int32_t, uint32_t, uint32_t);
    define_rhi_pfn(cmdBindVertexBuffers, void, CommandList*, uint32_t, TL::Span<const BufferBindingInfo>);
    define_rhi_pfn(cmdBindIndexBuffer, void, CommandList*, const BufferBindingInfo&, IndexType);
    define_rhi_pfn(cmdDraw, void, CommandList*, uint32_t, uint32_t, uint32_t, uint32_t);
    define_rhi_pfn(cmdDrawIndexed, void, CommandList*, uint32_t, uint32_t, uint32_t, int32_t, uint32_t);
    define_rhi_pfn(cmdDrawMeshTasks, void, CommandList*, uint32_t, uint32_t, uint32_t);
    define_rhi_pfn(cmdDrawIndirect, void, CommandList*, const BufferBindingInfo&, const BufferBindingInfo&, uint32_t, uint32_t);
    define_rhi_pfn(cmdDrawIndexedIndirect, void, CommandList*, const BufferBindingInfo&, const BufferBindingInfo&, uint32_t, uint32_t);
    define_rhi_pfn(cmdDrawMeshTasksIndirect, void, CommandList*, const BufferBindingInfo&, const BufferBindingInfo&, uint32_t, uint32_t);
    define_rhi_pfn(cmdDispatch, void, CommandList*, uint32_t, uint32_t, uint32_t);
    define_rhi_pfn(cmdDispatchIndirect, void, CommandList*, const BufferBindingInfo&);
    define_rhi_pfn(cmdDispatchRays, void, CommandList*, const DispatchRaysInfo&);
    define_rhi_pfn(cmdDispatchRaysIndirect, void, CommandList*, const BufferBindingInfo&);
    define_rhi_pfn(cmdCopyBuffer, void, CommandList*, const Buffer*, uint64_t, const Buffer*, uint64_t, uint64_t);
    define_rhi_pfn(cmdCopyImage, void, CommandList*, const ImageCopyInfo&, const ImageCopyInfo&, const Size3D&);
    define_rhi_pfn(cmdCopyImageToBuffer, void, CommandList*, const ImageCopyInfo&, const ImageMemoryLayout&, const Buffer*);
    define_rhi_pfn(cmdCopyBufferToImage, void, CommandList*, const Buffer*, const ImageCopyInfo&, const ImageMemoryLayout&);
    define_rhi_pfn(cmdCopyAccelerationStructure, void, CommandList*, AccelerationStructure*, const AccelerationStructure*, CopyMode);
    define_rhi_pfn(cmdCopyMicromap, void, CommandList*, Micromap*, const Micromap*, CopyMode);
    define_rhi_pfn(cmdClearBuffer, void, CommandList*, const BufferBindingInfo&);
    define_rhi_pfn(cmdBuildTlas, void, CommandList*, TL::Span<const TlasBuildInfo>);
    define_rhi_pfn(cmdBuildBlas, void, CommandList*, TL::Span<const BlasBuildInfo>);
    define_rhi_pfn(cmdBuildMicromaps, void, CommandList*, TL::Span<const MicromapBuildInfo>);
    define_rhi_pfn(cmdWriteAccelerationStructuresSizes, void, CommandList*, TL::Span<const AccelerationStructure*>, QueryPool*, uint32_t);
    define_rhi_pfn(cmdWriteMicromapsSizes, void, CommandList*, TL::Span<const Micromap*>, QueryPool*, uint32_t);
    define_rhi_pfn(cmdResetQueries, void, CommandList*, QueryPool*, uint32_t, uint32_t);
    define_rhi_pfn(cmdWriteTimestamp, void, CommandList*, QueryPool*, uint32_t);
    define_rhi_pfn(cmdBeginQuery, void, CommandList*, QueryPool*, uint32_t);
    define_rhi_pfn(cmdEndQuery, void, CommandList*, QueryPool*, uint32_t);
    define_rhi_pfn(cmdResolveQueries, void, CommandList*, QueryPool*, uint32_t, uint32_t, Buffer*, uint64_t);
#undef define_rhi_pfn
} // namespace RHI::Dynamic

// Outside RHI::Dynamic so the unqualified calls skip its pointers and find the backend's functions by ADL.
namespace RHI::DynamicBinding
{
    template<typename IDevice, typename IQueue, typename ICommandPool, typename ICommandList>
    inline static void bindBackend()
    {
        // clang-format off
        Dynamic::destroyDevice = [](Device* self) { return destroyDevice((IDevice*)self); };
        Dynamic::deviceWaitIdle = [](Device* self) { return deviceWaitIdle((IDevice*)self); };
        Dynamic::queueBeginAnnotation = [](Queue* self, auto... args) { return queueBeginAnnotation((IQueue*)self, args...); };
        Dynamic::queueEndAnnotation = [](Queue* self) { return queueEndAnnotation((IQueue*)self); };
        Dynamic::queueInsertAnnotation = [](Queue* self, auto... args) { return queueInsertAnnotation((IQueue*)self, args...); };
        Dynamic::queueSubmit = [](Queue* self, auto... args) { return queueSubmit((IQueue*)self, args...); };
        Dynamic::queueWaitIdle = [](Queue* self) { return queueWaitIdle((IQueue*)self); };
        Dynamic::queueWaitFence = [](Queue* self, auto... args) { return queueWaitFence((IQueue*)self, args...); };
        Dynamic::deviceGetBackend = [](const Device* self) { return deviceGetBackend((IDevice*)self); };
        Dynamic::deviceGetFeatures = [](const Device* self) { return deviceGetFeatures((IDevice*)self); };
        Dynamic::deviceGetLimits = [](const Device* self) { return deviceGetLimits((IDevice*)self); };
        Dynamic::deviceGarbageCollect = [](Device* self, auto... args) { return deviceGarbageCollect((IDevice*)self, args...); };
        Dynamic::deviceGetNativeHandle = [](Device* self, auto... args) { return deviceGetNativeHandle((IDevice*)self, args...); };
        Dynamic::deviceGetQueue = [](Device* self, auto... args) { return deviceGetQueue((IDevice*)self, args...); };
        Dynamic::createShaderModule = [](Device* self, auto... args) { return createShaderModule((IDevice*)self, args...); };
        Dynamic::destroyShaderModule = [](Device* self, auto... args) { return destroyShaderModule((IDevice*)self, args...); };
        Dynamic::createBindGroupLayout = [](Device* self, auto... args) { return createBindGroupLayout((IDevice*)self, args...); };
        Dynamic::destroyBindGroupLayout = [](Device* self, auto... args) { return destroyBindGroupLayout((IDevice*)self, args...); };
        Dynamic::createBindGroup = [](Device* self, auto... args) { return createBindGroup((IDevice*)self, args...); };
        Dynamic::destroyBindGroup = [](Device* self, auto... args) { return destroyBindGroup((IDevice*)self, args...); };
        Dynamic::bindGroupUpdate = [](Device* self, auto... args) { return bindGroupUpdate((IDevice*)self, args...); };
        Dynamic::createPipelineLayout = [](Device* self, auto... args) { return createPipelineLayout((IDevice*)self, args...); };
        Dynamic::destroyPipelineLayout = [](Device* self, auto... args) { return destroyPipelineLayout((IDevice*)self, args...); };
        Dynamic::createGraphicsPipeline = [](Device* self, auto... args) { return createGraphicsPipeline((IDevice*)self, args...); };
        Dynamic::destroyGraphicsPipeline = [](Device* self, auto... args) { return destroyGraphicsPipeline((IDevice*)self, args...); };
        Dynamic::createComputePipeline = [](Device* self, auto... args) { return createComputePipeline((IDevice*)self, args...); };
        Dynamic::destroyComputePipeline = [](Device* self, auto... args) { return destroyComputePipeline((IDevice*)self, args...); };
        Dynamic::createRayTracingPipeline = [](Device* self, auto... args) { return createRayTracingPipeline((IDevice*)self, args...); };
        Dynamic::destroyRayTracingPipeline = [](Device* self, auto... args) { return destroyRayTracingPipeline((IDevice*)self, args...); };
        Dynamic::rayTracingPipelineGetShaderBindingTableEntry = [](Device* self, auto... args) { return rayTracingPipelineGetShaderBindingTableEntry((IDevice*)self, args...); };
        Dynamic::createBuffer = [](Device* self, auto... args) { return createBuffer((IDevice*)self, args...); };
        Dynamic::destroyBuffer = [](Device* self, auto... args) { return destroyBuffer((IDevice*)self, args...); };
        Dynamic::bufferGetDeviceAddress = [](Device* self, auto... args) { return bufferGetDeviceAddress((IDevice*)self, args...); };
        Dynamic::bufferMap = [](Device* self, auto... args) { return bufferMap((IDevice*)self, args...); };
        Dynamic::bufferUnmap = [](Device* self, auto... args) { return bufferUnmap((IDevice*)self, args...); };
        Dynamic::bufferFlush = [](Device* self, auto... args) { return bufferFlush((IDevice*)self, args...); };
        Dynamic::bufferWriteMapped = [](Device* self, auto... args) { return bufferWriteMapped((IDevice*)self, args...); };
        Dynamic::bufferReadMapped = [](Device* self, auto... args) { return bufferReadMapped((IDevice*)self, args...); };
        Dynamic::createImage = [](Device* self, auto... args) { return createImage((IDevice*)self, args...); };
        Dynamic::destroyImage = [](Device* self, auto... args) { return destroyImage((IDevice*)self, args...); };
        Dynamic::createImageView = [](Device* self, auto... args) { return createImageView((IDevice*)self, args...); };
        Dynamic::destroyImageView = [](Device* self, auto... args) { return destroyImageView((IDevice*)self, args...); };
        Dynamic::createSampler = [](Device* self, auto... args) { return createSampler((IDevice*)self, args...); };
        Dynamic::destroySampler = [](Device* self, auto... args) { return destroySampler((IDevice*)self, args...); };
        Dynamic::createAccelerationStructure = [](Device* self, auto... args) { return createAccelerationStructure((IDevice*)self, args...); };
        Dynamic::destroyAccelerationStructure = [](Device* self, auto... args) { return destroyAccelerationStructure((IDevice*)self, args...); };
        Dynamic::accelerationStructureGetDeviceAddress = [](Device* self, auto... args) { return accelerationStructureGetDeviceAddress((IDevice*)self, args...); };
        Dynamic::accelerationStructureGetSizesInfo = [](Device* self, auto... args) { return accelerationStructureGetSizesInfo((IDevice*)self, args...); };
        Dynamic::createMicromap = [](Device* self, auto... args) { return createMicromap((IDevice*)self, args...); };
        Dynamic::destroyMicromap = [](Device* self, auto... args) { return destroyMicromap((IDevice*)self, args...); };
        Dynamic::createCommandPool = [](Device* self, auto... args) { return createCommandPool((IDevice*)self, args...); };
        Dynamic::destroyCommandPool = [](Device* self, auto... args) { return destroyCommandPool((IDevice*)self, args...); };
        Dynamic::createFence = [](Device* self, auto... args) { return createFence((IDevice*)self, args...); };
        Dynamic::destroyFence = [](Device* self, auto... args) { return destroyFence((IDevice*)self, args...); };
        Dynamic::fenceGetValue = [](Device* self, auto... args) { return fenceGetValue((IDevice*)self, args...); };
        Dynamic::createQueryPool = [](Device* self, auto... args) { return createQueryPool((IDevice*)self, args...); };
        Dynamic::destroyQueryPool = [](Device* self, auto... args) { return destroyQueryPool((IDevice*)self, args...); };
        Dynamic::createSwapchain = [](Device* self, auto... args) { return createSwapchain((IDevice*)self, args...); };
        Dynamic::destroySwapchain = [](Device* self, auto... args) { return destroySwapchain((IDevice*)self, args...); };
        Dynamic::swapchainGetImagesCount = [](Device* self, auto... args) { return swapchainGetImagesCount((IDevice*)self, args...); };
        Dynamic::swapchainAcquireImage = [](Device* self, auto... args) { return swapchainAcquireImage((IDevice*)self, args...); };
        Dynamic::swapchainGetSurfaceCapabilities = [](Device* self, auto... args) { return swapchainGetSurfaceCapabilities((IDevice*)self, args...); };
        Dynamic::swapchainResize = [](Device* self, auto... args) { return swapchainResize((IDevice*)self, args...); };
        Dynamic::swapchainConfigure = [](Device* self, auto... args) { return swapchainConfigure((IDevice*)self, args...); };
        Dynamic::commandPoolReset = [](CommandPool* self) { return commandPoolReset((ICommandPool*)self); };
        Dynamic::commandPoolAllocate = [](CommandPool* self) { return commandPoolAllocate((ICommandPool*)self); };
        Dynamic::cmdBegin = [](CommandList* self) { return cmdBegin((ICommandList*)self); };
        Dynamic::cmdEnd = [](CommandList* self) { return cmdEnd((ICommandList*)self); };
        Dynamic::cmdPushDebugMarker = [](CommandList* self, auto... args) { return cmdPushDebugMarker((ICommandList*)self, args...); };
        Dynamic::cmdPopDebugMarker = [](CommandList* self) { return cmdPopDebugMarker((ICommandList*)self); };
        Dynamic::cmdInsertDebugMarker = [](CommandList* self, auto... args) { return cmdInsertDebugMarker((ICommandList*)self, args...); };
        Dynamic::cmdAddPipelineBarrier = [](CommandList* self, auto... args) { return cmdAddPipelineBarrier((ICommandList*)self, args...); };
        Dynamic::cmdBeginRenderPass = [](CommandList* self, auto... args) { return cmdBeginRenderPass((ICommandList*)self, args...); };
        Dynamic::cmdEndRenderPass = [](CommandList* self) { return cmdEndRenderPass((ICommandList*)self); };
        Dynamic::cmdBeginComputePass = [](CommandList* self, auto... args) { return cmdBeginComputePass((ICommandList*)self, args...); };
        Dynamic::cmdEndComputePass = [](CommandList* self) { return cmdEndComputePass((ICommandList*)self); };
        Dynamic::cmdBeginConditionalCommands = [](CommandList* self, auto... args) { return cmdBeginConditionalCommands((ICommandList*)self, args...); };
        Dynamic::cmdEndConditionalCommands = [](CommandList* self) { return cmdEndConditionalCommands((ICommandList*)self); };
        Dynamic::cmdExecute = [](CommandList* self, auto... args) { return cmdExecute((ICommandList*)self, args...); };
        Dynamic::cmdBindPipelineLayout = [](CommandList* self, auto... args) { return cmdBindPipelineLayout((ICommandList*)self, args...); };
        Dynamic::cmdSetPushConstants = [](CommandList* self, auto... args) { return cmdSetPushConstants((ICommandList*)self, args...); };
        Dynamic::cmdPushBindGroup = [](CommandList* self, auto... args) { return cmdPushBindGroup((ICommandList*)self, args...); };
        Dynamic::cmdSetBindGroups = [](CommandList* self, auto... args) { return cmdSetBindGroups((ICommandList*)self, args...); };
        Dynamic::cmdBindGraphicsPipeline = [](CommandList* self, auto... args) { return cmdBindGraphicsPipeline((ICommandList*)self, args...); };
        Dynamic::cmdBindComputePipeline = [](CommandList* self, auto... args) { return cmdBindComputePipeline((ICommandList*)self, args...); };
        Dynamic::cmdBindRayTracingPipeline = [](CommandList* self, auto... args) { return cmdBindRayTracingPipeline((ICommandList*)self, args...); };
        Dynamic::cmdSetViewport = [](CommandList* self, auto... args) { return cmdSetViewport((ICommandList*)self, args...); };
        Dynamic::cmdSetScissor = [](CommandList* self, auto... args) { return cmdSetScissor((ICommandList*)self, args...); };
        Dynamic::cmdBindVertexBuffers = [](CommandList* self, auto... args) { return cmdBindVertexBuffers((ICommandList*)self, args...); };
        Dynamic::cmdBindIndexBuffer = [](CommandList* self, auto... args) { return cmdBindIndexBuffer((ICommandList*)self, args...); };
        Dynamic::cmdDraw = [](CommandList* self, auto... args) { return cmdDraw((ICommandList*)self, args...); };
        Dynamic::cmdDrawIndexed = [](CommandList* self, auto... args) { return cmdDrawIndexed((ICommandList*)self, args...); };
        Dynamic::cmdDrawMeshTasks = [](CommandList* self, auto... args) { return cmdDrawMeshTasks((ICommandList*)self, args...); };
        Dynamic::cmdDrawIndirect = [](CommandList* self, auto... args) { return cmdDrawIndirect((ICommandList*)self, args...); };
        Dynamic::cmdDrawIndexedIndirect = [](CommandList* self, auto... args) { return cmdDrawIndexedIndirect((ICommandList*)self, args...); };
        Dynamic::cmdDrawMeshTasksIndirect = [](CommandList* self, auto... args) { return cmdDrawMeshTasksIndirect((ICommandList*)self, args...); };
        Dynamic::cmdDispatch = [](CommandList* self, auto... args) { return cmdDispatch((ICommandList*)self, args...); };
        Dynamic::cmdDispatchIndirect = [](CommandList* self, auto... args) { return cmdDispatchIndirect((ICommandList*)self, args...); };
        Dynamic::cmdDispatchRays = [](CommandList* self, auto... args) { return cmdDispatchRays((ICommandList*)self, args...); };
        Dynamic::cmdDispatchRaysIndirect = [](CommandList* self, auto... args) { return cmdDispatchRaysIndirect((ICommandList*)self, args...); };
        Dynamic::cmdCopyBuffer = [](CommandList* self, auto... args) { return cmdCopyBuffer((ICommandList*)self, args...); };
        Dynamic::cmdCopyImage = [](CommandList* self, auto... args) { return cmdCopyImage((ICommandList*)self, args...); };
        Dynamic::cmdCopyImageToBuffer = [](CommandList* self, auto... args) { return cmdCopyImageToBuffer((ICommandList*)self, args...); };
        Dynamic::cmdCopyBufferToImage = [](CommandList* self, auto... args) { return cmdCopyBufferToImage((ICommandList*)self, args...); };
        Dynamic::cmdCopyAccelerationStructure = [](CommandList* self, auto... args) { return cmdCopyAccelerationStructure((ICommandList*)self, args...); };
        Dynamic::cmdCopyMicromap = [](CommandList* self, auto... args) { return cmdCopyMicromap((ICommandList*)self, args...); };
        Dynamic::cmdClearBuffer = [](CommandList* self, auto... args) { return cmdClearBuffer((ICommandList*)self, args...); };
        Dynamic::cmdBuildTlas = [](CommandList* self, auto... args) { return cmdBuildTlas((ICommandList*)self, args...); };
        Dynamic::cmdBuildBlas = [](CommandList* self, auto... args) { return cmdBuildBlas((ICommandList*)self, args...); };
        Dynamic::cmdBuildMicromaps = [](CommandList* self, auto... args) { return cmdBuildMicromaps((ICommandList*)self, args...); };
        Dynamic::cmdWriteAccelerationStructuresSizes = [](CommandList* self, auto... args) { return cmdWriteAccelerationStructuresSizes((ICommandList*)self, args...); };
        Dynamic::cmdWriteMicromapsSizes = [](CommandList* self, auto... args) { return cmdWriteMicromapsSizes((ICommandList*)self, args...); };
        Dynamic::cmdResetQueries = [](CommandList* self, auto... args) { return cmdResetQueries((ICommandList*)self, args...); };
        Dynamic::cmdWriteTimestamp = [](CommandList* self, auto... args) { return cmdWriteTimestamp((ICommandList*)self, args...); };
        Dynamic::cmdBeginQuery = [](CommandList* self, auto... args) { return cmdBeginQuery((ICommandList*)self, args...); };
        Dynamic::cmdEndQuery = [](CommandList* self, auto... args) { return cmdEndQuery((ICommandList*)self, args...); };
        Dynamic::cmdResolveQueries = [](CommandList* self, auto... args) { return cmdResolveQueries((ICommandList*)self, args...); };
        // clang-format on
    }
} // namespace RHI::DynamicBinding

namespace RHI::Dynamic
{
    inline static Device* createDevice(BackendType backend, const ApplicationInfo& appInfo)
    {
        TL::LogInfo("RHI: initializing dynamic dispatch table");
        switch (backend)
        {
#if RHI_BACKEND_VULKAN
        case BackendType::Vulkan1_3:
            DynamicBinding::bindBackend<Vulkan::IDevice, Vulkan::IQueue, Vulkan::ICommandPool, Vulkan::ICommandList>();
            return Vulkan::createDevice(backend, appInfo);
#endif
#if RHI_BACKEND_D3D12
        case BackendType::DirectX12_2:
            DynamicBinding::bindBackend<D3D12::IDevice, D3D12::IQueue, D3D12::ICommandPool, D3D12::ICommandList>();
            return D3D12::createDevice(backend, appInfo);
#endif
#if RHI_BACKEND_WEBGPU
        case BackendType::WebGPU:
            DynamicBinding::bindBackend<WebGPU::IDevice, WebGPU::IQueue, WebGPU::ICommandPool, WebGPU::ICommandList>();
            return WebGPU::createDevice(backend, appInfo);
#endif
#if RHI_BACKEND_METAL
        case BackendType::Metal3:
            DynamicBinding::bindBackend<Metal::IDevice, Metal::IQueue, Metal::ICommandPool, Metal::ICommandList>();
            return Metal::createDevice(backend, appInfo);
#endif
        default:
            TL::LogError("RHI: backend {} is not compiled in", uint32_t(backend));
            return nullptr;
        }
    }
} // namespace RHI::Dynamic
