/*
 * SPDX-License-Identifier: MIT
 *
 * Rigor implementation. Include via:
 *
 *     #define RIGOR_IMPLEMENTATION
 *     #include "rigor.h"
 *
 * The header is self-contained: it uses the minimal Vulkan ABI in
 * rigor_vk_min.h and loads the Vulkan loader dynamically (rigor_vk_load.h), so
 * consumers need neither a Vulkan SDK on the include path nor a -lvulkan link.
 */
#ifndef RIGOR_IMPL_H
#define RIGOR_IMPL_H

#include "rigor.h"
#include "rigor_shaders_spv.h"
#include "rigor_vk_load.h"

#include <stdlib.h>
#include <string.h>

typedef struct {
  VkShaderModule shader;
  VkDescriptorSetLayout dsl;
  VkPipelineLayout layout;
  VkPipeline pipeline;
  VkDescriptorPool desc_pool;
  VkDescriptorSet desc_set;
} RigorKernel;

struct RigorContext {
  VkInstance instance;
  VkPhysicalDevice phys_device;
  VkDevice device;
  VkQueue compute_queue;
  uint32_t queue_family;
  VkCommandPool cmd_pool;
  VkCommandBuffer cmd_buf;
  VkFence fence;
  char dev_name[VK_MAX_PHYSICAL_DEVICE_NAME_SIZE];
  bool strict_ieee;
  bool fast;

  /* Cached compute pipelines (only one variant is initialized per context) */
  RigorKernel kern_vec_add_f32;
  RigorKernel kern_matmul_f32;
  RigorKernel kern_elementwise_f32;
  RigorKernel kern_reduce_sum_f32;
  RigorKernel kern_copy_slice_f32;
  RigorKernel kern_vec_add_f32_fast;
  RigorKernel kern_matmul_f32_fast;
  RigorKernel kern_elementwise_f32_fast;
  RigorKernel kern_reduce_sum_f32_fast;
  RigorKernel kern_copy_slice_f32_fast;
};

typedef struct {
  uint32_t count;
  uint32_t op;
  float scalar;
} RigorElementwiseParams;

typedef struct RigorSlab {
  VkBuffer buffer;
  VkDeviceMemory memory;
  uint8_t *mapped;
  size_t capacity;
  size_t used;
  struct RigorSlab *next;
} RigorSlab;

struct RigorArena {
  RigorContext *ctx;
  RigorSlab *head;
  RigorSlab *cur;
  size_t slab_bytes;
  size_t total_used;
  size_t total_peak;
  bool growable;
};

typedef struct {
  uint32_t api_version;
  uint32_t device_type;
  char device_name[VK_MAX_PHYSICAL_DEVICE_NAME_SIZE];
} RigorDeviceProps;

static uint32_t find_memory_type(VkPhysicalDevice phys, uint32_t filter,
                                 VkFlags props) {
  VkPhysicalDeviceMemoryProperties mem_props;
  vkGetPhysicalDeviceMemoryProperties(phys, &mem_props);
  for (uint32_t i = 0; i < mem_props.memoryTypeCount; i++) {
    if ((filter & (1u << i)) &&
        (mem_props.memoryTypes[i].propertyFlags & props) == props) {
      return i;
    }
  }
  return UINT32_MAX;
}

static bool api_supports_vulkan_1_2(uint32_t api_version) {
  return VK_API_VERSION_MAJOR(api_version) > 1 ||
         (VK_API_VERSION_MAJOR(api_version) == 1 &&
          VK_API_VERSION_MINOR(api_version) >= 2);
}

static uint32_t find_compute_queue_family(VkPhysicalDevice phys) {
  uint32_t count = 0;
  vkGetPhysicalDeviceQueueFamilyProperties(phys, &count, NULL);
  if (count == 0)
    return UINT32_MAX;

  VkQueueFamilyProperties *qfs = malloc(sizeof(*qfs) * count);
  if (!qfs)
    return UINT32_MAX;
  vkGetPhysicalDeviceQueueFamilyProperties(phys, &count, qfs);

  uint32_t family = UINT32_MAX;
  for (uint32_t i = 0; i < count; i++) {
    if (qfs[i].queueFlags & VK_QUEUE_COMPUTE_BIT) {
      family = i;
      break;
    }
  }
  free(qfs);
  return family;
}

