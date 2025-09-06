#pragma once
#include <string>
#include <optional>

namespace mloader {

bool is_oneshot(const std::string& chapter_name, const std::string& chapter_subtitle);
std::optional<int> chapter_name_to_int(const std::string& name);
std::string escape_path(const std::string& path);
bool is_windows();

} // namespace mloader