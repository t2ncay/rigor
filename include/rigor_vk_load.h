/*
 * SPDX-License-Identifier: MIT
 *
 * Dynamic Vulkan loader for Rigor. Opens the system Vulkan loader at runtime and
 * binds only the functions Rigor uses, so the compiled library/amalgam needs no
 * `-lvulkan` link flag and no Vulkan SDK headers.
 *
 * Include this from exactly one translation unit (rigor_impl.h).
 */
#ifndef RIGOR_VK_LOAD_H
#define RIGOR_VK_LOAD_H

#include "rigor_vk_min.h"

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#else
#include <dlfcn.h>
#endif

typedef struct RigorVk {
  int loaded;
  PFN_vkGetInstanceProcAddr GetInstanceProcAddr;
  PFN_vkGetDeviceProcAddr GetDeviceProcAddr;

  PFN_vkCreateInstance CreateInstance;
  PFN_vkDestroyInstance DestroyInstance;
  PFN_vkEnumeratePhysicalDevices EnumeratePhysicalDevices;
  PFN_vkGetPhysicalDeviceProperties2 GetPhysicalDeviceProperties2;
  PFN_vkGetPhysicalDeviceMemoryProperties GetPhysicalDeviceMemoryProperties;
  PFN_vkGetPhysicalDeviceQueueFamilyProperties
      GetPhysicalDeviceQueueFamilyProperties;
  PFN_vkCreateDevice CreateDevice;
  PFN_vkDestroyDevice DestroyDevice;
  PFN_vkGetDeviceQueue GetDeviceQueue;
  PFN_vkCreateCommandPool CreateCommandPool;
  PFN_vkDestroyCommandPool DestroyCommandPool;
  PFN_vkAllocateCommandBuffers AllocateCommandBuffers;
  PFN_vkCreateFence CreateFence;
  PFN_vkDestroyFence DestroyFence;
  PFN_vkCreateShaderModule CreateShaderModule;
  PFN_vkDestroyShaderModule DestroyShaderModule;
  PFN_vkCreateDescriptorSetLayout CreateDescriptorSetLayout;
  PFN_vkDestroyDescriptorSetLayout DestroyDescriptorSetLayout;
  PFN_vkCreatePipelineLayout CreatePipelineLayout;
  PFN_vkDestroyPipelineLayout DestroyPipelineLayout;
  PFN_vkCreateComputePipelines CreateComputePipelines;
  PFN_vkDestroyPipeline DestroyPipeline;
  PFN_vkCreateDescriptorPool CreateDescriptorPool;
  PFN_vkDestroyDescriptorPool DestroyDescriptorPool;
  PFN_vkAllocateDescriptorSets AllocateDescriptorSets;
  PFN_vkUpdateDescriptorSets UpdateDescriptorSets;
  PFN_vkResetCommandBuffer ResetCommandBuffer;
  PFN_vkBeginCommandBuffer BeginCommandBuffer;
  PFN_vkEndCommandBuffer EndCommandBuffer;
  PFN_vkCmdBindPipeline CmdBindPipeline;
  PFN_vkCmdBindDescriptorSets CmdBindDescriptorSets;
  PFN_vkCmdPushConstants CmdPushConstants;
  PFN_vkCmdDispatch CmdDispatch;
  PFN_vkResetFences ResetFences;
  PFN_vkQueueSubmit QueueSubmit;
  PFN_vkWaitForFences WaitForFences;
  PFN_vkCreateBuffer CreateBuffer;
  PFN_vkDestroyBuffer DestroyBuffer;
  PFN_vkGetBufferMemoryRequirements GetBufferMemoryRequirements;
  PFN_vkAllocateMemory AllocateMemory;
  PFN_vkFreeMemory FreeMemory;
  PFN_vkBindBufferMemory BindBufferMemory;
  PFN_vkMapMemory MapMemory;
  PFN_vkUnmapMemory UnmapMemory;
} RigorVk;

static RigorVk g_rigor_vk;

/* Map the Vulkan names used by the implementation onto the loaded table. */
#define vkCreateInstance g_rigor_vk.CreateInstance
#define vkDestroyInstance g_rigor_vk.DestroyInstance
#define vkEnumeratePhysicalDevices g_rigor_vk.EnumeratePhysicalDevices
#define vkGetPhysicalDeviceProperties2 g_rigor_vk.GetPhysicalDeviceProperties2
#define vkGetPhysicalDeviceMemoryProperties                                     \
  g_rigor_vk.GetPhysicalDeviceMemoryProperties
