/*================================================================================
RayGene3D Framework
--------------------------------------------------------------------------------
RayGene3D is licensed under MIT License
================================================================================
The MIT License
--------------------------------------------------------------------------------
Copyright (c) 2021

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in
all copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
THE SOFTWARE.
================================================================================*/

#pragma once
#include "../raygene3d-wrap/wrap.h"

namespace RayGene3D
{
  namespace Render3D
  {
    class Scope
    {
    public:
      Core& core;
      const std::unique_ptr<Util>& util;

    public:
      std::shared_ptr<Property> prop_scene;
      std::shared_ptr<Property> prop_camera;
      std::shared_ptr<Property> prop_lighting;
      std::shared_ptr<Property> prop_environment;

      std::shared_ptr<Property> prop_eye;
      std::shared_ptr<Property> prop_lookat;
      std::shared_ptr<Property> prop_up;

      std::shared_ptr<Property> prop_fov_x;
      std::shared_ptr<Property> prop_fov_y;

      std::shared_ptr<Property> prop_extent_x;
      std::shared_ptr<Property> prop_extent_y;

      std::shared_ptr<Property> prop_n_plane;
      std::shared_ptr<Property> prop_f_plane;

      std::shared_ptr<Property> prop_counter;

      std::shared_ptr<Property> prop_theta;
      std::shared_ptr<Property> prop_phi;
      std::shared_ptr<Property> prop_intensity;

      std::shared_ptr<Property> prop_inst;
      std::shared_ptr<Property> prop_trng;
      std::shared_ptr<Property> prop_vert;

      //std::shared_ptr<Property> prop_vertices0;
      //std::shared_ptr<Property> prop_vertices1;
      //std::shared_ptr<Property> prop_vertices2;
      //std::shared_ptr<Property> prop_vertices3;

      //std::shared_ptr<Property> prop_t_boxes;
      //std::shared_ptr<Property> prop_b_boxes;

      //std::shared_ptr<Property> prop_textures0;
      //std::shared_ptr<Property> prop_textures1;
      //std::shared_ptr<Property> prop_textures2;
      //std::shared_ptr<Property> prop_textures3;
      //std::shared_ptr<Property> prop_textures4;
      //std::shared_ptr<Property> prop_textures5;
      //std::shared_ptr<Property> prop_textures6;
      //std::shared_ptr<Property> prop_textures7;

      //std::shared_ptr<Property> prop_lightmaps;

      //std::shared_ptr<Property> prop_skybox;
      //std::shared_ptr<Property> prop_reflection_probe;

    public:
      Resource* color_target{}; // 10-10-10-2 - color (GI+occlusion / material)
      Resource* depth_target{}; // 32 - depth
      Resource* shadow_map{};

      Resource* gbuffer_0_target{}; // 8-8-8-8 - albedo / metallic
      Resource* gbuffer_1_target{}; // 8-8-8-8 - normal / smoothness

      Resource* screen_data{};
      Resource* camera_data{};
      Resource* shadow_data{};
      Resource* reflection_probe_data{};

      Resource& scene_buffer_vert;
      Resource& scene_buffer_trng;
      Resource& scene_buffer_inst;
      //Resource* scene_vertices0{};
      //Resource* scene_vertices1{};
      //Resource* scene_vertices2{};
      //Resource* scene_vertices3{};

      Resource& scene_array_aaam;
      Resource& scene_array_snno;
      Resource& scene_array_eeet;
      //Resource& scene_array_aaam;
      //Resource* scene_textures4{};
      //Resource* scene_textures5{};
      //Resource* scene_textures6{};
      //Resource* scene_textures7{};

      Resource& trace_buffer_inst;
      Resource& trace_buffer_tbox;
      Resource& trace_buffer_bbox;

      Resource& trace_buffer_vidx;
      Resource& trace_buffer_tidx;

      //Copies of original resources bacause of DX11 limitations
      Resource& trace_buffer_vert;
      Resource& trace_buffer_trng;
      Resource& trace_buffer_mlet;

      Resource& lightmaps_input;
      Resource& lightmaps_accum;
      Resource& lightmaps_final;

      Resource* reflection_probe{};

      Resource* screen_quad_vertices{};
      Resource* screen_quad_triangles{};

      Resource& skybox_cubemap;
      Resource& reflection_map;

      Resource* graphic_arguments{};
      Resource* compute_arguments{};

    public:
      uint32_t shadow_resolution{ 4096 };
      uint32_t reflection_probe_size{ 1024 };
      glm::f32vec3 light_position{ -0.605f, 3.515f, 0.387f };

    protected:
      void CreateColorTarget();
      void CreateDepthTarget();
      void CreateShadowMap();

      void CreateGBufferTarget0();
      void CreateGBufferTarget1();

      void CreateScreenData();
      void CreateCameraData();
      void CreateShadowData();

      void CreateScreenQuadVertices();
      void CreateScreenQuadTriangles();

      void CreateGraphicArguments();
      void CreateComputeArguments();

    protected:
      void DestroyColorTarget();
      void DestroyDepthTarget();
      void DestroyShadowMap();

      void DestroyGBufferTarget0();
      void DestroyGBufferTarget1();

      void DestroyScreenData();
      void DestroyCameraData();
      void DestroyShadowData();

      void DestroyScreenQuadVertices();
      void DestroyScreenQuadTriangles();

      void DestroyGraphicArguments();
      void DestroyComputeArguments();

    public:
      Scope(Core& core, const std::unique_ptr<Util>& util);
      void Resize();
      ~Scope();
    };
  }
}