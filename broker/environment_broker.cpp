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
#include "environment_broker.h"

namespace RayGene3D
{
  const uint32_t EnvironmentBroker::levels;

  void EnvironmentBroker::BuildMaps()
  {
    const auto& prop_tree = wrap.GetUtil()->GetStorage()->GetTree();
    const auto& prop_environment = prop_tree->GetObjectItem("environment");

    path = prop_environment->GetObjectItem("path")->GetString();
    quality = prop_environment->GetObjectItem("quality")->GetUint();

    const auto mipmap = std::max(quality, levels);
    const auto extent = 1u << (int32_t(quality) - 1);

    auto pano_texture = TextureArrayHDR(FORMAT_R32G32B32A32_FLOAT, 2 * extent, extent, 1);
    pano_texture.Load(path.c_str(), 0);

    enum CUBEMAP_FACE
    {
      FACE_POSITIVE_X,
      FACE_NEGATIVE_X,
      FACE_POSITIVE_Y,
      FACE_NEGATIVE_Y,
      FACE_POSITIVE_Z,
      FACE_NEGATIVE_Z
    };

    const auto xyz_from_cube = [](const glm::f32vec2& uv, CUBEMAP_FACE face)
    {
      switch (face)
      {
      case FACE_POSITIVE_X:
        return glm::normalize(glm::f32vec3{ 1.0f,-(2.0f * uv[1] - 1.0f),-(2.0f * uv[0] - 1.0f) });
      case FACE_NEGATIVE_X:
        return glm::normalize(glm::f32vec3{-1.0f,-(2.0f * uv[1] - 1.0f), (2.0f * uv[0] - 1.0f) });
      case FACE_POSITIVE_Y:
        return glm::normalize(glm::f32vec3{ (2.0f * uv[0] - 1.0f), 1.0f, (2.0f * uv[1] - 1.0f) });
      case FACE_NEGATIVE_Y:
        return glm::normalize(glm::f32vec3{ (2.0f * uv[0] - 1.0f),-1.0f,-(2.0f * uv[1] - 1.0f) });
      case FACE_POSITIVE_Z:
        return glm::normalize(glm::f32vec3{ (2.0f * uv[0] - 1.0f),-(2.0f * uv[1] - 1.0f), 1.0f });
      case FACE_NEGATIVE_Z:
        return glm::normalize(glm::f32vec3{-(2.0f * uv[0] - 1.0f),-(2.0f * uv[1] - 1.0f),-1.0f });
      }

      return glm::f32vec3();
    };

    const auto pano_from_xyz = [](const glm::f32vec3& xyz)
    {
      const auto theta = std::atan2(xyz.x, xyz.z);
      const auto phi = std::asin(xyz.y);

      const auto u = 0.5f * (theta + glm::pi<float>()) / glm::pi<float>();
      const auto v = (glm::half_pi<float>() - phi) / glm::pi<float>();

      return glm::f32vec2(u, v);
    };

    auto cube_texture = TextureArrayHDR(FORMAT_R32G32B32A32_FLOAT, extent, extent, 6);   
    for (auto k = 0u; k < 6; ++k)
    {
      for (auto i = 0ull; i < size_t(extent * extent); ++i)
      {
        const auto cube_texel = glm::i32vec2(i % extent, i / extent);
        const auto cube_uv = glm::f32vec2((cube_texel.x + 0.5f) / extent, (cube_texel.y + 0.5f) / extent);
        const auto pano_uv = pano_from_xyz(xyz_from_cube(cube_uv, CUBEMAP_FACE(k)));
        const auto pano_texel = glm::i32vec2(pano_uv * glm::f32vec2(2 * extent, extent));

        cube_texture.Set(k, 0, { pano_texture.Get(0, 0, 2ull * extent * pano_texel.y + pano_texel.x).data(), 1 }, i);
      }
    }

    //for (auto k = 0u; k < 6; ++k)
    //{
    //    for (auto j = 0u; j < quality - 1; ++j)
    //    {            
    //        for (auto y = 0ull; y < size_t(extent >> j + 1); ++y)
    //        {
    //            for (auto x = 0ull; x < size_t(extent >> j + 1); ++x)
    //            {
    //                const auto value = glm::f32vec4(0.25f, 0.25f, 0.25f, 0.25f) * (
    //                    *cube_texture.Get(k, j, size_t(extent >> j) * (2 * y + 0) + 2 * x + 0).data() +
    //                    *cube_texture.Get(k, j, size_t(extent >> j) * (2 * y + 0) + 2 * x + 1).data() +
    //                    *cube_texture.Get(k, j, size_t(extent >> j) * (2 * y + 1) + 2 * x + 0).data() +
    //                    *cube_texture.Get(k, j, size_t(extent >> j) * (2 * y + 1) + 2 * x + 1).data());

    //                cube_texture.Set(k, j + 1, { &value, 1 }, size_t(extent >> j + 1) * y + x);
    //            }
    //        }
    //    }
    //}

    prop_tree->GetObjectItem("environment")->SetObjectItem("skybox_cubemap", cube_texture.Export());

    CreateSkyboxCubemap();
    CreateReflectionMap();


    for (auto i = 0u; i < levels; ++i)
    {
      CreateConstantData(i);
      CreateArgumentList(i);
    }


    for (auto i = 0u; i < levels; ++i)
    {
      CreatePass(i);
      CreateConfig(i);
      CreateBatch(i);
    }
  }

