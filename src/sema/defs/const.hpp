
//  Xero
//  Copyright (c) 2026 Fooxygen.
//  Licensed under the MIT License.

#pragma once

#include <string_view>

namespace sema::type_protocol {

    // Construct
    inline constexpr std::string_view Make      = "@make";

    // Cast
    inline constexpr std::string_view Cast      = "@cast";

    // Ownership
    inline constexpr std::string_view Copy      = "@copy";
    inline constexpr std::string_view Release   = "@release";

    // Assign
    inline constexpr std::string_view Assign    = "@assign";

    // Print
    inline constexpr std::string_view Print     = "@print";

    // Arithmetic Operator
    inline constexpr std::string_view Plus      = "@plus";
    inline constexpr std::string_view Minus     = "@minus";
    inline constexpr std::string_view Star      = "@star";
    inline constexpr std::string_view Slash     = "@slash";
    inline constexpr std::string_view Neg       = "@neg";
    inline constexpr std::string_view Modt      = "@modt";
    inline constexpr std::string_view Modf      = "@modf";

    // Comparison Operator
    inline constexpr std::string_view Gt        = "@gt";
    inline constexpr std::string_view Lt        = "@lt";
    inline constexpr std::string_view Ge        = "@ge";
    inline constexpr std::string_view Le        = "@le";
    inline constexpr std::string_view Eq        = "@eq";
    inline constexpr std::string_view Neq       = "@neq";

    // Logical Operator
    inline constexpr std::string_view And       = "@and";
    inline constexpr std::string_view Or        = "@or";
    inline constexpr std::string_view Not       = "@not";
    
    // Container Operator
    inline constexpr std::string_view Pick      = "@pick";
}
