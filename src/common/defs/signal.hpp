
//  Xero
//  Copyright (c) 2026 Fooxygen.
//  Licensed under the MIT License.

#pragma once

#include <string>
#include <utility>

enum class LoopSignal {
    Break, Continue
};

inline std::string LoopSignalName(LoopSignal signal) {
    using enum LoopSignal;
    switch (signal) {
        case Break:    return "break";
        case Continue: return "continue";

        default:       std::unreachable();
    }
}
