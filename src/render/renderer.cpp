#define STB_IMAGE_IMPLEMENTATION
#include "render/renderer.hpp"
#include <stb_image.h>

#include <SDL2/SDL.h>
#include <SDL2/SDL_vulkan.h>

#include <cstdint>
#include <cstdio>
#include <cstring>

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstring>
#include <fstream>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>
#include <vulkan/vulkan_core.h>

namespace vkt {

// Gameplay / feel tunables. Centralized here so a forked project can tweak
// camera speed, FOV, etc. without hunting through draw / input code. Use
// `constexpr float kFoo = ...;` style — keeps them inlinable and grep-able.
// (Vulkan struct sizes / hardware limits do NOT belong here — those stay near
// their use site so the spec context travels with them.)
namespace tunables {

// Free-look camera (apply_keyboard / apply_mouse_motion).
constexpr float kMoveSpeed = 3.0f;             // world units / second
constexpr float kMouseSensitivity = 0.002f;    // radians per pixel of mouse delta
constexpr float kMaxPitchDegrees = 89.0f;      // clamp to avoid gimbal flip at the poles

// Projection (update_uniform_buffer).
constexpr float kFovDegrees = 45.0f;
constexpr float kNearPlane = 0.1f;
constexpr float kFarPlane = 10.0f;

// Demo cube spin rate (update_uniform_buffer). Pure visual — drop when the
// template starts driving real transforms from gameplay code.
constexpr float kCubeSpinDegreesPerSecond = 90.0f;

} // namespace tunables

namespace {

constexpr const char *kValidationLayer = "VK_LAYER_KHRONOS_validation";

// Per-vertex CPU-side layout. Mirrors the `layout(location = N)` inputs in
// triangle.vert — keep the field order and the attribute_descriptions() table
// in sync with the shader, or the GPU will read garbage. Lives in the anon
// namespace because no caller outside renderer.cpp touches vertex data yet;
// promote to the `vkt` namespace once meshes are loaded at runtime.
struct Vertex {
  glm::vec3 pos;
  glm::vec3 color;
  glm::vec2 uv;

  static VkVertexInputBindingDescription binding_description() {
    return VkVertexInputBindingDescription{
        .binding = 0,
        .stride = sizeof(Vertex),
        .inputRate = VK_VERTEX_INPUT_RATE_VERTEX,
    };
  }
  static std::array<VkVertexInputAttributeDescription, 3>
  attribute_descriptions() {
    return {{
        {.location = 0,
         .binding = 0,
         .format = VK_FORMAT_R32G32B32_SFLOAT,
         .offset = offsetof(Vertex, pos)},
        {.location = 1,
         .binding = 0,
         .format = VK_FORMAT_R32G32B32_SFLOAT,
         .offset = offsetof(Vertex, color)},
        {.location = 2,
         .binding = 0,
         .format = VK_FORMAT_R32G32_SFLOAT,
         .offset = offsetof(Vertex, uv)},
    }};
  }
};

struct UniformBufferObject {
  alignas(16) glm::mat4 model;
  alignas(16) glm::mat4 view;
  alignas(16) glm::mat4 proj;
};

/// 6 faces × 4 verts per face = 24 verts. Each face gets its own copy of
/// the corner positions so we can color each face distinctly. (Sharing 8
/// corner verts would mean averaging colors across faces — looks muddled.)
/// Winding: each face is CCW when viewed from outside the cube, matching
/// the pipeline's frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE.
constexpr std::array<Vertex, 24> kCubeVertices = {{
    // +Z face (front) — blue
    {.pos = {-0.5f, -0.5f, 0.5f},
     .color = {0.0f, 0.0f, 1.0f},
     .uv = {0.0f, 0.0f}},
    {.pos = {0.5f, -0.5f, 0.5f},
     .color = {0.0f, 0.0f, 1.0f},
     .uv = {1.0f, 0.0f}},
    {.pos = {0.5f, 0.5f, 0.5f},
     .color = {0.0f, 0.0f, 1.0f},
     .uv = {1.0f, 1.0f}},
    {.pos = {-0.5f, 0.5f, 0.5f},
     .color = {0.0f, 0.0f, 1.0f},
     .uv = {0.0f, 1.0f}},
    // -Z face (back) — yellow
    {.pos = {0.5f, -0.5f, -0.5f},
     .color = {1.0f, 1.0f, 0.0f},
     .uv = {0.0f, 0.0f}},
    {.pos = {-0.5f, -0.5f, -0.5f},
     .color = {1.0f, 1.0f, 0.0f},
     .uv = {1.0f, 0.0f}},
    {.pos = {-0.5f, 0.5f, -0.5f},
     .color = {1.0f, 1.0f, 0.0f},
     .uv = {1.0f, 1.0f}},
    {.pos = {0.5f, 0.5f, -0.5f},
     .color = {1.0f, 1.0f, 0.0f},
     .uv = {0.0f, 1.0f}},
    // +X face (right) — red
    {.pos = {0.5f, -0.5f, 0.5f},
     .color = {1.0f, 0.0f, 0.0f},
     .uv = {0.0f, 0.0f}},
    {.pos = {0.5f, -0.5f, -0.5f},
     .color = {1.0f, 0.0f, 0.0f},
     .uv = {1.0f, 0.0f}},
    {.pos = {0.5f, 0.5f, -0.5f},
     .color = {1.0f, 0.0f, 0.0f},
     .uv = {1.0f, 1.0f}},
    {.pos = {0.5f, 0.5f, 0.5f},
     .color = {1.0f, 0.0f, 0.0f},
     .uv = {0.0f, 1.0f}},
    // -X face (left) — cyan
    {.pos = {-0.5f, -0.5f, -0.5f},
     .color = {0.0f, 1.0f, 1.0f},
     .uv = {0.0f, 0.0f}},
    {.pos = {-0.5f, -0.5f, 0.5f},
     .color = {0.0f, 1.0f, 1.0f},
     .uv = {1.0f, 0.0f}},
    {.pos = {-0.5f, 0.5f, 0.5f},
     .color = {0.0f, 1.0f, 1.0f},
     .uv = {1.0f, 1.0f}},
    {.pos = {-0.5f, 0.5f, -0.5f},
     .color = {0.0f, 1.0f, 1.0f},
     .uv = {0.0f, 1.0f}},
    // +Y face (top) — green
    {.pos = {-0.5f, 0.5f, 0.5f},
     .color = {0.0f, 1.0f, 0.0f},
     .uv = {0.0f, 0.0f}},
    {.pos = {0.5f, 0.5f, 0.5f},
     .color = {0.0f, 1.0f, 0.0f},
     .uv = {1.0f, 0.0f}},
    {.pos = {0.5f, 0.5f, -0.5f},
     .color = {0.0f, 1.0f, 0.0f},
     .uv = {1.0f, 1.0f}},
    {.pos = {-0.5f, 0.5f, -0.5f},
     .color = {0.0f, 1.0f, 0.0f},
     .uv = {0.0f, 1.0f}},
    // -Y face (bottom) — magenta
    {.pos = {-0.5f, -0.5f, -0.5f},
     .color = {1.0f, 0.0f, 1.0f},
     .uv = {0.0f, 0.0f}},
    {.pos = {0.5f, -0.5f, -0.5f},
     .color = {1.0f, 0.0f, 1.0f},
     .uv = {1.0f, 0.0f}},
    {.pos = {0.5f, -0.5f, 0.5f},
     .color = {1.0f, 0.0f, 1.0f},
     .uv = {1.0f, 1.0f}},
    {.pos = {-0.5f, -0.5f, 0.5f},
     .color = {1.0f, 0.0f, 1.0f},
     .uv = {0.0f, 1.0f}},
}};

/// 6 faces × 2 triangles × 3 indices = 36 indices.
/// Pattern per face: (base+0, +1, +2, +2, +3, +0) — two CCW triangles.
constexpr std::array<uint16_t, 36> kCubeIndices = {{
    0,  1,  2,  2,  3,  0,  // +Z
    4,  5,  6,  6,  7,  4,  // -Z
    8,  9,  10, 10, 11, 8,  // +X
    12, 13, 14, 14, 15, 12, // -X
    16, 17, 18, 18, 19, 16, // +Y
    20, 21, 22, 22, 23, 20, // -Y
}};

uint32_t find_memory_type(VkPhysicalDevice physical_device,
                          uint32_t type_filter,
                          VkMemoryPropertyFlags properties) {
  VkPhysicalDeviceMemoryProperties mem_props;
  vkGetPhysicalDeviceMemoryProperties(physical_device, &mem_props);
  for (uint32_t i = 0; i < mem_props.memoryTypeCount; ++i) {
    if ((type_filter & (1u << i)) &&
        (mem_props.memoryTypes[i].propertyFlags & properties) == properties) {
      return i;
    }
  }
  throw std::runtime_error("no suitable Vulkan memory type.");
}

bool layer_supported(const char *name) {
  uint32_t count = 0;
  vkEnumerateInstanceLayerProperties(&count, nullptr);
  std::vector<VkLayerProperties> available(count);
  vkEnumerateInstanceLayerProperties(&count, available.data());
  for (const auto &layer : available) {
    if (std::strcmp(layer.layerName, name) == 0)
      return true;
  }
  return false;
}

struct QueueFamilyIndices {
  uint32_t graphics = UINT32_MAX;
  uint32_t present = UINT32_MAX;

