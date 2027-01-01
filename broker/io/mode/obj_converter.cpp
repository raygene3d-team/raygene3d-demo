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
//#pragma once

#define TINYOBJLOADER_IMPLEMENTATION
#include <tinyobjloader/tiny_obj_loader.h>

//#define STB_IMAGE_IMPLEMENTATION
//#define STB_IMAGE_WRITE_IMPLEMENTATION
//#define STB_IMAGE_RESIZE_IMPLEMENTATION
#include <stb/stb_image.h>
#include <stb/stb_image_write.h>
#include <stb/stb_image_resize.h>

#define OBJ_TRIANGULATE
#include "obj_converter.h"

#include "../../../raygene3d-wrap/handle.h"

namespace RayGene3D
{
  namespace IO
  {
    void OBJConverter::Import()
    {
      tinyobj::attrib_t obj_attrib;
      std::vector<tinyobj::shape_t> obj_shapes;
      std::vector<tinyobj::material_t> obj_materials;

      std::string err, warn;
      BLAST_ASSERT(true == tinyobj::LoadObj(&obj_attrib, &obj_shapes, &obj_materials, &warn, &err, (scope.path_name + scope.file_name).c_str(), scope.path_name.c_str(), true));

      const auto texture_load_resize_fn = [](const std::string& path, const std::string& name,  uint32_t level)
      {
        int32_t src_extent_x = 0;
        int32_t src_extent_y = 0;
        int32_t src_channels = 0;
        using STBImageHandle = UniqueHandle<unsigned char*, stbi_image_free>;
        STBImageHandle src_data(stbi_load((path + name).c_str(), &src_extent_x, &src_extent_y, &src_channels, STBI_rgb_alpha));
        BLAST_ASSERT(src_data);

        auto dst_extent_x = 1u << (level - 1);
        auto dst_extent_y = 1u << (level - 1);
        auto dst_channels = 4;
        auto raw = Raw(sizeof(glm::u8vec4) * dst_extent_x * dst_extent_y);
        auto dst_data = reinterpret_cast<uint8_t*>(raw.AccessBytes().first);

        stbir_resize_uint8(src_data.get(), src_extent_x, src_extent_y, 0, dst_data, dst_extent_x, dst_extent_y, 0, dst_channels);


        for (uint32_t i = 0; i < dst_extent_x * dst_extent_y; ++i)
        {
          const auto r = dst_channels > 0 ? dst_data[i * dst_channels + 0] : 0; //0xFF;
          const auto g = dst_channels > 1 ? dst_data[i * dst_channels + 1] : r; //0xFF;
          const auto b = dst_channels > 2 ? dst_data[i * dst_channels + 2] : r; //0xFF;
          const auto a = dst_channels > 3 ? dst_data[i * dst_channels + 3] : r; //0xFF;
          raw.SetItem<glm::u8vec4>({ r, g, b, a }, i);
        }
        
        return raw;
      };

      const auto pos_data = std::pair{ reinterpret_cast<const uint8_t*>(obj_attrib.vertices.data()), uint32_t(obj_attrib.vertices.size()) };
      const auto pos_stride = 12;

      const auto nrm_data = std::pair{ reinterpret_cast<const uint8_t*>(obj_attrib.normals.data()), uint32_t(obj_attrib.normals.size()) };
      const auto nrm_stride = 12;

      const auto tc0_data = std::pair{ reinterpret_cast<const uint8_t*>(obj_attrib.texcoords.data()), uint32_t(obj_attrib.texcoords.size()) };
      const auto tc0_stride = 8;

      std::vector<std::string> texture_0_names;
      std::vector<std::string> texture_1_names;
      std::vector<std::string> texture_2_names;

      for (size_t i = 0; i < obj_shapes.size(); ++i)
      {
        const auto& obj_mesh = obj_shapes[i].mesh;

        std::unordered_map<int, std::vector<glm::uvec3>> material_id_map;
        for (size_t j = 0; j < obj_mesh.material_ids.size(); ++j)
        {
          const auto id = obj_mesh.material_ids[j];

          const auto& idx_0 = obj_mesh.indices[3 * j + 0];
          material_id_map[id].emplace_back(idx_0.vertex_index, idx_0.normal_index, idx_0.texcoord_index);
          const auto& idx_1 = obj_mesh.indices[3 * j + 1];
          material_id_map[id].emplace_back(idx_1.vertex_index, idx_1.normal_index, idx_1.texcoord_index);
          const auto& idx_2 = obj_mesh.indices[3 * j + 2];
          material_id_map[id].emplace_back(idx_2.vertex_index, idx_2.normal_index, idx_2.texcoord_index);
        }

        for (const auto& material_id : material_id_map)
        {
          const auto idx_count = uint32_t(material_id.second.size());
          const auto idx_align = 4u;

          const auto pos_idx_data = std::pair{ reinterpret_cast<const uint8_t*>(material_id.second.data()) + 0u, uint32_t(material_id.second.size()) };
          const auto pos_idx_stride = 3 * 4u;
          const auto nrm_idx_data = std::pair{ reinterpret_cast<const uint8_t*>(material_id.second.data()) + 4u, uint32_t(material_id.second.size()) };
          const auto nrm_idx_stride = 3 * 4u;
          const auto tc0_idx_data = std::pair{ reinterpret_cast<const uint8_t*>(material_id.second.data()) + 8u, uint32_t(material_id.second.size()) };
          const auto tc0_idx_stride = 3 * 4u;

          const auto rhs_transform = glm::fmat3x3(
           -1.0f, 0.0f, 0.0f,
            0.0f, 1.0f, 0.0f,
            0.0f, 0.0f, 1.0f
          );
          const auto nrm_transform = scope.conversion_rhs ? rhs_transform : glm::identity<glm::fmat3x3>();
          const auto pos_transform = nrm_transform * scope.position_scale;

          const auto flip_v_tranform = glm::fmat2x2(
            1.0f, 0.0f,
            0.0f,-1.0f
          );
          const auto tc0_transform = true ? flip_v_tranform : glm::identity<glm::fmat2x2>();
          const auto idx_order = scope.conversion_rhs ? glm::uvec3{ 0u, 2u, 1u } : glm::uvec3{ 0u, 1u, 2u };

          auto mesh = Mesh(idx_count, idx_align, idx_order,
            pos_data, pos_stride, pos_idx_data, pos_idx_stride, pos_transform,
            nrm_data, nrm_stride, nrm_idx_data, nrm_idx_stride, nrm_transform,
            tc0_data, tc0_stride, tc0_idx_data, tc0_idx_stride, tc0_transform,
            -1, -1, -1, -1,
            glm::zero<glm::f32vec4>(), glm::zero<glm::f32vec4>(), glm::zero<glm::f32vec4>(), glm::zero<glm::f32vec4>());

          if (mesh.vertices.empty() || mesh.triangles.empty()) continue;

          auto& material = mesh.material;
          if (material_id.first >= 0)
          {
            const auto& obj_material = obj_materials.at(material_id.first);
            material.material_param_0 = glm::vec4(obj_material.emission[0], obj_material.emission[1], obj_material.emission[2], obj_material.illum);
            material.material_param_1 = glm::vec4(obj_material.diffuse[0], obj_material.diffuse[1], obj_material.diffuse[2], obj_material.dissolve);
            material.material_param_2 = glm::vec4(obj_material.specular[0], obj_material.specular[1], obj_material.specular[2], obj_material.shininess);
            material.material_param_3 = glm::vec4(obj_material.transmittance[0], obj_material.transmittance[1], obj_material.transmittance[2], obj_material.ior);

            const auto tex_reindex_fn = [](std::vector<std::string>& tex_names, const std::string& tex_name)
            {
              if (tex_name.empty())
              {
                return -1;
              }

              const auto tex_iter = std::find_if(tex_names.cbegin(), tex_names.cend(), [&tex_name](const auto& name) { return tex_name == name; });
              const auto tex_index = tex_iter == tex_names.cend() ? int32_t(tex_names.size()) : int32_t(tex_iter - tex_names.cbegin());
              if (tex_index == tex_names.size())
              {
                tex_names.push_back(tex_name);
              }

              return tex_index;
            };

            const auto& texture_0_name = obj_material.diffuse_texname;
            material.aaam_texture_index = texture_0_name.empty() ? uint32_t(-1) : tex_reindex_fn(texture_0_names, texture_0_name);
            const auto& texture_1_name = obj_material.bump_texname;
            material.snno_texture_index = texture_1_name.empty() ? uint32_t(-1) : tex_reindex_fn(texture_1_names, texture_1_name);
            const auto& texture_2_name = obj_material.specular_texname;
            material.eeet_texture_index = texture_2_name.empty() ? uint32_t(-1) : tex_reindex_fn(texture_2_names, texture_2_name);

            if (obj_material.illum != 7) // glass material
            {
              material.material_param_3 = glm::vec4(0.0f, 0.0f, 0.0f, 1.0f);
            }
          }

          mesh_items.push_back(std::move(mesh));
        }
      }


      BuildGeometry();

      const auto extent = 1u << (scope.texture_level - 1);
      const auto load_textures = [&](TextureArrayLDR& array, const std::vector<std::string>& names)
      {
        if (names.empty()) return;
        array = TextureArrayLDR(FORMAT_R8G8B8A8_UNORM, extent, extent, names.size());
        for (size_t i = 0; i < names.size(); ++i)
          array.Set(i, 0, texture_load_resize_fn(scope.path_name, names[i], scope.texture_level).GetItems<glm::u8vec4>());
      };
      load_textures(scope.aaam_array, texture_0_names);
      load_textures(scope.snno_array, texture_1_names);
      load_textures(scope.eeet_array, texture_2_names);
    }

    void OBJConverter::Export()
    {
    }

    OBJConverter::OBJConverter(Scope& scope)
      : Mode(scope)
    {
    }

    OBJConverter::~OBJConverter()
    {
    }
  }
}