#pragma once
#include <string>
#include <vector>
#include <memory>
#include <variant>
#include <filesystem>
#include <fstream>

// Forward declarations for protobuf types
namespace manga {
    class Title;
    class Chapter;
}

namespace mloader {

using PageIndex = std::variant<int, std::pair<int, int>>; // int or range

class ExporterBase {
public:
    ExporterBase(const std::string& destination,
                 const manga::Title& title,
                 const manga::Chapter& chapter,
                 const manga::Chapter* next_chapter = nullptr,
                 bool add_chapter_title = false,
                 bool add_chapter_subdir = false);
    
    virtual ~ExporterBase() = default;
    
    virtual void add_image(const std::vector<uint8_t>& image_data, const PageIndex& index) = 0;
    virtual bool skip_image(const PageIndex& index) = 0;
    virtual void close() {}
    
    std::string format_page_name(const PageIndex& page, const std::string& ext = ".jpg") const;

protected:
    std::string destination_;
    bool add_chapter_title_;
    bool add_chapter_subdir_;
    std::string title_name_;
    bool is_oneshot_;
    bool is_extra_;
    std::vector<std::string> extra_info_;
    std::string chapter_prefix_;
    std::string chapter_suffix_;
    std::string chapter_name_;

private:
    bool is_extra(const std::string& chapter_name) const;
    std::string format_chapter_prefix(const std::string& title_name,
                                     const std::string& chapter_name,
                                     int language,
                                     const std::string& next_chapter_name = "") const;
    std::string format_chapter_suffix() const;
};

class RawExporter : public ExporterBase {
public:
    RawExporter(const std::string& destination,
                const manga::Title& title,
                const manga::Chapter& chapter,
                const manga::Chapter* next_chapter = nullptr,
                bool add_chapter_title = false,
                bool add_chapter_subdir = false);
    
    void add_image(const std::vector<uint8_t>& image_data, const PageIndex& index) override;
    bool skip_image(const PageIndex& index) override;

private:
    std::filesystem::path path_;
};

class CBZExporter : public ExporterBase {
public:
    CBZExporter(const std::string& destination,
                const manga::Title& title,
                const manga::Chapter& chapter,
                const manga::Chapter* next_chapter = nullptr,
                bool add_chapter_title = false,
                bool add_chapter_subdir = false);
    
    void add_image(const std::vector<uint8_t>& image_data, const PageIndex& index) override;
    bool skip_image(const PageIndex& index) override;
    void close() override;

private:
    struct ZipEntry {
        std::string filename;
        std::vector<uint8_t> data;
        uint32_t crc32;
    };

    std::filesystem::path path_;
    bool skip_all_images_;
    std::vector<ZipEntry> entries_;
    
    uint32_t calculate_crc32(const std::vector<uint8_t>& data);
    void write_zip_file();
};

} // namespace mloader