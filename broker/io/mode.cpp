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


#include "mode.h"
#include "../../raygene3d-wrap/handle.h"
#include <meshoptimizer.h>

namespace RayGene3D
{
  namespace IO
  {
    Mesh::Mesh(size_t idx_count, uint32_t idx_align, const glm::uvec3& idx_order,
      CByteData pos_data, uint32_t pos_stride, CByteData pos_idx_data, uint32_t pos_idx_stride, const glm::fmat4x4& pos_transform,
      CByteData nrm_data, uint32_t nrm_stride, CByteData nrm_idx_data, uint32_t nrm_idx_stride, const glm::fmat3x3& nrm_transform,
      CByteData tc0_data, uint32_t tc0_stride, CByteData tc0_idx_data, uint32_t tc0_idx_stride, const glm::fmat2x2& tc0_transform,
      uint32_t aaam_index, uint32_t snno_index, uint32_t eeet_index, uint32_t mask_index,
      const glm::f32vec4& param_0, const glm::f32vec4& param_1, const glm::f32vec4& param_2, const glm::f32vec4& param_3)
    {
      const auto create_vertex_fn = [idx_align,
        pos_transform, nrm_transform, tc0_transform,
        pos_data, pos_stride, pos_idx_data, pos_idx_stride,
        nrm_data, nrm_stride, nrm_idx_data, nrm_idx_stride,
        tc0_data, tc0_stride, tc0_idx_data, tc0_idx_stride]
        (size_t index)
        {
          const auto pos_idx =
            idx_align == 4 ? *(reinterpret_cast<const uint32_t*>(pos_idx_data.first + pos_idx_stride * index)) :
            idx_align == 2 ? *(reinterpret_cast<const uint16_t*>(pos_idx_data.first + pos_idx_stride * index)) :
            idx_align == 1 ? *(reinterpret_cast<const uint8_t*>(pos_idx_data.first + pos_idx_stride * index)) :
            -1;
          const auto pos_ptr = reinterpret_cast<const float*>(pos_data.first + pos_stride * pos_idx);
          const auto pos = glm::fvec3(pos_ptr[0], pos_ptr[1], pos_ptr[2]);

          const auto nrm_idx =
            idx_align == 4 ? *(reinterpret_cast<const uint32_t*>(nrm_idx_data.first + nrm_idx_stride * index)) :
            idx_align == 2 ? *(reinterpret_cast<const uint16_t*>(nrm_idx_data.first + nrm_idx_stride * index)) :
            idx_align == 1 ? *(reinterpret_cast<const uint8_t*>(nrm_idx_data.first + nrm_idx_stride * index)) :
            -1;
          const auto nrm_ptr = reinterpret_cast<const float*>(nrm_data.first + nrm_stride * nrm_idx);
          const auto nrm = glm::fvec3(nrm_ptr[0], nrm_ptr[1], nrm_ptr[2]);

          const auto tc0_idx =
            idx_align == 4 ? *(reinterpret_cast<const uint32_t*>(tc0_idx_data.first + tc0_idx_stride * index)) :
            idx_align == 2 ? *(reinterpret_cast<const uint16_t*>(tc0_idx_data.first + tc0_idx_stride * index)) :
            idx_align == 1 ? *(reinterpret_cast<const uint8_t*>(tc0_idx_data.first + tc0_idx_stride * index)) :
            -1;
          const auto tc0_ptr = reinterpret_cast<const float*>(tc0_data.first + tc0_stride * tc0_idx);
          const auto tc0 = glm::f32vec2(tc0_ptr[0], tc0_ptr[1]);

          Vertex vertex;

          vertex.pos = pos_transform * glm::f32vec4{ pos.x, pos.y, pos.z, 1.0f };
          vertex.nrm = nrm_transform * glm::f32vec3{ nrm.x, nrm.y, nrm.z };
          vertex.tc0 = tc0_transform * glm::f32vec2{ tc0.x, tc0.y };

          vertex.nrm = glm::normalize(vertex.nrm);

          return vertex;
        };

      const auto hash_vertex_fn =
        [](const Vertex& vertex)
        {
          const auto uref = reinterpret_cast<const glm::u32vec4*>(&vertex);

          auto hash = 0u;
          hash ^= std::hash<glm::u32vec4>()(uref[0]) + 0x9e3779b9 + (size_t(hash) << 6) + (hash >> 2);
          hash ^= std::hash<glm::u32vec4>()(uref[1]) + 0x9e3779b9 + (size_t(hash) << 6) + (hash >> 2);
          hash ^= std::hash<glm::u32vec4>()(uref[2]) + 0x9e3779b9 + (size_t(hash) << 6) + (hash >> 2);
          hash ^= std::hash<glm::u32vec4>()(uref[3]) + 0x9e3779b9 + (size_t(hash) << 6) + (hash >> 2);

          return hash;
        };

      const auto compare_vertex_fn = [](const Vertex& l, const Vertex& r) { return (memcmp(&l, &r, sizeof(Vertex)) == 0); };
      std::unordered_map<Vertex, uint32_t, decltype(hash_vertex_fn), decltype(compare_vertex_fn)> vertex_map(8, hash_vertex_fn, compare_vertex_fn);

      const auto remap_vertex_fn =
        [&vertex_map](std::vector<Vertex>& vertices, const Vertex& vertex)
        {
          const auto result = vertex_map.emplace(vertex, uint32_t(vertices.size()));
          if (result.second)
          {
            vertices.push_back(vertex);
          }
          return result.first->second;
        };

      for (size_t i = 0; i < idx_count / 3; ++i)
      {
        const auto vtx0 = create_vertex_fn(i * 3 + 0);

        const auto vtx1 = create_vertex_fn(i * 3 + 1);

        const auto vtx2 = create_vertex_fn(i * 3 + 2);

        const auto dp_10 = vtx1.pos - vtx0.pos;
        const auto dp_20 = vtx2.pos - vtx0.pos;
        const auto ng = glm::cross(dp_10, dp_20);
        if (glm::dot(ng, ng) == 0.0f) continue;

        Triangle triangle;

        triangle.idx[idx_order[0]] = remap_vertex_fn(vertices, vtx0);
        triangle.idx[idx_order[1]] = remap_vertex_fn(vertices, vtx1);
        triangle.idx[idx_order[2]] = remap_vertex_fn(vertices, vtx2);

        triangles.push_back(triangle);
      }

      material = { param_0, param_1, param_2, param_3, aaam_index, snno_index, eeet_index, mask_index };
    }


