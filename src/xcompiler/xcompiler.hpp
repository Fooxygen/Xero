
//  Xero
//  Copyright (c) 2026 Fooxygen.
//  Licensed under the MIT License.

#pragma once

#include <vector>
#include <filesystem>

#include "llvm/Support/Program.h"

#include "common/config.hpp"
#include "common/log.hpp"
#include "common/defs/ast.hpp"
#include "common/defs/const.hpp"
#include "context/module.hpp"
#include "sema/defs/fn.hpp"
#include "xcompiler/backend/backend.hpp"
#include "xcompiler/builtin.hpp"
#include "xcompiler/defs/type.hpp"
#include "xcompiler/ir/gen.hpp"
#include "xcompiler/optimizer/optimizer.hpp"

namespace xcompiler {

    class Xcompiler {
    private:
        const Config&  config_;
        sema::FnScope& fn_scope_;

    public:
        Xcompiler(const Config& config, sema::FnScope& fn_scope) : config_(config), fn_scope_(fn_scope) {}

    public:
        void Run(std::vector<context::Module>& modules) {

            // Project
            auto project_name = config_.project_.name_;
            auto profile_path =
                config_.project_.build_.path_ /
                config_.project_.profile_.name_;

            // TypeImpl
            {
                TypeImplTable::Init();

                // For Struct and Enum
                for (auto& module : modules) {
                    for (auto& child : ((BlockExpr&)*module.root()).children_) {
                        if (child->type_ == AstNode::Type::StructDeclExpr) {
                            TypeImplTable::Init_struct(
                                (sema::StructType*)((StructDeclExpr&)*child).resolved_type_
                            );
                        }
                        if (child->type_ == AstNode::Type::EnumDeclExpr) {
                            TypeImplTable::Init_enum(
                                (sema::EnumType*)((EnumDeclExpr&)*child).resolved_type_
                            );
                        }
                    }
                }

                // For Tuple
                for (auto& [elems, tuple_type] : sema::TypeTable::tuple_cache()) {
                    TypeImplTable::Init_tuple(tuple_type);
                }
            }

            // Builtin
            BuiltinFnRegister(fn_scope_);

            // Backend
            Backend backend;

            // IR Gen and Output
            auto ir_path = profile_path / "ir";
            IRGen irgen(project_name);
            backend.ModuleSet(*irgen.llvm_module());
            
            for (auto& module : modules) {
                irgen.ModuleSet(module.name_full());
                irgen.Declare(*module.root());
            }
            for (auto& module : modules) {
                irgen.Process(*module.root());
                LogBuild(LogStage::Xcompiler, module.name_full()).Print();
            }

            if (config_.project_.build_.is_emit_ir_) {
                std::filesystem::create_directories(ir_path);
                backend.IROutput(
                    (ir_path / (project_name + std::string(Xero_Ext_IR))).string(),
                    *irgen.llvm_module()
                );
            }

            // IR Optimize
            Optimizer optimizer;
            optimizer.Run(*irgen.llvm_module(), config_.project_.profile_.opt_level_);

            // Object Code Gen and Output
            auto obj_path = profile_path / "obj";
            std::filesystem::create_directories(obj_path);
            backend.ObjectCodeOutput(
                (obj_path / (project_name + std::string(Xero_Ext_Obj))).string(),
                *irgen.llvm_module()
            );

            // Linker
            auto gpp = llvm::sys::findProgramByName("g++");
            if (!gpp) {
                throw LogErr(LogStage::Xcompiler, "failed to find g++");
            }
            
            auto link_status = llvm::sys::ExecuteAndWait(*gpp, {
                *gpp, (obj_path / (project_name + std::string(Xero_Ext_Obj))).string(),
                "-o", (profile_path / (project_name + std::string(Xero_Ext_Executable))).string(),
            });
            if (link_status != 0) {
                throw LogErr(LogStage::Xcompiler, "failed to link object file");
            }
        }
    };
}
