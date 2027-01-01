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

#include "scope.h"
#include <bit>

namespace RayGene3D
{
  namespace Lightmap
  {
    void Scope::CreateScreenData()
    {
      screen_data = &core.GetDevice().CreateResource("lightmap_screen_data",
        Resource::BufferDesc
        {
          Usage(USAGE_CONSTANT_DATA),
          uint32_t(sizeof(Screen)),
          1,
        },
        Resource::Hint(Resource::HINT_DYNAMIC_BUFFER)
        );
    }

    void Scope::CreateLightmapsInput(std::span<const Instance> instances)
    {
      const auto size_x = prop_atlas_size_x->GetUint();
      const auto size_y = prop_atlas_size_y->GetUint();
      const auto layers = prop_atlas_layers->GetUint();
      lightmaps_input = &core.GetDevice().CreateResource("lightmaps_input",
        Resource::Tex2DDesc{ Usage(USAGE_RENDER_TARGET | USAGE_SHADER_RESOURCE), 1u, layers,
          FORMAT_R32G32B32A32_UINT, size_x, size_y }, Resource::HINT_LAYERED_IMAGE);

      auto& vertices = scene_buffer_vert.CreateView("lightmap_input_tc1", USAGE_VERTEX_ARRAY);
      auto& triangles = scene_buffer_trng.CreateView("lightmap_input_faces", USAGE_INDEX_ARRAY);
      std::vector<std::vector<Batch::Entity>> draws(layers);
      for (size_t i = 0; i < instances.size(); ++i)
      {
        const auto& instance = instances[i];
        if (instance.atlas >= layers || !instance.trng_count) continue;
        if (i > UINT32_MAX / sizeof(Instance)) throw std::length_error("lightmap instance offset exceeds 32 bits");

        draws[instance.atlas].push_back({
          { vertices }, { triangles }, nullptr,
          { 0, 1 },
          { instance.vert_offset, instance.vert_count },
          { size_t(instance.trng_offset) * 3, size_t(instance.trng_count) * 3 },
          std::array<uint32_t, 4>{ uint32_t(i * sizeof(Instance)), 0, 0, 0 }
        });
      }

      input_passes.reserve(layers);
      for (uint32_t layer = 0; layer < layers; ++layer)
      {
        auto& pass = CreateInputPass(layer);
        input_passes.push_back(&pass);
        if (!draws[layer].empty()) CreateInputBatch(CreateInputConfig(pass, layer), layer, draws[layer]);
      }
    }

    Pass& Scope::CreateInputPass(uint32_t layer)
    {
      auto& target = lightmaps_input->CreateView("lightmap_input_target_" + std::to_string(layer),
        USAGE_RENDER_TARGET, { 0, 1 }, { layer, 1 });
      // The tracing shader skips texels with invalid instance and primitive IDs.
      constexpr float invalid_id = std::bit_cast<float>(UINT32_MAX);
      const Pass::RTAttachment attachment{ target, std::array<float, 4>{ invalid_id, invalid_id, 0.f, 0.f } };
      return core.GetDevice().CreatePass("lightmap_input_pass_" + std::to_string(layer),
        Pass::TYPE_GRAPHIC, prop_atlas_size_x->GetUint(), prop_atlas_size_y->GetUint(), 1,
        { &attachment, 1 }, {});
    }

    Config& Scope::CreateInputConfig(Pass& pass, uint32_t layer)
    {
      const auto width = prop_atlas_size_x->GetUint();
      const auto height = prop_atlas_size_y->GetUint();
      const auto suffix = std::to_string(layer);
      const auto stages = Config::Compilation(Config::COMPILATION_VERT | Config::COMPILATION_FRAG);
      const Config::IAState ia{ Config::TOPOLOGY_TRIANGLELIST, Config::INDEXER_32_BIT,
        { { 0, offsetof(Vertex, tc1), sizeof(Vertex), FORMAT_R32G32_FLOAT, false } } };
      const Config::RCState rc{ Config::FILL_SOLID, Config::CULL_NONE,
        { { 0.f, 0.f, float(width), float(height), 0.f, 1.f } } };
      const Config::DSState ds{ false, false, Config::COMPARISON_ALWAYS };
      const Config::OMState om{ false, { Config::Blend{} } };

      const std::pair<std::string, std::string> defines[] = {
        { "ATLAS_WIDTH", std::to_string(width) }, { "ATLAS_HEIGHT", std::to_string(height) }
      };
      return pass.CreateConfig("lightmap_input_config_" + suffix,
        "./asset/shaders/", "lightmap_geom_raster.hlsl", stages, { defines, std::size(defines) }, ia, rc, ds, om);
    }

    void Scope::CreateInputBatch(Config& config, uint32_t layer, const std::vector<Batch::Entity>& entities)
    {
      const ViewBinding instances[] = {
        scene_buffer_inst.CreateView("lightmap_input_instances", USAGE_CONSTANT_DATA, { 0, sizeof(Instance) })
      };
      const ViewBinding geometry[] = {
        trace_buffer_trng.CreateView("lightmap_input_triangles", USAGE_SHADER_RESOURCE),
        trace_buffer_vert.CreateView("lightmap_input_vertices", USAGE_SHADER_RESOURCE)
      };
      config.CreateBatch("lightmap_input_batch_" + std::to_string(layer),
        { entities.data(), entities.size() }, {}, {}, { instances, std::size(instances) },
        {}, {}, { geometry, std::size(geometry) }, {});
    }

