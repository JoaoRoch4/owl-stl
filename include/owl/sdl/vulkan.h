// SPDX-License-Identifier: BSD-3-Clause
// owl::sdl::VulkanLoader and a window's surface: what Vulkan needs of SDL3.
// No Vulkan header: SDL forward-declares the two handles, the same types as
// vulkan.h's, so either can be included first.
#ifndef OWL_SDL_VULKAN_H
#define OWL_SDL_VULKAN_H

#include <SDL3/SDL_vulkan.h>

#include <span>
#include <utility>

#include "owl/sdl/error.h"
#include "owl/sdl/window.h"

namespace owl::sdl {

/** The system's Vulkan loader, held open. Outlives the instance. */
class VulkanLoader {
 public:
  [[nodiscard]] static Result<VulkanLoader> load();

  VulkanLoader(VulkanLoader&& other) noexcept
      : held_(std::exchange(other.held_, false)) {}
  VulkanLoader& operator=(VulkanLoader&& other) noexcept;
  VulkanLoader(const VulkanLoader&) = delete;
  VulkanLoader& operator=(const VulkanLoader&) = delete;
  ~VulkanLoader() { unload(); }

  /** vkGetInstanceProcAddr, to cast to PFN_vkGetInstanceProcAddr. */
  [[nodiscard]] void (*instance_proc() const)();
  /** What the instance has to be made with for a surface to exist. */
  [[nodiscard]] std::span<const char* const> instance_extensions() const;

 private:
  VulkanLoader() = default;
  void unload() noexcept;

  bool held_ = true;
};

/**
 * The surface of a window made with `.graphics = Vulkan{}`. The caller owns
 * it, and destroys it before the window and the instance.
 */
[[nodiscard]] Result<VkSurfaceKHR> create_surface(const Window& window,
                                                  VkInstance instance);

}  // namespace owl::sdl

#endif  // OWL_SDL_VULKAN_H
