#include "loader.hpp"
#include "exporter.hpp"
#include "utils.hpp"
#include "constants.hpp"
#include "proto/response.pb.h"
#include <curl/curl.h>
#include <algorithm>
#include <iostream>
#include <sstream>
#include <iomanip>
#include <limits>

namespace mloader {

// HTTP Session wrapper for libcurl
class MangaLoader::HttpSession {
public:
    HttpSession() {
        curl_ = curl_easy_init();
        if (curl_) {
            curl_easy_setopt(curl_, CURLOPT_USERAGENT, 
                           "Mozilla/5.0 (Windows NT 10.0; Win64; x64; rv:72.0) Gecko/20100101 Firefox/72.0");
            curl_easy_setopt(curl_, CURLOPT_WRITEFUNCTION, WriteCallback);
            // Enable SSL certificate verification and proper cleanup
            curl_easy_setopt(curl_, CURLOPT_SSL_VERIFYPEER, 1L);
            curl_easy_setopt(curl_, CURLOPT_SSL_VERIFYHOST, 2L);
        }
    }
    
    ~HttpSession() {
        if (curl_) {
            curl_easy_cleanup(curl_);
        }
    }
    
    std::vector<uint8_t> get(const std::string& url) {
        if (!curl_) return {};
        
        response_data_.clear();
        curl_easy_setopt(curl_, CURLOPT_URL, url.c_str());
        curl_easy_setopt(curl_, CURLOPT_WRITEDATA, &response_data_);
        
        CURLcode res = curl_easy_perform(curl_);
        if (res != CURLE_OK) {
            std::cerr << "curl_easy_perform() failed: " << curl_easy_strerror(res) << std::endl;
            return {};
        }
        
        return response_data_;
    }

private:
    static size_t WriteCallback(void* contents, size_t size, size_t nmemb, std::vector<uint8_t>* response) {
        size_t total_size = size * nmemb;
        uint8_t* data = static_cast<uint8_t*>(contents);
        response->insert(response->end(), data, data + total_size);
        return total_size;
    }

