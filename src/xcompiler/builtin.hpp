
//  Xero
//  Copyright (c) 2026 Fooxygen.
//  Licensed under the MIT License.

#pragma once

#include "llvm/IR/Function.h"

#include "sema/defs/fn.hpp"

namespace xcompiler {
    class IRGen;

    // LibC

    llvm::Function* LibCLookup(IRGen& gen, const std::string& name, llvm::FunctionType* fn_type);
    llvm::Function* LibC_printf(IRGen& gen);
    llvm::Function* LibC_malloc(IRGen& gen);
    llvm::Function* LibC_realloc(IRGen& gen);
    llvm::Function* LibC_free(IRGen& gen);
    llvm::Function* LibC_memmove(IRGen& gen);
    llvm::Function* LibC_read(IRGen& gen);
    llvm::Function* LibC_write(IRGen& gen);
    llvm::Function* LibC_exit(IRGen& gen);

    // Built-in Function

    void BuiltinFnRegister(sema::FnScope& fn_scope);
}
