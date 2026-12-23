// SPDX-License-Identifier: BSD-3-Clause
#include "owl/sdl/vulkan.h"

#include <cstdint>
#include <variant>

namespace owl::sdl {

Result<VulkanLoader> VulkanLoader::load() {
  // SDL counts the loads, so two of these don't close each other's.
  if (!SDL_Vulkan_LoadLibrary(nullptr)) return failed("SDL_Vulkan_LoadLibrary");
  VulkanLoader loader;
  // Asked for once here, so that the two questions below can't fail.
  if (loader.instance_proc() == nullptr) {
    return failed("SDL_Vulkan_GetVkGetInstanceProcAddr");
  }
  if (loader.instance_extensions().empty()) {
    return failed("SDL_Vulkan_GetInstanceExtensions");
  }
  return loader;
}

VulkanLoader& VulkanLoader::operator=(VulkanLoader&& other) noexcept {
  if (this != &other) {
    unload();
    held_ = std::exchange(other.held_, false);
  }
  return *this;
}

void VulkanLoader::unload() noexcept {
  if (std::exchange(held_, false)) SDL_Vulkan_UnloadLibrary();
}

void (*VulkanLoader::instance_proc() const)() {
  return SDL_Vulkan_GetVkGetInstanceProcAddr();
}

std::span<const char* const> VulkanLoader::instance_extensions() const {
  Uint32 count = 0;
  const char* const* const names = SDL_Vulkan_GetInstanceExtensions(&count);
  if (names == nullptr) return {};
  return {names, count};
}

Result<VkSurfaceKHR> create_surface(const Window& window, VkInstance instance) {
  if (!std::holds_alternative<Vulkan>(window.graphics())) {
    return std::unexpected{
        Error{"create_surface",
              "the window wasn't made with .graphics = owl::sdl::Vulkan{}"}};
  }
  VkSurfaceKHR surface{};
  if (!SDL_Vulkan_CreateSurface(window.handle(), instance, nullptr, &surface)) {
    return failed("SDL_Vulkan_CreateSurface");
  }
  return surface;
}

}  // namespace owl::sdl