static VkPhysicalDeviceFloatControlsProperties
query_float_controls(VkPhysicalDevice phys, RigorDeviceProps *out_props) {
  VkPhysicalDeviceFloatControlsProperties fc = {
      .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FLOAT_CONTROLS_PROPERTIES};
  VkPhysicalDeviceProperties2 props2 = {
      .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2, .pNext = &fc};
  vkGetPhysicalDeviceProperties2(phys, &props2);
  if (out_props) {
    out_props->api_version = props2.properties.apiVersion;
    out_props->device_type = props2.properties.deviceType;
    strncpy(out_props->device_name, props2.properties.deviceName,
            sizeof(out_props->device_name) - 1);
    out_props->device_name[sizeof(out_props->device_name) - 1] = '\0';
  }
  return fc;
}

/* Strict mode requires all three controls to match a CPU: round-to-nearest-
 * even, denormal preservation, and signed-zero/Inf/NaN preservation. */
static bool float_controls_strict(
    const VkPhysicalDeviceFloatControlsProperties *fc) {
  return fc->shaderRoundingModeRTEFloat32 == VK_TRUE &&
         fc->shaderDenormPreserveFloat32 == VK_TRUE &&
         fc->shaderSignedZeroInfNanPreserveFloat32 == VK_TRUE;
}

static int device_score(uint32_t device_type, bool strict) {
  int score = 0;
  switch (device_type) {
  case VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU:
    score += 1000;
    break;
  case VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU:
    score += 100;
    break;
  case VK_PHYSICAL_DEVICE_TYPE_VIRTUAL_GPU:
    score += 10;
    break;
  default:
    break;
  }
  if (strict)
    score += 50;
  return score;
}

static RigorStatus kernel_init_3buf(RigorContext *ctx, const uint32_t *spv_code,
                                    size_t spv_bytes, uint32_t push_const_bytes,
                                    RigorKernel *out_k) {
  VkShaderModuleCreateInfo sm_ci = {
      .sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO,
      .codeSize = spv_bytes,
      .pCode = spv_code};
  if (vkCreateShaderModule(ctx->device, &sm_ci, NULL, &out_k->shader) !=
      VK_SUCCESS)
    return RIGOR_ERR_PIPELINE;

  VkDescriptorSetLayoutBinding bindings[3] = {
      {.binding = 0,
       .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
       .descriptorCount = 1,
       .stageFlags = VK_SHADER_STAGE_COMPUTE_BIT},
      {.binding = 1,
       .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
       .descriptorCount = 1,
       .stageFlags = VK_SHADER_STAGE_COMPUTE_BIT},
      {.binding = 2,
       .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
       .descriptorCount = 1,
       .stageFlags = VK_SHADER_STAGE_COMPUTE_BIT}};
  VkDescriptorSetLayoutCreateInfo dsl_ci = {
      .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
      .bindingCount = 3,
      .pBindings = bindings};
  if (vkCreateDescriptorSetLayout(ctx->device, &dsl_ci, NULL, &out_k->dsl) !=
      VK_SUCCESS)
    return RIGOR_ERR_PIPELINE;

  VkPushConstantRange pc_range = {.stageFlags = VK_SHADER_STAGE_COMPUTE_BIT,
                                  .offset = 0,
                                  .size = push_const_bytes};
  VkPipelineLayoutCreateInfo pl_ci = {
      .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
      .setLayoutCount = 1,
      .pSetLayouts = &out_k->dsl,
      .pushConstantRangeCount = 1,
      .pPushConstantRanges = &pc_range};
  if (vkCreatePipelineLayout(ctx->device, &pl_ci, NULL, &out_k->layout) !=
      VK_SUCCESS)
    return RIGOR_ERR_PIPELINE;

  VkComputePipelineCreateInfo cp_ci = {
      .sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO,
      .stage = {.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
                .stage = VK_SHADER_STAGE_COMPUTE_BIT,
                .module = out_k->shader,
                .pName = "main"},
      .layout = out_k->layout};
  if (vkCreateComputePipelines(ctx->device, VK_NULL_HANDLE, 1, &cp_ci, NULL,
                               &out_k->pipeline) != VK_SUCCESS)
    return RIGOR_ERR_PIPELINE;

  VkDescriptorPoolSize pool_size = {.type = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
                                    .descriptorCount = 3};
  VkDescriptorPoolCreateInfo dp_ci = {
      .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO,
      .maxSets = 1,
      .poolSizeCount = 1,
      .pPoolSizes = &pool_size};
  if (vkCreateDescriptorPool(ctx->device, &dp_ci, NULL, &out_k->desc_pool) !=
      VK_SUCCESS)
    return RIGOR_ERR_PIPELINE;

  VkDescriptorSetAllocateInfo ds_ai = {
      .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,
      .descriptorPool = out_k->desc_pool,
      .descriptorSetCount = 1,
      .pSetLayouts = &out_k->dsl};
  if (vkAllocateDescriptorSets(ctx->device, &ds_ai, &out_k->desc_set) !=
      VK_SUCCESS)
    return RIGOR_ERR_PIPELINE;

  return RIGOR_OK;
}

