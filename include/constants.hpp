#pragma once

namespace mloader {

enum class Language {
    ENG = 0,
    SPA = 1,
    FRE = 2,
    IND = 3,
    POR = 4,
    RUS = 5,
    THA = 6,
    DEU = 7,
    VIE = 9
};

enum class ChapterType {
    LATEST = 0,
    SEQUENCE = 1,
    NOSEQUENCE = 2
};

enum class PageType {
    SINGLE = 0,
    LEFT = 1,
    RIGHT = 2,
    DOUBLE = 3
};

} // namespace mloader