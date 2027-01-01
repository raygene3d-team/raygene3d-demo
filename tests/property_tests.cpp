#include "../raygene3d-util/util/array.h"
#include "../raygene3d-util/util/buffer.h"
#include "../raygene3d-util/util/property.h"
#include "../raygene3d-util/util/storage/local_storage.h"

#include <filesystem>
#include <iostream>
#include <random>

using namespace RayGene3D;
namespace fs = std::filesystem;
using Json = nlohmann::json;

// Use a concrete subclass since abstract types are never constructible.
struct UsableProbe final : Usable
{
  using Usable::Usable;
  void Use() override {}
};
static_assert(std::is_constructible_v<UsableProbe, const std::string&>);
static_assert(!std::is_copy_constructible_v<UsableProbe>);
static_assert(!std::is_copy_assignable_v<UsableProbe>);
static_assert(!std::is_move_constructible_v<UsableProbe>);
static_assert(!std::is_move_assignable_v<UsableProbe>);

static_assert(!std::is_constructible_v<Property, char*>);
static_assert(!std::is_constructible_v<Property, const char*>);
static_assert(!std::is_constructible_v<Property, decltype("hello")>);
static_assert(!std::is_constructible_v<Property, std::nullptr_t>);
static_assert(std::is_constructible_v<Property, std::string>);

struct alignas(64) OverAligned { int value; };
static_assert(RawItem<uint32_t> && !RawItem<std::string> && !RawItem<OverAligned>);

template<typename T> concept CanWriteBytes = requires(T& value) { value.AccessBytes(); };
template<typename T> concept CanWriteItems = requires(T& value) { value.template AccessItems<int>(); };
template<typename T> concept CanSetItems = requires(T& value) { value.template SetItems<int>({ nullptr, 0 }); };
static_assert(CanWriteBytes<Raw> && !CanWriteBytes<const Raw>);
static_assert(CanWriteItems<Raw> && !CanWriteItems<const Raw>);
static_assert(CanSetItems<Raw> && !CanSetItems<const Raw>);
static_assert(std::is_same_v<decltype(std::declval<Raw&>().AccessItems()), std::span<uint8_t>>);
static_assert(std::is_same_v<decltype(std::declval<const TextureArrayLDR&>().Bytes()), CByteData>);
static_assert(std::is_same_v<decltype(std::declval<const TextureArrayHDR&>().Items()), std::span<const glm::f32vec4>>);
static_assert(std::is_same_v<decltype(std::declval<const Property&>().GetArrayItem(0)), SPtrProperty>);
static_assert(std::is_same_v<decltype(std::declval<const Property&>().GetObjectItem("")), SPtrProperty>);

#define CHECK(test) do { if (!(test)) throw std::runtime_error("check failed: " #test); } while (false)

template<typename Exception, typename Action>
void Throws(Action action)
{
  try { action(); }
  catch (const Exception&) { return; }
  throw std::runtime_error("expected exception was not thrown");
}

void TestRaw()
{
  Raw empty;
  CHECK(empty.GetBytes().second == 0 && empty.GetItems<float>().empty());
  Throws<std::invalid_argument>([] { Raw raw(CByteData{ nullptr, 1 }); });
  Throws<std::length_error>([] { Raw raw(SIZE_MAX, uint32_t{}); });
  const uint8_t bytes[]{ 1, 2, 3, 4 };
  Raw raw(CByteData{ bytes, 4 });
  raw.SetBytes({ raw.Data(), 3 }, 1);
  CHECK(raw.Data()[1] == 1 && raw.Data()[3] == 3);
  raw.SetItems<uint8_t>({ raw.Data() + 1, 3 });
  CHECK(raw.Data()[0] == 1 && raw.Data()[2] == 3);
  raw.SetItem(raw.Data()[0], 0);
  raw.SetBytes({ nullptr, 0 }, 4);
  CHECK(raw.GetItems<uint8_t>(4).empty());
  Throws<std::out_of_range>([&] { raw.GetItem<uint8_t>(4); });
  Throws<std::out_of_range>([&] { raw.SetItems<uint8_t>({ bytes, 1 }, SIZE_MAX); });
  Throws<std::logic_error>([&] { raw.Allocate(1); });
  Raw moved(std::move(raw));
  CHECK(raw.Empty() && !raw.Data() && moved.Size() == 4);
  moved.Free();
  CHECK(moved.Empty());
}

