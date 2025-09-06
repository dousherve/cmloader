#include "loader.hpp"
#include "exporter.hpp"
#include "proto/response.pb.h"
#include <curl/curl.h>
#include <iostream>
#include <regex>
#include <unordered_set>
#include <memory>
#include <limits>

namespace {

struct Config {
    std::string out_dir = "mloader_downloads";
    bool raw = false;
    std::string quality = "super_high";
    bool split = false;
    int begin = 0;
    int end = std::numeric_limits<int>::max();
    bool last = false;
    bool chapter_title = false;
    bool chapter_subdir = false;
    std::unordered_set<uint32_t> chapters;
    std::unordered_set<uint32_t> titles;
};

void print_usage() {
    std::cout << R"(
mloader - Command-line tool to download manga from mangaplus

Usage: mloader [OPTIONS] URLS...

Options:
  -o, --out <directory>     Save directory (default: mloader_downloads)
  -r, --raw                 Save raw images
  -q, --quality <quality>   Image quality: super_high, high, low (default: super_high)
  -s, --split               Split combined images
  -c, --chapter <id>        Chapter id (can be repeated)
  -t, --title <id>          Title id (can be repeated)
  -b, --begin <num>         Minimal chapter to try to download (default: 0)
  -e, --end <num>           Maximal chapter to try to download
  -l, --last               Download only the last chapter for title
  --chapter-title          Include chapter titles in filenames
  --chapter-subdir         Save raw images in sub directory by chapter
  -h, --help               Show this help message

Examples:
  mloader https://mangaplus.shueisha.co.jp/viewer/1
  mloader https://mangaplus.shueisha.co.jp/titles/2 -o .
  mloader https://mangaplus.shueisha.co.jp/viewer/1 https://mangaplus.shueisha.co.jp/titles/2 -r -q low
)";
}

bool parse_url(const std::string& url, Config& config) {
    std::regex url_regex(R"((\w+)/(\d+))");
    std::smatch match;
    
    if (!std::regex_search(url, match, url_regex)) {
        std::cerr << "Invalid url: " << url << std::endl;
        return false;
    }
    
    try {
        std::string type = match[1].str();
        uint32_t id = static_cast<uint32_t>(std::stoul(match[2].str()));
        
        if (type == "titles") {
            config.titles.insert(id);
        } else if (type == "viewer") {
            config.chapters.insert(id);
        } else {
            std::cerr << "Invalid url type: " << type << std::endl;
            return false;
        }
    } catch (const std::exception& e) {
        std::cerr << "Invalid url: " << url << " - " << e.what() << std::endl;
        return false;
    }
    
    return true;
}

