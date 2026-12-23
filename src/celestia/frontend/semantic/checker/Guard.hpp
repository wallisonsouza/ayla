// #include <vector>
// template <typename T> class StackGuard {
// public:
//   StackGuard(std::vector<T> &stack, T value) : stack(stack) { stack.push_back(std::move(value)); }

//   ~StackGuard() { stack.pop_back(); }

//   StackGuard(const StackGuard &) = delete;
//   StackGuard &operator=(const StackGuard &) = delete;

// private:
//   std::vector<T> &stack;
// };