  bool complete() const {
    return graphics != UINT32_MAX && present != UINT32_MAX;
  }
};

QueueFamilyIndices find_queue_families(VkPhysicalDevice device,
                                       VkSurfaceKHR surface) {
  QueueFamilyIndices idx{};

  uint32_t count = 0;
  vkGetPhysicalDeviceQueueFamilyProperties(device, &count, nullptr);

  std::vector<VkQueueFamilyProperties> families(count);
  vkGetPhysicalDeviceQueueFamilyProperties(device, &count, families.data());

  for (uint32_t i = 0; i < count; ++i) {
    if (families[i].queueFlags & VK_QUEUE_GRAPHICS_BIT) {
      idx.graphics = i;
    }
    VkBool32 present_support = VK_FALSE;
    vkGetPhysicalDeviceSurfaceSupportKHR(device, i, surface, &present_support);
    if (present_support) {
      idx.present = i;
    }
    if (idx.complete())
      break;
  }
  return idx;
}

bool device_supports_extensions(VkPhysicalDevice device,
                                const std::vector<const char *> &required) {
  uint32_t count = 0;
  vkEnumerateDeviceExtensionProperties(device, nullptr, &count, nullptr);
  std::vector<VkExtensionProperties> available(count);
  vkEnumerateDeviceExtensionProperties(device, nullptr, &count,
                                       available.data());
  for (const char *name : required) {
    bool found = false;
    for (const auto &ext : available) {
      if (std::strcmp(name, ext.extensionName) == 0) {
        found = true;
        break;
      }
    }
    if (!found)
      return false;
  }
  return true;
}

struct SwapchainSupport {
  VkSurfaceCapabilitiesKHR capabilities;
  std::vector<VkSurfaceFormatKHR> formats;
  std::vector<VkPresentModeKHR> present_modes;
};

SwapchainSupport query_swapchain_support(VkPhysicalDevice device,
                                         VkSurfaceKHR surface) {
  SwapchainSupport s;
  vkGetPhysicalDeviceSurfaceCapabilitiesKHR(device, surface, &s.capabilities);

  uint32_t fc = 0;
  vkGetPhysicalDeviceSurfaceFormatsKHR(device, surface, &fc, nullptr);
  s.formats.resize(fc);
  vkGetPhysicalDeviceSurfaceFormatsKHR(device, surface, &fc, s.formats.data());

  uint32_t pc = 0;
  vkGetPhysicalDeviceSurfacePresentModesKHR(device, surface, &pc, nullptr);
  s.present_modes.resize(pc);
  vkGetPhysicalDeviceSurfacePresentModesKHR(device, surface, &pc,
                                            s.present_modes.data());
  return s;
}

VkSurfaceFormatKHR
choose_surface_format(const std::vector<VkSurfaceFormatKHR> &formats) {
  // Prefer 8-bit BGRA in sRGB color space - the "do gamma correctly" combo.
  // If the GPU/driver doesn't offer it, fall back to whatever they listed
  // first (formats is garuntees non-empty).
  for (const auto &f : formats) {
    if (f.format == VK_FORMAT_B8G8R8A8_SRGB &&
        f.colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR) {
      return f;
    }
  }
  return formats[0];
}

VkPresentModeKHR
choose_present_mode(const std::vector<VkPresentModeKHR> &modes) {
  // MAILBOX = triple buggering, no tearing, low latency. Best when available.
  // FIFO = standard vsync, always available per the Vulkan spec - our fallback.
  for (auto m : modes) {
    if (m == VK_PRESENT_MODE_MAILBOX_KHR) {
      return m;
    }
  }
  return VK_PRESENT_MODE_FIFO_KHR;
}

VkExtent2D choose_extent(const VkSurfaceCapabilitiesKHR &caps,
                         SDL_Window *window) {
  // If the surface tells us its current extent (currentExtent.width !=
  // UINT32_MAX), we MUST use it. Otherwise (some compositors leave it unset) we
  // ask SDL for the drawable size and clamp into the surface's allowed range.
  if (caps.currentExtent.width != UINT32_MAX) {
    return caps.currentExtent;
  }
  int w = 0, h = 0;
  SDL_Vulkan_GetDrawableSize(window, &w, &h);
  VkExtent2D ext{static_cast<uint32_t>(w), static_cast<uint32_t>(h)};
  ext.width = std::clamp(ext.width, caps.minImageExtent.width,
                         caps.maxImageExtent.width);
  ext.height = std::clamp(ext.height, caps.minImageExtent.height,
                          caps.maxImageExtent.height);
  return ext;
}

std::vector<char> read_file(const std::string &path) {
  std::ifstream f(path, std::ios::ate | std::ios::binary);
  if (!f.is_open()) {
    throw std::runtime_error("failed to openfile: " + path);
  }
  size_t size = static_cast<size_t>(f.tellg());
  std::vector<char> buf(size);
  f.seekg(0);
  f.read(buf.data(), size);
  return buf;
}

VkShaderModule create_shader_module(VkDevice device,
                                    const std::vector<char> &code) {
  VkShaderModuleCreateInfo info{
      .sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO,
      .codeSize = code.size(),
      .pCode = reinterpret_cast<const uint32_t *>(code.data()),
  };
  VkShaderModule mod;
  if (vkCreateShaderModule(device, &info, nullptr, &mod) != VK_SUCCESS) {
    throw std::runtime_error("vkCreateShaderModule failed");
  }
  return mod;
}

VKAPI_ATTR VkBool32 VKAPI_CALL debug_callback(
    VkDebugUtilsMessageSeverityFlagBitsEXT severity,
    VkDebugUtilsMessageTypeFlagsEXT /*type*/,
    const VkDebugUtilsMessengerCallbackDataEXT *data, void * /*user*/) {
  // Only print warnings and errors; info/verbose is too chatty.
  if (severity >= VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT) {
    std::fprintf(stderr, "[vk] %s\n", data->pMessage);
  }
  return VK_FALSE; // returning VK_TRUE would abort the call that triggered
                   // this
}

} // namespace

void Renderer::init(SDL_Window *window) {
  window_ = window;
  create_instance();
  setup_debug_messenger();
  create_surface();
  pick_physical_device();
  create_logical_device();
  create_swapchain();
  create_render_finished_semaphores();
  create_image_views();
  create_depth_resources();
  create_render_pass();
  create_descriptor_set_layout();
  create_graphics_pipeline();
  create_framebuffers();
  create_command_pool();
  create_texture_image();
  create_texture_image_view();
  create_texture_sampler();
  create_vertex_buffer();
  create_command_buffers();
  create_index_buffer();
  create_uniform_buffers();
  create_descriptor_pool();
  create_descriptor_sets();
  create_sync_objects();

  std::fprintf(stderr, "Vulkan setup ok so far.\n");
}

void Renderer::shutdown() {
  if (device_ != VK_NULL_HANDLE) {
    vkDeviceWaitIdle(device_);
  }
  for (uint32_t i = 0; i < kMaxFramesInFlight; ++i) {
    if (i < image_available_semaphores_.size())
      vkDestroySemaphore(device_, image_available_semaphores_[i], nullptr);
    if (i < in_flight_fences_.size())
      vkDestroyFence(device_, in_flight_fences_[i], nullptr);
  }
  image_available_semaphores_.clear();
  in_flight_fences_.clear();
  if (command_pool_ != VK_NULL_HANDLE) {
    vkDestroyCommandPool(device_, command_pool_, nullptr);
    command_pool_ = VK_NULL_HANDLE;
    command_buffers_.clear();
  }
  if (pipeline_ != VK_NULL_HANDLE) {
    vkDestroyPipeline(device_, pipeline_, nullptr);
    pipeline_ = VK_NULL_HANDLE;
  }
  if (pipeline_layout_ != VK_NULL_HANDLE) {
    vkDestroyPipelineLayout(device_, pipeline_layout_, nullptr);
    pipeline_layout_ = VK_NULL_HANDLE;
  }
  if (descriptor_set_layout_ != VK_NULL_HANDLE) {
    vkDestroyDescriptorSetLayout(device_, descriptor_set_layout_, nullptr);
    descriptor_set_layout_ = VK_NULL_HANDLE;
  }
  if (render_pass_ != VK_NULL_HANDLE) {
    vkDestroyRenderPass(device_, render_pass_, nullptr);
    render_pass_ = VK_NULL_HANDLE;
  }
  if (descriptor_pool_ != VK_NULL_HANDLE) {
    vkDestroyDescriptorPool(device_, descriptor_pool_, nullptr);
    descriptor_pool_ = VK_NULL_HANDLE;
    descriptor_sets_.clear();
  }
  for (size_t i = 0; i < uniform_buffers_.size(); ++i) {
    vkDestroyBuffer(device_, uniform_buffers_[i], nullptr);
    vkFreeMemory(device_, uniform_buffers_memory_[i], nullptr);
  }
  uniform_buffers_.clear();
  uniform_buffers_memory_.clear();
  uniform_buffers_mapped_.clear();
  if (texture_sampler_ != VK_NULL_HANDLE) {
    vkDestroySampler(device_, texture_sampler_, nullptr);
    texture_sampler_ = VK_NULL_HANDLE;
  }
  if (texture_image_view_ != VK_NULL_HANDLE) {
    vkDestroyImageView(device_, texture_image_view_, nullptr);
    texture_image_view_ = VK_NULL_HANDLE;
  }
  if (texture_image_ != VK_NULL_HANDLE) {
    vkDestroyImage(device_, texture_image_, nullptr);
    texture_image_ = VK_NULL_HANDLE;
  }
  if (texture_image_memory_ != VK_NULL_HANDLE) {
    vkFreeMemory(device_, texture_image_memory_, nullptr);
    texture_image_memory_ = VK_NULL_HANDLE;
  }
  if (vertex_buffer_ != VK_NULL_HANDLE) {
    vkDestroyBuffer(device_, vertex_buffer_, nullptr);
    vertex_buffer_ = VK_NULL_HANDLE;
  }
  if (index_buffer_ != VK_NULL_HANDLE) {
    vkDestroyBuffer(device_, index_buffer_, nullptr);
    index_buffer_ = VK_NULL_HANDLE;
  }
  if (index_buffer_memory_ != VK_NULL_HANDLE) {
    vkFreeMemory(device_, index_buffer_memory_, nullptr);
    index_buffer_memory_ = VK_NULL_HANDLE;
  }
  if (vertex_buffer_memory_ != VK_NULL_HANDLE) {
    vkFreeMemory(device_, vertex_buffer_memory_, nullptr);
    vertex_buffer_memory_ = VK_NULL_HANDLE;
  }
  cleanup_swapchain();
  if (device_ != VK_NULL_HANDLE) {
    vkDestroyDevice(device_, nullptr);
    device_ = VK_NULL_HANDLE;
  }
  if (surface_ != VK_NULL_HANDLE) {
    vkDestroySurfaceKHR(instance_, surface_, nullptr);
    surface_ = VK_NULL_HANDLE;
  }
  if (debug_messenger_ != VK_NULL_HANDLE) {
    auto destroy = (PFN_vkDestroyDebugUtilsMessengerEXT)vkGetInstanceProcAddr(
        instance_, "vkDestroyDebugUtilsMessengerEXT");
    if (destroy)
      destroy(instance_, debug_messenger_, nullptr);
    debug_messenger_ = VK_NULL_HANDLE;
  }
  if (instance_ != VK_NULL_HANDLE) {
    vkDestroyInstance(instance_, nullptr);
    instance_ = VK_NULL_HANDLE;
  }
}

Renderer::~Renderer() { shutdown(); }

void Renderer::draw_frame() {
  vkWaitForFences(device_, 1, &in_flight_fences_[current_frame_], VK_TRUE,
                  UINT64_MAX);

  uint32_t image_index = 0;
  VkResult acq =
      vkAcquireNextImageKHR(device_, swapchain_, UINT64_MAX,
                            image_available_semaphores_[current_frame_],
                            VK_NULL_HANDLE, &image_index);
  if (acq == VK_ERROR_OUT_OF_DATE_KHR) {
    recreate_swapchain();
    return;
  }
  if (acq != VK_SUCCESS && acq != VK_SUBOPTIMAL_KHR) {
    throw std::runtime_error("vkAcquireNextImageKHR failed.");
  }
  vkResetFences(device_, 1, &in_flight_fences_[current_frame_]);
  vkResetCommandBuffer(command_buffers_[current_frame_], 0);
  update_uniform_buffer(current_frame_);
  record_command_buffer(command_buffers_[current_frame_], image_index);

  VkSemaphore wait_sems[] = {image_available_semaphores_[current_frame_]};
  VkPipelineStageFlags wait_stages[] = {
      VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT};
  VkSemaphore signal_sems[] = {render_finished_semaphores_[image_index]};

  VkSubmitInfo submit{
      .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO,
      .waitSemaphoreCount = 1,
      .pWaitSemaphores = wait_sems,
      .pWaitDstStageMask = wait_stages,
      .commandBufferCount = 1,
      .pCommandBuffers = &command_buffers_[current_frame_],
      .signalSemaphoreCount = 1,
      .pSignalSemaphores = signal_sems,
  };
  if (vkQueueSubmit(graphics_queue_, 1, &submit,
                    in_flight_fences_[current_frame_]) != VK_SUCCESS) {
    throw std::runtime_error("vkQueueSubmit failed.");
  }
  VkPresentInfoKHR present{
      .sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR,
      .waitSemaphoreCount = 1,
      .pWaitSemaphores = signal_sems,
      .swapchainCount = 1,
      .pSwapchains = &swapchain_,
      .pImageIndices = &image_index,
  };
  VkResult pres = vkQueuePresentKHR(present_queue_, &present);
  if (pres == VK_ERROR_OUT_OF_DATE_KHR || pres == VK_SUBOPTIMAL_KHR ||
      framebuffer_resized_) {
    framebuffer_resized_ = false;
    recreate_swapchain();
  } else if (pres != VK_SUCCESS) {
    throw std::runtime_error("vkQueuePresentKHR failed.");
  }
  current_frame_ = (current_frame_ + 1) % kMaxFramesInFlight;
}

void Renderer::create_instance() {
  if (enable_validation_ && !layer_supported(kValidationLayer)) {
    throw std::runtime_error("validation layer requested but not available");
  }
  // Ask SDL which instance extensions it needs to attach a surface to our
  // window.
  uint32_t sdl_ext_count = 0;
  if (!SDL_Vulkan_GetInstanceExtensions(window_, &sdl_ext_count, nullptr)) {
    throw std::runtime_error("SDL_Vulkan_GetInstanceExtensions failed");
  }
  std::vector<const char *> extensions(sdl_ext_count);
  SDL_Vulkan_GetInstanceExtensions(window_, &sdl_ext_count, extensions.data());

  // For validation layer messages we also need VK_EXT_debug_utils
  if (enable_validation_) {
    extensions.push_back(VK_EXT_DEBUG_UTILS_EXTENSION_NAME);
  }
  VkApplicationInfo app{
      .sType = VK_STRUCTURE_TYPE_APPLICATION_INFO,
      .pApplicationName = "Vulkan Template",
      .applicationVersion = VK_MAKE_VERSION(0, 1, 0),
      .pEngineName = "vkt",
      .engineVersion = VK_MAKE_VERSION(0, 1, 0),
      .apiVersion = VK_API_VERSION_1_3,
  };

  VkInstanceCreateInfo info{
      .sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO,
      .pApplicationInfo = &app,
      .enabledExtensionCount = static_cast<uint32_t>(extensions.size()),
      .ppEnabledExtensionNames = extensions.data(),
  };

  if (enable_validation_) {
    info.enabledLayerCount = 1;
    info.ppEnabledLayerNames = &kValidationLayer;
  }

  if (vkCreateInstance(&info, nullptr, &instance_) != VK_SUCCESS) {
    throw std::runtime_error("vkCreateInstance failed");
  }
}

void Renderer::create_surface() {
  // SDL hands us a VkSurfaceKHR for our window. Internally it picks the right
  // platform extension (xlib/xcb/wayland) based on how SDL is built/ run
  if (!SDL_Vulkan_CreateSurface(window_, instance_, &surface_)) {
    throw std::runtime_error("SDL_Vulkan_CreateSurface failed");
  }
}

void Renderer::pick_physical_device() {
  uint32_t count = 0;
  vkEnumeratePhysicalDevices(instance_, &count, nullptr);
  if (count == 0) {
    throw std::runtime_error("no Vulkan-capable GPU found.");
  }
  std::vector<VkPhysicalDevice> devices(count);
  vkEnumeratePhysicalDevices(instance_, &count, devices.data());

  // Walk candidates and pick the first one that satisfies our requirements.
  // Tutorial grade selection. A real engine would score them (prefer discrete
  // prefer more VRAM, etc.) - we'll skip for now.
  for (VkPhysicalDevice candidate : devices) {
    QueueFamilyIndices idx = find_queue_families(candidate, surface_);
    bool has_extensions =
        device_supports_extensions(candidate, required_device_extensions_);
    if (idx.complete() && has_extensions) {
      physical_device_ = candidate;
      graphics_family_ = idx.graphics;
      present_family_ = idx.present;
      break;
    }
  }
  if (physical_device_ == VK_NULL_HANDLE) {
    throw std::runtime_error("no suitable GPU found.");
  }

  // Print what we picked for sanity.
  VkPhysicalDeviceProperties props;
  vkGetPhysicalDeviceProperties(physical_device_, &props);
  std::fprintf(stderr, "GPU: %s\n", props.deviceName);
  std::fprintf(stderr, "Graphics queue family: %u, Present queue family: %u\n",
               graphics_family_, present_family_);
}

void Renderer::create_logical_device() {
  // graphics_family_ and present_family_ may be the same index. We must
  // pass each unique family to vkCreateDevice exactly once.
  std::set<uint32_t> unique_families = {graphics_family_, present_family_};

  std::vector<VkDeviceQueueCreateInfo> queue_infos;
  queue_infos.reserve(unique_families.size());

  // Set priority 0..1 per queue, even if you only have one.
  // Driver uses it to schedule work across queues that share hardware.
  // We pass &priority, so the storage must outlive vkCreateDevice - a
  // local on this stack frame is fine because vkCreateDevice consumes it
  // synchronously.
  float priority = 1.0f;

  for (uint32_t family : unique_families) {
    queue_infos.push_back(VkDeviceQueueCreateInfo{
        .sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO,
        .queueFamilyIndex = family,
        .queueCount = 1,
        .pQueuePriorities = &priority,
    });
  }
  VkPhysicalDeviceFeatures features{};
  VkDeviceCreateInfo info{
      .sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO,
      .queueCreateInfoCount = static_cast<uint32_t>(queue_infos.size()),
      .pQueueCreateInfos = queue_infos.data(),
      .enabledExtensionCount =
          static_cast<uint32_t>(required_device_extensions_.size()),
      .ppEnabledExtensionNames = required_device_extensions_.data(),
      .pEnabledFeatures = &features,
  };
  if (vkCreateDevice(physical_device_, &info, nullptr, &device_) !=
      VK_SUCCESS) {
    throw std::runtime_error("vkCreateDevice failed");
  }
  vkGetDeviceQueue(device_, graphics_family_, 0, &graphics_queue_);
  vkGetDeviceQueue(device_, present_family_, 0, &present_queue_);
}

void Renderer::create_swapchain() {
  SwapchainSupport support =
      query_swapchain_support(physical_device_, surface_);

  VkSurfaceFormatKHR sf = choose_surface_format(support.formats);
  VkPresentModeKHR pm = choose_present_mode(support.present_modes);
  VkExtent2D ext = choose_extent(support.capabilities, window_);

  // Image count: min + 1 so we never block waiting for the driver to finish
  // with the previous frame. maxImageCount == 0 means "no upper bound".
  uint32_t image_count = support.capabilities.minImageCount + 1;
  if (support.capabilities.maxImageCount > 0 &&
      image_count > support.capabilities.maxImageCount) {
    image_count = support.capabilities.maxImageCount;
  }

  VkSwapchainCreateInfoKHR info{
      .sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR,
      .surface = surface_,
      .minImageCount = image_count,
      .imageFormat = sf.format,
      .imageColorSpace = sf.colorSpace,
      .imageExtent = ext,
      .imageArrayLayers = 1,
      .imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT,
      .preTransform = support.capabilities.currentTransform,
      .compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR,
      .presentMode = pm,
      .clipped = VK_TRUE,
      .oldSwapchain = VK_NULL_HANDLE,
  };

  uint32_t qf[] = {graphics_family_, present_family_};
  if (graphics_family_ != present_family_) {
    info.imageSharingMode = VK_SHARING_MODE_CONCURRENT;
    info.queueFamilyIndexCount = 2;
    info.pQueueFamilyIndices = qf;
  } else {
    info.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE;
  }
  if (vkCreateSwapchainKHR(device_, &info, nullptr, &swapchain_) !=
      VK_SUCCESS) {
    throw std::runtime_error("vkCreateSwapchainKHR failed.");
  }
  uint32_t actual = 0;
  vkGetSwapchainImagesKHR(device_, swapchain_, &actual, nullptr);
  swapchain_images_.resize(actual);
  vkGetSwapchainImagesKHR(device_, swapchain_, &actual,
                          swapchain_images_.data());

  swapchain_format_ = sf.format;
  swapchain_extent_ = ext;

  std::fprintf(stderr,
               "Swapchain: %ux%u, %u images, format=%d, present_mode=%d\n",
               ext.width, ext.height, actual, static_cast<int>(sf.format),
               static_cast<int>(pm));
}

void Renderer::create_image_views() {
  swapchain_image_views_.resize(swapchain_images_.size());
  for (size_t i = 0; i < swapchain_images_.size(); ++i) {
    VkImageViewCreateInfo info{
        .sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
        .image = swapchain_images_[i],
        .viewType = VK_IMAGE_VIEW_TYPE_2D,
        .format = swapchain_format_,
        .components =
            {
                .r = VK_COMPONENT_SWIZZLE_IDENTITY,
                .g = VK_COMPONENT_SWIZZLE_IDENTITY,
                .b = VK_COMPONENT_SWIZZLE_IDENTITY,
                .a = VK_COMPONENT_SWIZZLE_IDENTITY,
            },
        .subresourceRange =
            {
                .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
                .baseMipLevel = 0,
                .levelCount = 1,
                .baseArrayLayer = 0,
                .layerCount = 1,
            },
    };
    if (vkCreateImageView(device_, &info, nullptr,
                          &swapchain_image_views_[i]) != VK_SUCCESS) {
      throw std::runtime_error("vkCreateImageView failed.");
    }
  }
}

void Renderer::create_depth_resources() {
  const VkFormat depth_format = VK_FORMAT_D32_SFLOAT;
  VkImageCreateInfo image_info{
      .sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,
      .imageType = VK_IMAGE_TYPE_2D,
      .format = depth_format,
      .extent = {swapchain_extent_.width, swapchain_extent_.height, 1},
      .mipLevels = 1,
      .arrayLayers = 1,
      .samples = VK_SAMPLE_COUNT_1_BIT,
      .tiling = VK_IMAGE_TILING_OPTIMAL,
      .usage = VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT,
      .sharingMode = VK_SHARING_MODE_EXCLUSIVE,
      .initialLayout = VK_IMAGE_LAYOUT_UNDEFINED,
  };
  if (vkCreateImage(device_, &image_info, nullptr, &depth_image_) !=
      VK_SUCCESS) {
    throw std::runtime_error("vkCreateImage (depth) failed.");
  }
  VkMemoryRequirements reqs;
  vkGetImageMemoryRequirements(device_, depth_image_, &reqs);
  VkMemoryAllocateInfo alloc_info{
      .sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,
      .allocationSize = reqs.size,
      .memoryTypeIndex = find_memory_type(physical_device_, reqs.memoryTypeBits,
                                          VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT),
  };
  if (vkAllocateMemory(device_, &alloc_info, nullptr, &depth_image_memory_) !=
      VK_SUCCESS) {
    throw std::runtime_error("vkAllocateMemory failed.");
  }
  vkBindImageMemory(device_, depth_image_, depth_image_memory_, 0);
  VkImageViewCreateInfo view_info{
      .sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
      .image = depth_image_,
      .viewType = VK_IMAGE_VIEW_TYPE_2D,
      .format = depth_format,
      .subresourceRange =
          {
              .aspectMask = VK_IMAGE_ASPECT_DEPTH_BIT,
              .baseMipLevel = 0,
              .levelCount = 1,
              .baseArrayLayer = 0,
              .layerCount = 1,
          },
  };
  if (vkCreateImageView(device_, &view_info, nullptr, &depth_image_view_) !=
      VK_SUCCESS) {
    throw std::runtime_error("vkCreateImageView (depth) failed.");
  }
}

void Renderer::create_render_pass() {
  VkAttachmentDescription color_attachment{
      .format = swapchain_format_,
      .samples = VK_SAMPLE_COUNT_1_BIT,
      .loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR,
      .storeOp = VK_ATTACHMENT_STORE_OP_STORE,
      .stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE,
      .stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE,
      .initialLayout = VK_IMAGE_LAYOUT_UNDEFINED,
      .finalLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR,
  };
  VkAttachmentDescription depth_attachment{
      .format = VK_FORMAT_D32_SFLOAT,
      .samples = VK_SAMPLE_COUNT_1_BIT,
      .loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR,
      .storeOp = VK_ATTACHMENT_STORE_OP_DONT_CARE,
      .stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE,
      .stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE,
      .initialLayout = VK_IMAGE_LAYOUT_UNDEFINED,
      .finalLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL,
  };
  VkAttachmentReference color_ref{
      .attachment = 0,
      .layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
  };
  VkAttachmentReference depth_ref{
      .attachment = 1,
      .layout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL,
  };
  VkSubpassDescription subpass{
      .pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS,
      .colorAttachmentCount = 1,
      .pColorAttachments = &color_ref,
      .pDepthStencilAttachment = &depth_ref,
  };
  VkSubpassDependency dep{
      .srcSubpass = VK_SUBPASS_EXTERNAL,
      .dstSubpass = 0,
      .srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT |
                      VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT,
      .dstStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT |
                      VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT,
      .srcAccessMask = 0,
      .dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT |
                       VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT,
  };
  VkAttachmentDescription attachments[] = {color_attachment, depth_attachment};
  VkRenderPassCreateInfo info{
      .sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO,
      .attachmentCount = 2,
      .pAttachments = attachments,
      .subpassCount = 1,
      .pSubpasses = &subpass,
      .dependencyCount = 1,
      .pDependencies = &dep,
  };
  if (vkCreateRenderPass(device_, &info, nullptr, &render_pass_) !=
      VK_SUCCESS) {
    throw std::runtime_error("vkCreateRenderPass failed");
  }
}

void Renderer::create_descriptor_set_layout() {
  VkDescriptorSetLayoutBinding ubo_binding{
      .binding = 0,
      .descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,
      .descriptorCount = 1,
      .stageFlags = VK_SHADER_STAGE_VERTEX_BIT,
      .pImmutableSamplers = nullptr,
  };
  VkDescriptorSetLayoutBinding sampler_binding{
      .binding = 1,
      .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
      .descriptorCount = 1,
      .stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT,
      .pImmutableSamplers = nullptr,
  };
  VkDescriptorSetLayoutBinding bindings[] = {ubo_binding, sampler_binding};
  VkDescriptorSetLayoutCreateInfo info{
      .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
      .bindingCount = 2,
      .pBindings = bindings,
  };
  if (vkCreateDescriptorSetLayout(device_, &info, nullptr,
                                  &descriptor_set_layout_) != VK_SUCCESS) {
    throw std::runtime_error("vkCreateDescriptorSetLayout failed.");
  }
}

void Renderer::create_graphics_pipeline() {
  std::vector<char> vert_code = read_file("build/shaders/triangle.vert.spv");
  std::vector<char> frag_code = read_file("build/shaders/triangle.frag.spv");
  VkShaderModule vert_mod = create_shader_module(device_, vert_code);
  VkShaderModule frag_mod = create_shader_module(device_, frag_code);
  VkPipelineShaderStageCreateInfo stages[2] = {
      {
          .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
          .stage = VK_SHADER_STAGE_VERTEX_BIT,
          .module = vert_mod,
          .pName = "main",
      },
      {
          .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
          .stage = VK_SHADER_STAGE_FRAGMENT_BIT,
          .module = frag_mod,
          .pName = "main",
      }};
  auto vertex_binding = Vertex::binding_description();
  auto vertex_attributes = Vertex::attribute_descriptions();
  VkPipelineVertexInputStateCreateInfo vertex_input{
      .sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO,
      .vertexBindingDescriptionCount = 1,
      .pVertexBindingDescriptions = &vertex_binding,
      .vertexAttributeDescriptionCount =
          static_cast<uint32_t>(vertex_attributes.size()),
      .pVertexAttributeDescriptions = vertex_attributes.data(),
  };
  // Triangle list
  VkPipelineInputAssemblyStateCreateInfo input_asm{
      .sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO,
      .topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST,
      .primitiveRestartEnable = VK_FALSE,
  };
  // Viewport + scissor count
  VkPipelineViewportStateCreateInfo viewport_state{
      .sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO,
      .viewportCount = 1,
      .scissorCount = 1,
  };
  VkPipelineRasterizationStateCreateInfo rasterizer{
      .sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO,
      .depthClampEnable = VK_FALSE,
      .rasterizerDiscardEnable = VK_FALSE,
      .polygonMode = VK_POLYGON_MODE_FILL,
      .cullMode = VK_CULL_MODE_BACK_BIT,
      .frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE,
      .depthBiasEnable = VK_FALSE,
      .lineWidth = 1.0f,
  };
  VkPipelineMultisampleStateCreateInfo multisample{
      .sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO,
      .rasterizationSamples = VK_SAMPLE_COUNT_1_BIT,
      .sampleShadingEnable = VK_FALSE,
  };
  VkPipelineColorBlendAttachmentState blend_attach{
      .blendEnable = VK_FALSE,
      .colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT |
                        VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT,
  };
  VkPipelineColorBlendStateCreateInfo blend{
      .sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO,
      .logicOpEnable = VK_FALSE,
      .attachmentCount = 1,
      .pAttachments = &blend_attach,
  };
  VkDynamicState dyn_states[] = {
      VK_DYNAMIC_STATE_VIEWPORT,
      VK_DYNAMIC_STATE_SCISSOR,
  };
  VkPipelineDynamicStateCreateInfo dynamic{
      .sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO,
      .dynamicStateCount = 2,
      .pDynamicStates = dyn_states,
  };
  VkPipelineLayoutCreateInfo layout_info{
      .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
      .setLayoutCount = 1,
      .pSetLayouts = &descriptor_set_layout_,
  };
  if (vkCreatePipelineLayout(device_, &layout_info, nullptr,
                             &pipeline_layout_) != VK_SUCCESS) {
    throw std::runtime_error("vkCreatePipelineLayout failed.");
  }
  VkPipelineDepthStencilStateCreateInfo depth_state{
      .sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO,
      .depthTestEnable = VK_TRUE,
      .depthWriteEnable = VK_TRUE,
      .depthCompareOp = VK_COMPARE_OP_LESS,
      .depthBoundsTestEnable = VK_FALSE,
      .stencilTestEnable = VK_FALSE,
  };
  VkGraphicsPipelineCreateInfo info{
      .sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO,
      .stageCount = 2,
      .pStages = stages,
      .pVertexInputState = &vertex_input,
      .pInputAssemblyState = &input_asm,
      .pViewportState = &viewport_state,
      .pRasterizationState = &rasterizer,
      .pMultisampleState = &multisample,
      .pDepthStencilState = &depth_state,
      .pColorBlendState = &blend,
      .pDynamicState = &dynamic,
      .layout = pipeline_layout_,
      .renderPass = render_pass_,
      .subpass = 0,
  };
  if (vkCreateGraphicsPipelines(device_, VK_NULL_HANDLE, 1, &info, nullptr,
                                &pipeline_) != VK_SUCCESS) {
    throw std::runtime_error("vkCreateGraphicsPipelines failed.");
  }
  vkDestroyShaderModule(device_, vert_mod, nullptr);
  vkDestroyShaderModule(device_, frag_mod, nullptr);
}

void Renderer::notify_resize() { framebuffer_resized_ = true; }

void Renderer::cleanup_swapchain() {
  for (VkSemaphore sem : render_finished_semaphores_) {
    vkDestroySemaphore(device_, sem, nullptr);
  }
  render_finished_semaphores_.clear();
  for (VkFramebuffer fb : swapchain_framebuffers_) {
    vkDestroyFramebuffer(device_, fb, nullptr);
  }
  swapchain_framebuffers_.clear();
  if (depth_image_view_ != VK_NULL_HANDLE) {
    vkDestroyImageView(device_, depth_image_view_, nullptr);
    depth_image_view_ = VK_NULL_HANDLE;
  }
  if (depth_image_ != VK_NULL_HANDLE) {
    vkDestroyImage(device_, depth_image_, nullptr);
    depth_image_ = VK_NULL_HANDLE;
  }
  if (depth_image_memory_ != VK_NULL_HANDLE) {
    vkFreeMemory(device_, depth_image_memory_, nullptr);
    depth_image_memory_ = VK_NULL_HANDLE;
  }
  for (VkImageView view : swapchain_image_views_) {
    vkDestroyImageView(device_, view, nullptr);
  }
  swapchain_image_views_.clear();
  if (swapchain_ != VK_NULL_HANDLE) {
    vkDestroySwapchainKHR(device_, swapchain_, nullptr);
    swapchain_ = VK_NULL_HANDLE;
    swapchain_images_.clear();
  }
}

void Renderer::recreate_swapchain() {
  int w = 0, h = 0;
  SDL_Vulkan_GetDrawableSize(window_, &w, &h);
  while (w == 0 || h == 0) {
    SDL_Event ev;
    SDL_WaitEvent(&ev);
    SDL_Vulkan_GetDrawableSize(window_, &w, &h);
  }
  vkDeviceWaitIdle(device_);
  cleanup_swapchain();
  create_swapchain();
  create_render_finished_semaphores();
  create_image_views();
  create_depth_resources();
  create_framebuffers();
}

void Renderer::create_framebuffers() {
  swapchain_framebuffers_.resize(swapchain_image_views_.size());
  for (size_t i = 0; i < swapchain_image_views_.size(); ++i) {
    VkImageView attachments[] = {swapchain_image_views_[i], depth_image_view_};
    VkFramebufferCreateInfo info{
        .sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO,
        .renderPass = render_pass_,
        .attachmentCount = 2,
        .pAttachments = attachments,
        .width = swapchain_extent_.width,
        .height = swapchain_extent_.height,
        .layers = 1,
    };
    if (vkCreateFramebuffer(device_, &info, nullptr,
                            &swapchain_framebuffers_[i]) != VK_SUCCESS) {
      throw std::runtime_error("vkCreateFramebuffer failed.");
    }
  }
}

void Renderer::create_command_pool() {
  VkCommandPoolCreateInfo info{
      .sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO,
      .flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT,
      .queueFamilyIndex = graphics_family_,
  };
  if (vkCreateCommandPool(device_, &info, nullptr, &command_pool_) !=
      VK_SUCCESS) {
    throw std::runtime_error("VkCreateCommandPool failed.");
  }
}

void Renderer::create_buffer(VkDeviceSize size, VkBufferUsageFlags usage,
                             VkMemoryPropertyFlags properties, VkBuffer &buffer,
                             VkDeviceMemory &memory) {
  VkBufferCreateInfo buf_info{
      .sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,
      .size = size,
      .usage = usage,
      .sharingMode = VK_SHARING_MODE_EXCLUSIVE,
  };
  if (vkCreateBuffer(device_, &buf_info, nullptr, &buffer) != VK_SUCCESS) {
    throw std::runtime_error("vkCreateBuffer failed");
  }
  VkMemoryRequirements reqs;
  vkGetBufferMemoryRequirements(device_, buffer, &reqs);

  VkMemoryAllocateInfo alloc_info{
      .sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,
      .allocationSize = reqs.size,
      .memoryTypeIndex =
          find_memory_type(physical_device_, reqs.memoryTypeBits, properties),
  };
  if (vkAllocateMemory(device_, &alloc_info, nullptr, &memory) != VK_SUCCESS) {
    throw std::runtime_error("vkAllocateMemory failed");
  }
  vkBindBufferMemory(device_, buffer, memory, 0);
}

void Renderer::copy_buffer(VkBuffer src, VkBuffer dst, VkDeviceSize size) {
  VkCommandBufferAllocateInfo alloc_info{
      .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,
      .commandPool = command_pool_,
      .level = VK_COMMAND_BUFFER_LEVEL_PRIMARY,
      .commandBufferCount = 1,
  };
  VkCommandBuffer cmd = VK_NULL_HANDLE;
  if (vkAllocateCommandBuffers(device_, &alloc_info, &cmd) != VK_SUCCESS) {
    throw std::runtime_error("vkAllocateCommandBuffers (copy_buffer) failed.");
  }
  VkCommandBufferBeginInfo begin{
      .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,
      .flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT,
  };
  if (vkBeginCommandBuffer(cmd, &begin) != VK_SUCCESS) {
    throw std::runtime_error("vkBeginCommandBuffer (copy_buffer) failed.");
  }
  VkBufferCopy region{
      .srcOffset = 0,
      .dstOffset = 0,
      .size = size,
  };
  vkCmdCopyBuffer(cmd, src, dst, 1, &region);
  if (vkEndCommandBuffer(cmd) != VK_SUCCESS) {
    throw std::runtime_error("vkCmdEndCommandBuffer (copy_buffer) failed.");
  }
  VkSubmitInfo submit{
      .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO,
      .commandBufferCount = 1,
      .pCommandBuffers = &cmd,
  };
  if (vkQueueSubmit(graphics_queue_, 1, &submit, VK_NULL_HANDLE) !=
      VK_SUCCESS) {
    throw std::runtime_error("vkQueueSubmit (copy_buffer) failed.");
  }
  vkQueueWaitIdle(graphics_queue_);
  vkFreeCommandBuffers(device_, command_pool_, 1, &cmd);
}
void Renderer::create_vertex_buffer() {
  VkDeviceSize size = sizeof(kCubeVertices[0]) * kCubeVertices.size();
  VkBuffer staging_buffer = VK_NULL_HANDLE;
  VkDeviceMemory staging_memory = VK_NULL_HANDLE;
  create_buffer(size, VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
                VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT |
                    VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
                staging_buffer, staging_memory);
  void *data = nullptr;
  vkMapMemory(device_, staging_memory, 0, size, 0, &data);
  std::memcpy(data, kCubeVertices.data(), static_cast<size_t>(size));
  vkUnmapMemory(device_, staging_memory);
  create_buffer(size,
                VK_BUFFER_USAGE_TRANSFER_DST_BIT |
                    VK_BUFFER_USAGE_VERTEX_BUFFER_BIT,
                VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, vertex_buffer_,
                vertex_buffer_memory_);
  copy_buffer(staging_buffer, vertex_buffer_, size);
  vkDestroyBuffer(device_, staging_buffer, nullptr);
  vkFreeMemory(device_, staging_memory, nullptr);
}

void Renderer::create_index_buffer() {
  VkDeviceSize size = sizeof(kCubeIndices[0]) * kCubeIndices.size();
  VkBuffer staging_buffer = VK_NULL_HANDLE;
  VkDeviceMemory staging_memory = VK_NULL_HANDLE;
  create_buffer(size, VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
                VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT |
                    VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
                staging_buffer, staging_memory);
  void *data = nullptr;
  vkMapMemory(device_, staging_memory, 0, size, 0, &data);
  std::memcpy(data, kCubeIndices.data(), static_cast<size_t>(size));
  vkUnmapMemory(device_, staging_memory);
  create_buffer(
      size, VK_BUFFER_USAGE_TRANSFER_DST_BIT | VK_BUFFER_USAGE_INDEX_BUFFER_BIT,
      VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, index_buffer_, index_buffer_memory_);
  copy_buffer(staging_buffer, index_buffer_, size);
  vkDestroyBuffer(device_, staging_buffer, nullptr);
  vkFreeMemory(device_, staging_memory, nullptr);
};

void Renderer::create_uniform_buffers() {
  VkDeviceSize size = sizeof(UniformBufferObject);
  uniform_buffers_.resize(kMaxFramesInFlight);
  uniform_buffers_memory_.resize(kMaxFramesInFlight);
  uniform_buffers_mapped_.resize(kMaxFramesInFlight);
  for (size_t i = 0; i < kMaxFramesInFlight; ++i) {
    create_buffer(size, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT,
                  VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT |
                      VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
                  uniform_buffers_[i], uniform_buffers_memory_[i]);
    vkMapMemory(device_, uniform_buffers_memory_[i], 0, size, 0,
                &uniform_buffers_mapped_[i]);
    UniformBufferObject ubo{
        .model = glm::mat4(1.0f),
        .view = glm::mat4(1.0f),
        .proj = glm::mat4(1.0f),
    };
    std::memcpy(uniform_buffers_mapped_[i], &ubo, sizeof(ubo));
  }
}

void Renderer::create_descriptor_pool() {
  VkDescriptorPoolSize pool_sizes[]{
      {.type = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,
       .descriptorCount = kMaxFramesInFlight},
      {.type = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
       .descriptorCount = kMaxFramesInFlight},
  };
  VkDescriptorPoolCreateInfo info{
      .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO,
      .maxSets = kMaxFramesInFlight,
      .poolSizeCount = 2,
      .pPoolSizes = pool_sizes,
  };
  if (vkCreateDescriptorPool(device_, &info, nullptr, &descriptor_pool_) !=
      VK_SUCCESS) {
    throw std::runtime_error("vkCreateDescriptorPool failed.");
  }
}

void Renderer::create_descriptor_sets() {
  std::vector<VkDescriptorSetLayout> layouts(kMaxFramesInFlight,
                                             descriptor_set_layout_);
  VkDescriptorSetAllocateInfo alloc_info{
      .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,
      .descriptorPool = descriptor_pool_,
      .descriptorSetCount = kMaxFramesInFlight,
      .pSetLayouts = layouts.data(),
  };
  descriptor_sets_.resize(kMaxFramesInFlight);
  if (vkAllocateDescriptorSets(device_, &alloc_info, descriptor_sets_.data()) !=
      VK_SUCCESS) {
    throw std::runtime_error("vkAllocateDescriptorSets failed.");
  }
  for (size_t i = 0; i < kMaxFramesInFlight; ++i) {
    VkDescriptorBufferInfo buf_info{
        .buffer = uniform_buffers_[i],
        .offset = 0,
        .range = sizeof(UniformBufferObject),
    };
    VkDescriptorImageInfo img_info{
        .sampler = texture_sampler_,
        .imageView = texture_image_view_,
        .imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
    };
    VkWriteDescriptorSet writes[]{
        {.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
         .dstSet = descriptor_sets_[i],
         .dstBinding = 0,
         .dstArrayElement = 0,
         .descriptorCount = 1,
         .descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,
         .pBufferInfo = &buf_info},
        {
            .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
            .dstSet = descriptor_sets_[i],
            .dstBinding = 1,
            .dstArrayElement = 0,
            .descriptorCount = 1,
            .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
            .pImageInfo = &img_info,
        },
    };
    vkUpdateDescriptorSets(device_, 2, writes, 0, nullptr);
  }
}

void Renderer::update_uniform_buffer(uint32_t current_frame) {
  static auto start_time = std::chrono::high_resolution_clock::now();
  auto now = std::chrono::high_resolution_clock::now();
  float time = std::chrono::duration<float>(now - start_time).count();

  float aspect = static_cast<float>(swapchain_extent_.width) /
                 static_cast<float>(swapchain_extent_.height);
  UniformBufferObject ubo{
      .model = glm::rotate(
          glm::mat4(1.0f),
          time * glm::radians(tunables::kCubeSpinDegreesPerSecond),
          glm::vec3(0.0f, 0.0f, 1.0f)),
      .view = camera_.view(),
      .proj = glm::perspective(glm::radians(tunables::kFovDegrees), aspect,
                               tunables::kNearPlane, tunables::kFarPlane),
  };
  ubo.proj[1][1] *= -1;
  std::memcpy(uniform_buffers_mapped_[current_frame], &ubo, sizeof(ubo));
}

void Renderer::create_command_buffers() {
  command_buffers_.resize(kMaxFramesInFlight);
  VkCommandBufferAllocateInfo info{
      .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,
      .commandPool = command_pool_,
      .level = VK_COMMAND_BUFFER_LEVEL_PRIMARY,
      .commandBufferCount = static_cast<uint32_t>(command_buffers_.size()),
  };
  if (vkAllocateCommandBuffers(device_, &info, command_buffers_.data()) !=
      VK_SUCCESS) {
    throw std::runtime_error("vkAllocateCommandBuffers failed.");
  }
}

void Renderer::record_command_buffer(VkCommandBuffer cmd,
                                     uint32_t image_index) {
  VkCommandBufferBeginInfo begin{
      .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,
  };
  if (vkBeginCommandBuffer(cmd, &begin) != VK_SUCCESS) {
    throw std::runtime_error("vkBeginCommandBuffer failed.");
  }
  VkClearValue clears[2]{};
  clears[0].color = {{0.02f, 0.02f, 0.05f, 1.0f}};
  clears[1].depthStencil = {.depth = 1.0f, .stencil = 0};
  VkRenderPassBeginInfo rp_begin{
      .sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO,
      .renderPass = render_pass_,
      .framebuffer = swapchain_framebuffers_[image_index],
      .renderArea = {.offset = {0, 0}, .extent = swapchain_extent_},
      .clearValueCount = 2,
      .pClearValues = clears,
  };
  vkCmdBeginRenderPass(cmd, &rp_begin, VK_SUBPASS_CONTENTS_INLINE);
  vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline_);
  VkViewport viewport{
      .x = 0.0f,
      .y = 0.0f,
      .width = static_cast<float>(swapchain_extent_.width),
      .height = static_cast<float>(swapchain_extent_.height),
      .minDepth = 0.0f,
      .maxDepth = 1.0f,
  };
  vkCmdSetViewport(cmd, 0, 1, &viewport);

