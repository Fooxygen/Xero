
//  Xero
//  Copyright (c) 2026 Fooxygen.
//  Licensed under the MIT License.

#pragma once

#include <string_view>

namespace sema::type_protocol {

    // Construct
    inline constexpr std::string_view kMake     = "@make";

    // Cast
    inline constexpr std::string_view kCast     = "@cast";

    // Ownership
    inline constexpr std::string_view kCopy     = "@copy";
    inline constexpr std::string_view kRelease  = "@release";

    // Assign
    inline constexpr std::string_view kAssign   = "@assign";

    // Print
    inline constexpr std::string_view kPrint    = "@print";

    // Arithmetic Operator
    inline constexpr std::string_view kPlus     = "@plus";
    inline constexpr std::string_view kMinus    = "@minus";
    inline constexpr std::string_view kStar     = "@star";
    inline constexpr std::string_view kSlash    = "@slash";
    inline constexpr std::string_view kNeg      = "@neg";
    inline constexpr std::string_view kModt     = "@modt";
    inline constexpr std::string_view kModf     = "@modf";

    // Comparison Operator
    inline constexpr std::string_view kGt       = "@gt";
    inline constexpr std::string_view kLt       = "@lt";
    inline constexpr std::string_view kGe       = "@ge";
    inline constexpr std::string_view kLe       = "@le";
    inline constexpr std::string_view kEq       = "@eq";
    inline constexpr std::string_view kNeq      = "@neq";

    // Logical Operator
    inline constexpr std::string_view kAnd      = "@and";
    inline constexpr std::string_view kOr       = "@or";
    inline constexpr std::string_view kNot      = "@not";
    
    // Container Operator
    inline constexpr std::string_view kPick     = "@pick";
}
