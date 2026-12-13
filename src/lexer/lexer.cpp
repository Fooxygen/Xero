
//  Xero
//  Copyright (c) 2026 Fooxygen.
//  Licensed under the MIT License.

#include <format>

#include "common/log.hpp"
#include "common/utils/utf8.hpp"
#include "lexer/lexer.hpp"

namespace lexer {

    std::optional<Token> Lexer::TokenNext() {
        while (true) {
            WhitespaceSkip();
            if (IsScanEnd()) return std::nullopt;

            // Comment
            if (module_.code()[pos_] != '#') break;
            else {
                // └─ Multi
                if (!IsNextScanEnd() && module_.code()[pos_ + 1] == '#') {
                    CharNext(2);
                    TokenScanMultiComment();
                }

                // └─ Single
                else {
                    CharNext();
                    TokenScanSingleComment();
                }
            }
        }

        loc_begin_ = loc_cursor_;
        char c = module_.code()[pos_];

        // Variable Length
        if (IsIdBegin(c))   return TokenScanWord();     // a... | _... | @...
        if (IsNumber(c))    return TokenScanNumber();   // 1...
        if (c == '"')       return TokenScanString();   // "..."
        if (c == '\'')      return TokenScanChar();     // '.'

        // Fixed Length
        CharNext();

        // └─ Multiple Chars
        char cn  = !IsScanEnd()     ? module_.code()[pos_]     : '\0';
        char cnn = !IsNextScanEnd() ? module_.code()[pos_ + 1] : '\0';
        switch (c) {
            case '=': {
                if (cn == '=') {
                    CharNext();
                    return TokenGen(TT::Eq, "==");
                }
                if (cn == '>') {
                    CharNext();
                    return TokenGen(TT::FatArrow, "=>");
                }
                if (cn == ']') {
                    CharNext();
                    return TokenGen(TT::REBkt, "=]");
                }
                return TokenGen(TT::Assign, "=");
            }
            case '+': {
                if (cn == '=') {
                    CharNext();
                    return TokenGen(TT::PlusAssign, "+=");
                }
                return TokenGen(TT::Plus, "+");
            }
            case '-': {
                if (cn == '=') {
                    CharNext();
                    return TokenGen(TT::MinusAssign, "-=");
                }
                if (cn == '>') {
                    CharNext();
                    return TokenGen(TT::Arrow, "->");
                }
                return TokenGen(TT::Minus, "-");
            }
            case '*': {
                if (cn == '=') {
                    CharNext();
                    return TokenGen(TT::StarAssign, "*=");
                }
                return TokenGen(TT::Star, "*");
            }
            case '/': {
                if (cn == '=') {
                    CharNext();
                    return TokenGen(TT::SlashAssign, "/=");
                }
                return TokenGen(TT::Slash, "/");
            }
            case '%': {
                if (cn == '%') {
                    if (cnn == '=') {
                        CharNext(2);
                        return TokenGen(TT::ModFAssign, "%%=");
                    }

                    CharNext();
                    return TokenGen(TT::ModF, "%%");
                }
                if (cn == '=') {
                    CharNext();
                    return TokenGen(TT::ModTAssign, "%=");
                }
                return TokenGen(TT::ModT, "%");
            }
            case '!': {
                if (cn == '=') {
                    CharNext();
                    return TokenGen(TT::Neq, "!=");
                }
                return TokenGen(TT::Not, "!");
            }
            case '>': {
                if (cn == '=') {
                    CharNext();
                    return TokenGen(TT::Ge, ">=");
                }
                return TokenGen(TT::Gt, ">");
            }
            case '<': {
                if (cn == '=') {
                    CharNext();
                    return TokenGen(TT::Le, "<=");
                }
                return TokenGen(TT::Lt, "<");
            }
            case '&': {
                if (cn == '&') {
                    CharNext();
                    return TokenGen(TT::And, "&&");
                }
                return TokenGen(TT::Amper, "&");
            }
            case '|': {
                if (cn == '|') {
                    CharNext();
                    return TokenGen(TT::Or, "||");
                }
                break;
            }
            case '.': {
                if (cn == '.') {
                    if (cnn == '=') {
                        CharNext(2);
                        return TokenGen(TT::DotDotEq, "..=");
                    }

                    CharNext();
                    return TokenGen(TT::DotDot, "..");
                }
                return TokenGen(TT::Dot, ".");
            }
            case '[': {
                if (cn == '=') {
                    CharNext();
                    return TokenGen(TT::LEBkt, "[=");
                }
                return TokenGen(TT::LBkt, "[");
            }
            case ':': {
                if (cn == ':') {
                    CharNext();
                    return TokenGen(TT::ColonColon, "::");
                }
                if (cn == '=') {
                    CharNext();
                    return TokenGen(TT::ColonAssign, ":=");
                }
                return TokenGen(TT::Colon, ":");
            }
        }

        // └─ Single Char
        switch (c) {
            case ';':   return TokenGen(TT::Semicolon, ";");
            case '(':   return TokenGen(TT::LParen,    "(");
            case ')':   return TokenGen(TT::RParen,    ")");
            case '{':   return TokenGen(TT::LBrace,    "{");
            case '}':   return TokenGen(TT::RBrace,    "}");
            case ']':   return TokenGen(TT::RBkt,      "]");
            case ',':   return TokenGen(TT::Comma,     ",");
        }

        throw LogErr(LogStage::Lexer, "invalid token", loc_begin_);
    }

    Token Lexer::TokenGen(TT type, const std::string& lexeme) {
        return Token(type, lexeme, loc_begin_);
    }