static void kernel_destroy(RigorContext *ctx, RigorKernel *k) {
  if (!k->pipeline)
    return;
  vkDestroyDescriptorPool(ctx->device, k->desc_pool, NULL);
  vkDestroyPipeline(ctx->device, k->pipeline, NULL);
  vkDestroyPipelineLayout(ctx->device, k->layout, NULL);
  vkDestroyDescriptorSetLayout(ctx->device, k->dsl, NULL);
  vkDestroyShaderModule(ctx->device, k->shader, NULL);
}

/* Locate the slab that owns [ptr, ptr+size) and return its buffer/offset. */
static bool rigor_arena_resolve(const RigorArena *arena, const void *ptr,
                                size_t size, VkBuffer *out_buf,
                                VkDeviceSize *out_off) {
  const uint8_t *p = (const uint8_t *)ptr;
  for (const RigorSlab *s = arena->head; s; s = s->next) {
    if (p >= s->mapped && p + size <= s->mapped + s->capacity) {
      *out_buf = s->buffer;
      *out_off = (VkDeviceSize)(p - s->mapped);
      return true;
    }
  }
  return false;
}

static RigorStatus dispatch_3buf(RigorContext *ctx, RigorKernel *kern,
                                 RigorArena *arena, const void *a,
                                 size_t size_a, const void *b, size_t size_b,
                                 void *c, size_t size_c, const void *push_data,
                                 uint32_t push_size, uint32_t groups_x,
                                 uint32_t groups_y, uint32_t groups_z) {
  VkBuffer bufs[3];
  VkDeviceSize offs[3];
  if (!rigor_arena_resolve(arena, a, size_a, &bufs[0], &offs[0]) ||
      !rigor_arena_resolve(arena, b, size_b, &bufs[1], &offs[1]) ||
      !rigor_arena_resolve(arena, c, size_c, &bufs[2], &offs[2]))
    return RIGOR_ERR_INVALID_ARG;

  VkDescriptorBufferInfo buf_infos[3] = {
      {.buffer = bufs[0], .offset = offs[0], .range = size_a},
      {.buffer = bufs[1], .offset = offs[1], .range = size_b},
      {.buffer = bufs[2], .offset = offs[2], .range = size_c}};
  VkWriteDescriptorSet writes[3] = {
      {.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
       .dstSet = kern->desc_set,
       .dstBinding = 0,
       .descriptorCount = 1,
       .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
       .pBufferInfo = &buf_infos[0]},
      {.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
       .dstSet = kern->desc_set,
       .dstBinding = 1,
       .descriptorCount = 1,
       .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
       .pBufferInfo = &buf_infos[1]},
      {.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
       .dstSet = kern->desc_set,
       .dstBinding = 2,
       .descriptorCount = 1,
       .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
       .pBufferInfo = &buf_infos[2]}};
  vkUpdateDescriptorSets(ctx->device, 3, writes, 0, NULL);

  vkResetCommandBuffer(ctx->cmd_buf, 0);
  VkCommandBufferBeginInfo bi = {
      .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,
      .flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT};
  vkBeginCommandBuffer(ctx->cmd_buf, &bi);
  vkCmdBindPipeline(ctx->cmd_buf, VK_PIPELINE_BIND_POINT_COMPUTE,
                    kern->pipeline);
  vkCmdBindDescriptorSets(ctx->cmd_buf, VK_PIPELINE_BIND_POINT_COMPUTE,
                          kern->layout, 0, 1, &kern->desc_set, 0, NULL);
  vkCmdPushConstants(ctx->cmd_buf, kern->layout, VK_SHADER_STAGE_COMPUTE_BIT, 0,
                     push_size, push_data);
  vkCmdDispatch(ctx->cmd_buf, groups_x, groups_y, groups_z);
  vkEndCommandBuffer(ctx->cmd_buf);

  vkResetFences(ctx->device, 1, &ctx->fence);
  VkSubmitInfo si = {.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO,
                     .commandBufferCount = 1,
                     .pCommandBuffers = &ctx->cmd_buf};
  if (vkQueueSubmit(ctx->compute_queue, 1, &si, ctx->fence) != VK_SUCCESS)
    return RIGOR_ERR_SUBMIT;

  vkWaitForFences(ctx->device, 1, &ctx->fence, VK_TRUE, UINT64_MAX);
  return RIGOR_OK;
}

