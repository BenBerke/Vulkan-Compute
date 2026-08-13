//
// Created by berke on 8/12/2026.
//

#include "../Headers/Renderer.hpp"

#include <iostream>
#include <map>
#include <vulkan/vulkan_raii.hpp>
#include <SDL3/SDL.h>
#include <SDL3/SDL_vulkan.h>

namespace {
    struct RendererContext {
        SDL_Window* window = nullptr;
        std::optional<vk::raii::Context> context;
        std::optional<vk::raii::Instance> instance;
        std::optional<vk::raii::SurfaceKHR> surface;
        std::optional<vk::raii::PhysicalDevice> physicalDevice;
        std::optional<vk::raii::Device> device;
        std::optional<vk::raii::Queue> queue;

        std::optional<vk::raii::SwapchainKHR> swapchain;
        vk::Extent2D swapchainExtent;
        std::vector<vk::Image> swapchainImages;
        std::vector<vk::raii::ImageView> swapchainImageViews;

        uint32_t queueFamilyIndex = std::numeric_limits<uint32_t>::max();
    };

    RendererContext renderer;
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

        renderer.device->waitIdle();

        // RAII automatically cleans up old views and swapchain when cleared/reset
        renderer.swapchainImageViews.clear();
        renderer.swapchainImages.clear();

        vk::SurfaceCapabilitiesKHR capabilities = renderer.physicalDevice->getSurfaceCapabilitiesKHR(*renderer.surface);
        renderer.swapchainExtent = vk::Extent2D{ static_cast<uint32_t>(width), static_cast<uint32_t>(height) };

        vk::SwapchainCreateInfoKHR swapchainCreateInfo(
            {},
            *renderer.surface,
            capabilities.minImageCount,
            vk::Format::eB8G8R8A8Unorm,
            vk::ColorSpaceKHR::eSrgbNonlinear,
            renderer.swapchainExtent,
            1,
            vk::ImageUsageFlagBits::eColorAttachment,
            vk::SharingMode::eExclusive
        );

        renderer.swapchain.emplace(*renderer.device, swapchainCreateInfo);
        renderer.swapchainImages = renderer.swapchain->getImages();

        renderer.swapchainImageViews.reserve(renderer.swapchainImages.size());
        for (const auto& image : renderer.swapchainImages) {
            vk::ImageViewCreateInfo viewInfo(
                {},
                image,
                vk::ImageViewType::e2D,
                vk::Format::eB8G8R8A8Unorm,
                {},
                { vk::ImageAspectFlagBits::eColor, 0, 1, 0, 1 }
            );
            renderer.swapchainImageViews.emplace_back(*renderer.device, viewInfo);
        }
    }

    void CreateLogicalDevice() {
        std::vector<vk::QueueFamilyProperties> queueFamilyProperties = renderer.physicalDevice->getQueueFamilyProperties();

        for (uint32_t qfpIndex = 0; qfpIndex < queueFamilyProperties.size(); ++qfpIndex) {
            if ((queueFamilyProperties[qfpIndex].queueFlags & (vk::QueueFlagBits::eGraphics | vk::QueueFlagBits::eCompute)) &&
                renderer.physicalDevice->getSurfaceSupportKHR(qfpIndex, *renderer.surface)) {
                renderer.queueFamilyIndex = qfpIndex;
                break;
                }
        }

        if (renderer.queueFamilyIndex == std::numeric_limits<uint32_t>::max())
            throw std::runtime_error("Could not find a queue family supporting both graphics and present!");

        float queuePriority = 0.5f;
        vk::DeviceQueueCreateInfo deviceQueueCreateInfo{
                {},
                renderer.queueFamilyIndex,
                1,
                &queuePriority
            };

        vk::StructureChain<
            vk::PhysicalDeviceFeatures2,
            vk::PhysicalDeviceVulkan13Features,
            vk::PhysicalDeviceExtendedDynamicStateFeaturesEXT
        > featureChain;

        // 1. Enable Core Physical Device Features
        featureChain.get<vk::PhysicalDeviceFeatures2>().features.samplerAnisotropy = VK_TRUE;

        // 2. Enable Vulkan 1.3 Features
        auto &vulkan13 = featureChain.get<vk::PhysicalDeviceVulkan13Features>();
        vulkan13.synchronization2 = VK_TRUE;
        vulkan13.dynamicRendering = VK_TRUE;

        // 3. Enable Extended Dynamic State Extension
        featureChain.get<vk::PhysicalDeviceExtendedDynamicStateFeaturesEXT>().extendedDynamicState = VK_TRUE;

        std::vector<const char*> requiredExtensions = { VK_KHR_SWAPCHAIN_EXTENSION_NAME };

        vk::DeviceCreateInfo deviceCreateInfo = {
            {},
            1,
            &deviceQueueCreateInfo,
            0,
            nullptr,
            static_cast<uint32_t>(requiredExtensions.size()),
            requiredExtensions.data(),
            nullptr
        };
        deviceCreateInfo.pNext = &featureChain.get<vk::PhysicalDeviceFeatures2>();

        renderer.device.emplace(*renderer.physicalDevice, deviceCreateInfo);
        renderer.queue.emplace(*renderer.device, renderer.queueFamilyIndex, 0);
    }

    void PickPhysicalDevice() {
        auto physicalDevices = renderer.instance->enumeratePhysicalDevices();
        if (physicalDevices.empty()) {
            throw std::runtime_error("Failed to find GPUs with Vulkan support!");
        }

        std::multimap<int, vk::raii::PhysicalDevice> candidates;

        for (auto& pd : physicalDevices) {
            auto deviceProperties = pd.getProperties();
            auto deviceFeatures = pd.getFeatures();

            if (!deviceFeatures.geometryShader) continue;
            if (deviceProperties.apiVersion < VK_API_VERSION_1_3) continue;

            auto queueFamilies = pd.getQueueFamilyProperties();
            bool supportsGraphics = std::ranges::any_of(queueFamilies, [](auto const &qfp) {
                return !!(qfp.queueFlags & (vk::QueueFlagBits::eGraphics) | vk::QueueFlagBits::eCompute);
            });

            std::vector<const char*> requiredExtensions = { VK_KHR_SWAPCHAIN_EXTENSION_NAME };
            auto availableExtensions = pd.enumerateDeviceExtensionProperties();

            bool supportsAllRequiredExtensions = std::ranges::all_of(requiredExtensions, [&](const char* req) {
                return std::ranges::any_of(availableExtensions, [req](const auto& ext) {
                    return std::strcmp(ext.extensionName.data(), req) == 0;
                });
            });

            auto features = pd.getFeatures2<
                vk::PhysicalDeviceFeatures2,
                vk::PhysicalDeviceVulkan13Features,
                vk::PhysicalDeviceExtendedDynamicStateFeaturesEXT
            >();

            bool supportsRequiredFeatures =
                features.get<vk::PhysicalDeviceFeatures2>().features.samplerAnisotropy &&
                features.get<vk::PhysicalDeviceVulkan13Features>().dynamicRendering &&
                features.get<vk::PhysicalDeviceVulkan13Features>().synchronization2 &&
                features.get<vk::PhysicalDeviceExtendedDynamicStateFeaturesEXT>().extendedDynamicState;

            if (!supportsAllRequiredExtensions || !supportsRequiredFeatures || !supportsGraphics) continue;

            uint32_t score = 0;
            if (deviceProperties.deviceType == vk::PhysicalDeviceType::eDiscreteGpu) score += 100;
            score += deviceProperties.limits.maxImageDimension2D;

            candidates.insert(std::make_pair(score, std::move(pd)));
        }

        if (!candidates.empty() && candidates.rbegin()->first > 0) {
            renderer.physicalDevice.emplace(std::move(candidates.rbegin()->second));
        } else {
            throw std::runtime_error("Failed to find a suitable GPU!");
        }
    }
}