  void EnvironmentBroker::Use()
  {
    try
    {
      BuildMaps();
      for (auto& pass : passes) pass->SetEnabled(true);
      core.GetDevice().Use();
    }
    catch (...)
    {
      ReleaseWork();
      DestroyReflectionMap();
      DestroySkyboxCubemap();
      throw;
    }

    // Keep the two generated maps registered for subsequent rendering.
    ReleaseWork();
  }

  void EnvironmentBroker::ReleaseWork() noexcept
  {
    for (auto i = 0u; i < levels; ++i)
    {
      if (batches[i]) DestroyBatch(i);
      if (configs[i]) DestroyConfig(i);
      DestroyPass(i);
    }

    for (auto i = 0u; i < levels; ++i)
    {
      DestroyConstantData(i);
      DestroyArgumentList(i);
    }
  }

  void EnvironmentBroker::CreateReflectionMap()
  {
    const auto format = FORMAT_R16G16B16A16_FLOAT;
    const auto layers = 6u;
    const auto mipmap = levels;
    const auto size_x = 1u << (int32_t(levels) - 1);
    const auto size_y = 1u << (int32_t(levels) - 1);

    reflection_map = &core.GetDevice().CreateResource("environment_reflection_map",
      Resource::Tex2DDesc
      {
        Usage(USAGE_UNORDERED_ACCESS | USAGE_SHADER_RESOURCE),
        mipmap,
        layers,
        format,
        size_x,
        size_y,
      },
      Resource::Hint(Resource::HINT_CUBEMAP_IMAGE | Resource::HINT_LAYERED_IMAGE)
    );
  }

  void EnvironmentBroker::CreateSkyboxCubemap()
  {
    const auto& prop_tree = wrap.GetUtil()->GetStorage()->GetTree();
    const auto& prop_environment = prop_tree->GetObjectItem("environment");
    const auto& prop_skybox = prop_environment->GetObjectItem("skybox_cubemap");

    const auto format = Format(prop_skybox->GetObjectItem("format")->GetUint());
    const auto layers = prop_skybox->GetObjectItem("layers")->GetUint();
    const auto levels = prop_skybox->GetObjectItem("levels")->GetUint();
    const auto size_x = prop_skybox->GetObjectItem("size_x")->GetUint();
    const auto size_y = prop_skybox->GetObjectItem("size_y")->GetUint();
    const auto bytes = prop_skybox->GetObjectItem("binary")->GetRawBytes();

    skybox_cubemap = &core.GetDevice().CreateResource("environment_skybox_cubemap",
      Resource::Tex2DDesc
      {
        Usage(USAGE_SHADER_RESOURCE),
        levels,
        layers,
        format,
        size_x,
        size_y,
      },
      Resource::Hint(Resource::HINT_CUBEMAP_IMAGE | Resource::HINT_LAYERED_IMAGE),
      bytes
    );
  }

