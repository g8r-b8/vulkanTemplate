#pragma once

#include <cstdint>
#include <glm/glm.hpp>
#include <vector>
#include <vulkan/vulkan.h>
#include <vulkan/vulkan_core.h>

struct SDL_Window;

namespace vkt {

class Renderer {
public:
  Renderer() = default;
  ~Renderer();

  // Non-copyable, non-movable for now (Vulkan handles are not safe to dup).
  Renderer(const Renderer &) = delete;
  Renderer &operator=(const Renderer &) = delete;

  // Build the whole Vulkan tree. Throws std::runtime_error on failure.
  void init(SDL_Window *window);

  // Tear down in reverse order.
  void shutdown();

  // Per-frame draw call. No-op until substep 2.9.
  void draw_frame();

  void notify_resize();

  void apply_mouse_motion(float dx, float dy);
  void apply_keyboard(const uint8_t *key_state, float dt);

private:
  void create_instance();
  void setup_debug_messenger();
  void create_surface();
  void pick_physical_device();
  void create_logical_device();
  void create_swapchain();
  void cleanup_swapchain();
  void recreate_swapchain();
  void create_image_views();
  void create_depth_resources();
  void create_render_pass();
  void create_descriptor_set_layout();
  void create_graphics_pipeline();
  void create_framebuffers();
  void create_command_pool();
  void create_command_buffers();
  void create_buffer(VkDeviceSize size, VkBufferUsageFlags usage,
                     VkMemoryPropertyFlags properties, VkBuffer &buffer,
                     VkDeviceMemory &memory);
  void copy_buffer(VkBuffer src, VkBuffer dst, VkDeviceSize size);
  void create_vertex_buffer();
  void create_index_buffer();
  void create_uniform_buffers();
  void create_descriptor_pool();
  void create_descriptor_sets();
  void create_texture_image();
  void create_texture_image_view();
  void create_texture_sampler();
  void transition_image_layout(VkImage image, VkFormat format,
                               VkImageLayout old_layout,
                               VkImageLayout new_layout);
  void copy_buffer_to_image(VkBuffer buffer, VkImage image, uint32_t width,
                            uint32_t height);
  void update_uniform_buffer(uint32_t current_frame);
  void record_command_buffer(VkCommandBuffer cmd, uint32_t image_index);
  void create_sync_objects();
  void create_render_finished_semaphores();

  // Z-up, yaw-around-Z, pitch-around-right free-look camera. Defaults aim
  // it at the origin from (2,2,2) — the canonical Vulkan-tutorial starting
  // pose. Tuning knobs (move speed, sensitivity, pitch clamp) live in
  // `tunables` at the top of renderer.cpp.
  struct Camera {
    glm::vec3 position{2.0f, 2.0f, 2.0f};
    float yaw = -2.356f;   // -3pi/4 — pointing toward -X, -Y in the XY plane
    float pitch = -0.615f; // asin(-1/sqrt(3)) — looking down at the origin
    glm::vec3 forward() const;
    glm::vec3 right() const;
    glm::mat4 view() const;
  };
  Camera camera_;

  SDL_Window *window_ = nullptr;
  VkInstance instance_ = VK_NULL_HANDLE;
  VkDebugUtilsMessengerEXT debug_messenger_ = VK_NULL_HANDLE;

  VkSurfaceKHR surface_ = VK_NULL_HANDLE;
  VkPhysicalDevice physical_device_ = VK_NULL_HANDLE;

  uint32_t graphics_family_ = UINT32_MAX;
  uint32_t present_family_ = UINT32_MAX;

  // VkDevice = our handle for actually doing work on the GPU
  // Queues are owned by the device; destroyed automatically with it
  VkDevice device_ = VK_NULL_HANDLE;
  VkQueue graphics_queue_ = VK_NULL_HANDLE;
  VkQueue present_queue_ = VK_NULL_HANDLE;

  // Swapchain: the OS-owned queue of images we present to the screen.
  // Images are owned by the swapchain - destroyed automatically with it.
  VkSwapchainKHR swapchain_ = VK_NULL_HANDLE;
  std::vector<VkImage> swapchain_images_;
  VkFormat swapchain_format_ = VK_FORMAT_UNDEFINED;
  VkExtent2D swapchain_extent_ = {0, 0};
  std::vector<VkImageView> swapchain_image_views_;
  VkImage depth_image_ = VK_NULL_HANDLE;
  VkDeviceMemory depth_image_memory_ = VK_NULL_HANDLE;
  VkImageView depth_image_view_ = VK_NULL_HANDLE;
  VkRenderPass render_pass_ = VK_NULL_HANDLE;

  VkDescriptorSetLayout descriptor_set_layout_ = VK_NULL_HANDLE;
  VkPipelineLayout pipeline_layout_ = VK_NULL_HANDLE;
  VkPipeline pipeline_ = VK_NULL_HANDLE;

  std::vector<VkFramebuffer> swapchain_framebuffers_;

  VkCommandPool command_pool_ = VK_NULL_HANDLE;
  std::vector<VkCommandBuffer> command_buffers_;

  VkBuffer vertex_buffer_ = VK_NULL_HANDLE;
  VkDeviceMemory vertex_buffer_memory_ = VK_NULL_HANDLE;
  VkBuffer index_buffer_ = VK_NULL_HANDLE;
  VkDeviceMemory index_buffer_memory_ = VK_NULL_HANDLE;
  std::vector<VkBuffer> uniform_buffers_;
  std::vector<VkDeviceMemory> uniform_buffers_memory_;
  std::vector<void *> uniform_buffers_mapped_;
  VkDescriptorPool descriptor_pool_ = VK_NULL_HANDLE;
  std::vector<VkDescriptorSet> descriptor_sets_;
  VkImage texture_image_ = VK_NULL_HANDLE;
  VkDeviceMemory texture_image_memory_ = VK_NULL_HANDLE;
  VkImageView texture_image_view_ = VK_NULL_HANDLE;
  VkSampler texture_sampler_ = VK_NULL_HANDLE;

  std::vector<VkSemaphore> image_available_semaphores_;
  std::vector<VkSemaphore> render_finished_semaphores_;
  std::vector<VkFence> in_flight_fences_;
  uint32_t current_frame_ = 0;
  bool framebuffer_resized_ = false;

  std::vector<const char *> required_device_extensions_ = {
      VK_KHR_SWAPCHAIN_EXTENSION_NAME,
  };

  static constexpr uint32_t kMaxFramesInFlight = 2;

#ifdef NDEBUG
  static constexpr bool enable_validation_ = false;
#else
  static constexpr bool enable_validation_ = true;
#endif
}; // class Renderer

} // namespace vkt
