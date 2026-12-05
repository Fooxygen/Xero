
//  Xero
//  Copyright (c) 2026 Fooxygen.
//  Licensed under the MIT License.

#pragma once

#include <iostream>
#include <string>
#include <optional>

#include "common/terminal.hpp"
#include "common/options.hpp"
#include "common/defs/loc.hpp"

enum class LogStage {
    Undefined,
    File,
    Config,
    Context,
    Lexer,
    Parser,
    Sema,
    Xcompiler
};

class Log {
private:
    LogStage            stage_;
    std::string         msg_;
    Highlight           highlight_;
    std::optional<Loc>  loc_;

public:
    Log(
        LogStage            stage,
        std::string_view    msg,
        Highlight           highlight = Highlight::Default,
        std::optional<Loc>  loc       = std::nullopt
    )
    :   stage_(stage), 
        msg_(msg),
        highlight_(highlight),
        loc_(loc)
    {}

    virtual ~Log() = default;

    std::string StageName() const {
        using enum LogStage;
        switch (stage_) {
            case File:      return "File";
            case Config:    return "Config";
            case Context:   return "Context";
            case Lexer:     return "Lexer";
            case Parser:    return "Parser";
            case Sema:      return "Sema";
            case Xcompiler: return "Xcompiler";
            default:        return "Undefined";
        }
    }
    std::string StageNameFixed() const {
        using enum LogStage;
        switch (stage_) {
            case File:      return "File     ";
            case Config:    return "Config   ";
            case Context:   return "Context  ";
            case Lexer:     return "Lexer    ";
            case Parser:    return "Parser   ";
            case Sema:      return "Sema     ";
            case Xcompiler: return "Xcompiler";
            default:        return "Undefined";
        }
    }

    void Print() const {

        // Stage
        HighlightPrint(StageNameFixed() + " | ", Highlight::Gray);

        // Module and Loc
        if (loc_.has_value()) {
            auto loc = loc_.value();
            
            // Module
            if (!loc.module().empty()) {
                HighlightPrint(loc.module(), Highlight::Cyan);
            }
            
            // Loc
            HighlightPrint(std::format("[{}:{}]\t", loc.line(), loc.col()), Highlight::Cyan);
        }

        // Message
        HighlightPrint(msg_, highlight_);
        std::cerr << std::endl;
    }
};

class LogInfo : public Log {
public:
    LogInfo(LogStage stage, std::string_view msg)
    :   Log(stage, std::format("info: {}", msg)) {}
};

class LogWarn : public Log {
public:
    LogWarn(LogStage stage, std::string_view msg, std::optional<Loc> loc = std::nullopt)
    :   Log(stage, std::format("warn: {}", msg), Highlight::Yellow, loc) {}
};

class LogErr : public Log {
public:
    LogErr(LogStage stage, std::string_view msg, std::optional<Loc> loc = std::nullopt)
    :   Log(stage, std::format("error: {}", msg), Highlight::Red, loc) {}
};

class LogBuild : public Log {
public:
    LogBuild(LogStage stage, const std::string& module)
    :   Log(stage, module, Highlight::Green) {}
};
