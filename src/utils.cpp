#include "utils.hpp"
#include <regex>
#include <algorithm>
#include <cctype>

#ifdef _WIN32
#include <windows.h>
#endif

namespace mloader {

bool is_oneshot(const std::string& chapter_name, const std::string& chapter_subtitle) {
    auto chapter_number = chapter_name_to_int(chapter_name);
    
    if (chapter_number.has_value()) {
        return false;
    }
    
    for (const auto& name : {chapter_name, chapter_subtitle}) {
        std::string lower_name = name;
        std::transform(lower_name.begin(), lower_name.end(), lower_name.begin(), ::tolower);
        if (lower_name.find("one") != std::string::npos && 
            lower_name.find("shot") != std::string::npos) {
            return true;
        }
    }
    return false;
}

std::optional<int> chapter_name_to_int(const std::string& name) {
    try {
        // Remove leading '#' characters
        std::string cleaned = name;
        while (!cleaned.empty() && cleaned.front() == '#') {
            cleaned.erase(0, 1);
        }
        
        if (cleaned.empty()) {
            return std::nullopt;
        }
        
        return std::stoi(cleaned);
    } catch (const std::exception&) {
        return std::nullopt;
    }
}

std::string escape_path(const std::string& path) {
    // Replace non-word characters with spaces and trim punctuation/spaces
    std::regex non_word_regex(R"([^\w]+)");
    std::string result = std::regex_replace(path, non_word_regex, " ");
    
    // Trim leading and trailing punctuation and spaces
    size_t start = 0;
    size_t end = result.length();
    
    while (start < end && (std::ispunct(result[start]) || std::isspace(result[start]))) {
        start++;
    }
    
    while (end > start && (std::ispunct(result[end-1]) || std::isspace(result[end-1]))) {
        end--;
    }
    
    return result.substr(start, end - start);
}

bool is_windows() {
#ifdef _WIN32
    return true;
#else
    return false;
#endif
}

} // namespace mloader