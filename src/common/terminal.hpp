
//  Xero
//  Copyright (c) 2026 Fooxygen.
//  Licensed under the MIT License.

#pragma once

#include <iostream>
#include <string_view>

#include "common/options.hpp"

enum class Highlight {
    Default,
    Gray,       // module
    Red,        // logerr, false
    Green,      // finish, true, char, string
    Yellow,     // logwarn
    Blue,       // id
    Magenta,    // asttype
    Cyan,       // loc
    White,
    Orange      // token, astnode, number
};

inline void HighlightPrint(std::string_view text, Highlight highlight) {
    auto AnsiCodeGet = [](Highlight highlight) -> std::string_view {
        using enum Highlight;
        switch (highlight) {
            case Default:   return "\033[0m";
            case Gray:      return "\033[90m";
            case Red:       return "\033[91m";
            case Green:     return "\033[92m";
            case Yellow:    return "\033[93m";
            case Blue:      return "\033[94m";
            case Magenta:   return "\033[95m";
            case Cyan:      return "\033[96m";
            case White:     return "\033[97m";
            case Orange:    return "\033[38;5;214m";
            
            default:        return "\033[0m";
        }
    };

    if (Options::is_highlight_visible) {
        std::cerr << AnsiCodeGet(highlight);
    }

    std::cerr << text;

    if (Options::is_highlight_visible) {
        std::cerr << AnsiCodeGet(Highlight::Default);
    }
}
inline void HighlightLinePrint(std::string_view text, Highlight highlight) {
    HighlightPrint(text, highlight);
    std::cerr << std::endl;
}