RigorStatus rigor_init(RigorFlags flags, RigorContext **out_ctx) {
  if ((flags & RIGOR_FLAG_REQUIRE_STRICT_IEEE) && (flags & RIGOR_FLAG_FAST))
    return RIGOR_ERR_INVALID_FLAGS;

  if (!rigor_vk_load())
    return RIGOR_ERR_NO_VULKAN;

  RigorContext *ctx = calloc(1, sizeof(RigorContext));
  if (!ctx)
    return RIGOR_ERR_OOM;
  ctx->fast = (flags & RIGOR_FLAG_FAST) != 0;

  VkApplicationInfo app = {.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO,
                           .pApplicationName = "rigor",
                           .apiVersion = VK_API_VERSION_1_2};
  VkInstanceCreateInfo inst_ci = {.sType =
                                      VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO,
                                  .pApplicationInfo = &app};
  if (vkCreateInstance(&inst_ci, NULL, &ctx->instance) != VK_SUCCESS) {
    free(ctx);
    return RIGOR_ERR_NO_VULKAN;
  }

  if (!rigor_vk_load_instance(ctx->instance)) {
    vkDestroyInstance(ctx->instance, NULL);
    free(ctx);
    return RIGOR_ERR_NO_VULKAN;
  }

  uint32_t dev_count = 0;
  vkEnumeratePhysicalDevices(ctx->instance, &dev_count, NULL);
  if (dev_count == 0) {
    vkDestroyInstance(ctx->instance, NULL);
    free(ctx);
    return RIGOR_ERR_NO_VULKAN;
  }

  VkPhysicalDevice *devs = malloc(sizeof(VkPhysicalDevice) * dev_count);
  if (!devs) {
    vkDestroyInstance(ctx->instance, NULL);
    free(ctx);
    return RIGOR_ERR_OOM;
  }
  vkEnumeratePhysicalDevices(ctx->instance, &dev_count, devs);

  /* Pick the best usable device. A usable device must expose a compute queue
   * and support Vulkan 1.2. Non-fast contexts run the strict kernels, whose
   * execution modes require RTE + denorm-preserve + signed-zero/Inf/NaN
   * preserve, so only devices exposing all three controls are considered.
   * Fast contexts impose no float-control requirement. */
  bool require_strict = !ctx->fast;
  bool have_choice = false;
  int best_score = -1;
  VkPhysicalDevice best_dev = VK_NULL_HANDLE;
  RigorDeviceProps best_props;
  VkPhysicalDeviceFloatControlsProperties best_fc;
  uint32_t best_family = UINT32_MAX;

  for (uint32_t i = 0; i < dev_count; i++) {
    RigorDeviceProps props;
    VkPhysicalDeviceFloatControlsProperties fc =
        query_float_controls(devs[i], &props);

    if (!api_supports_vulkan_1_2(props.api_version))
      continue;

    uint32_t family = find_compute_queue_family(devs[i]);
    if (family == UINT32_MAX)
      continue;

    bool strict = float_controls_strict(&fc);
    if (require_strict && !strict)
      continue;

    int score = device_score(props.device_type, strict);
    if (score > best_score) {
      best_score = score;
      best_dev = devs[i];
      best_props = props;
      best_fc = fc;
      best_family = family;
      have_choice = true;
    }
  }
  free(devs);

  if (!have_choice) {
    vkDestroyInstance(ctx->instance, NULL);
    free(ctx);
    return ctx->fast ? RIGOR_ERR_NO_COMPUTE_QUEUE : RIGOR_ERR_NO_STRICT_IEEE;
  }

  ctx->phys_device = best_dev;
  ctx->queue_family = best_family;
  ctx->strict_ieee = float_controls_strict(&best_fc);
  strncpy(ctx->dev_name, best_props.device_name, sizeof(ctx->dev_name) - 1);
  ctx->dev_name[sizeof(ctx->dev_name) - 1] = '\0';

  float prio = 1.0f;
  VkDeviceQueueCreateInfo q_ci = {
      .sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO,
      .queueFamilyIndex = ctx->queue_family,
      .queueCount = 1,
      .pQueuePriorities = &prio};
  VkDeviceCreateInfo dev_ci = {.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO,
                               .queueCreateInfoCount = 1,
                               .pQueueCreateInfos = &q_ci};
  if (vkCreateDevice(ctx->phys_device, &dev_ci, NULL, &ctx->device) !=
      VK_SUCCESS) {
    vkDestroyInstance(ctx->instance, NULL);
    free(ctx);
    return RIGOR_ERR_NO_VULKAN;
  }

  vkGetDeviceQueue(ctx->device, ctx->queue_family, 0, &ctx->compute_queue);

  VkCommandPoolCreateInfo pool_ci = {
      .sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO,
      .queueFamilyIndex = ctx->queue_family,
      .flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT};
  vkCreateCommandPool(ctx->device, &pool_ci, NULL, &ctx->cmd_pool);

  VkCommandBufferAllocateInfo cb_ai = {
      .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,
      .commandPool = ctx->cmd_pool,
      .level = VK_COMMAND_BUFFER_LEVEL_PRIMARY,
      .commandBufferCount = 1};
  vkAllocateCommandBuffers(ctx->device, &cb_ai, &ctx->cmd_buf);

  VkFenceCreateInfo fence_ci = {.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};
  vkCreateFence(ctx->device, &fence_ci, NULL, &ctx->fence);

  /* Precompile and cache the pipelines for the selected variant */
  RigorStatus kst;
  if (ctx->fast) {
    kst = kernel_init_3buf(ctx, kVecAddFastSpv, sizeof(kVecAddFastSpv),
                           sizeof(uint32_t), &ctx->kern_vec_add_f32_fast);
    if (kst == RIGOR_OK)
      kst = kernel_init_3buf(ctx, kMatmulF32FastSpv, sizeof(kMatmulF32FastSpv),
                             sizeof(uint32_t) * 3,
                             &ctx->kern_matmul_f32_fast);
    if (kst == RIGOR_OK)
      kst = kernel_init_3buf(ctx, kElementwiseF32FastSpv,
                             sizeof(kElementwiseF32FastSpv),
                             sizeof(RigorElementwiseParams),
                             &ctx->kern_elementwise_f32_fast);
    if (kst == RIGOR_OK)
      kst = kernel_init_3buf(ctx, kReduceSumF32FastSpv,
                             sizeof(kReduceSumF32FastSpv), sizeof(uint32_t),
                             &ctx->kern_reduce_sum_f32_fast);
    if (kst == RIGOR_OK)
      kst = kernel_init_3buf(ctx, kCopySliceF32FastSpv,
                             sizeof(kCopySliceF32FastSpv), sizeof(uint32_t),
                             &ctx->kern_copy_slice_f32_fast);
  } else {
    kst = kernel_init_3buf(ctx, kVecAddDetSpv, sizeof(kVecAddDetSpv),
                           sizeof(uint32_t), &ctx->kern_vec_add_f32);
    if (kst == RIGOR_OK)
      kst = kernel_init_3buf(ctx, kMatmulF32DetSpv, sizeof(kMatmulF32DetSpv),
                             sizeof(uint32_t) * 3, &ctx->kern_matmul_f32);
    if (kst == RIGOR_OK)
      kst = kernel_init_3buf(ctx, kElementwiseF32DetSpv,
                             sizeof(kElementwiseF32DetSpv),
                             sizeof(RigorElementwiseParams),
                             &ctx->kern_elementwise_f32);
    if (kst == RIGOR_OK)
      kst = kernel_init_3buf(ctx, kReduceSumF32DetSpv,
                             sizeof(kReduceSumF32DetSpv), sizeof(uint32_t),
                             &ctx->kern_reduce_sum_f32);
    if (kst == RIGOR_OK)
      kst = kernel_init_3buf(ctx, kCopySliceF32DetSpv,
                             sizeof(kCopySliceF32DetSpv), sizeof(uint32_t),
                             &ctx->kern_copy_slice_f32);
  }
  if (kst != RIGOR_OK) {
    rigor_shutdown(ctx);
    return RIGOR_ERR_PIPELINE;
  }

  *out_ctx = ctx;
  return RIGOR_OK;
}

