#include "exporter.hpp"
#include "utils.hpp"
#include "constants.hpp"
#include "proto/response.pb.h"
#include <algorithm>
#include <sstream>
#include <iomanip>
#include <filesystem>
#include <fstream>
#include <cctype>

namespace mloader {

ExporterBase::ExporterBase(const std::string& destination,
                          const manga::Title& title,
                          const manga::Chapter& chapter,
                          const manga::Chapter* next_chapter,
                          bool add_chapter_title,
                          bool add_chapter_subdir)
    : destination_(destination)
    , add_chapter_title_(add_chapter_title)
    , add_chapter_subdir_(add_chapter_subdir)
    , title_name_(escape_path(title.name()))
    , is_oneshot_(is_oneshot(chapter.name(), chapter.sub_title()))
    , is_extra_(is_extra(chapter.name())) {
    
    // Capitalize first letter of each word
    bool capitalize = true;
    std::transform(title_name_.begin(), title_name_.end(), title_name_.begin(),
                   [&capitalize](char c) {
                       if (std::isspace(c)) {
                           capitalize = true;
                           return c;
                       }
                       if (capitalize) {
                           capitalize = false;
                           return static_cast<char>(std::toupper(c));
                       }
                       return c;
                   });
    
    if (is_windows()) {
        std::filesystem::path dest_path(destination_);
        std::string resolved = std::filesystem::absolute(dest_path).string();
        std::replace(resolved.begin(), resolved.end(), '/', '\\');
        destination_ = "\\\\?\\" + resolved;
    }
    
    if (is_oneshot_) {
        extra_info_.push_back("[Oneshot]");
    }
    
    if (add_chapter_title_) {
        extra_info_.push_back("[" + escape_path(chapter.sub_title()) + "]");
    }
    
    std::string next_chapter_name;
    if (next_chapter) {
        next_chapter_name = next_chapter->name();
    }
    
    chapter_prefix_ = format_chapter_prefix(title_name_, chapter.name(), 
                                          title.language(), next_chapter_name);
    chapter_suffix_ = format_chapter_suffix();
    chapter_name_ = chapter_prefix_ + " " + chapter_suffix_;
}

bool ExporterBase::is_extra(const std::string& chapter_name) const {
    std::string trimmed = chapter_name;
    // Remove '#' characters
    trimmed.erase(std::remove(trimmed.begin(), trimmed.end(), '#'), trimmed.end());
    // Trim whitespace
    trimmed.erase(0, trimmed.find_first_not_of(" \t"));
    trimmed.erase(trimmed.find_last_not_of(" \t") + 1);
    return trimmed == "ex";
}

std::string ExporterBase::format_chapter_prefix(const std::string& title_name,
                                               const std::string& chapter_name,
                                               int language,
                                               const std::string& next_chapter_name) const {
    std::vector<std::string> components = {title_name};
    
    if (static_cast<Language>(language) != Language::ENG) {
        // Convert language enum to string
        std::string lang_str;
        switch (static_cast<Language>(language)) {
            case Language::SPA: lang_str = "spa"; break;
            case Language::FRE: lang_str = "fre"; break;
            case Language::IND: lang_str = "ind"; break;
            case Language::POR: lang_str = "por"; break;
            case Language::RUS: lang_str = "rus"; break;
            case Language::THA: lang_str = "tha"; break;
            case Language::DEU: lang_str = "deu"; break;
            case Language::VIE: lang_str = "vie"; break;
            default: lang_str = "unk"; break;
        }
        components.push_back("[" + lang_str + "]");
    }
    
    components.push_back("-");
    
    std::string suffix = "";
    std::string prefix = "";
    std::optional<int> chapter_num;
    
    if (is_oneshot_) {
        chapter_num = 0;
    } else if (is_extra_ && !next_chapter_name.empty()) {
        suffix = "x1";
        chapter_num = chapter_name_to_int(next_chapter_name);
        if (chapter_num.has_value()) {
            chapter_num = chapter_num.value() - 1;
            prefix = chapter_num.value() < 1000 ? "c" : "d";
        }
    } else {
        chapter_num = chapter_name_to_int(chapter_name);
        if (chapter_num.has_value()) {
            prefix = chapter_num.value() < 1000 ? "c" : "d";
        }
    }
    
    if (chapter_num.has_value()) {
        std::ostringstream oss;
        oss << prefix << std::setfill('0') << std::setw(3) << chapter_num.value() << suffix;
        components.push_back(oss.str());
    } else {
        components.push_back(escape_path(chapter_name));
    }
    
    components.push_back("(web)");
    
    std::ostringstream result;
    for (size_t i = 0; i < components.size(); ++i) {
        if (i > 0) result << " ";
        result << components[i];
    }
    
    return result.str();
}

std::string ExporterBase::format_chapter_suffix() const {
    std::ostringstream oss;
    for (size_t i = 0; i < extra_info_.size(); ++i) {
        if (i > 0) oss << " ";
        oss << extra_info_[i];
    }
    if (!extra_info_.empty()) oss << " ";
    oss << "[Unknown]";
    return oss.str();
}

std::string ExporterBase::format_page_name(const PageIndex& page, const std::string& ext) const {
    std::string page_str;
    std::string clean_ext = ext;
    if (!clean_ext.empty() && clean_ext[0] == '.') {
        clean_ext = clean_ext.substr(1);
    }
    
    if (std::holds_alternative<int>(page)) {
        int p = std::get<int>(page);
        std::ostringstream oss;
        oss << "p" << std::setfill('0') << std::setw(3) << p;
        page_str = oss.str();
    } else {
        auto range = std::get<std::pair<int, int>>(page);
        std::ostringstream oss;
        oss << "p" << std::setfill('0') << std::setw(3) << range.first 
            << "-" << std::setfill('0') << std::setw(3) << range.second;
        page_str = oss.str();
    }
    
    return chapter_prefix_ + " - " + page_str + " " + chapter_suffix_ + "." + clean_ext;
}

// RawExporter implementation
RawExporter::RawExporter(const std::string& destination,
                        const manga::Title& title,
                        const manga::Chapter& chapter,
                        const manga::Chapter* next_chapter,
                        bool add_chapter_title,
                        bool add_chapter_subdir)
    : ExporterBase(destination, title, chapter, next_chapter, add_chapter_title, add_chapter_subdir)
    , path_(std::filesystem::path(destination_) / title_name_) {
    
    std::filesystem::create_directories(path_);
    
    if (add_chapter_subdir_) {
        path_ = path_ / std::filesystem::path(chapter_name_);
        std::filesystem::create_directories(path_);
    }
}

void RawExporter::add_image(const std::vector<uint8_t>& image_data, const PageIndex& index) {
    std::string filename = format_page_name(index);
    std::filesystem::path file_path = path_ / std::filesystem::path(filename);
    
    std::ofstream file(file_path, std::ios::binary);
    file.write(reinterpret_cast<const char*>(image_data.data()), image_data.size());
}

bool RawExporter::skip_image(const PageIndex& index) {
    std::string filename = format_page_name(index);
    std::filesystem::path file_path = path_ / std::filesystem::path(filename);
    return std::filesystem::exists(file_path);
}

// CBZExporter implementation with proper ZIP format
CBZExporter::CBZExporter(const std::string& destination,
                        const manga::Title& title,
                        const manga::Chapter& chapter,
                        const manga::Chapter* next_chapter,
                        bool add_chapter_title,
                        bool add_chapter_subdir)
    : ExporterBase(destination, title, chapter, next_chapter, add_chapter_title, add_chapter_subdir)
    , path_(std::filesystem::path(destination_))
    , skip_all_images_(false) {
    
    path_ = path_ / std::filesystem::path(title_name_);
    std::filesystem::create_directories(path_);
    path_ = path_ / std::filesystem::path(chapter_name_ + ".cbz");
    
    skip_all_images_ = std::filesystem::exists(path_);
}

void CBZExporter::add_image(const std::vector<uint8_t>& image_data, const PageIndex& index) {
    if (skip_all_images_) {
        return;
    }
    
    ZipEntry entry;
    entry.filename = format_page_name(index);
    entry.data = image_data;
    entry.crc32 = calculate_crc32(image_data);
    
    entries_.push_back(std::move(entry));
}

bool CBZExporter::skip_image(const PageIndex& index) {
    (void)index; // Suppress unused parameter warning
    return skip_all_images_;
}

void CBZExporter::close() {
    if (skip_all_images_ || entries_.empty()) {
        return;
    }
    
    write_zip_file();
}

// CRC32 table for ZIP format
static const uint32_t crc32_table[256] = {
    0x00000000, 0x77073096, 0xee0e612c, 0x990951ba, 0x076dc419, 0x706af48f,
    0xe963a535, 0x9e6495a3, 0x0edb8832, 0x79dcb8a4, 0xe0d5e91e, 0x97d2d988,
    0x09b64c2b, 0x7eb17cbd, 0xe7b82d07, 0x90bf1d91, 0x1db71064, 0x6ab020f2,
    0xf3b97148, 0x84be41de, 0x1adad47d, 0x6ddde4eb, 0xf4d4b551, 0x83d385c7,
    0x136c9856, 0x646ba8c0, 0xfd62f97a, 0x8a65c9ec, 0x14015c4f, 0x63066cd9,
    0xfa0f3d63, 0x8d080df5, 0x3b6e20c8, 0x4c69105e, 0xd56041e4, 0xa2677172,
    0x3c03e4d1, 0x4b04d447, 0xd20d85fd, 0xa50ab56b, 0x35b5a8fa, 0x42b2986c,
    0xdbbbc9d6, 0xacbcf940, 0x32d86ce3, 0x45df5c75, 0xdcd60dcf, 0xabd13d59,
    0x26d930ac, 0x51de003a, 0xc8d75180, 0xbfd06116, 0x21b4f4b5, 0x56b3c423,
    0xcfba9599, 0xb8bda50f, 0x2802b89e, 0x5f058808, 0xc60cd9b2, 0xb10be924,
    0x2f6f7c87, 0x58684c11, 0xc1611dab, 0xb6662d3d, 0x76dc4190, 0x01db7106,
    0x98d220bc, 0xefd5102a, 0x71b18589, 0x06b6b51f, 0x9fbfe4a5, 0xe8b8d433,
    0x7807c9a2, 0x0f00f934, 0x9609a88e, 0xe10e9818, 0x7f6a0dbb, 0x086d3d2d,
    0x91646c97, 0xe6635c01, 0x6b6b51f4, 0x1c6c6162, 0x856530d8, 0xf262004e,
    0x6c0695ed, 0x1b01a57b, 0x8208f4c1, 0xf50fc457, 0x65b0d9c6, 0x12b7e950,
    0x8bbeb8ea, 0xfcb9887c, 0x62dd1ddf, 0x15da2d49, 0x8cd37cf3, 0xfbd44c65,
    0x4db26158, 0x3ab551ce, 0xa3bc0074, 0xd4bb30e2, 0x4adfa541, 0x3dd895d7,
    0xa4d1c46d, 0xd3d6f4fb, 0x4369e96a, 0x346ed9fc, 0xad678846, 0xda60b8d0,
    0x44042d73, 0x33031de5, 0xaa0a4c5f, 0xdd0d7cc9, 0x5005713c, 0x270241aa,
    0xbe0b1010, 0xc90c2086, 0x5768b525, 0x206f85b3, 0xb966d409, 0xce61e49f,
    0x5edef90e, 0x29d9c998, 0xb0d09822, 0xc7d7a8b4, 0x59b33d17, 0x2eb40d81,
    0xb7bd5c3b, 0xc0ba6cad, 0xedb88320, 0x9abfb3b6, 0x03b6e20c, 0x74b1d29a,
    0xead54739, 0x9dd277af, 0x04db2615, 0x73dc1683, 0xe3630b12, 0x94643b84,
    0x0d6d6a3e, 0x7a6a5aa8, 0xe40ecf0b, 0x9309ff9d, 0x0a00ae27, 0x7d079eb1,
    0xf00f9344, 0x8708a3d2, 0x1e01f268, 0x6906c2fe, 0xf762575d, 0x806567cb,
    0x196c3671, 0x6e6b06e7, 0xfed41b76, 0x89d32be0, 0x10da7a5a, 0x67dd4acc,
    0xf9b9df6f, 0x8ebeeff9, 0x17b7be43, 0x60b08ed5, 0xd6d6a3e8, 0xa1d1937e,
    0x38d8c2c4, 0x4fdff252, 0xd1bb67f1, 0xa6bc5767, 0x3fb506dd, 0x48b2364b,
    0xd80d2bda, 0xaf0a1b4c, 0x36034af6, 0x41047a60, 0xdf60efc3, 0xa867df55,
    0x316e8eef, 0x4669be79, 0xcb61b38c, 0xbc66831a, 0x256fd2a0, 0x5268e236,
    0xcc0c7795, 0xbb0b4703, 0x220216b9, 0x5505262f, 0xc5ba3bbe, 0xb2bd0b28,
    0x2bb45a92, 0x5cb36a04, 0xc2d7ffa7, 0xb5d0cf31, 0x2cd99e8b, 0x5bdeae1d,
    0x9b64c2b0, 0xec63f226, 0x756aa39c, 0x026d930a, 0x9c0906a9, 0xeb0e363f,
    0x72076785, 0x05005713, 0x95bf4a82, 0xe2b87a14, 0x7bb12bae, 0x0cb61b38,
    0x92d28e9b, 0xe5d5be0d, 0x7cdcefb7, 0x0bdbdf21, 0x86d3d2d4, 0xf1d4e242,
    0x68ddb3f8, 0x1fda836e, 0x81be16cd, 0xf6b9265b, 0x6fb077e1, 0x18b74777,
    0x88085ae6, 0xff0f6a70, 0x66063bca, 0x11010b5c, 0x8f659eff, 0xf862ae69,
    0x616bffd3, 0x166ccf45, 0xa00ae278, 0xd70dd2ee, 0x4e048354, 0x3903b3c2,
    0xa7672661, 0xd06016f7, 0x4969474d, 0x3e6e77db, 0xaed16a4a, 0xd9d65adc,
    0x40df0b66, 0x37d83bf0, 0xa9bcae53, 0xdebb9ec5, 0x47b2cf7f, 0x30b5ffe9,
    0xbdbdf21c, 0xcabac28a, 0x53b39330, 0x24b4a3a6, 0xbad03605, 0xcdd70693,
    0x54de5729, 0x23d967bf, 0xb3667a2e, 0xc4614ab8, 0x5d681b02, 0x2a6f2b94,
    0xb40bbe37, 0xc30c8ea1, 0x5a05df1b, 0x2d02ef8d
};

uint32_t CBZExporter::calculate_crc32(const std::vector<uint8_t>& data) {
    uint32_t crc = 0xFFFFFFFF;
    for (uint8_t byte : data) {
        crc = crc32_table[(crc ^ byte) & 0xFF] ^ (crc >> 8);
    }
    return crc ^ 0xFFFFFFFF;
}

void CBZExporter::write_zip_file() {
    std::ofstream file(path_, std::ios::binary);
    if (!file.is_open()) {
        return;
    }

    // Write local file headers and data
    std::vector<uint32_t> local_header_offsets;
    
    for (const auto& entry : entries_) {
        local_header_offsets.push_back(static_cast<uint32_t>(file.tellp()));
        
        // Local file header signature
        uint32_t signature = 0x04034b50;
        file.write(reinterpret_cast<const char*>(&signature), 4);
        
        // Version needed to extract (2.0)
        uint16_t version = 20;
        file.write(reinterpret_cast<const char*>(&version), 2);
        
        // General purpose bit flag
        uint16_t flags = 0;
        file.write(reinterpret_cast<const char*>(&flags), 2);
        
        // Compression method (0 = stored)
        uint16_t compression = 0;
        file.write(reinterpret_cast<const char*>(&compression), 2);
        
        // Last mod time and date (set to 0 for simplicity)
        uint32_t mod_time_date = 0;
        file.write(reinterpret_cast<const char*>(&mod_time_date), 4);
        
        // CRC-32
        file.write(reinterpret_cast<const char*>(&entry.crc32), 4);
        
        // Compressed size
        uint32_t compressed_size = static_cast<uint32_t>(entry.data.size());
        file.write(reinterpret_cast<const char*>(&compressed_size), 4);
        
        // Uncompressed size
        uint32_t uncompressed_size = static_cast<uint32_t>(entry.data.size());
        file.write(reinterpret_cast<const char*>(&uncompressed_size), 4);
        
        // File name length
        uint16_t filename_length = static_cast<uint16_t>(entry.filename.length());
        file.write(reinterpret_cast<const char*>(&filename_length), 2);
        
        // Extra field length
        uint16_t extra_length = 0;
        file.write(reinterpret_cast<const char*>(&extra_length), 2);
        
        // File name
        file.write(entry.filename.c_str(), filename_length);
        
        // File data
        file.write(reinterpret_cast<const char*>(entry.data.data()), entry.data.size());
    }
    
    // Central directory start offset
    uint32_t central_dir_offset = static_cast<uint32_t>(file.tellp());
    
    // Write central directory
    for (size_t i = 0; i < entries_.size(); ++i) {
        const auto& entry = entries_[i];
        
        // Central directory signature
        uint32_t signature = 0x02014b50;
        file.write(reinterpret_cast<const char*>(&signature), 4);
        
        // Version made by
        uint16_t version_made = 20;
        file.write(reinterpret_cast<const char*>(&version_made), 2);
        
        // Version needed to extract
        uint16_t version_needed = 20;
        file.write(reinterpret_cast<const char*>(&version_needed), 2);
        
        // General purpose bit flag
        uint16_t flags = 0;
        file.write(reinterpret_cast<const char*>(&flags), 2);
        
        // Compression method
        uint16_t compression = 0;
        file.write(reinterpret_cast<const char*>(&compression), 2);
        
        // Last mod time and date
        uint32_t mod_time_date = 0;
        file.write(reinterpret_cast<const char*>(&mod_time_date), 4);
        
        // CRC-32
        file.write(reinterpret_cast<const char*>(&entry.crc32), 4);
        
        // Compressed size
        uint32_t compressed_size = static_cast<uint32_t>(entry.data.size());
        file.write(reinterpret_cast<const char*>(&compressed_size), 4);
        
        // Uncompressed size
        uint32_t uncompressed_size = static_cast<uint32_t>(entry.data.size());
        file.write(reinterpret_cast<const char*>(&uncompressed_size), 4);
        
        // File name length
        uint16_t filename_length = static_cast<uint16_t>(entry.filename.length());
        file.write(reinterpret_cast<const char*>(&filename_length), 2);
        
        // Extra field length
        uint16_t extra_length = 0;
        file.write(reinterpret_cast<const char*>(&extra_length), 2);
        
        // File comment length
        uint16_t comment_length = 0;
        file.write(reinterpret_cast<const char*>(&comment_length), 2);
        
        // Disk number start
        uint16_t disk_start = 0;
        file.write(reinterpret_cast<const char*>(&disk_start), 2);
        
        // Internal file attributes
        uint16_t internal_attr = 0;
        file.write(reinterpret_cast<const char*>(&internal_attr), 2);
        
        // External file attributes
        uint32_t external_attr = 0;
        file.write(reinterpret_cast<const char*>(&external_attr), 4);
        
        // Relative offset of local header
        file.write(reinterpret_cast<const char*>(&local_header_offsets[i]), 4);
        
        // File name
        file.write(entry.filename.c_str(), filename_length);
    }
    
    // End of central directory record
    uint32_t central_dir_size = static_cast<uint32_t>(file.tellp()) - central_dir_offset;
    
    // End of central directory signature
    uint32_t end_signature = 0x06054b50;
    file.write(reinterpret_cast<const char*>(&end_signature), 4);
    
    // Number of this disk
    uint16_t disk_number = 0;
    file.write(reinterpret_cast<const char*>(&disk_number), 2);
    
    // Disk where central directory starts
    uint16_t central_disk = 0;
    file.write(reinterpret_cast<const char*>(&central_disk), 2);
    
    // Number of central directory records on this disk
    uint16_t records_on_disk = static_cast<uint16_t>(entries_.size());
    file.write(reinterpret_cast<const char*>(&records_on_disk), 2);
    
    // Total number of central directory records
    uint16_t total_records = static_cast<uint16_t>(entries_.size());
    file.write(reinterpret_cast<const char*>(&total_records), 2);
    
    // Size of central directory
    file.write(reinterpret_cast<const char*>(&central_dir_size), 4);
    
    // Offset of start of central directory
    file.write(reinterpret_cast<const char*>(&central_dir_offset), 4);
    
    // ZIP file comment length
    uint16_t comment_length = 0;
    file.write(reinterpret_cast<const char*>(&comment_length), 2);
    
    file.close();
}

} // namespace mloader