namespace Renderer {
    bool Init() {
        if (!SDL_Init(SDL_INIT_VIDEO)) {
            std::cerr << "Failed to initialize SDL: " << SDL_GetError() << std::endl;
            return false;
        }

        renderer.window = SDL_CreateWindow(
            "SDL3 + Vulkan Starter",
            800, 600,
            SDL_WINDOW_VULKAN | SDL_WINDOW_RESIZABLE
        );

        if (!renderer.window) {
            std::cerr << "Failed to create window: " << SDL_GetError() << std::endl;
            SDL_Quit();
            return false;
        }

        // Initialize RAII context
        renderer.context.emplace();

        uint32_t sdlExtensionCount = 0;
        const char* const* sdlExtensions = SDL_Vulkan_GetInstanceExtensions(&sdlExtensionCount);
        std::vector<const char*> extensions(sdlExtensions, sdlExtensions + sdlExtensionCount);

        vk::ApplicationInfo appInfo("SDL3 Vulkan App", 1, "No Engine", 1, VK_API_VERSION_1_3);
        vk::InstanceCreateInfo createInfo({}, &appInfo, 0, nullptr, static_cast<uint32_t>(extensions.size()), extensions.data());

        renderer.instance.emplace(*renderer.context, createInfo);

        VkSurfaceKHR rawSurface = VK_NULL_HANDLE;
        if (!SDL_Vulkan_CreateSurface(renderer.window, static_cast<VkInstance>(**renderer.instance), nullptr, &rawSurface)) {
            std::cerr << "Failed to create Vulkan surface: " << SDL_GetError() << std::endl;
            return false;
        }

        renderer.surface.emplace(*renderer.instance, rawSurface);

        PickPhysicalDevice();
        CreateLogicalDevice();
        RecreateSwapChain();

        return true;
    }

    void Destroy() {
        if (renderer.device) {
            renderer.device->waitIdle();
        }

        renderer.swapchainImageViews.clear();
        renderer.swapchain.reset();
        renderer.queue.reset();
        renderer.device.reset();
        renderer.surface.reset();
        renderer.instance.reset();
        renderer.context.reset();

        if (renderer.window) {
            SDL_DestroyWindow(renderer.window);
            renderer.window = nullptr;
        }
        SDL_Quit();
    }

    void OnFrameBufferResize() {
        RecreateSwapChain();
    }
}