    Mode::Mode(Scope& scope)
      : scope(scope)
    {
    }

    Mode::~Mode()
    {
    }



    void Mode::CalculateTangents()
    {
      for (auto& mesh : mesh_items)
      {
        SMikkTSpaceInterface input = { 0 };

        input.m_getNumFaces = [](const SMikkTSpaceContext* ctx)
          {
            const auto mesh = reinterpret_cast<const Mesh*>(ctx->m_pUserData);
            return int32_t(mesh->triangles.size());
          };

        input.m_getNumVerticesOfFace = [](const SMikkTSpaceContext*, int) { return 3; };

        input.m_getPosition = [](const SMikkTSpaceContext* ctx, float fvPosOut[], int iFace, int iVert)
          {
            const auto mesh = reinterpret_cast<const Mesh*>(ctx->m_pUserData);
            const auto idx = mesh->triangles[iFace].idx[iVert];
            const auto& pos = mesh->vertices[idx].pos;
            fvPosOut[0] = pos.x;
            fvPosOut[1] = pos.y;
            fvPosOut[2] = pos.z;
          };

        input.m_getNormal = [](const SMikkTSpaceContext* ctx, float fvNormOut[], int iFace, int iVert)
          {
            const auto mesh = reinterpret_cast<const Mesh*>(ctx->m_pUserData);
            const auto idx = mesh->triangles[iFace].idx[iVert];
            const auto& nrm = mesh->vertices[idx].nrm;
            fvNormOut[0] = nrm.x;
            fvNormOut[1] = nrm.y;
            fvNormOut[2] = nrm.z;
          };

        input.m_getTexCoord = [](const SMikkTSpaceContext* ctx, float fvTexcOut[], int iFace, int iVert)
          {
            const auto mesh = reinterpret_cast<const Mesh*>(ctx->m_pUserData);
            const auto idx = mesh->triangles[iFace].idx[iVert];
            const auto& tc0 = mesh->vertices[idx].tc0;
            fvTexcOut[0] = tc0.x;
            fvTexcOut[1] = tc0.y;
          };

        input.m_setTSpaceBasic = [](const SMikkTSpaceContext* ctx, const float fvTangent[], float fSign, int iFace, int iVert)
          {
            auto mesh = reinterpret_cast<Mesh*>(ctx->m_pUserData);
            const auto idx = mesh->triangles[iFace].idx[iVert];
            auto& tng = mesh->vertices[idx].tng;
            tng.x = fvTangent[0];
            tng.y = fvTangent[1];
            tng.z = fvTangent[2];
            auto& sgn = mesh->vertices[idx].sgn;
            sgn = fSign;
          };

        SMikkTSpaceContext context = { 0 };
        context.m_pInterface = &input;
        context.m_pUserData = &mesh;

        BLAST_ASSERT(1 == genTangSpaceDefault(&context));
      }
    }

