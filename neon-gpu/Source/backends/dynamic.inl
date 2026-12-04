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

namespace neon::gpu::dynamic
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
} // namespace neon::gpu::dynamic

// Outside gpu::dynamic so the unqualified calls skip its pointers and find the backend's functions by ADL.
namespace neon::gpu::dynamicBinding
{
    template<typename IDevice, typename IQueue, typename ICommandPool, typename ICommandList>
    inline static void bindBackend()
    {
        // clang-format off
        dynamic::deviceWaitIdle = [](Device* self) { return deviceWaitIdle((IDevice*)self); };
        dynamic::queueBeginAnnotation = [](Queue* self, auto... args) { return queueBeginAnnotation((IQueue*)self, args...); };
        dynamic::queueEndAnnotation = [](Queue* self) { return queueEndAnnotation((IQueue*)self); };
        dynamic::queueInsertAnnotation = [](Queue* self, auto... args) { return queueInsertAnnotation((IQueue*)self, args...); };
        dynamic::queueSubmit = [](Queue* self, auto... args) { return queueSubmit((IQueue*)self, args...); };
        dynamic::queueWaitIdle = [](Queue* self) { return queueWaitIdle((IQueue*)self); };
        dynamic::queueWaitFence = [](Queue* self, auto... args) { return queueWaitFence((IQueue*)self, args...); };
        dynamic::deviceGetBackend = [](const Device* self) { return deviceGetBackend((IDevice*)self); };
        dynamic::deviceGetFeatures = [](const Device* self) { return deviceGetFeatures((IDevice*)self); };
        dynamic::deviceGetLimits = [](const Device* self) { return deviceGetLimits((IDevice*)self); };
        dynamic::deviceGarbageCollect = [](Device* self, auto... args) { return deviceGarbageCollect((IDevice*)self, args...); };
        dynamic::deviceGetNativeHandle = [](Device* self, auto... args) { return deviceGetNativeHandle((IDevice*)self, args...); };
        dynamic::deviceGetQueue = [](Device* self, auto... args) { return deviceGetQueue((IDevice*)self, args...); };
        dynamic::createShaderModule = [](Device* self, auto... args) { return createShaderModule((IDevice*)self, args...); };
        dynamic::destroyShaderModule = [](Device* self, auto... args) { return destroyShaderModule((IDevice*)self, args...); };
        dynamic::createBindGroupLayout = [](Device* self, auto... args) { return createBindGroupLayout((IDevice*)self, args...); };
        dynamic::destroyBindGroupLayout = [](Device* self, auto... args) { return destroyBindGroupLayout((IDevice*)self, args...); };
        dynamic::createBindGroup = [](Device* self, auto... args) { return createBindGroup((IDevice*)self, args...); };
        dynamic::destroyBindGroup = [](Device* self, auto... args) { return destroyBindGroup((IDevice*)self, args...); };
        dynamic::bindGroupUpdate = [](Device* self, auto... args) { return bindGroupUpdate((IDevice*)self, args...); };
        dynamic::createPipelineLayout = [](Device* self, auto... args) { return createPipelineLayout((IDevice*)self, args...); };
        dynamic::destroyPipelineLayout = [](Device* self, auto... args) { return destroyPipelineLayout((IDevice*)self, args...); };
        dynamic::createGraphicsPipeline = [](Device* self, auto... args) { return createGraphicsPipeline((IDevice*)self, args...); };
        dynamic::destroyGraphicsPipeline = [](Device* self, auto... args) { return destroyGraphicsPipeline((IDevice*)self, args...); };
        dynamic::createComputePipeline = [](Device* self, auto... args) { return createComputePipeline((IDevice*)self, args...); };
        dynamic::destroyComputePipeline = [](Device* self, auto... args) { return destroyComputePipeline((IDevice*)self, args...); };
        dynamic::createRayTracingPipeline = [](Device* self, auto... args) { return createRayTracingPipeline((IDevice*)self, args...); };
        dynamic::destroyRayTracingPipeline = [](Device* self, auto... args) { return destroyRayTracingPipeline((IDevice*)self, args...); };
        dynamic::rayTracingPipelineGetShaderBindingTableEntry = [](Device* self, auto... args) { return rayTracingPipelineGetShaderBindingTableEntry((IDevice*)self, args...); };
        dynamic::createBuffer = [](Device* self, auto... args) { return createBuffer((IDevice*)self, args...); };
        dynamic::destroyBuffer = [](Device* self, auto... args) { return destroyBuffer((IDevice*)self, args...); };
        dynamic::bufferGetDeviceAddress = [](Device* self, auto... args) { return bufferGetDeviceAddress((IDevice*)self, args...); };
        dynamic::bufferMap = [](Device* self, auto... args) { return bufferMap((IDevice*)self, args...); };
        dynamic::bufferUnmap = [](Device* self, auto... args) { return bufferUnmap((IDevice*)self, args...); };
        dynamic::bufferFlush = [](Device* self, auto... args) { return bufferFlush((IDevice*)self, args...); };
        dynamic::bufferWriteMapped = [](Device* self, auto... args) { return bufferWriteMapped((IDevice*)self, args...); };
        dynamic::bufferReadMapped = [](Device* self, auto... args) { return bufferReadMapped((IDevice*)self, args...); };
        dynamic::createImage = [](Device* self, auto... args) { return createImage((IDevice*)self, args...); };
        dynamic::destroyImage = [](Device* self, auto... args) { return destroyImage((IDevice*)self, args...); };
        dynamic::createImageView = [](Device* self, auto... args) { return createImageView((IDevice*)self, args...); };
        dynamic::destroyImageView = [](Device* self, auto... args) { return destroyImageView((IDevice*)self, args...); };
        dynamic::createSampler = [](Device* self, auto... args) { return createSampler((IDevice*)self, args...); };
        dynamic::destroySampler = [](Device* self, auto... args) { return destroySampler((IDevice*)self, args...); };
        dynamic::createAccelerationStructure = [](Device* self, auto... args) { return createAccelerationStructure((IDevice*)self, args...); };
        dynamic::destroyAccelerationStructure = [](Device* self, auto... args) { return destroyAccelerationStructure((IDevice*)self, args...); };
        dynamic::accelerationStructureGetDeviceAddress = [](Device* self, auto... args) { return accelerationStructureGetDeviceAddress((IDevice*)self, args...); };
        dynamic::accelerationStructureGetSizesInfo = [](Device* self, auto... args) { return accelerationStructureGetSizesInfo((IDevice*)self, args...); };
        dynamic::createMicromap = [](Device* self, auto... args) { return createMicromap((IDevice*)self, args...); };
        dynamic::destroyMicromap = [](Device* self, auto... args) { return destroyMicromap((IDevice*)self, args...); };
        dynamic::createCommandPool = [](Device* self, auto... args) { return createCommandPool((IDevice*)self, args...); };
        dynamic::destroyCommandPool = [](Device* self, auto... args) { return destroyCommandPool((IDevice*)self, args...); };
        dynamic::createFence = [](Device* self, auto... args) { return createFence((IDevice*)self, args...); };
        dynamic::destroyFence = [](Device* self, auto... args) { return destroyFence((IDevice*)self, args...); };
        dynamic::fenceGetValue = [](Device* self, auto... args) { return fenceGetValue((IDevice*)self, args...); };
        dynamic::createQueryPool = [](Device* self, auto... args) { return createQueryPool((IDevice*)self, args...); };
        dynamic::destroyQueryPool = [](Device* self, auto... args) { return destroyQueryPool((IDevice*)self, args...); };
        dynamic::createSwapchain = [](Device* self, auto... args) { return createSwapchain((IDevice*)self, args...); };
        dynamic::destroySwapchain = [](Device* self, auto... args) { return destroySwapchain((IDevice*)self, args...); };
        dynamic::swapchainGetImagesCount = [](Device* self, auto... args) { return swapchainGetImagesCount((IDevice*)self, args...); };
        dynamic::swapchainAcquireImage = [](Device* self, auto... args) { return swapchainAcquireImage((IDevice*)self, args...); };
        dynamic::swapchainGetSurfaceCapabilities = [](Device* self, auto... args) { return swapchainGetSurfaceCapabilities((IDevice*)self, args...); };
        dynamic::swapchainResize = [](Device* self, auto... args) { return swapchainResize((IDevice*)self, args...); };
        dynamic::swapchainConfigure = [](Device* self, auto... args) { return swapchainConfigure((IDevice*)self, args...); };
        dynamic::commandPoolReset = [](CommandPool* self) { return commandPoolReset((ICommandPool*)self); };
        dynamic::commandPoolAllocate = [](CommandPool* self) { return commandPoolAllocate((ICommandPool*)self); };
        dynamic::cmdBegin = [](CommandList* self) { return cmdBegin((ICommandList*)self); };
        dynamic::cmdEnd = [](CommandList* self) { return cmdEnd((ICommandList*)self); };
        dynamic::cmdPushDebugMarker = [](CommandList* self, auto... args) { return cmdPushDebugMarker((ICommandList*)self, args...); };
        dynamic::cmdPopDebugMarker = [](CommandList* self) { return cmdPopDebugMarker((ICommandList*)self); };
        dynamic::cmdInsertDebugMarker = [](CommandList* self, auto... args) { return cmdInsertDebugMarker((ICommandList*)self, args...); };
        dynamic::cmdAddPipelineBarrier = [](CommandList* self, auto... args) { return cmdAddPipelineBarrier((ICommandList*)self, args...); };
        dynamic::cmdBeginRenderPass = [](CommandList* self, auto... args) { return cmdBeginRenderPass((ICommandList*)self, args...); };
        dynamic::cmdEndRenderPass = [](CommandList* self) { return cmdEndRenderPass((ICommandList*)self); };
        dynamic::cmdBeginComputePass = [](CommandList* self, auto... args) { return cmdBeginComputePass((ICommandList*)self, args...); };
        dynamic::cmdEndComputePass = [](CommandList* self) { return cmdEndComputePass((ICommandList*)self); };
        dynamic::cmdBeginConditionalCommands = [](CommandList* self, auto... args) { return cmdBeginConditionalCommands((ICommandList*)self, args...); };
        dynamic::cmdEndConditionalCommands = [](CommandList* self) { return cmdEndConditionalCommands((ICommandList*)self); };
        dynamic::cmdExecute = [](CommandList* self, auto... args) { return cmdExecute((ICommandList*)self, args...); };
        dynamic::cmdBindPipelineLayout = [](CommandList* self, auto... args) { return cmdBindPipelineLayout((ICommandList*)self, args...); };
        dynamic::cmdSetPushConstants = [](CommandList* self, auto... args) { return cmdSetPushConstants((ICommandList*)self, args...); };
        dynamic::cmdPushBindGroup = [](CommandList* self, auto... args) { return cmdPushBindGroup((ICommandList*)self, args...); };
        dynamic::cmdSetBindGroups = [](CommandList* self, auto... args) { return cmdSetBindGroups((ICommandList*)self, args...); };
        dynamic::cmdBindGraphicsPipeline = [](CommandList* self, auto... args) { return cmdBindGraphicsPipeline((ICommandList*)self, args...); };
        dynamic::cmdBindComputePipeline = [](CommandList* self, auto... args) { return cmdBindComputePipeline((ICommandList*)self, args...); };
        dynamic::cmdBindRayTracingPipeline = [](CommandList* self, auto... args) { return cmdBindRayTracingPipeline((ICommandList*)self, args...); };
        dynamic::cmdSetViewport = [](CommandList* self, auto... args) { return cmdSetViewport((ICommandList*)self, args...); };
        dynamic::cmdSetScissor = [](CommandList* self, auto... args) { return cmdSetScissor((ICommandList*)self, args...); };
        dynamic::cmdBindVertexBuffers = [](CommandList* self, auto... args) { return cmdBindVertexBuffers((ICommandList*)self, args...); };
        dynamic::cmdBindIndexBuffer = [](CommandList* self, auto... args) { return cmdBindIndexBuffer((ICommandList*)self, args...); };
        dynamic::cmdDraw = [](CommandList* self, auto... args) { return cmdDraw((ICommandList*)self, args...); };
        dynamic::cmdDrawIndexed = [](CommandList* self, auto... args) { return cmdDrawIndexed((ICommandList*)self, args...); };
        dynamic::cmdDrawMeshTasks = [](CommandList* self, auto... args) { return cmdDrawMeshTasks((ICommandList*)self, args...); };
        dynamic::cmdDrawIndirect = [](CommandList* self, auto... args) { return cmdDrawIndirect((ICommandList*)self, args...); };
        dynamic::cmdDrawIndexedIndirect = [](CommandList* self, auto... args) { return cmdDrawIndexedIndirect((ICommandList*)self, args...); };
        dynamic::cmdDrawMeshTasksIndirect = [](CommandList* self, auto... args) { return cmdDrawMeshTasksIndirect((ICommandList*)self, args...); };
        dynamic::cmdDispatch = [](CommandList* self, auto... args) { return cmdDispatch((ICommandList*)self, args...); };
        dynamic::cmdDispatchIndirect = [](CommandList* self, auto... args) { return cmdDispatchIndirect((ICommandList*)self, args...); };
        dynamic::cmdDispatchRays = [](CommandList* self, auto... args) { return cmdDispatchRays((ICommandList*)self, args...); };
        dynamic::cmdDispatchRaysIndirect = [](CommandList* self, auto... args) { return cmdDispatchRaysIndirect((ICommandList*)self, args...); };
        dynamic::cmdCopyBuffer = [](CommandList* self, auto... args) { return cmdCopyBuffer((ICommandList*)self, args...); };
        dynamic::cmdCopyImage = [](CommandList* self, auto... args) { return cmdCopyImage((ICommandList*)self, args...); };
        dynamic::cmdCopyImageToBuffer = [](CommandList* self, auto... args) { return cmdCopyImageToBuffer((ICommandList*)self, args...); };
        dynamic::cmdCopyBufferToImage = [](CommandList* self, auto... args) { return cmdCopyBufferToImage((ICommandList*)self, args...); };
        dynamic::cmdCopyAccelerationStructure = [](CommandList* self, auto... args) { return cmdCopyAccelerationStructure((ICommandList*)self, args...); };
        dynamic::cmdCopyMicromap = [](CommandList* self, auto... args) { return cmdCopyMicromap((ICommandList*)self, args...); };
        dynamic::cmdClearBuffer = [](CommandList* self, auto... args) { return cmdClearBuffer((ICommandList*)self, args...); };
        dynamic::cmdBuildTlas = [](CommandList* self, auto... args) { return cmdBuildTlas((ICommandList*)self, args...); };
        dynamic::cmdBuildBlas = [](CommandList* self, auto... args) { return cmdBuildBlas((ICommandList*)self, args...); };
        dynamic::cmdBuildMicromaps = [](CommandList* self, auto... args) { return cmdBuildMicromaps((ICommandList*)self, args...); };
        dynamic::cmdWriteAccelerationStructuresSizes = [](CommandList* self, auto... args) { return cmdWriteAccelerationStructuresSizes((ICommandList*)self, args...); };
        dynamic::cmdWriteMicromapsSizes = [](CommandList* self, auto... args) { return cmdWriteMicromapsSizes((ICommandList*)self, args...); };
        dynamic::cmdResetQueries = [](CommandList* self, auto... args) { return cmdResetQueries((ICommandList*)self, args...); };
        dynamic::cmdWriteTimestamp = [](CommandList* self, auto... args) { return cmdWriteTimestamp((ICommandList*)self, args...); };
        dynamic::cmdBeginQuery = [](CommandList* self, auto... args) { return cmdBeginQuery((ICommandList*)self, args...); };
        dynamic::cmdEndQuery = [](CommandList* self, auto... args) { return cmdEndQuery((ICommandList*)self, args...); };
        dynamic::cmdResolveQueries = [](CommandList* self, auto... args) { return cmdResolveQueries((ICommandList*)self, args...); };
        // clang-format on
    }
} // namespace neon::gpu::dynamicBinding