void rigor_shutdown(RigorContext *ctx) {
  if (!ctx)
    return;
  kernel_destroy(ctx, &ctx->kern_copy_slice_f32_fast);
  kernel_destroy(ctx, &ctx->kern_reduce_sum_f32_fast);
  kernel_destroy(ctx, &ctx->kern_elementwise_f32_fast);
  kernel_destroy(ctx, &ctx->kern_matmul_f32_fast);
  kernel_destroy(ctx, &ctx->kern_vec_add_f32_fast);
  kernel_destroy(ctx, &ctx->kern_copy_slice_f32);
  kernel_destroy(ctx, &ctx->kern_reduce_sum_f32);
  kernel_destroy(ctx, &ctx->kern_elementwise_f32);
  kernel_destroy(ctx, &ctx->kern_matmul_f32);
  kernel_destroy(ctx, &ctx->kern_vec_add_f32);
  if (ctx->fence)
    vkDestroyFence(ctx->device, ctx->fence, NULL);
  if (ctx->cmd_pool)
    vkDestroyCommandPool(ctx->device, ctx->cmd_pool, NULL);
  if (ctx->device)
    vkDestroyDevice(ctx->device, NULL);
  if (ctx->instance)
    vkDestroyInstance(ctx->instance, NULL);
  free(ctx);
}