    void Mode::CalculateMeshlets()
    {
      static_assert(MESHOPTIMIZER_VERSION == 1030, "Review meshlet packing when changing meshoptimizer");
      static_assert(sizeof(Triangle) == 3 * sizeof(uint32_t));
      constexpr size_t vertex_limit = 64;
      constexpr size_t triangle_limit = 128;

      for (auto& mesh : mesh_items)
      {
        mesh.meshlets.clear();
        mesh.v_indices.clear();
        mesh.t_indices.clear();
        if (mesh.triangles.empty()) continue;

        const size_t index_count = mesh.triangles.size() * 3;
        auto* indices = reinterpret_cast<uint32_t*>(mesh.triangles.data());
        const auto* positions = &mesh.vertices.front().pos.x;
        meshopt_optimizeVertexCache(indices, indices, index_count, mesh.vertices.size());
        meshopt_optimizeOverdraw(indices, indices, index_count, positions, mesh.vertices.size(), sizeof(Vertex), 1.0f);
        meshopt_optimizeVertexFetch(mesh.vertices.data(), indices, index_count,
          mesh.vertices.data(), mesh.vertices.size(), sizeof(Vertex));

        // v1.3 uses tightly packed triangle bytes, with at most one byte per input index.
        std::vector<meshopt_Meshlet> clusters(meshopt_buildMeshletsBound(index_count, vertex_limit, triangle_limit));
        std::vector<uint32_t> vertices(index_count);
        std::vector<uint8_t> triangles(index_count);
        clusters.resize(meshopt_buildMeshlets(clusters.data(), vertices.data(), triangles.data(),
          indices, index_count, positions, mesh.vertices.size(), sizeof(Vertex), vertex_limit, triangle_limit, 0.0f));

        mesh.meshlets.reserve(clusters.size());
        mesh.t_indices.reserve(mesh.triangles.size());
        for (const auto& cluster : clusters)
        {
          auto* local = triangles.data() + cluster.triangle_offset;
          meshopt_optimizeMeshlet(vertices.data() + cluster.vertex_offset, local,
            cluster.triangle_count, cluster.vertex_count);

          // GPU offsets count packed uint32 triangles, not meshoptimizer's bytes.
          mesh.meshlets.push_back({ cluster.vertex_offset, cluster.vertex_count,
            static_cast<uint32_t>(mesh.t_indices.size()), cluster.triangle_count });
          for (size_t j = 0; j < cluster.triangle_count; ++j)
          {
            const auto* tri = local + 3 * j;
            mesh.t_indices.push_back(glm::packUint4x8(glm::u8vec4(tri[0], tri[1], tri[2], 255)));
          }
        }

        if (!clusters.empty())
        {
          const auto& last = clusters.back();
          mesh.v_indices.assign(vertices.begin(), vertices.begin() + last.vertex_offset + last.vertex_count);
        }
      }
    }