Config parse_args(int argc, char* argv[]) {
    Config config;
    
    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        
        if (arg == "-h" || arg == "--help") {
            print_usage();
            exit(0);
        } else if (arg == "-o" || arg == "--out") {
            if (i + 1 < argc) {
                config.out_dir = argv[++i];
            } else {
                std::cerr << "Option " << arg << " requires an argument" << std::endl;
                exit(1);
            }
        } else if (arg == "-r" || arg == "--raw") {
            config.raw = true;
        } else if (arg == "-q" || arg == "--quality") {
            if (i + 1 < argc) {
                config.quality = argv[++i];
                if (config.quality != "super_high" && config.quality != "high" && config.quality != "low") {
                    std::cerr << "Invalid quality: " << config.quality << std::endl;
                    exit(1);
                }
            } else {
                std::cerr << "Option " << arg << " requires an argument" << std::endl;
                exit(1);
            }
        } else if (arg == "-s" || arg == "--split") {
            config.split = true;
        } else if (arg == "-c" || arg == "--chapter") {
            if (i + 1 < argc) {
                try {
                    config.chapters.insert(static_cast<uint32_t>(std::stoul(argv[++i])));
                } catch (const std::exception& e) {
                    std::cerr << "Invalid chapter id: " << argv[i] << std::endl;
                    exit(1);
                }
            } else {
                std::cerr << "Option " << arg << " requires an argument" << std::endl;
                exit(1);
            }
        } else if (arg == "-t" || arg == "--title") {
            if (i + 1 < argc) {
                try {
                    config.titles.insert(static_cast<uint32_t>(std::stoul(argv[++i])));
                } catch (const std::exception& e) {
                    std::cerr << "Invalid title id: " << argv[i] << std::endl;
                    exit(1);
                }
            } else {
                std::cerr << "Option " << arg << " requires an argument" << std::endl;
                exit(1);
            }
        } else if (arg == "-b" || arg == "--begin") {
            if (i + 1 < argc) {
                try {
                    config.begin = std::stoi(argv[++i]);
                } catch (const std::exception& e) {
                    std::cerr << "Invalid begin value: " << argv[i] << std::endl;
                    exit(1);
                }
            } else {
                std::cerr << "Option " << arg << " requires an argument" << std::endl;
                exit(1);
            }
        } else if (arg == "-e" || arg == "--end") {
            if (i + 1 < argc) {
                try {
                    config.end = std::stoi(argv[++i]);
                } catch (const std::exception& e) {
                    std::cerr << "Invalid end value: " << argv[i] << std::endl;
                    exit(1);
                }
            } else {
                std::cerr << "Option " << arg << " requires an argument" << std::endl;
                exit(1);
            }
        } else if (arg == "-l" || arg == "--last") {
            config.last = true;
        } else if (arg == "--chapter-title") {
            config.chapter_title = true;
        } else if (arg == "--chapter-subdir") {
            config.chapter_subdir = true;
        } else if (arg.substr(0, 4) == "http") {
            if (!parse_url(arg, config)) {
                exit(1);
            }
        } else {
            std::cerr << "Unknown option: " << arg << std::endl;
            exit(1);
        }
    }
    
    return config;
}

} // anonymous namespace

int main(int argc, char* argv[]) {
    // Initialize libcurl globally
    CURLcode curl_result = curl_global_init(CURL_GLOBAL_DEFAULT);
    if (curl_result != CURLE_OK) {
        std::cerr << "Failed to initialize libcurl: " << curl_easy_strerror(curl_result) << std::endl;
        return 1;
    }
    
    // Initialize protobuf
    GOOGLE_PROTOBUF_VERIFY_VERSION;
    
    std::cout << R"(
            _                 _
  _ __ ___ | | ___   __ _  __| | ___ _ __
 | '_ ` _ \| |/ _ \ / _` |/ _` |/ _ \ '__|
 | | | | | | | (_) | (_| | (_| |  __/ |
 |_| |_| |_|_|\___/ \__,_|\__,_|\___|_|
)" << std::endl;

    auto config = parse_args(argc, argv);
    
    if (config.chapters.empty() && config.titles.empty()) {
        print_usage();
        return 1;
    }
    
    std::cout << "Started export" << std::endl;
    
    // Create exporter factory
    auto exporter_factory = [&config](const manga::Title& title, 
                                      const manga::Chapter& chapter, 
                                      const manga::Chapter* next_chapter) -> std::unique_ptr<mloader::ExporterBase> {
        if (config.raw) {
            return std::make_unique<mloader::RawExporter>(
                config.out_dir, title, chapter, next_chapter, 
                config.chapter_title, config.chapter_subdir
            );
        } else {
            return std::make_unique<mloader::CBZExporter>(
                config.out_dir, title, chapter, next_chapter, 
                config.chapter_title, config.chapter_subdir
            );
        }
    };
    
    int return_code = 0;
    try {
        mloader::MangaLoader loader(exporter_factory, config.quality, config.split);
        loader.download(config.titles, config.chapters, config.begin, config.end, config.last);
        std::cout << "SUCCESS" << std::endl;
    } catch (const std::exception& e) {
        std::cerr << "Failed to download manga: " << e.what() << std::endl;
        return_code = 1;
    }
    
    // Clean up protobuf
    google::protobuf::ShutdownProtobufLibrary();
    
    // Clean up libcurl globally
    curl_global_cleanup();
    
    return return_code;
}