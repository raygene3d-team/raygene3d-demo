#pragma once

#include "../broker/render_3d_broker.h"
#include <GLFW/glfw3.h>
#include <algorithm>
#include <fstream>
#include <string_view>
#include <stdexcept>

namespace RayGene3D
{
#ifdef _WIN32
  // Capture the client area only, including GPU-composited content.
  inline bool HasScenePixels(GLFWwindow* window)
  {
    const auto hwnd = glfwGetWin32Window(window);
    RECT rect{};
    if (!GetClientRect(hwnd, &rect) || rect.right <= 0 || rect.bottom <= 0)
      throw std::runtime_error("No drawable client area for pixel test");

    BITMAPINFO info{};
    info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth = rect.right;
    info.bmiHeader.biHeight = -rect.bottom;
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    info.bmiHeader.biCompression = BI_RGB;
    void* bits = nullptr;
    const auto dc = CreateCompatibleDC(nullptr);
    const auto bitmap = CreateDIBSection(dc, &info, DIB_RGB_COLORS, &bits, nullptr, 0);
    const auto previous = dc && bitmap ? SelectObject(dc, bitmap) : nullptr;
    const bool captured = previous && PrintWindow(hwnd, dc, PW_CLIENTONLY | PW_RENDERFULLCONTENT) && GdiFlush();

    // Ignore alpha, window edges and small overlays. Sponza should have
    // substantial non-black content and a range of brightness levels.
    constexpr int columns = 64, rows = 36;
    int visible = 0, darkest = 255, brightest = 0;
    if (captured)
    {
      const auto pixels = static_cast<const RGBQUAD*>(bits);
      for (int y = 0; y < rows; ++y)
        for (int x = 0; x < columns; ++x)
        {
          const int u = rect.right * (columns + 2 * x + 1) / (4 * columns);
          const int v = rect.bottom * (rows + 2 * y + 1) / (4 * rows);
          const auto& pixel = pixels[v * rect.right + u];
          const int value = (pixel.rgbRed + pixel.rgbGreen + pixel.rgbBlue) / 3;
          if (value > 8) ++visible;
          darkest = std::min(darkest, value);
          brightest = std::max(brightest, value);
        }
    }
    if (previous) SelectObject(dc, previous);
    if (bitmap) DeleteObject(bitmap);
    if (dc) DeleteDC(dc);
    if (!captured) throw std::runtime_error("Failed to capture demo window for pixel test");
    BLAST_LOG("Frame samples: %d/%d visible, brightness %d..%d", visible, columns * rows, darkest, brightest);
    return visible >= columns * rows / 10 && brightest - darkest >= 16;
  }
#endif

  inline bool SmokeSupported(const std::string& scenario, const Device& device)
  {
#ifdef _WIN32
    if (scenario == "pixels") return true;
#endif
    if (scenario != "shadows" && scenario != "mesh" && scenario != "rt" &&
        scenario != "mesh-rt" && scenario != "resize" &&
        scenario != "fallback" && scenario != "fallback-no-rt" && scenario != "fallback-no-mesh")
      throw std::invalid_argument("Unknown GPU smoke test: " + scenario);
    if ((scenario == "mesh" || scenario == "mesh-rt") && !device.GetMeshShaderSupported())
    {
      BLAST_LOG("Skipping %s: mesh shaders unavailable", scenario.c_str());
      return false;
    }
    if ((scenario == "rt" || scenario == "mesh-rt") && !device.GetRayTracingSupported())
    {
      BLAST_LOG("Skipping %s: hardware ray tracing unavailable", scenario.c_str());
      return false;
    }
    return true;
  }