  VkRect2D scissor{.offset = {0, 0}, .extent = swapchain_extent_};
  vkCmdSetScissor(cmd, 0, 1, &scissor);
  VkBuffer vertex_buffers[] = {vertex_buffer_};
  VkDeviceSize offsets[] = {0};
  vkCmdBindVertexBuffers(cmd, 0, 1, vertex_buffers, offsets);
  vkCmdBindIndexBuffer(cmd, index_buffer_, 0, VK_INDEX_TYPE_UINT16);
  vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS,
                          pipeline_layout_, 0, 1,
                          &descriptor_sets_[current_frame_], 0, nullptr);
  vkCmdDrawIndexed(cmd, static_cast<uint32_t>(kCubeIndices.size()), 1, 0, 0, 0);
  vkCmdEndRenderPass(cmd);
  if (vkEndCommandBuffer(cmd) != VK_SUCCESS) {
    throw std::runtime_error("vkEndCommandBuffer failed.");
  }
}

void Renderer::create_render_finished_semaphores() {
  render_finished_semaphores_.resize(swapchain_images_.size());
  VkSemaphoreCreateInfo sem_info{
      .sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO,
  };
  for (size_t i = 0; i < render_finished_semaphores_.size(); ++i) {
    if (vkCreateSemaphore(device_, &sem_info, nullptr,
                          &render_finished_semaphores_[i]) != VK_SUCCESS) {
      throw std::runtime_error("vkCreateSemaphore (render_finished) failed.");
    }
  }
}