#define vkGetPhysicalDeviceQueueFamilyProperties                               \
  g_rigor_vk.GetPhysicalDeviceQueueFamilyProperties
#define vkCreateDevice g_rigor_vk.CreateDevice
#define vkDestroyDevice g_rigor_vk.DestroyDevice
#define vkGetDeviceQueue g_rigor_vk.GetDeviceQueue
#define vkCreateCommandPool g_rigor_vk.CreateCommandPool
#define vkDestroyCommandPool g_rigor_vk.DestroyCommandPool
#define vkAllocateCommandBuffers g_rigor_vk.AllocateCommandBuffers
#define vkCreateFence g_rigor_vk.CreateFence
#define vkDestroyFence g_rigor_vk.DestroyFence
#define vkCreateShaderModule g_rigor_vk.CreateShaderModule
#define vkDestroyShaderModule g_rigor_vk.DestroyShaderModule
#define vkCreateDescriptorSetLayout g_rigor_vk.CreateDescriptorSetLayout
#define vkDestroyDescriptorSetLayout g_rigor_vk.DestroyDescriptorSetLayout
#define vkCreatePipelineLayout g_rigor_vk.CreatePipelineLayout
#define vkDestroyPipelineLayout g_rigor_vk.DestroyPipelineLayout
#define vkCreateComputePipelines g_rigor_vk.CreateComputePipelines
#define vkDestroyPipeline g_rigor_vk.DestroyPipeline
#define vkCreateDescriptorPool g_rigor_vk.CreateDescriptorPool
#define vkDestroyDescriptorPool g_rigor_vk.DestroyDescriptorPool
#define vkAllocateDescriptorSets g_rigor_vk.AllocateDescriptorSets
#define vkUpdateDescriptorSets g_rigor_vk.UpdateDescriptorSets
#define vkResetCommandBuffer g_rigor_vk.ResetCommandBuffer
#define vkBeginCommandBuffer g_rigor_vk.BeginCommandBuffer
#define vkEndCommandBuffer g_rigor_vk.EndCommandBuffer
#define vkCmdBindPipeline g_rigor_vk.CmdBindPipeline
#define vkCmdBindDescriptorSets g_rigor_vk.CmdBindDescriptorSets
#define vkCmdPushConstants g_rigor_vk.CmdPushConstants
#define vkCmdDispatch g_rigor_vk.CmdDispatch
#define vkResetFences g_rigor_vk.ResetFences
#define vkQueueSubmit g_rigor_vk.QueueSubmit
#define vkWaitForFences g_rigor_vk.WaitForFences
#define vkCreateBuffer g_rigor_vk.CreateBuffer
#define vkDestroyBuffer g_rigor_vk.DestroyBuffer
#define vkGetBufferMemoryRequirements g_rigor_vk.GetBufferMemoryRequirements
#define vkAllocateMemory g_rigor_vk.AllocateMemory
#define vkFreeMemory g_rigor_vk.FreeMemory
#define vkBindBufferMemory g_rigor_vk.BindBufferMemory
#define vkMapMemory g_rigor_vk.MapMemory
#define vkUnmapMemory g_rigor_vk.UnmapMemory

#if defined(_WIN32)
typedef HMODULE RigorVkLib;
static RigorVkLib rigor_vk_open_lib(void) {
  return LoadLibraryA("vulkan-1.dll");
}
static PFN_vkVoidFunction rigor_vk_sym(RigorVkLib lib, const char *name) {
  return (PFN_vkVoidFunction)GetProcAddress(lib, name);
}
#else
typedef void *RigorVkLib;
static RigorVkLib rigor_vk_open_lib(void) {
  void *lib = dlopen("libvulkan.so.1", RTLD_NOW | RTLD_LOCAL);
#if defined(__APPLE__)
  if (!lib)
    lib = dlopen("libvulkan.1.dylib", RTLD_NOW | RTLD_LOCAL);
  if (!lib)
    lib = dlopen("libvulkan.dylib", RTLD_NOW | RTLD_LOCAL);
#endif
  return lib;
}
static PFN_vkVoidFunction rigor_vk_sym(RigorVkLib lib, const char *name) {
  return (PFN_vkVoidFunction)dlsym(lib, name);
}
#endif