RigorStatus rigor_probe(RigorFlags flags) {
  RigorContext *ctx = NULL;
  RigorStatus st = rigor_init(flags, &ctx);
  if (st == RIGOR_OK)
    rigor_shutdown(ctx);
  return st;
}

bool rigor_is_available(RigorFlags flags) {
  return rigor_probe(flags) == RIGOR_OK;
}

const char *rigor_device_name(const RigorContext *ctx) { return ctx->dev_name; }
bool rigor_has_strict_ieee(const RigorContext *ctx) { return ctx->strict_ieee; }
bool rigor_is_fast(const RigorContext *ctx) { return ctx->fast; }

/* --- slab / arena --------------------------------------------------------- */

static RigorStatus slab_create(RigorContext *ctx, size_t capacity,
                               RigorSlab **out_slab) {
  RigorSlab *s = calloc(1, sizeof(*s));
  if (!s)
    return RIGOR_ERR_OOM;
  s->capacity = capacity;

  VkBufferCreateInfo buf_ci = {.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,
                               .size = capacity,
                               .usage = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT,
                               .sharingMode = VK_SHARING_MODE_EXCLUSIVE};
  if (vkCreateBuffer(ctx->device, &buf_ci, NULL, &s->buffer) != VK_SUCCESS) {
    free(s);
    return RIGOR_ERR_OOM;
  }

  VkMemoryRequirements req;
  vkGetBufferMemoryRequirements(ctx->device, s->buffer, &req);
  uint32_t mem_idx = find_memory_type(
      ctx->phys_device, req.memoryTypeBits,
      VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
  if (mem_idx == UINT32_MAX) {
    vkDestroyBuffer(ctx->device, s->buffer, NULL);
    free(s);
    return RIGOR_ERR_OOM;
  }

  VkMemoryAllocateInfo alloc_info = {
      .sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,
      .allocationSize = req.size,
      .memoryTypeIndex = mem_idx};
  if (vkAllocateMemory(ctx->device, &alloc_info, NULL, &s->memory) !=
      VK_SUCCESS) {
    vkDestroyBuffer(ctx->device, s->buffer, NULL);
    free(s);
    return RIGOR_ERR_OOM;
  }
  if (vkBindBufferMemory(ctx->device, s->buffer, s->memory, 0) != VK_SUCCESS) {
    vkFreeMemory(ctx->device, s->memory, NULL);
    vkDestroyBuffer(ctx->device, s->buffer, NULL);
    free(s);
    return RIGOR_ERR_OOM;
  }
  if (vkMapMemory(ctx->device, s->memory, 0, capacity, 0,
                  (void **)&s->mapped) != VK_SUCCESS ||
      !s->mapped) {
    vkFreeMemory(ctx->device, s->memory, NULL);
    vkDestroyBuffer(ctx->device, s->buffer, NULL);
    free(s);
    return RIGOR_ERR_OOM;
  }

  *out_slab = s;
  return RIGOR_OK;
}

static void slab_destroy(RigorContext *ctx, RigorSlab *s) {
  if (!s)
    return;
  if (s->mapped)
    vkUnmapMemory(ctx->device, s->memory);
  if (s->memory)
    vkFreeMemory(ctx->device, s->memory, NULL);
  if (s->buffer)
    vkDestroyBuffer(ctx->device, s->buffer, NULL);
  free(s);
}

static RigorStatus arena_create_impl(RigorContext *ctx, size_t slab_bytes,
                                     bool growable, RigorArena **out_arena) {
  RigorArena *arena = calloc(1, sizeof(*arena));
  if (!arena)
    return RIGOR_ERR_OOM;
  arena->ctx = ctx;
  arena->slab_bytes = slab_bytes;
  arena->growable = growable;

  RigorSlab *first = NULL;
  RigorStatus st = slab_create(ctx, slab_bytes, &first);
  if (st != RIGOR_OK) {
    free(arena);
    return st;
  }
  arena->head = arena->cur = first;

  *out_arena = arena;
  return RIGOR_OK;
}

RigorStatus rigor_arena_create(RigorContext *ctx, size_t capacity_bytes,
                               RigorArena **out_arena) {
  return arena_create_impl(ctx, capacity_bytes, false, out_arena);
}

RigorStatus rigor_arena_create_growable(RigorContext *ctx, size_t slab_bytes,
                                       RigorArena **out_arena) {
  return arena_create_impl(ctx, slab_bytes, true, out_arena);
}

void *rigor_arena_alloc(RigorArena *arena, size_t bytes, size_t alignment) {
  if (!arena || !arena->cur || alignment == 0 ||
      (alignment & (alignment - 1)) != 0)
    return NULL;

  size_t aligned = (arena->cur->used + (alignment - 1)) & ~(alignment - 1);
  if (aligned + bytes > arena->cur->capacity) {
    if (!arena->growable)
      return NULL;

    size_t cap = arena->slab_bytes;
    if (cap < bytes + alignment)
      cap = bytes + alignment;

    RigorSlab *s = NULL;
    if (slab_create(arena->ctx, cap, &s) != RIGOR_OK)
      return NULL;

    /* Account the unused tail of the previous slab as consumed so cumulative
     * marks align with slab boundaries. Every non-tail slab is therefore full,
     * which is what rigor_arena_rewind assumes. */
    arena->total_used += arena->cur->capacity - arena->cur->used;
    arena->cur->used = arena->cur->capacity;
    arena->cur->next = s;
    arena->cur = s;
    aligned = 0;
  }

  size_t before = arena->cur->used;
  void *ptr = arena->cur->mapped + aligned;
  arena->cur->used = aligned + bytes;
  arena->total_used += arena->cur->used - before;
  if (arena->total_used > arena->total_peak)
    arena->total_peak = arena->total_used;
  return ptr;
}

size_t rigor_arena_mark(const RigorArena *arena) {
  return arena ? arena->total_used : 0;
}

void rigor_arena_rewind(RigorArena *arena, size_t mark) {
  if (!arena || mark > arena->total_used)
    return;

  size_t remaining = mark;
  for (RigorSlab *s = arena->head; s; s = s->next) {
    if (remaining >= s->capacity) {
      remaining -= s->capacity;
      continue;
    }

    s->used = remaining;
    RigorSlab *extra = s->next;
    s->next = NULL;
    arena->cur = s;
    while (extra) {
      RigorSlab *next = extra->next;
      slab_destroy(arena->ctx, extra);
      extra = next;
    }
    arena->total_used = mark;
    return;
  }
  arena->total_used = mark;
}

size_t rigor_arena_used(const RigorArena *arena) {
  return arena ? arena->total_used : 0;
}

void rigor_arena_reset(RigorArena *arena) { rigor_arena_rewind(arena, 0); }

void rigor_arena_destroy(RigorArena *arena) {
  if (!arena)
    return;
  RigorSlab *s = arena->head;
  while (s) {
    RigorSlab *next = s->next;
    slab_destroy(arena->ctx, s);
    s = next;
  }
  free(arena);
}

/* --- kernels -------------------------------------------------------------- */

RigorStatus rigor_vec_add_f32(RigorContext *ctx, RigorArena *arena,
                              const float *a, const float *b, float *c,
                              uint32_t count) {
  size_t bytes = (size_t)count * sizeof(float);
  RigorKernel *k =
      ctx->fast ? &ctx->kern_vec_add_f32_fast : &ctx->kern_vec_add_f32;
  return dispatch_3buf(ctx, k, arena, a, bytes, b, bytes, c, bytes, &count,
                       sizeof(uint32_t), (count + 63u) / 64u, 1, 1);
}

RigorStatus rigor_matmul_f32(RigorContext *ctx, RigorArena *arena,
                             const float *a, const float *b, float *c,
                             uint32_t M, uint32_t N, uint32_t K) {
  if (M == 0 || N == 0 || K == 0)
    return RIGOR_OK;
  uint32_t dims[3] = {M, N, K};
  RigorKernel *k =
      ctx->fast ? &ctx->kern_matmul_f32_fast : &ctx->kern_matmul_f32;
  return dispatch_3buf(ctx, k, arena, a, (size_t)M * K * sizeof(float), b,
                       (size_t)K * N * sizeof(float), c,
                       (size_t)M * N * sizeof(float), dims, sizeof(dims),
                       (N + 15u) / 16u, (M + 15u) / 16u, 1);
}

RigorStatus rigor_elementwise_f32(RigorContext *ctx, RigorArena *arena,
                                  RigorElementwiseOp op, const float *a,
                                  const float *b, float *c, float scalar,
                                  uint32_t count) {
  if (count == 0)
    return RIGOR_OK;
  size_t bytes = (size_t)count * sizeof(float);
  RigorKernel *k = ctx->fast ? &ctx->kern_elementwise_f32_fast
                             : &ctx->kern_elementwise_f32;
  RigorElementwiseParams params = {count, (uint32_t)op, scalar};
  return dispatch_3buf(ctx, k, arena, a, bytes, b, bytes, c, bytes, &params,
                       (uint32_t)sizeof(params), (count + 63u) / 64u, 1, 1);
}

RigorStatus rigor_reduce_sum_f32(RigorContext *ctx, RigorArena *arena,
                                 const float *in, float *out, uint32_t count) {
  if (count == 0) {
    *out = 0.0f;
    return RIGOR_OK;
  }
  size_t bytes = (size_t)count * sizeof(float);
  RigorKernel *k =
      ctx->fast ? &ctx->kern_reduce_sum_f32_fast : &ctx->kern_reduce_sum_f32;
  return dispatch_3buf(ctx, k, arena, in, bytes, in, bytes, out, sizeof(float),
                       &count, (uint32_t)sizeof(count), 1, 1, 1);
}

RigorStatus rigor_copy_slice_f32(RigorContext *ctx, RigorArena *arena,
                                 float *dst, const float *src,
                                 uint32_t src_offset, uint32_t count) {
  if (count == 0)
    return RIGOR_OK;
  size_t bytes = (size_t)count * sizeof(float);
  const float *s = src + src_offset;
  RigorKernel *k =
      ctx->fast ? &ctx->kern_copy_slice_f32_fast : &ctx->kern_copy_slice_f32;
  return dispatch_3buf(ctx, k, arena, s, bytes, s, bytes, dst, bytes, &count,
                       (uint32_t)sizeof(count), (count + 63u) / 64u, 1, 1);
}

#endif /* RIGOR_IMPL_H */