    void Mode::CalculateAtlas()
    {
      const uint32_t resolution = 2048;
      const float texel_density = 40.0;

      using XAtlasHandle = UniqueHandle<xatlas::Atlas*, xatlas::Destroy>;
      const XAtlasHandle atlas(xatlas::Create());
      if (!atlas) throw std::runtime_error("xatlas creation failed");

      for (auto& mesh : mesh_items)
      {
        xatlas::MeshDecl mesh_decl;
        mesh_decl.vertexCount = mesh.vertices.size();
        mesh_decl.vertexPositionData = &mesh.vertices.front().pos;
        mesh_decl.vertexPositionStride = uint32_t(sizeof(Vertex));
        mesh_decl.vertexNormalData = &mesh.vertices.front().nrm;
        mesh_decl.vertexNormalStride = uint32_t(sizeof(Vertex));
        mesh_decl.vertexUvData = &mesh.vertices.front().tc0;
        mesh_decl.vertexUvStride = uint32_t(sizeof(Vertex));
        mesh_decl.indexCount = mesh.triangles.size() * 3u;
        mesh_decl.indexData = mesh.triangles.data();
        mesh_decl.indexFormat = xatlas::IndexFormat::UInt32;
        const auto res = xatlas::AddMesh(atlas.get(), mesh_decl);
        if (res != xatlas::AddMeshError::Success) throw std::runtime_error(xatlas::StringForEnum(res));
      }

      xatlas::ChartOptions chartOptions;
      chartOptions.useInputMeshUvs = true;
      xatlas::ComputeCharts(atlas.get(), chartOptions);

      xatlas::PackOptions packOptions;
      packOptions.resolution = resolution;
      packOptions.texelsPerUnit = texel_density;
      xatlas::PackCharts(atlas.get(), packOptions);

      if (atlas->meshCount != mesh_items.size())
        throw std::runtime_error("atlas mesh count differs from source mesh count");

      std::vector<glm::u8vec4> colors(atlas->chartCount);
      for (auto& color : colors)
        color = glm::u8vec4{ rand() % 64 + 63, rand() % 64 + 63, rand() % 64 + 63, 255 };

      std::vector<Mesh> parts;
      parts.reserve(mesh_items.size());
      // Slot zero holds uncharted faces. Reuse both lookup tables across source meshes.
      std::vector<size_t> layers(size_t(atlas->atlasCount) + 1);
      std::vector<uint32_t> local;
      for (uint32_t i = 0; i < atlas->meshCount; ++i)
      {
        const auto& source = mesh_items[i];
        const auto& xmesh = atlas->meshes[i];
        if (xmesh.indexCount != source.triangles.size() * 3)
          throw std::runtime_error("atlas triangle count differs from source mesh");

        std::fill(layers.begin(), layers.end(), SIZE_MAX);
        local.assign(xmesh.vertexCount, UINT32_MAX);
        for (size_t face = 0; face < source.triangles.size(); ++face)
        {
          const auto* indices = xmesh.indexArray + 3 * face;
          if (indices[0] >= xmesh.vertexCount || indices[1] >= xmesh.vertexCount || indices[2] >= xmesh.vertexCount)
            throw std::out_of_range("atlas index exceeds vertex count");
          const auto layer = xmesh.vertexArray[indices[0]].atlasIndex;
          if (xmesh.vertexArray[indices[1]].atlasIndex != layer || xmesh.vertexArray[indices[2]].atlasIndex != layer)
            throw std::runtime_error("triangle spans multiple atlas layers");

          auto& part_index = layers.at(size_t(int64_t(layer) + 1));
          if (part_index == SIZE_MAX)
          {
            part_index = parts.size();
            parts.emplace_back(source.material, uint32_t(layer));
          }
          auto& part = parts[part_index];

          Triangle triangle;
          for (int corner = 0; corner < 3; ++corner)
          {
            const auto index = indices[corner];
            if (local[index] == UINT32_MAX)
            {
              const auto& xv = xmesh.vertexArray[index];
              auto vertex = source.vertices.at(xv.xref);
              vertex.tc1 = { xv.uv[0], xv.uv[1] };
              if (xv.chartIndex >= 0) vertex.col = colors.at(xv.chartIndex);
              local[index] = uint32_t(part.vertices.size());
              part.vertices.push_back(vertex);
              part.aabb_min = glm::min(part.aabb_min, vertex.pos);
              part.aabb_max = glm::max(part.aabb_max, vertex.pos);
            }
            triangle.idx[corner] = local[index];
          }
          part.triangles.push_back(triangle);
        }
      }
      mesh_items.swap(parts);
    }


