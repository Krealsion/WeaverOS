#include "room_fence.hpp"

namespace terminal {

struct Fence::Impl {
  std::string trouble = missing();
};

std::string Fence::missing() { return "there is no practice room on Linux yet: nothing here holds one in so far"; }
Fence::Fence(const std::string&, const std::filesystem::path&, const std::filesystem::path&) : _(std::make_unique<Impl>()) {}
Fence::~Fence() = default;
const std::string& Fence::trouble() const { return _->trouble; }
std::string Fence::start(const Start&) { return _->trouble; }
bool Fence::type(const std::string&) { return false; }
std::string Fence::read() { return {}; }
void Fence::end() {}
std::string Fence::system_folder() { return {}; }
void Fence::forget(const std::string&) {}
bool Fence::around_us() { return false; }

} // namespace terminal
