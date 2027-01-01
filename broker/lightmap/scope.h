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
  namespace Lightmap
  {
    class Scope
    {
    public:
      Core& core;

      std::shared_ptr<Property> prop_atlas_size_x;
      std::shared_ptr<Property> prop_atlas_size_y;
      std::shared_ptr<Property> prop_atlas_layers;

    public:
      Resource* screen_data{};

      Resource& scene_buffer_inst;
      Resource& scene_buffer_trng;
      Resource& scene_buffer_vert;

      Resource& scene_array_aaam;
      Resource& scene_array_snno;
      Resource& scene_array_eeet;

      Resource& trace_buffer_tbox;
      Resource& trace_buffer_bbox;

      //Copies of original resources bacause of DX11 limitations
      Resource& trace_buffer_inst;
      Resource& trace_buffer_trng;
      Resource& trace_buffer_vert;

      Resource* lightmaps_input{};
      Resource* lightmaps_accum{};
      Resource* lightmaps_final{};

    protected:
      std::vector<Pass*> input_passes;

      void CreateScreenData();
      Pass& CreateInputPass(uint32_t layer);
      Config& CreateInputConfig(Pass& pass, uint32_t layer);
      void CreateInputBatch(Config& config, uint32_t layer, const std::vector<Batch::Entity>& entities);

      void CreateLightmapsInput(std::span<const Instance> instances);
      void CreateLightmapsAccum();
      void CreateLightmapsFinal();

    protected:
      void DestroyScreenData();

      void DestroyLightmapsInput();
      void DestroyLightmapsAccum();
      void DestroyLightmapsFinal();

    public:
      void SetInputEnabled(bool enabled);

      Scope(Core& core, const std::unique_ptr<Util>& util);
      ~Scope();
    };
  }
}