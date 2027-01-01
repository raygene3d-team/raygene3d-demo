#include "base.hlsl"

VK_BINDING(0) cbuffer mesh : register(b0)
{
  Instance instance;
};
VK_BINDING(1) StructuredBuffer<Primitive> triangles : register(t0);
VK_BINDING(2) StructuredBuffer<Vertex> vertices : register(t1);

float4 vs_main(VK_LOCATION(0) float2 tc1 : register0) : SV_Position
{
  const float2 uv = tc1 / float2(ATLAS_WIDTH, ATLAS_HEIGHT);
  return float4(uv * float2(2.0, -2.0) + float2(-1.0, 1.0), 0.0, 1.0);
}

float SignedArea(float2 a, float2 b)
{
  return a.x * b.y - a.y * b.x;
}

uint4 ps_main(float4 position : SV_Position, uint face : SV_PrimitiveID) : SV_Target0
{
  // Primitive IDs start at zero for each indexed mesh draw. tc1 and SV_Position
  // are both in texel coordinates, with the sample at the pixel center.
  const Primitive tri = triangles[instance.trng_offset + face];
  const float2 a = vertices[instance.vert_offset + tri.idx0].tc1;
  const float2 b = vertices[instance.vert_offset + tri.idx1].tc1;
  const float2 c = vertices[instance.vert_offset + tri.idx2].tc1;
  const float2 ac = a - c;
  const float2 bc = b - c;
  const float2 pc = position.xy - c;
  const float area = SignedArea(ac, bc);
  if (area == 0.0) discard;

  // Rasterization snaps edges to subpixels. Keep the reconstructed point inside the face.
  float2 weights = saturate(float2(SignedArea(pc, bc), SignedArea(ac, pc)) / area);
  weights /= max(1.0, weights.x + weights.y);
  return uint4(instance.index, face, asuint(weights));
}