void Renderer::create_sync_objects() {
  image_available_semaphores_.resize(kMaxFramesInFlight);
  in_flight_fences_.resize(kMaxFramesInFlight);
  VkSemaphoreCreateInfo sem_info{
      .sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO,
  };
  VkFenceCreateInfo fence_info{
      .sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO,
      .flags = VK_FENCE_CREATE_SIGNALED_BIT,
  };
  for (uint32_t i = 0; i < kMaxFramesInFlight; ++i) {
    if (vkCreateSemaphore(device_, &sem_info, nullptr,
                          &image_available_semaphores_[i]) != VK_SUCCESS ||
        vkCreateFence(device_, &fence_info, nullptr, &in_flight_fences_[i]) !=
            VK_SUCCESS) {
      throw std::runtime_error("failed to create sync objects");
    }
  }
}

void Renderer::transition_image_layout(VkImage image, VkFormat /*format*/,
                                       VkImageLayout old_layout,
                                       VkImageLayout new_layout) {
  VkCommandBufferAllocateInfo alloc_info{
      .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,
      .commandPool = command_pool_,
      .level = VK_COMMAND_BUFFER_LEVEL_PRIMARY,
      .commandBufferCount = 1,
  };
  VkCommandBuffer cmd;
  vkAllocateCommandBuffers(device_, &alloc_info, &cmd);
  VkCommandBufferBeginInfo begin{
      .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,
      .flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT,
  };
  vkBeginCommandBuffer(cmd, &begin);
  VkImageMemoryBarrier barrier{
      .sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER,
      .oldLayout = old_layout,
      .newLayout = new_layout,
      .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
      .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
      .image = image,
      .subresourceRange =
          {
              .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
              .baseMipLevel = 0,
              .levelCount = 1,
              .baseArrayLayer = 0,
              .layerCount = 1,
          },
  };
  VkPipelineStageFlags src_stage, dst_stage;
  if (old_layout == VK_IMAGE_LAYOUT_UNDEFINED &&
      new_layout == VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL) {
    barrier.srcAccessMask = 0;
    barrier.dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
    src_stage = VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT;
    dst_stage = VK_PIPELINE_STAGE_TRANSFER_BIT;
  } else if (old_layout == VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL &&
             new_layout == VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL) {
    barrier.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
    barrier.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
    src_stage = VK_PIPELINE_STAGE_TRANSFER_BIT;
    dst_stage = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT;
  } else {
    throw std::runtime_error("unsupported layout transition");
  }
  vkCmdPipelineBarrier(cmd, src_stage, dst_stage, 0, 0, nullptr, 0, nullptr, 1,
                       &barrier);
  vkEndCommandBuffer(cmd);
  VkSubmitInfo submit{
      .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO,
      .commandBufferCount = 1,
      .pCommandBuffers = &cmd,
  };
  vkQueueSubmit(graphics_queue_, 1, &submit, VK_NULL_HANDLE);
  vkQueueWaitIdle(graphics_queue_);
  vkFreeCommandBuffers(device_, command_pool_, 1, &cmd);
}

