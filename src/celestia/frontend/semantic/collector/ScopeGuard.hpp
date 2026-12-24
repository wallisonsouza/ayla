#include <functional>
#include <utility>

namespace {

class ScopeGuard {
public:
  explicit ScopeGuard(std::function<void()> callback)
      : callback(std::move(callback)) {}

  ~ScopeGuard() {
    if (callback) callback();
  }

  ScopeGuard(const ScopeGuard &) = delete;
  ScopeGuard &operator=(const ScopeGuard &) = delete;

private:
  std::function<void()> callback;
};

} // namespace