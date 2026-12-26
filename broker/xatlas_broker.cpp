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
#include "xatlas_broker.h"

#include <xatlas/xatlas.h>


namespace RayGene3D
{
  void XAtlasBroker::Initialize()
  {
  }

  void XAtlasBroker::Use()
  {
    //if (prop_maps->GetBool() == false) return;

    const auto ins_array = prop_inst->GetObjectItem("binary")->GetRawItems<Instance>();
    const auto trg_array = prop_trng->GetObjectItem("binary")->GetRawItems<Triangle>();
    const auto vrt_array = prop_vert->GetObjectItem("binary")->GetRawItems<Vertex>();
    if (ins_array.size() > UINT32_MAX)
      throw std::length_error("too many instances for atlas");

    const std::unique_ptr<xatlas::Atlas, decltype(&xatlas::Destroy)> atlas(xatlas::Create(), xatlas::Destroy);

    for (const auto& instance : ins_array)
    {
      if (instance.vert_offset > vrt_array.size() || instance.vert_count > vrt_array.size() - instance.vert_offset ||
          instance.trng_offset > trg_array.size() || instance.trng_count > trg_array.size() - instance.trng_offset)
        throw std::out_of_range("atlas instance exceeds source buffer");
      if (instance.trng_count > UINT32_MAX / 3)
        throw std::length_error("too many indices for atlas mesh");

      const auto vertices = vrt_array.subspan(instance.vert_offset, instance.vert_count);
      const auto triangles = trg_array.subspan(instance.trng_offset, instance.trng_count);
      if (vertices.empty() || triangles.empty())
        throw std::invalid_argument("empty atlas mesh");

      xatlas::MeshDecl mesh_decl;
      mesh_decl.vertexCount = instance.vert_count;
      mesh_decl.vertexPositionData = &vertices.front().pos;
      mesh_decl.vertexPositionStride = uint32_t(sizeof(Vertex));
      mesh_decl.vertexNormalData = &vertices.front().nrm;
      mesh_decl.vertexNormalStride = uint32_t(sizeof(Vertex));
      mesh_decl.vertexUvData = &vertices.front().tc0;
      mesh_decl.vertexUvStride = uint32_t(sizeof(Vertex));
      mesh_decl.indexCount = instance.trng_count * 3u;
      mesh_decl.indexData = triangles.data();
      mesh_decl.indexFormat = xatlas::IndexFormat::UInt32;
      const auto res = xatlas::AddMesh(atlas.get(), mesh_decl);
      if (res != xatlas::AddMeshError::Success)
        throw std::runtime_error("failed to add atlas mesh");

      //xatlas::UvMeshDecl uv_mesh_decl;
      //uv_mesh_decl.vertexCount = vertex_count;
      //uv_mesh_decl.vertexStride = vertex_stride;
      //uv_mesh_decl.vertexUvData = vertex_data + 48;
      //uv_mesh_decl.indexCount = index_count;
      //uv_mesh_decl.indexData = index_data;
      //uv_mesh_decl.indexFormat = index_format;
      //uv_mesh_decl.indexOffset = 0;
      //BLAST_ASSERT(xatlas::AddMeshError::Success == xatlas::AddUvMesh(atlas.get(), uv_mesh_decl));
    }

    xatlas::ChartOptions chartOptions;
    chartOptions.useInputMeshUvs = true;
    xatlas::ComputeCharts(atlas.get(), chartOptions);

    xatlas::PackOptions packOptions;
    packOptions.resolution = prop_quality->GetUint();
    packOptions.texelsPerUnit = prop_density->GetReal();
    xatlas::PackCharts(atlas.get(), packOptions);

    if (atlas->meshCount != ins_array.size())
      throw std::runtime_error("atlas mesh count differs from instance count");

    auto updated_vrt_count = 0u;
    auto updated_trg_count = 0u;
    auto updated_ins_count = 0u;
    for (uint32_t i = 0; i < atlas->meshCount; i++)
    {
      const auto& mesh = atlas->meshes[i];

      if (mesh.indexCount % 3 || mesh.indexCount / 3 > ins_array[i].trng_count)
        throw std::out_of_range("atlas triangle count exceeds source mesh");
      if (mesh.vertexCount > UINT32_MAX - updated_vrt_count || mesh.indexCount / 3 > UINT32_MAX - updated_trg_count)
        throw std::length_error("atlas output exceeds 32-bit offsets");
      updated_vrt_count += mesh.vertexCount;
      updated_trg_count += mesh.indexCount / 3;
      updated_ins_count += 1u;
    }

    const auto updated_prop_vrt = std::shared_ptr<Property>(new Property(Property::TYPE_RAW));
    updated_prop_vrt->AllocateRaw(updated_vrt_count * sizeof(Vertex));

    const auto updated_prop_trg = std::shared_ptr<Property>(new Property(Property::TYPE_RAW));
    updated_prop_trg->AllocateRaw(updated_trg_count * sizeof(Triangle));

    const auto updated_prop_ins = std::shared_ptr<Property>(new Property(Property::TYPE_RAW));
    updated_prop_ins->AllocateRaw(updated_ins_count * sizeof(Instance));

    auto updated_vrt_offset = 0u;
    auto updated_trg_offset = 0u;
    for (uint32_t i = 0; i < atlas->meshCount; ++i)
    {
      const auto& mesh = atlas->meshes[i];

      for (uint32_t j = 0; j < mesh.vertexCount; j++)
      {
        const auto& vertex = mesh.vertexArray[j];

        if (vertex.xref >= ins_array[i].vert_count)
          throw std::out_of_range("atlas vertex exceeds source mesh");
        auto updated_vrt = vrt_array[size_t(ins_array[i].vert_offset) + vertex.xref];
        updated_vrt.msk = vertex.atlasIndex;
        updated_vrt.tc1 = { vertex.uv[0] / atlas->width, vertex.uv[1] / atlas->height };
        updated_prop_vrt->SetRawItem(updated_vrt, size_t(updated_vrt_offset) + j);
      }

      for (uint32_t j = 0; j < mesh.indexCount / 3; j++)
      {
        const auto idx0 = mesh.indexArray[j * 3 + 0];
        const auto idx1 = mesh.indexArray[j * 3 + 1];
        const auto idx2 = mesh.indexArray[j * 3 + 2];

        auto updated_trg = trg_array[size_t(ins_array[i].trng_offset) + j];
        updated_trg.idx = { idx0, idx1, idx2 };
        updated_prop_trg->SetRawItem(updated_trg, size_t(updated_trg_offset) + j);
      }

      for (uint32_t j = 0; j < mesh.chartCount; ++j)
      {
        const auto& chart = mesh.chartArray[j];

        const auto color = glm::u8vec4
        {
          rand() % 64 + 63,
          rand() % 64 + 63,
          rand() % 64 + 63,
          255
        };

        for (uint32_t k = 0; k < chart.faceCount; ++k)
        {
          const auto face = chart.faceArray[k];
          if (face >= mesh.indexCount / 3)
            throw std::out_of_range("atlas face index exceeds mesh triangle count");

          for (size_t corner = 0; corner < 3; ++corner)
          {
            const auto local = mesh.indexArray[3 * size_t(face) + corner];
            if (local >= mesh.vertexCount)
              throw std::out_of_range("atlas vertex index exceeds mesh vertex count");
            const size_t index = size_t(updated_vrt_offset) + local;
            auto vertex = updated_prop_vrt->GetRawItem<Vertex>(index);
            vertex.col = color;
            updated_prop_vrt->SetRawItem(vertex, index);
          }
        }
      }

      auto updated_ins = ins_array[i];
      updated_ins.vert_count = mesh.vertexCount;
      updated_ins.vert_offset = updated_vrt_offset;
      updated_ins.trng_count = mesh.indexCount / 3;
      updated_ins.trng_offset = updated_trg_offset;
      updated_prop_ins->SetRawItem(updated_ins, i);

      updated_vrt_offset += mesh.vertexCount;
      updated_trg_offset += mesh.indexCount / 3;
    }

    prop_scene->GetObjectItem("buffer_inst")->SetObjectItem("binary", updated_prop_ins);
    prop_scene->GetObjectItem("buffer_inst")->SetObjectItem("length", SPtrProperty(new Property(updated_ins_count)));

    prop_scene->GetObjectItem("buffer_trng")->SetObjectItem("binary", updated_prop_trg);
    prop_scene->GetObjectItem("buffer_trng")->SetObjectItem("length", SPtrProperty(new Property(updated_trg_count)));

    prop_scene->GetObjectItem("buffer_vert")->SetObjectItem("binary", updated_prop_vrt);
    prop_scene->GetObjectItem("buffer_vert")->SetObjectItem("length", SPtrProperty(new Property(updated_vrt_count)));

    prop_inst = prop_scene->GetObjectItem("buffer_inst");
    prop_trng = prop_scene->GetObjectItem("buffer_trng");
    prop_vert = prop_scene->GetObjectItem("buffer_vert");

    prop_atlas_size_x->SetUint(atlas->width);
    prop_atlas_size_y->SetUint(atlas->height);
    prop_atlas_layers->SetUint(atlas->atlasCount);

    prop_illumination->SetObjectItem("atlas_size_x", prop_atlas_size_x);
    prop_illumination->SetObjectItem("atlas_size_y", prop_atlas_size_y);
    prop_illumination->SetObjectItem("atlas_layers", prop_atlas_layers);
  }