void Renderer::copy_buffer_to_image(VkBuffer buffer, VkImage image,
                                    uint32_t width, uint32_t height) {
  VkCommandBufferAllocateInfo alloc_info{
      .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,
      .commandPool = command_pool_,
      .level = VK_COMMAND_BUFFER_LEVEL_PRIMARY,
      .commandBufferCount = 1,
  };
  VkCommandBuffer cmd;
  vkAllocateCommandBuffers(device_, &alloc_info, &cmd);
  VkCommandBufferBeginInfo begin{
      .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,
      .flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT,
  };
  vkBeginCommandBuffer(cmd, &begin);

  VkBufferImageCopy region{
      .bufferOffset = 0,
      .bufferRowLength = 0,
      .bufferImageHeight = 0,
      .imageSubresource =
          {
              .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
              .mipLevel = 0,
              .baseArrayLayer = 0,
              .layerCount = 1,
          },
      .imageOffset = {0, 0, 0},
      .imageExtent = {width, height, 1},
  };
  vkCmdCopyBufferToImage(cmd, buffer, image,
                         VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &region);
  vkEndCommandBuffer(cmd);
  VkSubmitInfo submit{
      .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO,
      .commandBufferCount = 1,
      .pCommandBuffers = &cmd,
  };
  vkQueueSubmit(graphics_queue_, 1, &submit, VK_NULL_HANDLE);
  vkQueueWaitIdle(graphics_queue_);
  vkFreeCommandBuffers(device_, command_pool_, 1, &cmd);
}

