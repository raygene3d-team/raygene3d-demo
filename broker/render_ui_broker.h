#pragma once
#include "../raygene3d-wrap/wrap.h"
#include "../raygene3d-wrap/handle.h"
#include <imgui/imgui.h>

namespace RayGene3D
{
  using ImGuiContextHandle = UniqueHandle<ImGuiContext*, ImGui::DestroyContext>;

  class RenderUIBroker : public Broker
  {
    ImGuiContextHandle context;

  protected:
    std::shared_ptr<Property> prop_camera;

  protected:
    std::shared_ptr<Property> prop_extent_x;
    std::shared_ptr<Property> prop_extent_y;

  protected:
    std::shared_ptr<Property> proj_property;
    std::shared_ptr<Property> font_property;

  protected:
    bool show_test_window{ false };

    const uint32_t vtx_limit{ 10000 };
    const uint32_t idx_limit{ 10000 };

    static const uint32_t sub_limit{ 10 };
    static const uint32_t arg_limit{ 10 };

    Pass* pass{};
    Batch* batch{};
    Config* config{};

    Resource* proj_resource{};
    Resource* font_resource{};

    Resource* vtx_resource{};
    Resource* idx_resource{};
    Resource* arg_resource{};

  protected:
    std::chrono::high_resolution_clock::time_point time;

  public:
    void SetShowTestWindow(bool show_test_window) { this->show_test_window = show_test_window; }
    bool GetShowTestWindow() const { return show_test_window; }

  public:
    void Use() override;

  public:
    void OnCursor(double xpos, double ypos);
    void OnKeyboard(int key, int scancode, int action, int mods);
    void OnMouse(int button, int action, int mods);
    void OnScroll(double xoffset, double yoffset);
    void OnChar(unsigned int glyph);

  public:
    RenderUIBroker(Wrap& wrap);
    virtual ~RenderUIBroker();
  };
}