// check-table: a maker's table for kit/checks/texts.py. It writes down what it was told as it began, adds a row to the text that it
// was given, and stays until a file called `close` lies beside that, or for a minute.

#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>
#include <thread>

int main() {
  const auto said = [](const char* name) {
    const char* const v = std::getenv(name);
    return std::string(v ? v : "");
  };
  const std::filesystem::path in = std::filesystem::path(said("MAKER_TABLE"));
  std::ofstream(in / "told.txt") << said("MAKER_TABLE_OPENS") << "\n" << said("WEAVEROS_HOME") << "\n";
  std::ofstream(in / (said("MAKER_TABLE_OPENS") + ".txt"), std::ios::app) << "step 100\n";
  for (int i = 0; i < 600 && !std::filesystem::exists(in / "close"); ++i) std::this_thread::sleep_for(std::chrono::milliseconds(100));
}