void TestTypedAccess()
{
  Property data(Raw(3, uint32_t{ 1 }));
  const Property& read = data;
  static_assert(std::is_same_v<decltype(read.GetRawItems<uint32_t>()), std::span<const uint32_t>>);
  data.SetRawItem(uint32_t{ 7 }, 1);
  auto tail = data.AccessRawItems<uint32_t>(1);
  CHECK(tail.size() == 2 && tail[0] == 7);
  tail[1] = 9;
  CHECK(read.GetRawItem<uint32_t>(2) == 9);
  data.SetRawItems(read.GetRawItems<uint32_t>(1));
  CHECK(read.GetRawItem<uint32_t>(0) == 7 && read.GetRawItem<uint32_t>(1) == 9);
  CHECK(read.GetRawItems().size() == 3 * sizeof(uint32_t));
  CHECK(read.GetRawItems<uint32_t>(3).empty());
  Throws<std::out_of_range>([&] { read.GetRawItems<uint32_t>(4); });
  Throws<std::out_of_range>([&] { read.GetRawItem<uint32_t>(3); });
  Throws<std::out_of_range>([&] { data.SetRawItem(uint32_t{ 0 }, 3); });

  Raw partial(5, uint8_t{ 0 });
  CHECK(partial.GetItems().size() == 5);
  Throws<std::invalid_argument>([&] { partial.GetItems<uint32_t>(); });
  Throws<std::invalid_argument>([&] { partial.AccessItems<uint32_t>(); });
  Throws<std::invalid_argument>([&] { partial.GetItem<uint32_t>(0); });
  Throws<std::invalid_argument>([&] { partial.SetItem(uint32_t{ 0 }, 0); });
  Throws<std::invalid_argument>([&] { partial.SetItems<uint32_t>({ nullptr, 0 }); });

  StructureBuffer<uint32_t> buffer;
  Throws<std::out_of_range>([&] { buffer[0] = 1; });
  buffer.Resize(2);
  buffer[1] = 7;
  buffer.Resize(3);
  CHECK(std::as_const(buffer)[1] == 7);
  Throws<std::out_of_range>([&] { buffer[3] = 1; });
  CHECK(buffer.Export()->GetObjectItem("binary")->GetRawItem<uint32_t>(1) == 7);
}

void TestTextures()
{
  const glm::u8vec4 pixels[] = { glm::u8vec4(20), glm::u8vec4(220) };
  glm::u8vec4 resized[2]{};
  ResizeLDR(pixels, 1, 2, resized, 1, 2);
  CHECK(resized[0].r < resized[1].r);
  const glm::f32vec4 hdr[] = { glm::f32vec4(0.25f), glm::f32vec4(0.75f) };
  glm::f32vec4 output[2]{};
  ResizeHDR(hdr, 1, 2, output, 1, 2);
  CHECK(output[0].r < output[1].r);

  TextureArrayLDR texture(Format::FORMAT_R8G8B8A8_SRGB, 1, 1, 1);
  Throws<std::out_of_range>([&] { texture.Load("missing.png", 1); });
  Throws<std::runtime_error>([&] { texture.Load("missing.png", 0); });
}

void TestChildOwnership()
{
  auto object = Property::MakeObject({ { "key", Property::MakeUInt(7) } });
  const auto& held = object->GetObjectItem("key");
  auto found = object->FindObjectItem("key");
  object->RemoveObjectItem("key");
  CHECK(!object->FindObjectItem("key") && found == held && held->GetUint() == 7);
  auto array = Property::MakeArray({ Property::MakeUInt(8) });
  const auto& first = array->GetArrayItem(0);
  array->ResizeArray(128);
  array->SetBool(false);
  CHECK(first->GetUint() == 8);

  auto shared = Property::MakeReal(5);
  auto vec = Property::MakeArray({ shared, shared, shared });
  vec->FromFVec2({ 1, 2 });
  CHECK(vec->ToFVec2() == glm::f32vec2(1, 2));
  CHECK(vec->GetArrayItem(2) == shared && shared->GetReal() == 5);
  auto u = Property::MakeUInt(9);
  auto unsignedVec = Property::MakeArray({ u, u });
  unsignedVec->FromUVec2({ 3, 4 });
  CHECK(unsignedVec->ToUVec2() == glm::u32vec2(3, 4) && u->GetUint() == 9);
  auto matrix = Property::MakeArray({ shared, shared });
  glm::f32mat3x4 expected(1.0f);
  matrix->FromFMat3x4(expected);
  CHECK(matrix->ToFMat3x4() == expected && shared->GetReal() == 5);
}