void Renderer::create_texture_image() {
  int w, h, channels;
  stbi_uc *pixels =
      stbi_load("assets/texture.jpg", &w, &h, &channels, STBI_rgb_alpha);
  if (!pixels) {
    throw std::runtime_error("stbi_load failed for assets/texture.jpg");
  }
  VkDeviceSize image_size = static_cast<VkDeviceSize>(w) * h * 4;
  VkBuffer staging_buffer;
  VkDeviceMemory staging_memory;
  create_buffer(image_size, VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
                VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT |
                    VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
                staging_buffer, staging_memory);
  void *data;
  vkMapMemory(device_, staging_memory, 0, image_size, 0, &data);
  std::memcpy(data, pixels, static_cast<size_t>(image_size));
  vkUnmapMemory(device_, staging_memory);
  stbi_image_free(pixels);
  VkImageCreateInfo image_info{
      .sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,
      .imageType = VK_IMAGE_TYPE_2D,
      .format = VK_FORMAT_R8G8B8A8_SRGB,
      .extent = {static_cast<uint32_t>(w), static_cast<uint32_t>(h), 1},
      .mipLevels = 1,
      .arrayLayers = 1,
      .samples = VK_SAMPLE_COUNT_1_BIT,
      .tiling = VK_IMAGE_TILING_OPTIMAL,
      .usage = VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT,
      .sharingMode = VK_SHARING_MODE_EXCLUSIVE,
  };
  if (vkCreateImage(device_, &image_info, nullptr, &texture_image_) !=
      VK_SUCCESS) {
    throw std::runtime_error("vkCreateImage (texture) failed");
  }
  VkMemoryRequirements reqs;
  vkGetImageMemoryRequirements(device_, texture_image_, &reqs);
  VkMemoryAllocateInfo alloc_info{
      .sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,
      .allocationSize = reqs.size,
      .memoryTypeIndex = find_memory_type(physical_device_, reqs.memoryTypeBits,
                                          VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT),
  };
  if (vkAllocateMemory(device_, &alloc_info, nullptr, &texture_image_memory_) !=
      VK_SUCCESS) {
    throw std::runtime_error("vkAllocateMemory (texture) failed");
  }
  vkBindImageMemory(device_, texture_image_, texture_image_memory_, 0);
  transition_image_layout(texture_image_, VK_FORMAT_R8G8B8A8_SRGB,
                          VK_IMAGE_LAYOUT_UNDEFINED,
                          VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
  copy_buffer_to_image(staging_buffer, texture_image_, static_cast<uint32_t>(w),
                       static_cast<uint32_t>(h));
  transition_image_layout(texture_image_, VK_FORMAT_R8G8B8A8_SRGB,
                          VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                          VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
  vkDestroyBuffer(device_, staging_buffer, nullptr);
  vkFreeMemory(device_, staging_memory, nullptr);
}

void Renderer::create_texture_image_view() {
  VkImageViewCreateInfo info{
      .sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
      .image = texture_image_,
      .viewType = VK_IMAGE_VIEW_TYPE_2D,
      .format = VK_FORMAT_R8G8B8A8_SRGB,
      .subresourceRange =
          {
              .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
              .baseMipLevel = 0,
              .levelCount = 1,
              .baseArrayLayer = 0,
              .layerCount = 1,
          },
  };
  if (vkCreateImageView(device_, &info, nullptr, &texture_image_view_) !=
      VK_SUCCESS) {
    throw std::runtime_error("vkCreateImageView (texture) failed.");
  }
}

void Renderer::create_texture_sampler() {
  VkSamplerCreateInfo info{
      .sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO,
      .magFilter = VK_FILTER_LINEAR,
      .minFilter = VK_FILTER_LINEAR,
      .mipmapMode = VK_SAMPLER_MIPMAP_MODE_LINEAR,
      .addressModeU = VK_SAMPLER_ADDRESS_MODE_REPEAT,
      .addressModeV = VK_SAMPLER_ADDRESS_MODE_REPEAT,
      .addressModeW = VK_SAMPLER_ADDRESS_MODE_REPEAT,
      .mipLodBias = 0.0f,
      .anisotropyEnable = VK_FALSE,
      .maxAnisotropy = 1.0f,
      .compareEnable = VK_FALSE,
      .compareOp = VK_COMPARE_OP_ALWAYS,
      .minLod = 0.0f,
      .maxLod = 0.0f,
      .borderColor = VK_BORDER_COLOR_INT_OPAQUE_BLACK,
      .unnormalizedCoordinates = VK_FALSE,
  };
  if (vkCreateSampler(device_, &info, nullptr, &texture_sampler_) !=
      VK_SUCCESS) {
    throw std::runtime_error("vkCreateSampler failed");
  }
}

void Renderer::setup_debug_messenger() {
  if (!enable_validation_)
    return;

  VkDebugUtilsMessengerCreateInfoEXT info{
      .sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_MESSENGER_CREATE_INFO_EXT,
      .messageSeverity = VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT |
                         VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT,
      .messageType = VK_DEBUG_UTILS_MESSAGE_TYPE_GENERAL_BIT_EXT |
                     VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT |
                     VK_DEBUG_UTILS_MESSAGE_TYPE_PERFORMANCE_BIT_EXT,
      .pfnUserCallback = debug_callback,
  };

  auto create = (PFN_vkCreateDebugUtilsMessengerEXT)vkGetInstanceProcAddr(
      instance_, "vkCreateDebugUtilsMessengerEXT");
  if (!create)
    throw std::runtime_error("vkCreateDebugUtilsMessengerEXT not found");
  if (create(instance_, &info, nullptr, &debug_messenger_) != VK_SUCCESS) {
    throw std::runtime_error("vkCreateDebugUtilsMessengerEXT failed");
  }
}

glm::vec3 Renderer::Camera::forward() const {
  return glm::vec3(std::cos(pitch) * std::cos(yaw),
                   std::cos(pitch) * std::sin(yaw), std::sin(pitch));
}

glm::vec3 Renderer::Camera::right() const {
  return glm::vec3(std::sin(yaw), -std::cos(yaw), 0.0f);
}

glm::mat4 Renderer::Camera::view() const {
  return glm::lookAt(position, position + forward(),
                     glm::vec3(0.0f, 0.0f, 1.0f));
}

void Renderer::apply_mouse_motion(float dx, float dy) {
  camera_.yaw -= dx * tunables::kMouseSensitivity;
  camera_.pitch -= dy * tunables::kMouseSensitivity;
  const float max_pitch = glm::radians(tunables::kMaxPitchDegrees);
  if (camera_.pitch > max_pitch)
    camera_.pitch = max_pitch;
  if (camera_.pitch < -max_pitch)
    camera_.pitch = -max_pitch;
}

void Renderer::apply_keyboard(const uint8_t *keys, float dt) {
  glm::vec3 delta(0.0f);
  if (keys[SDL_SCANCODE_W])
    delta += camera_.forward();
  if (keys[SDL_SCANCODE_S])
    delta -= camera_.forward();
  if (keys[SDL_SCANCODE_A])
    delta -= camera_.right();
  if (keys[SDL_SCANCODE_D])
    delta += camera_.right();
  if (keys[SDL_SCANCODE_E])
    delta += glm::vec3(0.0f, 0.0f, 1.0f);
  if (keys[SDL_SCANCODE_Q])
    delta -= glm::vec3(0.0f, 0.0f, 1.0f);
  if (glm::length(delta) > 0.0f) {
    camera_.position += glm::normalize(delta) * tunables::kMoveSpeed * dt;
  }
}

} // namespace vkt
