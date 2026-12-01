/*
 * SPDX-License-Identifier: MIT
 *
 * Minimal Vulkan ABI subset used by Rigor.
 *
 * This header intentionally does NOT include <vulkan/vulkan.h>. It declares only
 * the types, enums, structs and function-pointer typedefs Rigor needs, so the
 * vendored/amalgamated build requires no Vulkan SDK on the include path. The
 * loader (rigor_vk_load.h) binds the functions at runtime.
 *
 * Field order and structure sizes must match the Vulkan ABI exactly. Values were
 * taken from the Khronos Vulkan-Headers (Apache-2.0 OR MIT).
 */
#ifndef RIGOR_VK_MIN_H
#define RIGOR_VK_MIN_H

#include <stddef.h>
#include <stdint.h>

#if defined(_WIN32)
#define RIGOR_VKAPI __stdcall
#else
#define RIGOR_VKAPI
#endif

typedef uint32_t VkBool32;
typedef uint32_t VkFlags;
typedef uint32_t VkSampleMask;
typedef uint64_t VkDeviceSize;
typedef uint32_t VkResult;
typedef uint32_t VkStructureType;
typedef uint32_t VkMemoryMapFlags;

/* Dispatchable handles: pointers to opaque structs. */
typedef struct VkInstance_T *VkInstance;
typedef struct VkPhysicalDevice_T *VkPhysicalDevice;
typedef struct VkDevice_T *VkDevice;
typedef struct VkQueue_T *VkQueue;
typedef struct VkCommandPool_T *VkCommandPool;
typedef struct VkCommandBuffer_T *VkCommandBuffer;

/* Non-dispatchable handles: 64-bit values on 64-bit platforms. */
typedef uint64_t VkBuffer;
typedef uint64_t VkDeviceMemory;
typedef uint64_t VkShaderModule;
typedef uint64_t VkDescriptorSetLayout;
typedef uint64_t VkPipelineLayout;
typedef uint64_t VkPipeline;
typedef uint64_t VkPipelineCache;
typedef uint64_t VkDescriptorPool;
typedef uint64_t VkDescriptorSet;
typedef uint64_t VkFence;

#define VK_NULL_HANDLE ((uint64_t)0)

#ifndef VK_TRUE
#define VK_TRUE ((VkBool32)1)
#define VK_FALSE ((VkBool32)0)
#endif

#define VK_SUCCESS 0
#define VK_MAX_MEMORY_TYPES 32U
#define VK_MAX_MEMORY_HEAPS 16U
#define VK_MAX_PHYSICAL_DEVICE_NAME_SIZE 256U
#define VK_UUID_SIZE 16U
#define VK_WHOLE_SIZE (~0ULL)

#define VK_MAKE_API_VERSION(variant, major, minor, patch)                      \
  ((((uint32_t)(variant)) << 29) | (((uint32_t)(major)) << 22) |               \
   (((uint32_t)(minor)) << 12) | ((uint32_t)(patch)))
#define VK_API_VERSION_1_2 VK_MAKE_API_VERSION(0, 1, 2, 0)
#define VK_API_VERSION_MAJOR(v) (((uint32_t)(v)) >> 22)
#define VK_API_VERSION_MINOR(v) ((((uint32_t)(v)) >> 12) & 0x3FFU)

/* --- structure types ------------------------------------------------------ */
#define VK_STRUCTURE_TYPE_APPLICATION_INFO 0
#define VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO 1
#define VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO 2
#define VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO 3
#define VK_STRUCTURE_TYPE_SUBMIT_INFO 4
#define VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO 5
#define VK_STRUCTURE_TYPE_FENCE_CREATE_INFO 8
#define VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO 12
#define VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO 16
#define VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO 18
#define VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO 29
#define VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO 30
#define VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO 32
#define VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO 33
#define VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO 34
#define VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET 35
#define VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO 39
#define VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO 40
#define VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO 42
#define VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2 1000059001
#define VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FLOAT_CONTROLS_PROPERTIES 1000197000

/* --- flags and enums ------------------------------------------------------ */
#define VK_BUFFER_USAGE_STORAGE_BUFFER_BIT 0x00000020U
#define VK_SHARING_MODE_EXCLUSIVE 0
#define VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT 0x00000002U
#define VK_MEMORY_PROPERTY_HOST_COHERENT_BIT 0x00000004U
#define VK_QUEUE_COMPUTE_BIT 0x00000002U
#define VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT 0x00000002U
#define VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT 0x00000001U
#define VK_COMMAND_BUFFER_LEVEL_PRIMARY 0
#define VK_PIPELINE_BIND_POINT_COMPUTE 1
#define VK_DESCRIPTOR_TYPE_STORAGE_BUFFER 7
#define VK_SHADER_STAGE_COMPUTE_BIT 0x00000020U

