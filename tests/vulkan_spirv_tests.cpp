#include "../raygene3d-core/core/vlk/vlk_spirv.h"
#include <vector>

namespace
{
  using Words = std::vector<uint32_t>;

  void Adapt(Words& words, bool geometry, bool tessellation)
  {
    RayGene3D::AdaptFragmentPrimitiveId(
      { reinterpret_cast<char*>(words.data()), words.size() * sizeof(uint32_t) },
      geometry, tessellation, "test");
  }

  bool Rejected(Words words, bool tessellation)
  {
    const auto original = words;
    try { Adapt(words, false, tessellation); }
    catch (const std::runtime_error&) { return words == original; }
    return false;
  }
}

int main()
{
  // Only the instruction prefix inspected by the adapter is needed here.
  using namespace spv;
  constexpr uint32_t capability = (2u << WordCountShift) | OpCapability;
  constexpr uint32_t decorate = (4u << WordCountShift) | OpDecorate;
  const Words original{
    MagicNumber, 0x00010500, 0, 10, 0,
    capability, CapabilityShader,
    capability, CapabilityGeometry,
    decorate, 1, DecorationBuiltIn, BuiltInPrimitiveId
  };

  auto words = original;
  Adapt(words, true, true);
  Adapt(words, true, false);
  if (words != original) return 1;

  Adapt(words, false, true);
  auto expected = original;
  expected[8] = CapabilityTessellation;
  if (words != expected) return 2;
  Adapt(words, false, true);
  if (words != expected) return 3;
  if (!Rejected(original, false)) return 4;

  auto layer = original;
  layer.insert(layer.end(), { decorate, 2, DecorationBuiltIn, BuiltInLayer });
  if (!Rejected(layer, true)) return 5;
  auto unrelated = original;
  unrelated.resize(9);
  if (!Rejected(unrelated, true)) return 6;

  // Operand words that resemble a capability instruction must be skipped.
  Words literal{ MagicNumber, 0x00010500, 0, 10, 0, capability, CapabilityShader,
    (5u << WordCountShift) | OpConstant, 1, 2, capability, CapabilityGeometry };
  const auto before = literal;
  Adapt(literal, false, false);
  if (literal != before) return 7;

  words = original;
  words.push_back(0);
  if (!Rejected(words, true)) return 8;
  words.back() = decorate;
  if (!Rejected(words, true)) return 9;
  return 0;
}