  void EnvironmentBroker::CreateConstantData(uint32_t level)
  {
    const auto constant = glm::u32vec4{ level, 1u << (int32_t(levels) - (1 + level)), 0u, 0u };
    
    const auto data = reinterpret_cast<const uint8_t*>(&constant);
    const auto count = 1u;
    const auto stride = sizeof(glm::u32vec4);
    const auto bytes = std::pair{ reinterpret_cast<const uint8_t*>(&constant), count * stride };

    std::pair<const uint8_t*, size_t> interops[] = {
      { data, count * stride },
    };

    constant_data[level] = &core.GetDevice().CreateResource("environment_constant_data_" + std::to_string(level),
      Resource::BufferDesc
      {
        Usage(USAGE_CONSTANT_DATA),
        stride,
        count,
      },
      Resource::Hint(Resource::HINT_UNKNOWN),
      bytes
    );
  }


  void EnvironmentBroker::CreateArgumentList(uint32_t level)
  {
    argument_list[level] = &core.GetDevice().CreateResource("environment_argument_list_" + std::to_string(level),
      Resource::BufferDesc
      {
        Usage(USAGE_ARGUMENT_LIST),
        sizeof(Batch::Graphic),
        1u,
      },
      Resource::Hint(Resource::Hint::HINT_DYNAMIC_BUFFER)
    );
  }


  void EnvironmentBroker::CreatePass(uint32_t level)
  {
    const auto size_x = 1u << (int32_t(levels) - (1 + level));
    const auto size_y = 1u << (int32_t(levels) - (1 + level));
    const auto layers = 1u;

    passes[level] = &core.GetDevice().CreatePass("environment_reflection_pass_" + std::to_string(level),
      Pass::TYPE_COMPUTE,
      size_x,
      size_y,
      layers,
      {},
      {}
    );
  }


  void EnvironmentBroker::CreateConfig(uint32_t level)
  {
    std::vector<std::pair<std::string, std::string>> defines;
    //defines.push_back({ "NORMAL_ENCODING_ALGORITHM", normal_encoding_method });

    configs[level] = &passes[level]->CreateConfig("environment_reflection_config_" + std::to_string(level),
      "./asset/shaders/", "render_3d_reflection_probe.hlsl",
      Config::Compilation(Config::COMPILATION_COMP),
      { defines.data(), defines.size() },
        {},
        {},
        {},
        {}
    );
  }


