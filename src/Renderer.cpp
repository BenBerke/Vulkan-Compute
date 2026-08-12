//
// Created by berke on 8/12/2026.
//

#include "../Headers/Renderer.hpp"

#include <iostream>
#include <vulkan/vulkan.hpp>
#include <SDL3/SDL.h>
#include <SDL3/SDL_vulkan.h>

namespace {
    struct SwapchainContext {
        vk::SwapchainKHR swapchain;
        vk::Extent2D extent;
        std::vector<vk::Image> images;
        std::vector<vk::ImageView> imageViews;
    };

    struct RendererContext {
        SDL_Window* window;
        vk::PhysicalDevice physicalDevice;
        vk::Device device;
        vk::SurfaceKHR surface;
        SwapchainContext swapchainContext;
        vk::Instance instance;
    };

    RendererContext renderer = {0};
    bool frameBufferResized = false;

    void RecreateSwapChain() {

        int width = 0, height = 0;
        SDL_GetWindowSizeInPixels(renderer.window, &width, &height);

        while (width == 0 || height == 0) {
            SDL_GetWindowSizeInPixels(renderer.window, &width, &height);
            SDL_Event event;
            SDL_WaitEvent(&event);

            if (event.type == SDL_EVENT_QUIT) {
                SDL_PushEvent(&event);
                return;
            }
        }

        renderer.device.waitIdle();

        for (const auto imageView : renderer.swapchainContext.imageViews) renderer.device.destroyImageView(imageView);
        renderer.swapchainContext.images.clear();

        if (renderer.swapchainContext.swapchain)
            renderer.device.destroySwapchainKHR(renderer.swapchainContext.swapchain);

        vk::SurfaceCapabilitiesKHR capabilities
        = renderer.physicalDevice.getSurfaceCapabilitiesKHR(renderer.surface);

        vk::SwapchainCreateInfoKHR swapchainCreateInfo(
            {},
            renderer.surface,
            capabilities.minImageCount,
            vk::Format::eB8G8R8A8Unorm,
            vk::ColorSpaceKHR::eSrgbNonlinear,
            renderer.swapchainContext.extent,
            1,
            vk::ImageUsageFlagBits::eColorAttachment,
            vk::SharingMode::eExclusive
        );

        renderer.swapchainContext.swapchain = renderer.device.createSwapchainKHR(swapchainCreateInfo);
        renderer.swapchainContext.images = renderer.device.getSwapchainImagesKHR(renderer.swapchainContext.swapchain);

        renderer.swapchainContext.imageViews.resize(renderer.swapchainContext.images.size());
        for (size_t i = 0; i < renderer.swapchainContext.images.size(); ++i) {
            vk::ImageViewCreateInfo viewInfo(
                {},
                renderer.swapchainContext.images[i],
                vk::ImageViewType::e2D,
                vk::Format::eB8G8R8A8Unorm,
                {},
                { vk::ImageAspectFlagBits::eColor, 0, 1, 0, 1 }
            );
            renderer.swapchainContext.imageViews[i] = renderer.device.createImageView(viewInfo);
        }
    }
}

namespace Renderer {
    bool Init() {
        if (!SDL_Init(SDL_INIT_VIDEO)) {
            std::cerr << "Failed to initialize SDL: " << SDL_GetError() << std::endl;
            return false;
        }

        SDL_Window* window = SDL_CreateWindow(
        "SDL3 + Vulkan Starter",
            800, 600,
            SDL_WINDOW_VULKAN | SDL_WINDOW_RESIZABLE
        );

        if (!window) {
            std::cerr << "Failed to create window: " << SDL_GetError() << std::endl;
            SDL_Quit();
            return false;
        }

        uint32_t sdlExtensionCount = 0;
        const char* const* sdlExtensions = SDL_Vulkan_GetInstanceExtensions(&sdlExtensionCount);
        const std::vector<const char*> extensions(sdlExtensions, sdlExtensions + sdlExtensionCount);

        const vk::ApplicationInfo appInfo("SDL3 Vulkan App", 1, "No Engine", 1, VK_API_VERSION_1_3);
        const vk::InstanceCreateInfo createInfo({}, &appInfo, 0, nullptr, static_cast<uint32_t>(extensions.size()), extensions.data());

        vk::Instance instance = vk::createInstance(createInfo);

        VkSurfaceKHR rawSurface;
        SDL_Vulkan_CreateSurface(window, static_cast<VkInstance>(instance), nullptr, &rawSurface);
        vk::SurfaceKHR surface = rawSurface;

        std::vector<vk::PhysicalDevice> physicalDevices = instance.enumeratePhysicalDevices();
        //todo pick a device properly
        vk::PhysicalDevice physicalDevice = physicalDevices.front();

        //todo proper queue family
        float queuePriority = 1.0f;
        vk::DeviceQueueCreateInfo queueCreateInfo({}, 0, 1, &queuePriority);
        std::vector<const char*> deviceExtensions = { VK_KHR_SWAPCHAIN_EXTENSION_NAME };

        vk::DeviceCreateInfo deviceCreateInfo({}, 1, &queueCreateInfo, 0, nullptr, static_cast<uint32_t>(deviceExtensions.size()), deviceExtensions.data());
        vk::Device device = physicalDevice.createDevice(deviceCreateInfo);

        renderer.physicalDevice = physicalDevice;
        renderer.device = device;
        renderer.instance = instance;
        renderer.window = window;
        renderer.surface = surface;

        RecreateSwapChain();

        return true;
    }

    void Destroy() {
        renderer.device.waitIdle();
        for (const auto imageView : renderer.swapchainContext.imageViews)
            renderer.device.destroyImageView(imageView);

        if (renderer.swapchainContext.swapchain)
            renderer.device.destroySwapchainKHR(renderer.swapchainContext.swapchain);

        renderer.device.destroy();
        renderer.instance.destroySurfaceKHR(renderer.surface);
        renderer.instance.destroy();
        SDL_DestroyWindow(renderer.window);
    }

    void OnFrameBufferResize() {
        RecreateSwapChain();
    }
}
