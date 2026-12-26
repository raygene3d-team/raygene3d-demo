#pragma once

#ifdef RAYGENE_TEST_VULKAN
#include "../raygene3d-core/core/vlk/vlk_device.h"
#endif
#include "../broker/render_3d_broker.h"
#include <GLFW/glfw3.h>
#include <stdexcept>

namespace RayGene3D
{
  inline bool SmokeSupported(const std::string& scenario, const Device& device)
  {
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

  template<class Render>
  void RunGpuSmoke(const std::string& scenario, GLFWwindow* window, Render3DBroker& broker, const Device& device, Render render)
  {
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
        if (device.GetPresentedFrames() == before || !screen ||
            device.GetExtentX() != uint32_t(x) || device.GetExtentY() != uint32_t(y) ||
            screen->GetSizeX() != uint32_t(x) || screen->GetSizeY() != uint32_t(y))
          throw std::runtime_error("Swapchain, presentation or backbuffer resize failed");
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