  inline void CheckResourceLifetime(Device& device)
  {
    std::ifstream log(Logger::GetFilePath(), std::ios::ate);
    if (!log) throw std::runtime_error("Cannot read the release diagnostic log");

    auto& buffer = device.CreateResource("test_mapping",
      Resource::BufferDesc{ Usage(USAGE_VERTEX_ARRAY), 16, 4 }, Resource::HINT_DYNAMIC_BUFFER);
    {
      auto first = buffer.Map();
      auto moved = std::move(first);
      if (first.data() || !moved.data()) throw std::runtime_error("Mapping transfer failed");
      static_assert(noexcept(device.DestroyResource(buffer)));
      if (!buffer.InUse()) throw std::runtime_error("Mapping not tracked");
      if (device.DestroyResource(buffer)) throw std::runtime_error("Released a mapped resource");
      try
      {
        auto duplicate = buffer.Map();
        throw std::runtime_error("Duplicate mapping succeeded");
      }
      catch (const std::logic_error&) {}
      auto& other = device.CreateResource("test_other_mapping",
        Resource::BufferDesc{ Usage(USAGE_VERTEX_ARRAY), 16, 4 }, Resource::HINT_DYNAMIC_BUFFER);
      Resource::Mapping assigned(other);
      const auto address = moved.data();
      assigned = std::move(moved);
      if (other.InUse() || moved.data() || assigned.data() != address || !buffer.InUse())
        throw std::runtime_error("Mapping move assignment failed");
      if (!device.DestroyResource(other)) throw std::runtime_error("Previous mapping still active");
      assigned.Reset();
      assigned.Reset();
      if (assigned.data() || buffer.InUse()) throw std::runtime_error("Mapping reset failed");
    }
    { auto retry = buffer.Map(); }
    if (!device.DestroyResource(buffer)) throw std::runtime_error("Unmapped buffer still in use");
    try
    {
      device.ObtainResource("test_mapping");
      throw std::runtime_error("Released buffer still registered");
    }
    catch (const std::out_of_range&) {}

    if (device.DestroyResource(device.ObtainResource("imgui_vtx_resource")))
      throw std::runtime_error("Released a batch input");

    auto& target = device.CreateResource("test_target",
      Resource::Tex2DDesc{ Usage(USAGE_RENDER_TARGET), 1, 1, FORMAT_B8G8R8A8_UNORM, 16, 16 },
      Resource::HINT_UNKNOWN);
    auto& original = device.GetScreen();
    struct Rollback {};
    try
    {
      Device::RegistrationGuard guard(device);
      device.SetScreen(target);
      if (device.DestroyResource(target)) throw std::runtime_error("Released the active screen");
      throw Rollback{};
    }
    catch (const Rollback&) {}
    if (&device.GetScreen() != &original) throw std::runtime_error("Screen rollback failed");

    auto& view = target.CreateView("test_color", Usage(USAGE_RENDER_TARGET));
    static_assert(noexcept(target.DestroyView(view)));
    if (original.DestroyView(view)) throw std::runtime_error("Released another resource's view");
    const Pass::RTAttachment attachment{ view, std::nullopt };
    auto& pass = device.CreatePass("test_pass", Pass::TYPE_GRAPHIC, 16, 16, 1, { &attachment, 1 }, {});
    auto& second = device.CreatePass("test_second_pass", Pass::TYPE_GRAPHIC, 16, 16, 1, { &attachment, 1 }, {});
    if (view.GetBindingCount() != 2) throw std::runtime_error("Shared attachment count incorrect");
    device.DestroyPass(second);
    if (view.GetBindingCount() != 1) throw std::runtime_error("Shared attachment released incorrectly");
    if (device.DestroyResource(target) || target.DestroyView(view))
      throw std::runtime_error("Released a bound attachment");
    device.DestroyPass(pass);
    if (view.GetBindingCount() != 0) throw std::runtime_error("Attachment count did not return to zero");
    if (!target.DestroyView(view) || !device.DestroyResource(target))
      throw std::runtime_error("Attachment still bound after pass release");

    // Each rejected call emits one error at the caller. Queries and successful releases are silent.
    constexpr std::string_view expected[] = {
      "Cannot destroy resource 'test_mapping'. It is mapped.",
      "Cannot destroy resource 'imgui_vtx_resource'. View 'vtx_view_0' has ",
      "Cannot destroy resource 'test_target'. It is the active screen.",
      "Cannot destroy view 'test_color' on resource 'backbuffer_resource'. It belongs to resource 'test_target'.",
      "Cannot destroy resource 'test_target'. View 'test_color' has 1 active binding.",
      "Cannot destroy view 'test_color' on resource 'test_target'. It has 1 active binding."
    };
    size_t index = 0;
    std::string line;
    while (std::getline(log, line))
    {
      if (line.find("Cannot destroy ") == std::string::npos) continue;
      if (index >= std::size(expected) || line.find("[error] [gpu_smoke.h:") == std::string::npos ||
          line.find(expected[index]) == std::string::npos)
        throw std::runtime_error("Unexpected release diagnostic: " + line);
      ++index;
    }
    if (index != std::size(expected)) throw std::runtime_error("Missing release diagnostic");
  }