#define VK_PHYSICAL_DEVICE_TYPE_OTHER 0
#define VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU 1
#define VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU 2
#define VK_PHYSICAL_DEVICE_TYPE_VIRTUAL_GPU 3
#define VK_PHYSICAL_DEVICE_TYPE_CPU 4

/* --- structs -------------------------------------------------------------- */
typedef struct VkExtent3D {
  uint32_t width;
  uint32_t height;
  uint32_t depth;
} VkExtent3D;

typedef struct VkApplicationInfo {
  VkStructureType sType;
  const void *pNext;
  const char *pApplicationName;
  uint32_t applicationVersion;
  const char *pEngineName;
  uint32_t engineVersion;
  uint32_t apiVersion;
} VkApplicationInfo;

typedef struct VkInstanceCreateInfo {
  VkStructureType sType;
  const void *pNext;
  VkFlags flags;
  const VkApplicationInfo *pApplicationInfo;
  uint32_t enabledLayerCount;
  const char *const *ppEnabledLayerNames;
  uint32_t enabledExtensionCount;
  const char *const *ppEnabledExtensionNames;
} VkInstanceCreateInfo;

typedef struct VkDeviceQueueCreateInfo {
  VkStructureType sType;
  const void *pNext;
  VkFlags flags;
  uint32_t queueFamilyIndex;
  uint32_t queueCount;
  const float *pQueuePriorities;
} VkDeviceQueueCreateInfo;

typedef struct VkDeviceCreateInfo {
  VkStructureType sType;
  const void *pNext;
  VkFlags flags;
  uint32_t queueCreateInfoCount;
  const VkDeviceQueueCreateInfo *pQueueCreateInfos;
  uint32_t enabledLayerCount;
  const char *const *ppEnabledLayerNames;
  uint32_t enabledExtensionCount;
  const char *const *ppEnabledExtensionNames;
  const void *pEnabledFeatures;
} VkDeviceCreateInfo;

typedef struct VkCommandPoolCreateInfo {
  VkStructureType sType;
  const void *pNext;
  VkFlags flags;
  uint32_t queueFamilyIndex;
} VkCommandPoolCreateInfo;

typedef struct VkCommandBufferAllocateInfo {
  VkStructureType sType;
  const void *pNext;
  VkCommandPool commandPool;
  uint32_t level;
  uint32_t commandBufferCount;
} VkCommandBufferAllocateInfo;

typedef struct VkFenceCreateInfo {
  VkStructureType sType;
  const void *pNext;
  VkFlags flags;
} VkFenceCreateInfo;

typedef struct VkBufferCreateInfo {
  VkStructureType sType;
  const void *pNext;
  VkFlags flags;
  VkDeviceSize size;
  VkFlags usage;
  uint32_t sharingMode;
  uint32_t queueFamilyIndexCount;
  const uint32_t *pQueueFamilyIndices;
} VkBufferCreateInfo;

typedef struct VkMemoryRequirements {
  VkDeviceSize size;
  VkDeviceSize alignment;
  uint32_t memoryTypeBits;
} VkMemoryRequirements;

typedef struct VkMemoryAllocateInfo {
  VkStructureType sType;
  const void *pNext;
  VkDeviceSize allocationSize;
  uint32_t memoryTypeIndex;
} VkMemoryAllocateInfo;

typedef struct VkMemoryType {
  VkFlags propertyFlags;
  uint32_t heapIndex;
} VkMemoryType;

typedef struct VkMemoryHeap {
  VkDeviceSize size;
  VkFlags flags;
} VkMemoryHeap;

typedef struct VkPhysicalDeviceMemoryProperties {
  uint32_t memoryTypeCount;
  VkMemoryType memoryTypes[VK_MAX_MEMORY_TYPES];
  uint32_t memoryHeapCount;
  VkMemoryHeap memoryHeaps[VK_MAX_MEMORY_HEAPS];
} VkPhysicalDeviceMemoryProperties;

typedef struct VkQueueFamilyProperties {
  VkFlags queueFlags;
  uint32_t queueCount;
  uint32_t timestampValidBits;
  VkExtent3D minImageTransferGranularity;
} VkQueueFamilyProperties;