namespace neon::gpu::dynamic
{
    inline static Device* createDevice(BackendType backend, const ApplicationInfo& appInfo)
    {
        TL::LogInfo("RHI: initializing dynamic dispatch table");
        // destroyDevice is bound here, not in bindBackend: an unqualified call there would also find gpu::destroyDevice.
        switch (backend)
        {
#if RHI_BACKEND_VULKAN
        case BackendType::Vulkan1_3:
            dynamicBinding::bindBackend<vulkan::IDevice, vulkan::IQueue, vulkan::ICommandPool, vulkan::ICommandList>();
            destroyDevice = vulkan::destroyDevice;
            return vulkan::createDevice(backend, appInfo);
#endif
#if RHI_BACKEND_D3D12
        case BackendType::DirectX12_2:
            dynamicBinding::bindBackend<d3d12::IDevice, d3d12::IQueue, d3d12::ICommandPool, d3d12::ICommandList>();
            destroyDevice = d3d12::destroyDevice;
            return d3d12::createDevice(backend, appInfo);
#endif
#if RHI_BACKEND_WEBGPU
        case BackendType::WebGPU:
            dynamicBinding::bindBackend<webgpu::IDevice, webgpu::IQueue, webgpu::ICommandPool, webgpu::ICommandList>();
            destroyDevice = webgpu::destroyDevice;
            return webgpu::createDevice(backend, appInfo);
#endif
#if RHI_BACKEND_METAL
        case BackendType::Metal3:
            dynamicBinding::bindBackend<metal::IDevice, metal::IQueue, metal::ICommandPool, metal::ICommandList>();
            destroyDevice = metal::destroyDevice;
            return metal::createDevice(backend, appInfo);
#endif
        default:
            TL::LogError("RHI: backend {} is not compiled in", uint32_t(backend));
            return nullptr;
        }
    }
} // namespace neon::gpu::dynamic