    CURL* curl_;
    std::vector<uint8_t> response_data_;
};

MangaLoader::MangaLoader(ExporterFactory exporter_factory,
                        const std::string& quality,
                        bool split)
    : exporter_factory_(std::move(exporter_factory))
    , quality_(quality)
    , split_(split)
    , api_url_("https://jumpg-webapi.tokyo-cdn.com")
    , session_(std::make_unique<HttpSession>()) {
}

MangaLoader::~MangaLoader() = default;

std::vector<uint8_t> MangaLoader::decrypt_image(const std::string& url, const std::string& encryption_hex) {
    auto data = session_->get(url);
    if (data.empty()) {
        return {};
    }
    
    // Convert hex string to bytes
    std::vector<uint8_t> key;
    for (size_t i = 0; i < encryption_hex.length(); i += 2) {
        std::string hex_byte = encryption_hex.substr(i, 2);
        uint8_t byte = static_cast<uint8_t>(std::stoul(hex_byte, nullptr, 16));
        key.push_back(byte);
    }
    
    // XOR decrypt
    size_t key_len = key.size();
    for (size_t i = 0; i < data.size(); ++i) {
        data[i] ^= key[i % key_len];
    }
    
    return data;
}

std::unique_ptr<manga::MangaViewer> MangaLoader::load_pages(uint32_t chapter_id) {
    auto it = page_cache_.find(chapter_id);
    if (it != page_cache_.end()) {
        return std::make_unique<manga::MangaViewer>(*it->second);
    }
    
    std::string url = api_url_ + "/api/manga_viewer";
    std::string full_url = url + "?chapter_id=" + std::to_string(chapter_id) +
                          "&split=" + (split_ ? "yes" : "no") +
                          "&img_quality=" + quality_;
    
    auto response_data = session_->get(full_url);
    if (response_data.empty()) {
        return nullptr;
    }
    
    auto response = std::make_unique<manga::Response>();
    if (!response->ParseFromArray(response_data.data(), response_data.size())) {
        return nullptr;
    }
    
    auto viewer = std::make_unique<manga::MangaViewer>(response->success().manga_viewer());
    page_cache_[chapter_id] = std::make_unique<manga::MangaViewer>(*viewer);
    
    return viewer;
}

std::unique_ptr<manga::TitleDetailView> MangaLoader::get_title_details(uint32_t title_id) {
    auto it = title_cache_.find(title_id);
    if (it != title_cache_.end()) {
        return std::make_unique<manga::TitleDetailView>(*it->second);
    }
    
    std::string url = api_url_ + "/api/title_detailV3";
    std::string full_url = url + "?title_id=" + std::to_string(title_id);
    
    auto response_data = session_->get(full_url);
    if (response_data.empty()) {
        return nullptr;
    }
    
    auto response = std::make_unique<manga::Response>();
    if (!response->ParseFromArray(response_data.data(), response_data.size())) {
        return nullptr;
    }
    
    auto detail_view = std::make_unique<manga::TitleDetailView>(response->success().title_detail_view());
    title_cache_[title_id] = std::make_unique<manga::TitleDetailView>(*detail_view);
    
    return detail_view;
}

MangaList MangaLoader::normalize_ids(const std::unordered_set<uint32_t>& title_ids,
                                    const std::unordered_set<uint32_t>& chapter_ids,
                                    int min_chapter,
                                    int max_chapter,
                                    bool last_chapter) {
    if (title_ids.empty() && chapter_ids.empty()) {
        throw std::runtime_error("Expected at least one title or chapter id");
    }
    
    std::unordered_set<uint32_t> remaining_title_ids = title_ids;
    MangaList mangas;
    std::unordered_map<uint32_t, std::vector<ChapterMeta>> chapter_metas;
    
    // Process individual chapters
    for (uint32_t cid : chapter_ids) {
        auto viewer = load_pages(cid);
        if (!viewer) continue;
        
        uint32_t title_id = viewer->title_id();
        
        if (remaining_title_ids.count(title_id)) {
            remaining_title_ids.erase(title_id);
            // Add all chapters from this title
            for (const auto& chapter : viewer->chapters()) {
                chapter_metas[title_id].push_back({chapter.chapter_id(), chapter.name()});
            }
        } else {
            // Add just this chapter
            chapter_metas[title_id].push_back({viewer->chapter_id(), viewer->chapter_name()});
        }
    }
    
    // Process remaining titles
    for (uint32_t tid : remaining_title_ids) {
        auto details = get_title_details(tid);
        if (!details) continue;
        
        for (const auto& group : details->chapter_list_group()) {
            for (const auto& chapter : group.first_chapter_list()) {
                chapter_metas[tid].push_back({chapter.chapter_id(), chapter.name()});
            }
            for (const auto& chapter : group.last_chapter_list()) {
                chapter_metas[tid].push_back({chapter.chapter_id(), chapter.name()});
            }
        }
    }
    
    // Filter chapters based on criteria
    for (auto& [tid, chapters] : chapter_metas) {
        std::vector<ChapterMeta> filtered_chapters;
        
        if (last_chapter && !chapters.empty()) {
            filtered_chapters.push_back(chapters.back());
        } else {
            for (const auto& c : chapters) {
                auto chapter_num = chapter_name_to_int(c.name);
                int num = chapter_num.value_or(0);
                if (num >= min_chapter && num <= max_chapter) {
                    filtered_chapters.push_back(c);
                }
            }
        }
        
        std::unordered_set<uint32_t> chapter_id_set;
        for (const auto& c : filtered_chapters) {
            chapter_id_set.insert(c.id);
        }
        
        mangas[tid] = chapter_id_set;
    }
    
    return mangas;
}

void MangaLoader::download_impl(const MangaList& manga_list) {
    size_t manga_num = manga_list.size();
    size_t title_index = 0;
    
    for (const auto& [title_id, chapters] : manga_list) {
        ++title_index;
        
        auto details = get_title_details(title_id);
        if (!details) continue;
        
        const auto& title = details->title();
        std::string title_name = title.name();
        
        std::cout << title_index << "/" << manga_num << ") Manga: " << title_name << std::endl;
        std::cout << "    Author: " << title.author() << std::endl;
        
        size_t chapter_num = chapters.size();
        size_t chapter_index = 0;
        
        // Sort chapters
        std::vector<uint32_t> sorted_chapters(chapters.begin(), chapters.end());
        std::sort(sorted_chapters.begin(), sorted_chapters.end());
        
        for (uint32_t chapter_id : sorted_chapters) {
            ++chapter_index;
            
            auto viewer = load_pages(chapter_id);
            if (!viewer) continue;
            
            const auto& last_page = viewer->pages(viewer->pages_size() - 1).last_page();
            const auto& chapter = last_page.current_chapter();
            const manga::Chapter* next_chapter = nullptr;
            
            if (last_page.next_chapter().chapter_id() != 0) {
                next_chapter = &last_page.next_chapter();
            }
            
            std::string chapter_name = viewer->chapter_name();
            std::cout << "    " << chapter_index << "/" << chapter_num << ") "
                      << "Chapter " << chapter_name << ": " << chapter.sub_title() << std::endl;
            
            auto exporter = exporter_factory_(title, chapter, next_chapter);
            
            std::vector<const manga::MangaPage*> pages;
            for (const auto& page : viewer->pages()) {
                if (page.has_manga_page() && !page.manga_page().image_url().empty()) {
                    pages.push_back(&page.manga_page());
                }
            }
            
            int page_counter = 0;
            for (const auto* page : pages) {
                PageIndex page_index;
                if (static_cast<PageType>(page->type()) == PageType::DOUBLE) {
                    page_index = std::make_pair(page_counter, page_counter + 1);
                    page_counter += 2;
                } else {
                    page_index = page_counter;
                    ++page_counter;
                }
                
                if (!exporter->skip_image(page_index)) {
                    auto image_data = decrypt_image(page->image_url(), page->encryption_key());
                    if (!image_data.empty()) {
                        exporter->add_image(image_data, page_index);
                    }
                }
            }
            
            exporter->close();
        }
    }
}

void MangaLoader::download(const std::unordered_set<uint32_t>& title_ids,
                          const std::unordered_set<uint32_t>& chapter_ids,
                          int min_chapter,
                          int max_chapter,
                          bool last_chapter) {
    auto manga_list = normalize_ids(title_ids, chapter_ids, min_chapter, max_chapter, last_chapter);
    download_impl(manga_list);
}

} // namespace mloader