typedef struct VkPhysicalDeviceFloatControlsProperties {
  VkStructureType sType;
  void *pNext;
  VkBool32 denormBehaviorIndependence;
  VkBool32 roundingModeIndependence;
  VkBool32 shaderSignedZeroInfNanPreserveFloat16;
  VkBool32 shaderSignedZeroInfNanPreserveFloat32;
  VkBool32 shaderSignedZeroInfNanPreserveFloat64;
  VkBool32 shaderDenormPreserveFloat16;
  VkBool32 shaderDenormPreserveFloat32;
  VkBool32 shaderDenormPreserveFloat64;
  VkBool32 shaderDenormFlushToZeroFloat16;
  VkBool32 shaderDenormFlushToZeroFloat32;
  VkBool32 shaderDenormFlushToZeroFloat64;
  VkBool32 shaderRoundingModeRTEFloat16;
  VkBool32 shaderRoundingModeRTEFloat32;
  VkBool32 shaderRoundingModeRTEFloat64;
  VkBool32 shaderRoundingModeRTZFloat16;
  VkBool32 shaderRoundingModeRTZFloat32;
  VkBool32 shaderRoundingModeRTZFloat64;
} VkPhysicalDeviceFloatControlsProperties;

/*
 * VkPhysicalDeviceProperties is large (limits + sparse properties). Rather than
 * reproduce it, declare a padded overlay whose leading fields match the real
 * layout; the driver writes the full struct into `properties`, which is large
 * enough to absorb it. Only apiVersion/deviceType/deviceName are read.
 */
typedef struct VkPhysicalDeviceProperties2 {
  VkStructureType sType;
  void *pNext;
  struct {
    uint32_t apiVersion;
    uint32_t driverVersion;
    uint32_t vendorID;
    uint32_t deviceID;
    uint32_t deviceType;
    char deviceName[VK_MAX_PHYSICAL_DEVICE_NAME_SIZE];
    uint8_t _tail[4096];
  } properties;
} VkPhysicalDeviceProperties2;

typedef struct VkShaderModuleCreateInfo {
  VkStructureType sType;
  const void *pNext;
  VkFlags flags;
  size_t codeSize;
  const uint32_t *pCode;
} VkShaderModuleCreateInfo;

typedef struct VkDescriptorSetLayoutBinding {
  uint32_t binding;
  uint32_t descriptorType;
  uint32_t descriptorCount;
  VkFlags stageFlags;
  const void *pImmutableSamplers;
} VkDescriptorSetLayoutBinding;

typedef struct VkDescriptorSetLayoutCreateInfo {
  VkStructureType sType;
  const void *pNext;
  VkFlags flags;
  uint32_t bindingCount;
  const VkDescriptorSetLayoutBinding *pBindings;
} VkDescriptorSetLayoutCreateInfo;

typedef struct VkPushConstantRange {
  VkFlags stageFlags;
  uint32_t offset;
  uint32_t size;
} VkPushConstantRange;

typedef struct VkPipelineLayoutCreateInfo {
  VkStructureType sType;
  const void *pNext;
  VkFlags flags;
  uint32_t setLayoutCount;
  const VkDescriptorSetLayout *pSetLayouts;
  uint32_t pushConstantRangeCount;
  const VkPushConstantRange *pPushConstantRanges;
} VkPipelineLayoutCreateInfo;

typedef struct VkPipelineShaderStageCreateInfo {
  VkStructureType sType;
  const void *pNext;
  VkFlags flags;
  uint32_t stage;
  VkShaderModule module;
  const char *pName;
  const void *pSpecializationInfo;
} VkPipelineShaderStageCreateInfo;

typedef struct VkComputePipelineCreateInfo {
  VkStructureType sType;
  const void *pNext;
  VkFlags flags;
  VkPipelineShaderStageCreateInfo stage;
  VkPipelineLayout layout;
  VkPipeline basePipelineHandle;
  int32_t basePipelineIndex;
} VkComputePipelineCreateInfo;

typedef struct VkDescriptorPoolSize {
  uint32_t type;
  uint32_t descriptorCount;
} VkDescriptorPoolSize;

typedef struct VkDescriptorPoolCreateInfo {
  VkStructureType sType;
  const void *pNext;
  VkFlags flags;
  uint32_t maxSets;
  uint32_t poolSizeCount;
  const VkDescriptorPoolSize *pPoolSizes;
} VkDescriptorPoolCreateInfo;

typedef struct VkDescriptorSetAllocateInfo {
  VkStructureType sType;
  const void *pNext;
  VkDescriptorPool descriptorPool;
  uint32_t descriptorSetCount;
  const VkDescriptorSetLayout *pSetLayouts;
} VkDescriptorSetAllocateInfo;

typedef struct VkDescriptorBufferInfo {
  VkBuffer buffer;
  VkDeviceSize offset;
  VkDeviceSize range;
} VkDescriptorBufferInfo;