  void XAtlasBroker::Discard()
  {
  }

  XAtlasBroker::XAtlasBroker(Wrap& wrap)
    : Broker("xatlas_broker", wrap)
  {
    const auto& prop_tree = wrap.GetUtil()->GetStorage()->GetTree();

    prop_scene = prop_tree->GetObjectItem("scene");
    {
      prop_inst = prop_scene->GetObjectItem("buffer_inst");
      prop_trng = prop_scene->GetObjectItem("buffer_trng");
      prop_vert = prop_scene->GetObjectItem("buffer_vert");
    }

    prop_illumination = prop_tree->GetObjectItem("illumination");
    {
      prop_maps = prop_illumination->GetObjectItem("maps");
      prop_quality = prop_illumination->GetObjectItem("quality");
      prop_density = prop_illumination->GetObjectItem("density");
    }

    prop_atlas_size_x = std::shared_ptr<RayGene3D::Property>(new RayGene3D::Property(RayGene3D::Property::TYPE_UINT));
    prop_atlas_size_y = std::shared_ptr<RayGene3D::Property>(new RayGene3D::Property(RayGene3D::Property::TYPE_UINT));
    prop_atlas_layers = std::shared_ptr<RayGene3D::Property>(new RayGene3D::Property(RayGene3D::Property::TYPE_UINT));
  }

  XAtlasBroker::~XAtlasBroker()
  {
    prop_vert.reset();
    prop_trng.reset();
    prop_inst.reset();

    prop_scene.reset();

    prop_maps.reset();
    prop_quality.reset();
    prop_density.reset();

    prop_illumination.reset();
  }
}