    void Mode::BuildGeometry()
    {
      std::erase_if(mesh_items, [](const Mesh& mesh) { return mesh.triangles.empty(); });
      if (mesh_items.empty()) throw std::runtime_error("scene has no triangles");

      CalculateTangents();
      CalculateAtlas();
      CalculateMeshlets();
      CalculateBoxes();

      // StructureBuffer::Resize copies the entire buffer. Allocate once across all parts.
      scope.inst_buffer.Resize(mesh_items.size());
      for (size_t i = 0; i < mesh_items.size(); ++i)
      {
        const auto& mesh = mesh_items[i];
        auto& instance = scope.inst_buffer[i];
        instance.transform = glm::identity<glm::fmat3x4>();
        instance.index = uint32_t(i);
        instance.atlas = mesh.atlas;
        instance.aabb_min = mesh.aabb_min;
        instance.aabb_max = mesh.aabb_max;
        instance.aaam_layer = mesh.material.aaam_texture_index;
        instance.snno_layer = mesh.material.snno_texture_index;
        instance.eeet_layer = mesh.material.eeet_texture_index;
        instance.mask_layer = mesh.material.mask_texture_index;
        instance.fparam_0 = mesh.material.material_param_0;
        instance.fparam_1 = mesh.material.material_param_1;
        instance.fparam_2 = mesh.material.material_param_2;
        instance.fparam_3 = mesh.material.material_param_3;
      }

      const auto pack = [&](auto& buffer, auto items, auto offset, auto count)
      {
        size_t total = 0;
        for (size_t i = 0; i < mesh_items.size(); ++i)
        {
          const auto size = (mesh_items[i].*items).size();
          if (size > UINT32_MAX - total) throw std::length_error("geometry exceeds 32-bit offsets");
          scope.inst_buffer[i].*offset = uint32_t(total);
          scope.inst_buffer[i].*count = uint32_t(size);
          total += size;
        }
        buffer.Resize(total);
        for (size_t i = 0; i < mesh_items.size(); ++i)
        {
          const auto& data = mesh_items[i].*items;
          buffer.Set({ data.data(), data.size() }, scope.inst_buffer[i].*offset);
        }
      };
      pack(scope.vert_buffer, &Mesh::vertices, &Instance::vert_offset, &Instance::vert_count);
      pack(scope.trng_buffer, &Mesh::triangles, &Instance::trng_offset, &Instance::trng_count);
      pack(scope.mlet_buffer, &Mesh::meshlets, &Instance::mlet_offset, &Instance::mlet_count);
      pack(scope.bbox_buffer, &Mesh::boxes, &Instance::bbox_offset, &Instance::bbox_count);
      pack(scope.vidx_buffer, &Mesh::v_indices, &Instance::vidx_offset, &Instance::vidx_count);
      pack(scope.tidx_buffer, &Mesh::t_indices, &Instance::tidx_offset, &Instance::tidx_count);
      scope.tbox_buffer.Resize(boxes.size());
      scope.tbox_buffer.Set({ boxes.data(), boxes.size() });
    }