typedef struct VkWriteDescriptorSet {
  VkStructureType sType;
  const void *pNext;
  VkDescriptorSet dstSet;
  uint32_t dstBinding;
  uint32_t dstArrayElement;
  uint32_t descriptorCount;
  uint32_t descriptorType;
  const void *pImageInfo;
  const VkDescriptorBufferInfo *pBufferInfo;
  const void *pTexelBufferView;
} VkWriteDescriptorSet;

typedef struct VkCommandBufferBeginInfo {
  VkStructureType sType;
  const void *pNext;
  VkFlags flags;
  const void *pInheritanceInfo;
} VkCommandBufferBeginInfo;

typedef struct VkSubmitInfo {
  VkStructureType sType;
  const void *pNext;
  uint32_t waitSemaphoreCount;
  const void *pWaitSemaphores;
  const VkFlags *pWaitDstStageMask;
  uint32_t commandBufferCount;
  const VkCommandBuffer *pCommandBuffers;
  uint32_t signalSemaphoreCount;
  const void *pSignalSemaphores;
} VkSubmitInfo;

/* --- function pointer typedefs ------------------------------------------- */
typedef void(RIGOR_VKAPI *PFN_vkVoidFunction)(void);
typedef PFN_vkVoidFunction(RIGOR_VKAPI *PFN_vkGetInstanceProcAddr)(
    VkInstance, const char *);
typedef PFN_vkVoidFunction(RIGOR_VKAPI *PFN_vkGetDeviceProcAddr)(VkDevice,
                                                                 const char *);
typedef VkResult(RIGOR_VKAPI *PFN_vkCreateInstance)(
    const VkInstanceCreateInfo *, const void *, VkInstance *);
typedef void(RIGOR_VKAPI *PFN_vkDestroyInstance)(VkInstance, const void *);
typedef VkResult(RIGOR_VKAPI *PFN_vkEnumeratePhysicalDevices)(
    VkInstance, uint32_t *, VkPhysicalDevice *);
typedef void(RIGOR_VKAPI *PFN_vkGetPhysicalDeviceProperties2)(
    VkPhysicalDevice, VkPhysicalDeviceProperties2 *);
typedef void(RIGOR_VKAPI *PFN_vkGetPhysicalDeviceMemoryProperties)(
    VkPhysicalDevice, VkPhysicalDeviceMemoryProperties *);
typedef void(RIGOR_VKAPI *PFN_vkGetPhysicalDeviceQueueFamilyProperties)(
    VkPhysicalDevice, uint32_t *, VkQueueFamilyProperties *);
typedef VkResult(RIGOR_VKAPI *PFN_vkCreateDevice)(
    VkPhysicalDevice, const VkDeviceCreateInfo *, const void *, VkDevice *);
typedef void(RIGOR_VKAPI *PFN_vkDestroyDevice)(VkDevice, const void *);
typedef void(RIGOR_VKAPI *PFN_vkGetDeviceQueue)(VkDevice, uint32_t, uint32_t,
                                               VkQueue *);
typedef VkResult(RIGOR_VKAPI *PFN_vkCreateCommandPool)(
    VkDevice, const VkCommandPoolCreateInfo *, const void *, VkCommandPool *);
typedef void(RIGOR_VKAPI *PFN_vkDestroyCommandPool)(VkDevice, VkCommandPool,
                                                    const void *);
typedef VkResult(RIGOR_VKAPI *PFN_vkAllocateCommandBuffers)(
    VkDevice, const VkCommandBufferAllocateInfo *, VkCommandBuffer *);
typedef VkResult(RIGOR_VKAPI *PFN_vkCreateFence)(VkDevice,
                                                 const VkFenceCreateInfo *,
                                                 const void *, VkFence *);
typedef void(RIGOR_VKAPI *PFN_vkDestroyFence)(VkDevice, VkFence, const void *);
typedef VkResult(RIGOR_VKAPI *PFN_vkCreateShaderModule)(
    VkDevice, const VkShaderModuleCreateInfo *, const void *, VkShaderModule *);
typedef void(RIGOR_VKAPI *PFN_vkDestroyShaderModule)(VkDevice, VkShaderModule,
                                                     const void *);
typedef VkResult(RIGOR_VKAPI *PFN_vkCreateDescriptorSetLayout)(
    VkDevice, const VkDescriptorSetLayoutCreateInfo *, const void *,
    VkDescriptorSetLayout *);
typedef void(RIGOR_VKAPI *PFN_vkDestroyDescriptorSetLayout)(
    VkDevice, VkDescriptorSetLayout, const void *);