/* Open the loader and resolve vkCreateInstance. Idempotent. */
static int rigor_vk_load(void) {
  if (g_rigor_vk.loaded)
    return 1;

  RigorVkLib lib = rigor_vk_open_lib();
  if (!lib)
    return 0;

  g_rigor_vk.GetInstanceProcAddr = (PFN_vkGetInstanceProcAddr)rigor_vk_sym(lib, "vkGetInstanceProcAddr");
  if (!g_rigor_vk.GetInstanceProcAddr)
    return 0;

  g_rigor_vk.CreateInstance = (PFN_vkCreateInstance)g_rigor_vk.GetInstanceProcAddr(NULL, "vkCreateInstance");
  if (!g_rigor_vk.CreateInstance)
    return 0;

  g_rigor_vk.loaded = 1;
  return 1;
}

/* Resolve the remaining (instance/device-level) commands. */
static int rigor_vk_load_instance(VkInstance instance) {
#define RIGOR_VK_BIND(field)                                                    \
  do {                                                                          \
    g_rigor_vk.field =                                                          \
        (PFN_vk##field)g_rigor_vk.GetInstanceProcAddr(instance, "vk" #field);   \
    if (!g_rigor_vk.field)                                                      \
      return 0;                                                                 \
  } while (0)

  RIGOR_VK_BIND(DestroyInstance);
  RIGOR_VK_BIND(EnumeratePhysicalDevices);
  RIGOR_VK_BIND(GetPhysicalDeviceProperties2);
  RIGOR_VK_BIND(GetPhysicalDeviceMemoryProperties);
  RIGOR_VK_BIND(GetPhysicalDeviceQueueFamilyProperties);
  RIGOR_VK_BIND(CreateDevice);
  RIGOR_VK_BIND(DestroyDevice);
  RIGOR_VK_BIND(GetDeviceQueue);
  RIGOR_VK_BIND(CreateCommandPool);
  RIGOR_VK_BIND(DestroyCommandPool);
  RIGOR_VK_BIND(AllocateCommandBuffers);
  RIGOR_VK_BIND(CreateFence);
  RIGOR_VK_BIND(DestroyFence);
  RIGOR_VK_BIND(CreateShaderModule);
  RIGOR_VK_BIND(DestroyShaderModule);
  RIGOR_VK_BIND(CreateDescriptorSetLayout);
  RIGOR_VK_BIND(DestroyDescriptorSetLayout);
  RIGOR_VK_BIND(CreatePipelineLayout);
  RIGOR_VK_BIND(DestroyPipelineLayout);
  RIGOR_VK_BIND(CreateComputePipelines);
  RIGOR_VK_BIND(DestroyPipeline);
  RIGOR_VK_BIND(CreateDescriptorPool);
  RIGOR_VK_BIND(DestroyDescriptorPool);
  RIGOR_VK_BIND(AllocateDescriptorSets);
  RIGOR_VK_BIND(UpdateDescriptorSets);
  RIGOR_VK_BIND(ResetCommandBuffer);
  RIGOR_VK_BIND(BeginCommandBuffer);
  RIGOR_VK_BIND(EndCommandBuffer);
  RIGOR_VK_BIND(CmdBindPipeline);
  RIGOR_VK_BIND(CmdBindDescriptorSets);
  RIGOR_VK_BIND(CmdPushConstants);
  RIGOR_VK_BIND(CmdDispatch);
  RIGOR_VK_BIND(ResetFences);
  RIGOR_VK_BIND(QueueSubmit);
  RIGOR_VK_BIND(WaitForFences);
  RIGOR_VK_BIND(CreateBuffer);
  RIGOR_VK_BIND(DestroyBuffer);
  RIGOR_VK_BIND(GetBufferMemoryRequirements);
  RIGOR_VK_BIND(AllocateMemory);
  RIGOR_VK_BIND(FreeMemory);
  RIGOR_VK_BIND(BindBufferMemory);
  RIGOR_VK_BIND(MapMemory);
  RIGOR_VK_BIND(UnmapMemory);
#undef RIGOR_VK_BIND
  return 1;
}

#endif /* RIGOR_VK_LOAD_H */