    void static RecursiveBuild(std::vector<Box>& leaves, size_t begin, size_t end, std::vector<Box>& nodes, uint32_t depth)
    {
      Box node;

      for (size_t i = begin; i < end; ++i)
      {
        const auto& leaf = leaves[i];

        node.min = glm::min(node.min, leaf.min);
        node.max = glm::max(node.max, leaf.max);
      }

      const auto node_center = 0.5f * (node.max + node.min);
      const auto node_extent = 0.5f * (node.max - node.min);
      const auto node_area = 4.0f * std::abs(node_extent.x * node_extent.y + node_extent.y * node_extent.z + node_extent.z * node_extent.x);

      node.offset = begin;
      node.count = 2 * (end - begin) - 1;
      nodes.emplace_back(node);

      if (end - begin > 1)
      {
        Box area;

        for (size_t i = begin; i < end; ++i)
        {
          const auto& leaf = leaves[i];

          const auto leaf_center = 0.5f * (leaf.max + leaf.min);
          const auto leaf_extent = 0.5f * (leaf.max - leaf.min);

          area.min = glm::min(area.min, leaf_center);
          area.max = glm::max(area.max, leaf_center);
        }

        const auto area_center = 0.5f * (area.max + area.min);
        const auto area_extent = 0.5f * (area.max - area.min);

        const auto area_norm = ((area_extent.y > area_extent.x) || (area_extent.z > area_extent.x)) ? area_extent.z > area_extent.y ? area_extent.z : area_extent.y : area_extent.x;
        const auto axis = /* (depth + 0) % 3; */ ((area_extent.y > area_extent.x) || (area_extent.z > area_extent.x)) ? area_extent.z > area_extent.y ? 2 : 1 : 0;
        //nodes[nodes.size() - 1].flags = axis;

        std::stable_sort(&leaves[begin], &leaves[end - 1] + 1, [axis](const Box& a, const Box& b)
          {
            return (a.max[axis] + a.min[axis]) > (b.max[axis] + b.min[axis]);
          });
        auto median = (begin + end) / 2;


        bool use_sah = true;
        if (use_sah && (end - begin > 2))
        {
          constexpr auto bucket_count = 16;
          const auto bucket_stride = (leaves[end - 1].count - leaves[begin].count) / bucket_count + 1;

          std::array<Box, bucket_count> bucket_array;
          for (size_t i = begin; i < end; ++i)
          {
            const auto& leaf = leaves[i];

            const auto leaf_center = 0.5f * (leaf.max + leaf.min);
            const auto leaf_extent = 0.5f * (leaf.max - leaf.min);

            const auto leaf_norm = 0.5f * (leaf_center - area.min) / area_extent;
            const auto leaf_index = int(leaf_norm[axis] * bucket_count);
            auto& leaf_bucket = bucket_array[std::max(0, std::min(bucket_count - 1, leaf_index))];

            leaf_bucket.count += 1;
            leaf_bucket.min = glm::min(leaf_bucket.min, leaf.min);
            leaf_bucket.max = glm::max(leaf_bucket.max, leaf.max);
          }

          std::array<float, bucket_count - 1> cost_array;
          for (size_t i = 0; i < cost_array.size(); ++i)
          {
            Box box0;
            for (size_t j = 0; j <= i; ++j)
            {
              const auto& bucket = bucket_array[j];
              box0.min = glm::min(box0.min, bucket.min);
              box0.max = glm::max(box0.max, bucket.max);
              box0.count += bucket.count;
            }
            const auto extent0 = 0.5f * (box0.max - box0.min);
            const auto area0 = std::min(FLT_MAX, 4.0f * std::abs(extent0.x * extent0.y + extent0.y * extent0.z + extent0.z * extent0.x));

            Box box1;
            for (size_t j = i + 1; j < cost_array.size(); ++j)
            {
              const auto& bucket = bucket_array[j];
              box1.min = glm::min(box1.min, bucket.min);
              box1.max = glm::max(box1.max, bucket.max);
              box1.count += bucket.count;
            }
            const auto extent1 = 0.5f * (box1.max - box1.min);
            const auto area1 = std::min(FLT_MAX, 4.0f * std::abs(extent1.x * extent1.y + extent1.y * extent1.z + extent1.z * extent1.x));

            cost_array[i] = 1.0f + (box0.count * area0 + box1.count * area1) / node_area;
          }

          const auto median_index = std::distance(cost_array.begin(), std::min_element(cost_array.begin(), cost_array.end()));

          if (cost_array[median_index] < end - begin)
          {
            const auto median_leaf = std::stable_partition(&leaves[begin], &leaves[end - 1] + 1, [&](const Box& leaf)
              {
                const auto leaf_center = 0.5f * (leaf.max + leaf.min);
                const auto leaf_extent = 0.5f * (leaf.max - leaf.min);

                const auto leaf_norm = 0.5f * (leaf_center - area.min) / area_extent;
                const auto leaf_index = int(leaf_norm[axis] * bucket_count);

                return leaf_index > median_index;
              });
            median = size_t(median_leaf - &leaves[0]);
          }
        }

        RecursiveBuild(leaves, begin, median, nodes, depth + 1);
        RecursiveBuild(leaves, median, end, nodes, depth + 1);
      }
    }