    Token Lexer::TokenScanWord() {
        // Lexeme
        size_t pbeg = pos_;
        while (pos_ + 1 < module_.code().length() && IsIdContinue(module_.code()[pos_ + 1])) {
            CharNext();
        }
        CharNext();
        std::string lexeme = std::string(module_.code().substr(pbeg, pos_ - pbeg));

        // Type
        TT type = TT::Id;
        {
            if      (lexeme == "use")      type = TT::Use;
            if      (lexeme == "as")       type = TT::As;

            else if (lexeme == "true")     type = TT::True;
            else if (lexeme == "false")    type = TT::False;

            else if (lexeme == "if")       type = TT::If;
            else if (lexeme == "elif")     type = TT::Elif;
            else if (lexeme == "else")     type = TT::Else;
            else if (lexeme == "match")    type = TT::Match;

            else if (lexeme == "in")       type = TT::In;
            else if (lexeme == "for")      type = TT::For;
            else if (lexeme == "while")    type = TT::While;
            else if (lexeme == "break")    type = TT::Break;
            else if (lexeme == "continue") type = TT::Continue;
            else if (lexeme == "return")   type = TT::Return;

            else if (lexeme == "fn")       type = TT::Fn;
            else if (lexeme == "struct")   type = TT::Struct;
            else if (lexeme == "enum")     type = TT::Enum;
            else if (lexeme == "const")    type = TT::Const;
        }

        return TokenGen(type, lexeme);
    }

    Token Lexer::TokenScanNumber() {
        size_t pbeg    = pos_;
        bool   has_dot = false;

        while (pos_ + 1 < module_.code().length()) {
            char cn = module_.code()[pos_ + 1];

            if (IsNumber(cn)) CharNext();

            // 123.
            else if (IsDot(cn) && !has_dot) {

                // 123.4
                if (pos_ + 2 < module_.code().length() && IsNumber(module_.code()[pos_ + 2])) {
                    has_dot = true;
                    CharNext();
                }

                // 123.. or 123.a
                else break;
            }
            else break;
        }
        CharNext();

        return TokenGen(
            TT::Number,
            std::string(module_.code().substr(pbeg, pos_ - pbeg))
        );
    }

    Token Lexer::TokenScanChar() {
        std::string bytes = "";
        CharNext();
        if (IsScanEnd())
            throw LogErr(LogStage::Lexer, "unclosed single quotes of char", loc_begin_);

        // Escape Char
        if (module_.code()[pos_] == '\\') {
            CharNext();
            if (IsScanEnd())
                throw LogErr(LogStage::Lexer, "unclosed single quotes of char", loc_begin_);

            switch (module_.code()[pos_]) {
                case 'n':  bytes += '\n'; break;
                case 't':  bytes += '\t'; break;
                case 'r':  bytes += '\r'; break;
                case '\'': bytes += '\''; break;
                case '\\': bytes += '\\'; break;
                default:
                    throw LogErr(LogStage::Lexer, std::format(
                        "unknown escape '{}'", module_.code()[pos_]
                    ), loc_begin_);
            }
            CharNext();
        }

        // UTF8
        else {
            size_t bytes_get = utf8::BytesCntGet((uint8_t)module_.code()[pos_], LogStage::Lexer, loc_begin_);
            for (size_t i = 0; i < bytes_get; i++) {
                if (IsScanEnd())
                    throw LogErr(LogStage::Lexer, "unclosed single quotes of char", loc_begin_);
                bytes += module_.code()[pos_];
                CharNext();
            }
        }

        if (IsScanEnd() || module_.code()[pos_] != '\'')
            throw LogErr(LogStage::Lexer, "unclosed single quotes of char", loc_begin_);
        CharNext();
        return TokenGen(TT::Char, bytes);
    }

    Token Lexer::TokenScanString() {
        std::string lexeme = "";
        CharNext();

        while (!IsScanEnd()) {
            char c = module_.code()[pos_];

            if (c == '"') {
                CharNext();
                return TokenGen(TT::String, lexeme);
            }

            if (c == '\n')
                throw LogErr(LogStage::Lexer, "unclosed double quotes of string", loc_begin_);

            if (c == '\\') {
                CharNext();

                if (IsScanEnd())
                    throw LogErr(LogStage::Lexer, "unclosed double quotes of string", loc_begin_);

                switch (module_.code()[pos_]) {
                    case 'n':  lexeme += '\n'; break;
                    case 't':  lexeme += '\t'; break;
                    case 'r':  lexeme += '\r'; break;
                    case '"':  lexeme += '"';  break;
                    case '\\': lexeme += '\\'; break;
                    default:
                        throw LogErr(LogStage::Lexer, std::format(
                            "unknown escape '{}'", module_.code()[pos_]
                        ), loc_begin_);
                }
                CharNext();
                continue;
            }

            lexeme += c;
            CharNext();
        }

        throw LogErr(LogStage::Lexer, "unclosed double quotes of string", loc_begin_);
    }

    void  Lexer::TokenScanSingleComment() {
        while (!IsScanEnd() && module_.code()[pos_] != '\n') CharNext();
    }

    void  Lexer::TokenScanMultiComment() {
        while (!IsScanEnd()) {
            if (module_.code()[pos_] == '#' && !IsNextScanEnd() && module_.code()[pos_ + 1] == '#') {
                CharNext(2);
                return;
            }
            CharNext();
        }
    }

    void  Lexer::Run(bool is_print) {
        while (!IsScanEnd()) {
            auto next = TokenNext();
            if (!next) break;

            auto& token = tokens_.emplace_back(std::move(*next));
            if (is_print) token.MetaPrint();
        }

        LogBuild(LogStage::Lexer, module_.name_full()).Print();
    }
}
