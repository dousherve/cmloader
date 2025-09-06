#pragma once
#include <string>
#include <vector>
#include <unordered_map>
#include <unordered_set>
#include <functional>
#include <memory>
#include <optional>
#include <limits>

// Forward declarations for protobuf types
namespace manga {
    class MangaViewer;
    class TitleDetailView;
    class Title;
    class Chapter;
}

namespace mloader {

class ExporterBase;

using MangaList = std::unordered_map<uint32_t, std::unordered_set<uint32_t>>; // Title ID -> Set[Chapter ID]

class MangaLoader {
public:
    using ExporterFactory = std::function<std::unique_ptr<ExporterBase>(
        const manga::Title&, 
        const manga::Chapter&, 
        const manga::Chapter*
    )>;

    MangaLoader(ExporterFactory exporter_factory,
                const std::string& quality = "super_high",
                bool split = false);
    
    // For proper unique_ptr destruction of forward declared class
    ~MangaLoader();
    
    void download(const std::unordered_set<uint32_t>& title_ids = {},
                  const std::unordered_set<uint32_t>& chapter_ids = {},
                  int min_chapter = 0,
                  int max_chapter = std::numeric_limits<int>::max(),
                  bool last_chapter = false);

private:
    struct ChapterMeta {
        uint32_t id;
        std::string name;
    };

    std::vector<uint8_t> decrypt_image(const std::string& url, const std::string& encryption_hex);
    std::unique_ptr<manga::MangaViewer> load_pages(uint32_t chapter_id);
    std::unique_ptr<manga::TitleDetailView> get_title_details(uint32_t title_id);
    
    MangaList normalize_ids(const std::unordered_set<uint32_t>& title_ids,
                           const std::unordered_set<uint32_t>& chapter_ids,
                           int min_chapter,
                           int max_chapter,
                           bool last_chapter);
    
    void download_impl(const MangaList& manga_list);

    ExporterFactory exporter_factory_;
    std::string quality_;
    bool split_;
    std::string api_url_;
    
    // Cache for loaded pages and title details
    std::unordered_map<uint32_t, std::unique_ptr<manga::MangaViewer>> page_cache_;
    std::unordered_map<uint32_t, std::unique_ptr<manga::TitleDetailView>> title_cache_;
    
    class HttpSession;
    std::unique_ptr<HttpSession> session_;
};

} // namespace mloader