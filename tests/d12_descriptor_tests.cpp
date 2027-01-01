#include "../raygene3d-core/core/d12/d12_descriptor.h"
#include <type_traits>

using RayGene3D::D12DescriptorSlot;

static_assert(!std::is_copy_constructible_v<D12DescriptorSlot>);

int main()
{
  auto pool = std::make_shared<std::vector<bool>>(2);
  std::weak_ptr<std::vector<bool>> lifetime = pool;
  {
    D12DescriptorSlot first;
    first.Acquire(pool);
    if (first.GetIndex() != 0) return 1;

    try
    {
      D12DescriptorSlot second;
      second.Acquire(pool);
      if (second.GetIndex() != 1) return 2;
      D12DescriptorSlot extra;
      extra.Acquire(pool);
      return 3;
    }
    catch (const std::runtime_error&) {}

    if (!(*pool)[0] || (*pool)[1]) return 4;
    D12DescriptorSlot retry;
    retry.Acquire(pool);
    if (retry.GetIndex() != 1) return 5;

    pool.reset();
    if (lifetime.expired()) return 6;
  }
  return lifetime.expired() ? 0 : 7;
}
