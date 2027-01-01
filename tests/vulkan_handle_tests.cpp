#include "../raygene3d-core/core/vlk/vlk_common.h"

namespace
{
  void CountRelease(int* count) noexcept { ++*count; }

  struct Object {};
  struct Parent
  {
    Object object;
    int releases{};
    bool wrong_object{};
  };

  VkResult Create(Parent* parent, const VkResult* result, const VkAllocationCallbacks*, Object** out)
  {
    // Simulate a driver writing an unusable non-null output on failure.
    static Object invalid;
    *out = *result == VK_SUCCESS ? &parent->object : &invalid;
    return *result;
  }

  void Destroy(Parent* parent, Object* object, const VkAllocationCallbacks*) noexcept
  {
    ++parent->releases;
    if (object != &parent->object) parent->wrong_object = true;
  }
}

int main()
{
  using namespace RayGene3D;
  using Stateless = UniqueHandle<int*, CountRelease>;
  static_assert(!std::is_copy_constructible_v<Stateless>);
  int releases = 0;
  {
    Stateless original(&releases);
    auto moved = std::move(original);
    if (original || moved.get() != &releases) return 9;
    moved.reset();
    if (releases != 1) return 10;
    moved.reset(&releases);
  }
  if (releases != 2) return 11;

  using Handle = VLKUniqueHandle<Object*, Create, Destroy, Parent*>;
  Parent first, second;
  Handle owner;
  if (VLKCreateHandle(&first, VK_SUCCESS, owner) != VK_SUCCESS) return 1;
  if (VLKCreateHandle(&second, VK_ERROR_DEVICE_LOST, owner) != VK_ERROR_DEVICE_LOST) return 2;
  if (owner.get() != &first.object || first.releases || second.releases) return 3;

  if (VLKCreateHandle(&second, VK_SUCCESS, owner) != VK_SUCCESS) return 4;
  if (first.releases != 1 || owner.get() != &second.object) return 5;
  VLKDestroyHandle(owner);
  VLKDestroyHandle(owner);
  if (owner || second.releases != 1) return 6;

  try
  {
    Handle local;
    if (VLKCreateHandle(&first, VK_SUCCESS, local) != VK_SUCCESS) return 7;
    throw VK_ERROR_OUT_OF_DEVICE_MEMORY;
  }
  catch (VkResult) {}
  if (first.releases != 2 || first.wrong_object || second.wrong_object) return 8;

  using Traits = VLKHandleTraits<Object*, Create, Destroy, Parent*>;
  SharedHandle<Object*> shared;
  if (CreateHandle<Object, Traits>(shared, &first, VK_SUCCESS) != VK_SUCCESS) return 12;
  if (CreateHandle<Object, Traits>(shared, &second, VK_ERROR_DEVICE_LOST) != VK_ERROR_DEVICE_LOST) return 13;
  if (shared.get() != &first.object || first.releases != 2) return 14;
  shared.reset();
  if (first.releases != 3 || second.releases != 1) return 15;
}