void TestProperty()
{
  CHECK(Property(std::string("hello")).GetString() == "hello");
  CHECK(Property::MakeString("hello")->GetString() == "hello");
  CHECK(ParseJSON(Json::parse("4294967295"))->GetUint() == UINT32_MAX);
  CHECK(ParseJSON(Json::parse("-2147483648"))->GetSint() == INT32_MIN);
  for (auto input : { "4294967296", "-2147483649", "1e39", "-1e39", "1e-60" })
    Throws<std::out_of_range>([&] { ParseJSON(Json::parse(input)); });

  std::map<SPtrProperty, std::string> blobs;
  Throws<std::out_of_range>([&] { Property::ToJSON(Property::MakeReal(INFINITY), blobs); });
  auto child = Property::MakeObject({});
  auto root = Property::MakeArray({ child, child });
  CHECK(Property::ToJSON(root, blobs).at("root").size() == 2);
  child->SetObjectItem("parent", root);
  Throws<std::logic_error>([&] { Property::ToJSON(root, blobs); });
  child->RemoveObjectItem("parent");

  auto nested = Property::MakeBool(true);
  for (int i = 0; i < 128; ++i)
    nested = Property::MakeArray({ nested });
  auto json = Property::ToJSON(nested, blobs);
  CHECK(Property::FromJSON(json, blobs)->GetArraySize() == 1);
  Throws<std::length_error>([&] { ParseJSON(Json::array({ json.at("root") })); });
  Throws<std::length_error>([&] { Property::ToJSON(Property::MakeArray({ nested }), blobs); });
}

void TestSerialization()
{
  const std::string digest = "-d4-1d-8c-d9-8f-00-b2-04-e9-80-09-98-ec-f8-42-7e";
  auto root = Property::MakeObject({
    { "numbers", Property::MakeArray({ Property::MakeSInt(-1), Property::MakeSInt(7), Property::MakeUInt(7) }) },
    { "version", Property::MakeString("user value") },
    { "absent", nullptr },
    { "list", Property::MakeArray({ nullptr, std::make_shared<Property>(Property::TYPE_UNDEFINED) }) }
  });
  SaveProperty("docs", "versioned", root);
  const auto document = Json::parse(std::ifstream("docs/versioned.json"));
  CHECK(document.at("version") == 2);
  const auto& payload = document.at("root");
  CHECK(payload.at("numbers") == Json::array({ -1, 7, 7 }));
  CHECK(payload.at("version") == "user value");
  CHECK(!payload.contains("absent"));
  CHECK(payload.at("list") == Json::array({ nullptr, nullptr }));
  auto copy = LoadProperty("docs", "versioned");
  auto numbers = copy->GetObjectItem("numbers");
  CHECK(numbers->GetArrayItem(0)->GetSint() == -1);
  CHECK(numbers->GetArrayItem(1)->GetUint() == 7);
  CHECK(numbers->GetArrayItem(2)->GetUint() == 7);
  std::map<SPtrProperty, std::string> blobs;
  auto legacyVersion = Property::FromJSON(Json::parse(R"({"version":7,"name":"asset"})"), blobs);
  CHECK(legacyVersion->GetObjectItem("version")->GetUint() == 7);
  for (auto invalid : { R"({"version":3,"root":0})", R"({"version":"2","root":0})" })
    Throws<std::invalid_argument>([&] { Property::FromJSON(Json::parse(invalid), blobs); });

  // Handwritten legacy manifest and empty blob, independent of the new writer.
  std::ofstream("docs/legacy.json") << Json::array({ digest, nullptr, 42 });
  std::ofstream("cache/legacy" + digest, std::ios::binary);
  auto legacy = LoadProperty("docs", "legacy");
  CHECK(legacy->GetArrayItem(0)->GetRaw().Empty());
  CHECK(legacy->GetArrayItem(1)->GetType() == Property::TYPE_UNDEFINED);
  CHECK(legacy->GetArrayItem(2)->GetUint() == 42);
  auto deep = Property::MakeSInt(42);
  for (int i = 0; i < 128; ++i) deep = Property::MakeArray({ deep });
  SaveProperty("docs", "boundary", deep);
  CHECK(LoadProperty("docs", "boundary")->GetArraySize() == 1);
}

