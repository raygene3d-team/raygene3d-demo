#include "../raygene3d-wrap/base.h"

int main(int argc, char** argv)
{
  using RayGene3D::Logger;
  Logger::Settings settings;
  if (argc == 2 && std::string_view(argv[1]) == "fallback")
  {
    // An existing regular file cannot also be the session directory.
    settings.directory = "logging-test-blocker";
    if (!std::ofstream(settings.directory)) return 8;
    settings.console_level = Logger::Level::Warning;
    settings.colored = false;
    Logger::Initialize(settings);
    if (!Logger::GetFilePath().empty()) return 9;
    BLAST_INFO("Filtered");
    BLAST_WARN("Console survived");
    return 0;
  }

  if (argc == 2 && std::string_view(argv[1]) == "fixed")
  {
    settings.timestamped = false;
    settings.console_enabled = false;
    settings.filename = "logging-test-fixed";
    std::filesystem::create_directories(settings.directory);
    const auto path = settings.directory + "/" + settings.filename + ".log";
    std::ofstream(path) << "Old session";
    Logger::Initialize(settings);
    Logger::SetConsoleLevel(Logger::Level::Trace);
    if (Logger::GetFilePath() != path || std::filesystem::file_size(path) != 0) return 10;
    Logger::SetFileLevel(Logger::Level::Off);
    BLAST_CRITICAL("Filtered");
    Logger::SetFileLevel(Logger::Level::Trace);
    Logger::Write(Logger::Level::Trace, "C:\\source\\test.cpp", 42, "File only");
    std::ifstream file(path);
    std::string line;
    if (!std::getline(file, line) || !line.ends_with("[trace] [test.cpp:42] File only")) return 11;
    return std::getline(file, line) ? 12 : 0;
  }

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

  static_assert(noexcept(Logger::Initialize()));
  static_assert(noexcept(Logger::Initialize(settings)));
  static_assert(noexcept(Logger::GetFilePath()));
  static_assert(noexcept(Logger::SetConsoleLevel(Logger::Level::Off)));
  static_assert(noexcept(Logger::SetFileLevel(Logger::Level::Off)));
  static_assert(noexcept(Logger::Flush()));
  static_assert(noexcept(BLAST_ERROR("Cleanup failed")));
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

  const std::string suffix = " [truncated]";
  const auto cutoff = Logger::MaxMessageBytes - suffix.size();
  const std::string exact(Logger::MaxMessageBytes, 'a');
  const std::string over(Logger::MaxMessageBytes + 1, 'b');
  const std::string prefix_utf8(cutoff - 1, 'c');
  BLAST_LOG("%s", exact.c_str());
  BLAST_LOG("%s", over.c_str());
  BLAST_LOG("%s\xe2\x82\xac%s", prefix_utf8.c_str(), over.c_str());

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
  std::set<std::string> expected{"debug Details", "warning Fallback", "error Failure", "info Initialized"};
  expected.insert("info " + ("DXC: " + diagnostic).substr(0, cutoff) + suffix);
  expected.insert("info " + exact);
  expected.insert("info " + over.substr(0, cutoff) + suffix);
  expected.insert("info " + prefix_utf8 + suffix);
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