    void Mode::CalculateBoxes()
    {
      for (auto& mesh : mesh_items)
      {
        std::vector<Box> triangle_leaves(mesh.triangles.size());
        for (size_t j = 0; j < triangle_leaves.size(); ++j)
        {
          const auto& triangle = mesh.triangles[j];
          const auto& vertex0 = mesh.vertices[triangle.idx[0]];
          const auto& vertex1 = mesh.vertices[triangle.idx[1]];
          const auto& vertex2 = mesh.vertices[triangle.idx[2]];

          auto& leaf = triangle_leaves[j];
          leaf.offset = j;
          leaf.count = 1;
          leaf.min = glm::min(vertex0.pos, glm::min(vertex1.pos, vertex2.pos));
          leaf.max = glm::max(vertex0.pos, glm::max(vertex1.pos, vertex2.pos));
        }

        std::vector<Box> nodes;
        RecursiveBuild(triangle_leaves, 0u, triangle_leaves.size(), nodes, 0);

        uint32_t counter = 0;
        for (uint32_t j = 0; j < nodes.size(); ++j)
        {
          auto& node = nodes[j];
          if (node.count > 1) continue;

          node.offset = triangle_leaves[node.offset].offset;
          ++counter;
        }
        BLAST_ASSERT(counter == triangle_leaves.size());

        for (auto& node : nodes)
        {
          if (node.count == 1)
          {
            const auto& triangle = mesh.triangles[node.offset];
            const auto& vertex0 = mesh.vertices[triangle.idx[0]];
            const auto& vertex1 = mesh.vertices[triangle.idx[1]];
            const auto& vertex2 = mesh.vertices[triangle.idx[2]];

            auto center = (vertex0.pos + vertex1.pos + vertex2.pos) / 3.0f;
            center.x = glm::unpackHalf2x16(glm::packHalf2x16(glm::f32vec2(center.x, center.x))).x;
            center.y = glm::unpackHalf2x16(glm::packHalf2x16(glm::f32vec2(center.y, center.y))).x;
            center.z = glm::unpackHalf2x16(glm::packHalf2x16(glm::f32vec2(center.z, center.z))).x;

            const auto delta0 = (vertex0.pos - center);
            const auto delta1 = (vertex1.pos - center);
            const auto delta2 = (vertex2.pos - center);

            glm::uvec3 packed_min;
            packed_min.x = glm::packHalf2x16(glm::f32vec2(center.x, delta0.x));
            packed_min.y = glm::packHalf2x16(glm::f32vec2(center.y, delta0.y));
            packed_min.z = glm::packHalf2x16(glm::f32vec2(center.z, delta0.z));
            memcpy(&node.min, &packed_min, 3 * sizeof(uint32_t));

            glm::uvec3 packed_max;
            packed_max.x = glm::packHalf2x16(glm::f32vec2(delta1.x, delta2.x));
            packed_max.y = glm::packHalf2x16(glm::f32vec2(delta1.y, delta2.y));
            packed_max.z = glm::packHalf2x16(glm::f32vec2(delta1.z, delta2.z));
            memcpy(&node.max, &packed_max, 3 * sizeof(uint32_t));
          }
        }
        std::swap(mesh.boxes, nodes);
      }



      std::vector<Box> instance_leaves(mesh_items.size());
      for (size_t i = 0; i < instance_leaves.size(); ++i)
      {
        const auto& mesh = mesh_items[i];

        auto& leaf = instance_leaves[i];
        leaf.offset = i;
        leaf.count = 1;
        leaf.min = mesh.aabb_min;
        leaf.max = mesh.aabb_max;
      }

      std::vector<Box> nodes;
      RecursiveBuild(instance_leaves, 0, instance_leaves.size(), nodes, 0);

      uint32_t counter = 0;
      for (uint32_t i = 0; i < nodes.size(); ++i)
      {
        auto& node = nodes[i];
        if (node.count > 1) continue;

        node.offset = instance_leaves[node.offset].offset;
        ++counter;
      }
      BLAST_ASSERT(counter == instance_leaves.size());

        for (auto& node : nodes)
        {
          if (node.count == 1)
          {
            const auto center = 0.5f * (node.max + node.min);
            const auto extent = 0.5f * (node.max - node.min);

            glm::uvec3 packed_min;
            packed_min.x = glm::packHalf2x16(glm::f32vec2(center.x, extent.x));
            packed_min.y = glm::packHalf2x16(glm::f32vec2(center.y, extent.y));
            packed_min.z = glm::packHalf2x16(glm::f32vec2(center.z, extent.z));
            memcpy(&node.min, &packed_min, 3 * sizeof(uint32_t));

            glm::uvec3 packed_max;
            packed_max.x = glm::packHalf2x16(glm::f32vec2(extent.x, center.x));
            packed_max.y = glm::packHalf2x16(glm::f32vec2(extent.y, center.y));
            packed_max.z = glm::packHalf2x16(glm::f32vec2(extent.z, center.z));
            memcpy(&node.max, &packed_max, 3 * sizeof(uint32_t));
          }
        }

      std::swap(boxes, nodes);
    }
  }
}