    void Scope::SetInputEnabled(bool enabled)
    {
      for (auto* pass : input_passes) pass->SetEnabled(enabled);
    }

    void Scope::CreateLightmapsAccum()
    {
      const auto format = FORMAT_R32G32B32A32_FLOAT;
      const auto size_x = prop_atlas_size_x->GetUint();
      const auto size_y = prop_atlas_size_y->GetUint();
      const auto layers = prop_atlas_layers->GetUint();
      const auto mipmap = 1u;

      const auto raw = Raw(size_x * size_y * layers, glm::zero<glm::f32vec4>());

      lightmaps_accum = &core.GetDevice().CreateResource("lightmaps_accum",
        Resource::Tex2DDesc
        {
          Usage(USAGE_UNORDERED_ACCESS | USAGE_SHADER_RESOURCE),
          mipmap,
          layers,
          format,
          size_x,
          size_y,
        },
        Resource::Hint(Resource::HINT_LAYERED_IMAGE),
        raw.GetBytes());
    }

    void Scope::CreateLightmapsFinal()
    {
      const auto format = FORMAT_R32G32B32A32_FLOAT;
      const auto size_x = prop_atlas_size_x->GetUint();
      const auto size_y = prop_atlas_size_y->GetUint();
      const auto layers = prop_atlas_layers->GetUint();
      const auto mipmap = 1u;

      const auto raw = Raw(size_x * size_y * layers, glm::zero<glm::f32vec4>());

      lightmaps_final = &core.GetDevice().CreateResource("lightmaps_final",
        Resource::Tex2DDesc
        {
          Usage(USAGE_UNORDERED_ACCESS | USAGE_SHADER_RESOURCE),
          mipmap,
          layers,
          format,
          size_x,
          size_y,
        },
        Resource::Hint(Resource::HINT_LAYERED_IMAGE),
        raw.GetBytes());
    }

    void Scope::DestroyScreenData()
    {
      if (screen_data) core.GetDevice().DestroyResource(*screen_data);
      screen_data = nullptr;
    }

    void Scope::DestroyLightmapsInput()
    {
      // Passes own their configs and batches. Release all views before their resources.
      for (auto* pass : input_passes) core.GetDevice().DestroyPass(*pass);
      input_passes.clear();
      if (lightmaps_input) core.GetDevice().DestroyResource(*lightmaps_input);
      lightmaps_input = nullptr;
    }

    void Scope::DestroyLightmapsAccum()
    {
      if (lightmaps_accum) core.GetDevice().DestroyResource(*lightmaps_accum);
      lightmaps_accum = nullptr;
    }

    void Scope::DestroyLightmapsFinal()
    {
      if (lightmaps_final) core.GetDevice().DestroyResource(*lightmaps_final);
      lightmaps_final = nullptr;
    }

    Scope::Scope(Core& core, const std::unique_ptr<Util>& util)
      : core(core)
      , scene_buffer_inst(core.GetDevice().ObtainResource("scene_buffer_inst"))
      , scene_buffer_trng(core.GetDevice().ObtainResource("scene_buffer_trng"))
      , scene_buffer_vert(core.GetDevice().ObtainResource("scene_buffer_vert"))
      , scene_array_aaam(core.GetDevice().ObtainResource("scene_array_aaam"))
      , scene_array_snno(core.GetDevice().ObtainResource("scene_array_snno"))
      , scene_array_eeet(core.GetDevice().ObtainResource("scene_array_eeet"))
      , trace_buffer_tbox(core.GetDevice().ObtainResource("trace_buffer_tbox"))
      , trace_buffer_bbox(core.GetDevice().ObtainResource("trace_buffer_bbox"))
      , trace_buffer_inst(core.GetDevice().ObtainResource("trace_buffer_inst"))
      , trace_buffer_trng(core.GetDevice().ObtainResource("trace_buffer_trng"))
      , trace_buffer_vert(core.GetDevice().ObtainResource("trace_buffer_vert"))
    {
      const auto& tree = util->GetStorage()->GetTree();
      const auto illumination = tree->GetObjectItem("illumination");
      prop_atlas_size_x = illumination->GetObjectItem("quality");
      prop_atlas_size_y = prop_atlas_size_x;
      prop_atlas_layers = illumination->GetObjectItem("limit");
      const auto instances = tree->GetObjectItem("scene")->GetObjectItem("buffer_inst")->GetObjectItem("binary");

      Device::RegistrationGuard registrations(core.GetDevice());
      CreateScreenData();

      CreateLightmapsInput(instances->GetRawItems<Instance>());
      CreateLightmapsAccum();
      CreateLightmapsFinal();

    }

    Scope::~Scope()
    {
      DestroyLightmapsInput();
      DestroyLightmapsAccum();
      DestroyLightmapsFinal();

      DestroyScreenData();
    }
  }
}