  template<class Render>
  void RunGpuSmoke(const std::string& scenario, GLFWwindow* window, Render3DBroker& broker, Device& device, Render render)
  {
    if (scenario == "shadows") CheckResourceLifetime(device);

    using Renderer = Render3DBroker;
    auto frames = [&] {
      const auto start = device.GetPresentedFrames();
      for (int i = 0; i < 3; ++i)
      {
        glfwPollEvents();
        if (glfwWindowShouldClose(window)) throw std::runtime_error("Test window closed early");
        render();
      }
      if (device.GetPresentedFrames() == start)
        throw std::runtime_error("No frames presented");
    };
    frames();
#ifdef _WIN32
    if (scenario == "pixels")
    {
      // Allow the desktop compositor to catch up after startup.
      for (int attempt = 0; attempt < 3; ++attempt)
      {
        glfwWaitEventsTimeout(0.05);
        if (HasScenePixels(window)) return;
        if (attempt < 2) frames();
      }
      throw std::runtime_error("Presented Sponza frame is black or lacks contrast");
    }
#endif
    if (scenario.starts_with("fallback"))
    {
      const bool mesh = device.GetMeshShaderSupported();
      const bool rt = device.GetRayTracingSupported();
      if ((scenario != "fallback-no-rt" && mesh) || (scenario != "fallback-no-mesh" && rt))
        throw std::runtime_error("Optional feature was not disabled");

      const auto before = device.GetPresentedFrames();
      broker.TogglePipeline();
      if (broker.GetPipelineType() != (mesh ? Renderer::MESH_PIPELINE : Renderer::IA_PIPELINE))
        throw std::runtime_error("F3 selected the wrong pipeline");
      broker.SetShadowType(Renderer::SW_TRACED_SHADOW);
      broker.CycleShadow();
      if (broker.GetShadowType() != (rt ? Renderer::HW_TRACED_SHADOW : Renderer::NO_SHADOW))
        throw std::runtime_error("F2 selected the wrong shadow mode");
      frames();

      broker.SetPipelineType(Renderer::MESH_PIPELINE);
      broker.SetShadowType(Renderer::HW_TRACED_SHADOW);
      if (broker.GetPipelineType() != (mesh ? Renderer::MESH_PIPELINE : Renderer::IA_PIPELINE) ||
          broker.GetShadowType() != (rt ? Renderer::HW_TRACED_SHADOW : Renderer::SW_TRACED_SHADOW))
        throw std::runtime_error("Incorrect fallback for explicit renderer request");
      broker.Update();
      frames();
      if (device.GetPresentedFrames() < before + 6)
        throw std::runtime_error("Fallback frames were not presented");
      BLAST_LOG("Verified fallback pipeline %d, shadow %d", int(broker.GetPipelineType()), int(broker.GetShadowType()));
      return;
    }
    if (scenario == "resize")
    {
      int width, height, original_x, original_y;
      glfwGetWindowSize(window, &width, &height);
      glfwGetFramebufferSize(window, &original_x, &original_y);
      for (bool restore : { false, true })
      {
        const int target_x = restore ? width : width * 3 / 4 + 1;
        const int target_y = restore ? height : height * 3 / 4;
        glfwSetWindowSize(window, target_x, target_y);
        const double deadline = glfwGetTime() + 5.0;
        int x, y, w, h;
        do
        {
          glfwWaitEventsTimeout(0.05);
          glfwGetWindowSize(window, &w, &h);
          glfwGetFramebufferSize(window, &x, &y);
          if (glfwGetTime() > deadline) throw std::runtime_error("Framebuffer resize timed out");
        } while (w != target_x || h != target_y || x <= 0 || y <= 0 ||
                 (restore ? (x != original_x || y != original_y) : (x >= original_x || y >= original_y)));
        const auto before = device.GetPresentedFrames();
        frames();
        const auto& screen = device.GetScreen();
        if (device.GetPresentedFrames() == before ||
            device.GetExtentX() != uint32_t(x) || device.GetExtentY() != uint32_t(y) ||
            screen.GetSizeX() != uint32_t(x) || screen.GetSizeY() != uint32_t(y))
        {
          BLAST_LOG("Resize mismatch: window %dx%d, framebuffer %dx%d, swapchain %ux%u, backbuffer %ux%u",
            w, h, x, y, device.GetExtentX(), device.GetExtentY(),
            screen.GetSizeX(), screen.GetSizeY());
          throw std::runtime_error("Swapchain, presentation or backbuffer resize failed");
        }
        BLAST_LOG("Presented with matching swapchain and backbuffer at %dx%d", x, y);
      }
      return;
    }

    const auto pipeline = scenario.starts_with("mesh") ? Renderer::MESH_PIPELINE : Renderer::IA_PIPELINE;
    auto change = [&](Renderer::PipelineType type, Renderer::ShadowType shadow) {
      broker.SetPipelineType(type);
      broker.SetShadowType(shadow);
      broker.Update();
      frames();
      BLAST_LOG("Rendered pipeline %d, shadow mode %d", int(type), int(shadow));
    };
    if (pipeline == Renderer::MESH_PIPELINE) change(pipeline, Renderer::NO_SHADOW);
    if (scenario.ends_with("rt"))
      change(pipeline, Renderer::HW_TRACED_SHADOW);
    else
    {
      change(pipeline, Renderer::CUBEMAP_SHADOW);
      change(pipeline, Renderer::SW_TRACED_SHADOW);
    }
    change(Renderer::IA_PIPELINE, Renderer::NO_SHADOW);
  }
}
