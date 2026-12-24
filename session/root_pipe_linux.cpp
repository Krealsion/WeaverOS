// There is no way into root on Linux yet (root_pipe.hpp): it cannot be made, and says so.

#include "root_pipe.hpp"

namespace living {

struct RootPipe::Impl {
  std::string name, trouble = "there is no root on Linux yet, so what is root's alone to do cannot be done here";
};

RootPipe::RootPipe(unsigned, std::function<void()>, std::string) : _(std::make_unique<Impl>()) {}
RootPipe::~RootPipe() = default;
const std::string& RootPipe::name() const { return _->name; }
const std::string& RootPipe::trouble() const { return _->trouble; }
std::vector<Knock> RootPipe::knocks() { return {}; }
bool RootPipe::open() const { return false; }
bool RootPipe::gone() const { return false; }
std::vector<std::string> RootPipe::take() { return {}; }
void RootPipe::say(std::string) {}

} // namespace living