void TestBinaryBudget()
{
  uint64_t remaining = 10;
  CHECK(PropertyIO::CheckSize(6, remaining, "first") == 6);
  Throws<std::length_error>([&] { PropertyIO::CheckSize(5, remaining, "too large"); });
  CHECK(PropertyIO::CheckSize(4, remaining, "exact fit") == 4);
  CHECK(remaining == 0);
  Throws<std::length_error>([&] { PropertyIO::CheckSize(1, remaining, "over limit"); });
}

void TestFiles()
{
  SaveProperty("docs", "scene", Property::MakeUInt(42));
  auto data = Property::MakeRaw(Raw(4, uint8_t{ 7 }));
  std::ofstream("cache") << "block cache creation";
  Throws<fs::filesystem_error>([&] { SaveProperty("docs", "scene", data); });
  CHECK(LoadProperty("docs", "scene")->GetUint() == 42);
  fs::remove("cache");
  SaveProperty("docs", "scene", data);
  CHECK(LoadProperty("docs", "scene")->GetRaw().GetItem<uint8_t>(3) == 7);
  const auto digest = Json::parse(std::ifstream("docs/scene.json")).at("root").get<std::string>();
  const auto path = fs::path("cache") / ("scene" + digest);
  CHECK(fs::file_size(path) == 4);
  std::ofstream(path, std::ios::binary) << "xxxx";
  Throws<std::runtime_error>([] { LoadProperty("docs", "scene"); });
  fs::resize_file(path, 1);
  Throws<std::runtime_error>([] { LoadProperty("docs", "scene"); });
  fs::remove(path);
  Throws<std::runtime_error>([] { LoadProperty("docs", "scene"); });

  SaveProperty("docs", "empty", Property::MakeRaw(Raw{}));
  CHECK(LoadProperty("docs", "empty")->GetRaw().Empty());
  std::ofstream("docs/deep.json") << std::string(129, '[') << '0' << std::string(129, ']');
  Throws<std::length_error>([] { LoadProperty("docs", "deep"); });

  LocalStorage storage;
  SPtrProperty output = data;
  storage.Load("absent", output);
  CHECK(output == data);
  storage.Save("local", data);
  storage.Load("local", output);
  CHECK(output != data && output->GetRaw().Size() == 4);
  fs::remove("cache/local" + digest);
  Throws<std::runtime_error>([&] { storage.Load("local", output); });
  CHECK(output->GetRaw().Size() == 4);

  fs::create_directory("docs/blocked.json");
  Throws<fs::filesystem_error>([&] { SaveProperty("docs", "blocked", data); });
  for (const auto& file : fs::directory_iterator("docs"))
    CHECK(!file.path().filename().string().starts_with(".property-"));
}

int main()
{
  const auto original = fs::current_path();
  const auto dir = fs::temp_directory_path() / ("raygene-test-" + std::to_string(std::random_device{}()));
  if (!fs::create_directory(dir)) return 1;
  int result = 0;
  try
  {
    fs::current_path(dir);
    TestRaw();
    TestTypedAccess();
    TestTextures();
    TestChildOwnership();
    TestProperty();
    TestBinaryBudget();
    TestFiles();
    TestSerialization();
  }
  catch (const std::exception& error)
  {
    std::cerr << error.what() << '\n';
    result = 1;
  }
  fs::current_path(original);
  fs::remove_all(dir);
  return result;
}