  void EnvironmentBroker::CreateBatch(uint32_t level)
  {
    auto& argument_view = argument_list[level]->CreateView("environment_argument_view_" + std::to_string(level),
      Usage(USAGE_ARGUMENT_LIST)
    );

    //const auto& ins_range = Range{ 0u, 6u };
    //const auto& vtx_range = Range{ 0u, 4u };
    //const auto& idx_range = Range{ 0u, 6u };
    const auto& grid_x = Range{ 0u, 1u << (int32_t(levels) - (1 + level)) };
    const auto& grid_y = Range{ 0u, 1u << (int32_t(levels) - (1 + level)) };
    const auto& grid_z = Range{ 0u, 1u };
    const auto& sb_offset = std::nullopt; // std::array<uint32_t, 4>{ 0u, 0u, 0u, 0u };
    const auto& push_data = std::nullopt;

    const auto entity = Batch::Entity{
      {},
      {},
      nullptr, //argument_view,
      grid_x,
      grid_y,
      grid_z,
      sb_offset,
      push_data
    };

    const Batch::Sampler samplers[] = {
      { Batch::Sampler::FILTERING_LINEAR, 0, Batch::Sampler::ADDRESSING_REPEAT, Batch::Sampler::COMPARISON_NEVER, {0.0f, 0.0f, 0.0f, 0.0f},-FLT_MAX, FLT_MAX, 0.0f },
    };

    auto& constant_view = constant_data[level]->CreateView("environment_argument_view_" + std::to_string(level),
      Usage(USAGE_CONSTANT_DATA)
    );

    const ViewBinding ub_views[] = {
      constant_view,
    };


    auto& skybox_ri_view = level == 0
      ? skybox_cubemap->CreateView("environment_skybox_view_" + std::to_string(level),
        Usage(USAGE_SHADER_RESOURCE),
        { 0u, 1u }, //{ uint32_t(std::min(0, int32_t(quality) - int32_t(1u))), 1u},
        { 0u, 6u },
        View::BIND_CUBEMAP_LAYER)
      : reflection_map->CreateView("environment_skybox_view_" + std::to_string(level),
        Usage(USAGE_SHADER_RESOURCE),
        { level - 1u, 1u }, //{ uint32_t(std::min(0, int32_t(quality) - int32_t(1u))), 1u},
        { 0u, 6u },
        View::BIND_CUBEMAP_LAYER);


    const ViewBinding ri_views[] = {
      skybox_ri_view,
    };

    auto& skybox_wi_view = reflection_map->CreateView("environment_skybox_view_" + std::to_string(level),
            Usage(USAGE_UNORDERED_ACCESS),
            { level, 1u }, //{ uint32_t(std::min(0, int32_t(quality) - int32_t(1u))), 1u},
            { 0u, 6u });


    const ViewBinding wi_views[] = {
      skybox_wi_view,
    };

    batches[level] = &configs[level]->CreateBatch("environment_reflection_batch_" + std::to_string(level),
      { &entity, 1u },
      { samplers, std::size(samplers) },
      { ub_views, std::size(ub_views) },
      {},
      { ri_views, std::size(ri_views) },
      { wi_views, std::size(wi_views) },
      {},
      {}
    );
  }

  void EnvironmentBroker::DestroyPass(uint32_t level)
  {
    if (passes[level]) core.GetDevice().DestroyPass(*passes[level]);
    passes[level] = nullptr;
  }

  void EnvironmentBroker::DestroyConfig(uint32_t level)
  {
    passes[level]->DestroyConfig(*configs[level]);
    configs[level] = nullptr;
  }

  void EnvironmentBroker::DestroyBatch(uint32_t level)
  {
    configs[level]->DestroyBatch(*batches[level]);
    batches[level] = nullptr;
  }

  void EnvironmentBroker::DestroySkyboxCubemap()
  {
    if (skybox_cubemap) core.GetDevice().DestroyResource(*skybox_cubemap);
    skybox_cubemap = nullptr;
  }

  void EnvironmentBroker::DestroyReflectionMap()
  {
    if (reflection_map) core.GetDevice().DestroyResource(*reflection_map);
    reflection_map = nullptr;
  }

  void EnvironmentBroker::DestroyConstantData(uint32_t level)
  {
    if (constant_data[level]) core.GetDevice().DestroyResource(*constant_data[level]);
    constant_data[level] = nullptr;
  }

  void EnvironmentBroker::DestroyArgumentList(uint32_t level)
  {
    if (argument_list[level]) core.GetDevice().DestroyResource(*argument_list[level]);
    argument_list[level] = nullptr;
  }

  EnvironmentBroker::EnvironmentBroker(Wrap& wrap)
    : Broker("environment_broker", wrap)
    , core(wrap.GetCore())
    , util(wrap.GetUtil())
  {}

  EnvironmentBroker::~EnvironmentBroker()
  {}
}