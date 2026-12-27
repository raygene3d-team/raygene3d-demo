#include "../raygene3d-wrap/base.h"

int main()
{
  using RayGene3D::Logger;
  int evaluations = 0;
  BLAST_ASSERT(++evaluations == 1);
  if (evaluations != 1) return 5;
  try
  {
    BLAST_ASSERT(++evaluations == 0);
    return 6;
  }
  catch (const std::runtime_error& error)
  {
    const std::string message = error.what();
    if (evaluations != 2 || message.find("Assertion failed: ++evaluations == 0") == std::string::npos ||
        message.find("logging_tests.cpp:") == std::string::npos ||
        message.find("main") == std::string::npos) return 7;
  }

  Logger::Settings settings;
  settings.console_level = Logger::Level::Warning;
  settings.file_level = Logger::Level::Info;
  Logger::Initialize(settings);
  BLAST_DEBUG("Filtered");
  Logger::Initialize();
  Logger::SetFileLevel(Logger::Level::Debug);
  Logger::SetConsoleLevel(Logger::Level::Off);
  const auto& path = RayGene3D::Logger::GetFilePath();
  const std::regex filename(R"(^logs/blast3d_\d{4}-\d\d-\d\d_\d\d-\d\d-\d\d(_\d+)?\.log$)");
  if (!std::regex_match(path, filename) || std::filesystem::file_size(path) != 0) return 1;

  BLAST_DEBUG("Details");
  BLAST_WARN("Fallback");
  BLAST_ERROR("Failure");
  BLAST_LOG("Initialized");
  const std::string diagnostic = std::string(4096, 'x') + " {shader} 100%";
  BLAST_LOG("DXC: %s", diagnostic.c_str());

  std::vector<std::thread> workers;
  for (int id = 0; id < 4; ++id)
    workers.emplace_back([id] {
      for (int i = 0; i < 32; ++i)
        BLAST_LOG("worker %d message %d", id, i);
    });
  for (auto& worker : workers) worker.join();

  Logger::Flush();
  // Check the flushed file while the logger is still alive.
  std::ifstream file(path);
  std::string line;
  std::set<std::string> expected{"debug Details", "warning Fallback", "error Failure", "info Initialized", "info DXC: " + diagnostic};
  for (int id = 0; id < 4; ++id)
    for (int i = 0; i < 32; ++i)
      expected.insert("info worker " + std::to_string(id) + " message " + std::to_string(i));

  const std::regex prefix(
    R"(^\[\d{4}-\d\d-\d\d \d\d:\d\d:\d\d\.\d{3}\] \[([a-z]+)\] \[logging_tests\.cpp:\d+\] )");
  while (std::getline(file, line))
  {
    std::smatch match;
    if (!std::regex_search(line, match, prefix) || !expected.erase(match[1].str() + " " + match.suffix().str()))
      return 2;
  }
  return expected.empty() ? 0 : 3;
}