typedef VkResult(RIGOR_VKAPI *PFN_vkCreatePipelineLayout)(
    VkDevice, const VkPipelineLayoutCreateInfo *, const void *,
    VkPipelineLayout *);
typedef void(RIGOR_VKAPI *PFN_vkDestroyPipelineLayout)(VkDevice,
                                                       VkPipelineLayout,
                                                       const void *);
typedef VkResult(RIGOR_VKAPI *PFN_vkCreateComputePipelines)(
    VkDevice, VkPipelineCache, uint32_t, const VkComputePipelineCreateInfo *,
    const void *, VkPipeline *);
typedef void(RIGOR_VKAPI *PFN_vkDestroyPipeline)(VkDevice, VkPipeline,
                                                 const void *);
typedef VkResult(RIGOR_VKAPI *PFN_vkCreateDescriptorPool)(
    VkDevice, const VkDescriptorPoolCreateInfo *, const void *,
    VkDescriptorPool *);
typedef void(RIGOR_VKAPI *PFN_vkDestroyDescriptorPool)(VkDevice,
                                                       VkDescriptorPool,
                                                       const void *);
typedef VkResult(RIGOR_VKAPI *PFN_vkAllocateDescriptorSets)(
    VkDevice, const VkDescriptorSetAllocateInfo *, VkDescriptorSet *);
typedef void(RIGOR_VKAPI *PFN_vkUpdateDescriptorSets)(
    VkDevice, uint32_t, const VkWriteDescriptorSet *, uint32_t, const void *);
typedef VkResult(RIGOR_VKAPI *PFN_vkResetCommandBuffer)(VkCommandBuffer,
                                                        VkFlags);
typedef VkResult(RIGOR_VKAPI *PFN_vkBeginCommandBuffer)(
    VkCommandBuffer, const VkCommandBufferBeginInfo *);
typedef VkResult(RIGOR_VKAPI *PFN_vkEndCommandBuffer)(VkCommandBuffer);
typedef void(RIGOR_VKAPI *PFN_vkCmdBindPipeline)(VkCommandBuffer, uint32_t,
                                                 VkPipeline);
typedef void(RIGOR_VKAPI *PFN_vkCmdBindDescriptorSets)(
    VkCommandBuffer, uint32_t, VkPipelineLayout, uint32_t, uint32_t,
    const VkDescriptorSet *, uint32_t, const uint32_t *);
typedef void(RIGOR_VKAPI *PFN_vkCmdPushConstants)(VkCommandBuffer,
                                                  VkPipelineLayout, VkFlags,
                                                  uint32_t, uint32_t,
                                                  const void *);
typedef void(RIGOR_VKAPI *PFN_vkCmdDispatch)(VkCommandBuffer, uint32_t,
                                             uint32_t, uint32_t);
typedef VkResult(RIGOR_VKAPI *PFN_vkResetFences)(VkDevice, uint32_t,
                                                 const VkFence *);
typedef VkResult(RIGOR_VKAPI *PFN_vkQueueSubmit)(VkQueue, uint32_t,
                                                 const VkSubmitInfo *, VkFence);
typedef VkResult(RIGOR_VKAPI *PFN_vkWaitForFences)(VkDevice, uint32_t,
                                                   const VkFence *, VkBool32,
                                                   uint64_t);
typedef VkResult(RIGOR_VKAPI *PFN_vkCreateBuffer)(VkDevice,
                                                  const VkBufferCreateInfo *,
                                                  const void *, VkBuffer *);
typedef void(RIGOR_VKAPI *PFN_vkDestroyBuffer)(VkDevice, VkBuffer, const void *);
typedef void(RIGOR_VKAPI *PFN_vkGetBufferMemoryRequirements)(
    VkDevice, VkBuffer, VkMemoryRequirements *);
typedef VkResult(RIGOR_VKAPI *PFN_vkAllocateMemory)(
    VkDevice, const VkMemoryAllocateInfo *, const void *, VkDeviceMemory *);
typedef void(RIGOR_VKAPI *PFN_vkFreeMemory)(VkDevice, VkDeviceMemory,
                                            const void *);
typedef VkResult(RIGOR_VKAPI *PFN_vkBindBufferMemory)(VkDevice, VkBuffer,
                                                      VkDeviceMemory,
                                                      VkDeviceSize);
typedef VkResult(RIGOR_VKAPI *PFN_vkMapMemory)(VkDevice, VkDeviceMemory,
                                               VkDeviceSize, VkDeviceSize,
                                               VkMemoryMapFlags, void **);
typedef void(RIGOR_VKAPI *PFN_vkUnmapMemory)(VkDevice, VkDeviceMemory);

#endif /* RIGOR_VK_MIN_H */
