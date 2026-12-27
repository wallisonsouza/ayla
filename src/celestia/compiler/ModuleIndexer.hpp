
#pragma once

#include "celestia/compiler/CompilerEnvironment.hpp"
#include "celestia/compiler/ModuleHeaderScanner.hpp"

#include <algorithm>
#include <filesystem>
#include <iostream>
#include <string>
#include <unordered_map>
#include <vector>

class ModuleIndexer {
public:
  using ModuleProviders =
      std::unordered_map<std::string, std::vector<std::filesystem::path>>;

  static std::vector<std::filesystem::path>
  discover(const std::filesystem::path &root) {
    namespace fs = std::filesystem;

    std::vector<fs::path> files;

    std::cout << "\n[ModuleIndexer] Discovering source files\n";
    std::cout << "  Root: " << root << '\n';

    if (!fs::exists(root)) {
      std::cout << "  [ERROR] Root directory does not exist\n";
      return files;
    }

    for (const auto &entry : fs::recursive_directory_iterator(root)) {
      if (!entry.is_regular_file()) continue;
      if (entry.path().extension() != ".ayla") continue;

      files.push_back(entry.path());
    }

    std::sort(files.begin(), files.end());

    std::cout << "  Files discovered: " << files.size() << '\n';

    return files;
  }

  static std::string get_implicit_module_name(
      const std::filesystem::path &root,
      const std::filesystem::path &file) {
    namespace fs = std::filesystem;

    const auto normalized_root = fs::weakly_canonical(root);
    const auto normalized_file = fs::weakly_canonical(file);
    const auto relative = normalized_file.lexically_relative(normalized_root);

    if (relative.empty() || relative.is_absolute() ||
        *relative.begin() == "..") {
      std::cout << "  [ERROR] Cannot calculate implicit module name\n";
      return {};
    }

    std::string name;

    for (const auto &part : relative) {
      if (part == "." || part == "..") continue;

      if (!name.empty()) name += ".";

      name += part.extension() == ".ayla"
                  ? part.stem().string()
                  : part.string();
    }

    return name;
  }

  static void register_module(
      CompilerEnvironment &env,
      const std::string &name,
      const std::filesystem::path &file) {
    auto id = env.modules.find(name);

    if (!id.is_valid()) {
      id = env.modules.register_module(name);
    }

    if (!id.is_valid()) {
      std::cout << "    [ERROR] Failed to register module: "
                << name << '\n';
      return;
    }

    env.index.add(id, file);
  }

  static void add_provider(
      ModuleProviders &providers,
      const std::string &name,
      const std::filesystem::path &file) {
    auto &files = providers[name];

    if (std::find(files.begin(), files.end(), file) == files.end()) {
      files.push_back(file);
    }
  }

  static void link(
      CompilerEnvironment &env,
      const std::filesystem::path &file,
      ModuleProviders &providers) {
    namespace fs = std::filesystem;

    std::cout << "\n----------------------------------------\n";
    std::cout << "[File] " << file.filename().string() << '\n';
    std::cout << "  Path: " << file << '\n';

    auto info =
        celestia::compiler::ModuleHeaderScanner::scan(env.language, file);

    if (info.has_explicit_modules) {
      std::cout << "  Declaration type: EXPLICIT\n";
      std::cout << "  Modules declared: " << info.modules.size() << '\n';

      if (info.modules.empty()) {
        std::cout << "  [WARNING] No valid module name extracted\n";
      }

      for (const auto &name : info.modules) {
        std::cout << "    - module " << name << '\n';

        register_module(env, name, file);
        add_provider(providers, name, file);
      }
    } else {
      const auto name = get_implicit_module_name(env.root, file);

      std::cout << "  Declaration type: IMPLICIT\n";

      if (name.empty()) {
        std::cout << "  [WARNING] Could not determine implicit module\n";
        return;
      }

      std::cout << "  Implicit module: " << name << '\n';

      register_module(env, name, file);
      add_provider(providers, name, file);
    }
  }

  static void print_providers(const ModuleProviders &providers) {
    std::vector<std::string> modules;
    modules.reserve(providers.size());

    for (const auto &[name, files] : providers) {
      modules.push_back(name);
    }

    std::sort(modules.begin(), modules.end());

    std::cout << "\n\n========================================\n";
    std::cout << "          MODULE PROVIDERS\n";
    std::cout << "========================================\n";

    for (const auto &name : modules) {
      const auto &files = providers.at(name);

      std::cout << "\nmodule " << name
                << "\n  Providers (" << files.size() << "):\n";

      for (const auto &file : files) {
        std::cout << "    - " << file.filename().string() << '\n';
      }
    }

    std::cout << "\n========================================\n";
    std::cout << "  Total modules: " << modules.size() << '\n';
    std::cout << "========================================\n\n";
  }

  static void run(CompilerEnvironment &env) {
    std::cout << "\n========================================\n";
    std::cout << "          MODULE INDEXER\n";
    std::cout << "========================================\n";

    const auto files = discover(env.root);

    ModuleProviders providers;

    for (const auto &file : files) {
      link(env, file, providers);
    }

    print_providers(providers);

    std::cout << "[ModuleIndexer] Indexing completed\n";
    std::cout << "  Files processed: " << files.size() << '\n';
  }
};
