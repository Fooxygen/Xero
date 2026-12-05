# AGENTS.md

## Project overview

Xero is a statically typed programming language. This repository contains its compiler, the standard library (`lib/xero/`), and a sample project (`example/`).

The language specification, type references, standard library pages, and release notes live in the [Wiki](https://github.com/Fooxygen/Xero/wiki). This repository implements the language; it does not carry the documentation.

## Architecture

The compiler consists of five stages. Each stage consumes the artifact produced by the previous one, and failures are reported through `LogErr`.

| Stage | Directory | Consumes | Produces |
| - | - | - | - |
| Context | `src/context/` | project config file | module set |
| Lexer | `src/lexer/` | `.xe` source | Token stream |
| Parser | `src/parser/` | Token stream | abstract syntax tree |
| Sema | `src/sema/` | abstract syntax tree | abstract syntax tree with semantic types, plus global scopes |
| Xcompiler | `src/xcompiler/` | abstract syntax tree with semantic types | intermediate representation, object file, executable |

`src/common/` holds definitions shared across stages: the abstract syntax tree, tokens, source locations, access paths, scopes, project config, and logging.

## Dependencies

| Package | Purpose | Version |
| - | - | - |
| LLVM | intermediate representation, IR optimization, object code | 22.1.8 |
| toml++ | project config parsing | 3.4.0 |
| CMake | build configuration | 3.21+ |
| Ninja | build tool | 1.13.2 |
| MinGW-w64 | toolchain | 16.1.0 |

Third-party dependencies are vendored as sources under `deps/vendor/` and brought in through the process under `deps/fetch/`. Do not edit them by hand.

## Execution pipeline

The compiler starts as `xero.exe <xero.project.toml>`, builds on the Common module, and runs the Context, Lexer, Parser, Sema, and Xcompiler stages in order.

### Common

Base definitions shared by several stages; must never depend on any stage in return.

### Context

The context module performs the project module load and the dependency load.

The project module load reads the module set from the config file; each module enters lexical analysis and syntax analysis as soon as it is read, followed by the dependency load, which scans its abstract syntax tree through `Declare`, resolves newly appearing access paths into module files, and keeps loading until the module set stops growing.

Access paths resolve as follows: the first segment matches a package folder in the package set, the remaining segments descend through namespace folders, and the last one lands on a module file. A package folder is any directory that contains a package config file.

### Lexer

The lexical analysis module. It reads `.xe` source character by character, skips whitespace and comments, cuts tokens out of the text, and records a source location for each one; unrecognizable characters are reported through `LogErr`.

### Parser

The syntax analysis module. It consumes the token stream with a symbol stack and grammar rules, advances by shift and reduce, and builds the abstract syntax tree in the reduce callbacks; it validates syntax only, and token sequences that form no valid rule are reported through `LogErr`.

### Sema

The semantic analysis module. It scans the Ast over the module set in two passes: `Declare` first collects every global declaration, then `Process` resolves types, selects function overloads, checks patterns and constant expressions, and writes the results back onto the abstract syntax tree. The function scope, type definition table, and type cast graph it produces are reused directly by the next stage.

### Xcompiler

The code generation module, responsible for code generation and optimization. It declares functions and types, performs IR generation for every module body, runs IR optimization, outputs object code, and links the result. Currently the whole project is emitted into one intermediate representation.

## Standard library

`lib/xero/` is the standard library. It is an ordinary package with its own package config file.

It ships with the compiler: the project config file does **not** list the standard library, and the compiler looks for `lib/xero` next to `xero.exe`. A release archive must therefore contain both `xero.exe` and `lib/xero/`, in that relative layout.

Its version must be updated together with Xero.

## Build

Build commands run from `src/`.

- Copy `src/CMakeUserPresets.json.example` to `src/CMakeUserPresets.json` and fill in `CMAKE_CXX_COMPILER` and `LLVM_DIR` for the local machine. This file is machine-specific and is not checked in.

- Configure and build:

  ```sh
  cmake --preset mingw-debug-x64      # or mingw-release-x64
  cmake --build --preset mingw-debug-x64
  ```

- The compiler is written to `build-debug/bin/xero.exe` at the repository root (or `build-release/`).

- Compile and run the sample project:

  ```sh
  .\build-debug\bin\xero.exe .\example\xero.project.toml
  .\example\build\debug\example.exe
  ```

The profile in the project config file selects the optimization level and output directory of the compiled program, independently of the profile used to build the toolchain.

## Wiki

The Wiki is the public face of the language: syntax, type references, standard library pages, release notes, and the naming specification. A change that affects language behavior or external capability should be reflected there. Implementation details do not go into the Wiki, and language rules do not go into this file.

## Code style

### C++

- C++23, four-space indentation, opening braces on the same line;
- every file starts with the license header and uses `#pragma once`;
- namespaces are lowercase (`lexer`, `parser`, `sema`, `xcompiler`, `context`) and their contents are indented one level;
- type names are PascalCase nouns: `Lexer`, `AstNode`, `BasicType`;
- function names are PascalCase and read "subject first, action second": `FileRead`, `WhitespaceSkip`, `OverloadLookup`, `CastRecompute`, not the verb-first `readFile` style;
- local variables and parameters are snake_case; members are snake_case with a trailing underscore (`code_`, `tokens_`, `pos_`);
- prefer `constexpr` for compile-time helpers;

```cpp
namespace lexer {
    class Lexer {
    private:
        std::string_view code_;
        size_t           pos_ = 0;

        static constexpr bool IsAlpha(char c) {
            return (c >= 'a' && c <= 'z') ||
                   (c >= 'A' && c <= 'Z');
        }

    public:
        std::vector<Token>& tokens() { return tokens_; }

        Token TokenScanWord();
    };
}
```

No formatter or linter configuration is checked in. Match the surrounding code.

### Xero

`.xe` sources follow the project [Naming-Specification](https://github.com/Fooxygen/Xero/wiki/Naming-Specification).

## Maintenance workflow

A test suite lives in `tests/`; run it with `py tests/run.py` after building the toolchain. It compiles every case under `tests/cases/` and compares the result with the matching `main.golden`. CI does not run it. End-to-end behavior still needs the sample project compiled and run.

```sh
cmake --build --preset mingw-debug-x64
.\build-debug\bin\xero.exe .\example\xero.project.toml
.\example\build\debug\example.exe
```

Before analyzing or changing behavior, check whether a case under `tests/cases/` already covers it, and run `py tests/run.py` to observe the actual behavior rather than inferring it. Add or update a case when the behavior changes or is not yet covered; a failing case usually pinpoints a problem faster than reading the implementation.

When a change adds or alters a language feature, extend `example/main.xe` so the new behavior is actually executed. For lexical analysis, syntax analysis, or semantic analysis work, `diag.print_tokens` and `diag.print_ast` in the project config file dump the intermediate artifacts.

Pushing a version tag triggers `release-windows.yml`: it builds on Windows, packages `xero-windows-x64.zip` and `.tar.gz` (including `lib/xero/`), and opens a draft release; the same workflow can be run manually (`workflow_dispatch`) without tagging. Release notes live in the Wiki and must be updated together with the draft release body.

### Ask first

- Changing language syntax, semantics, or the type system.
- Adding or removing dependencies, or editing CMake files.
- Modifying CI or the release process.
- Changing anything under `deps/`.

### Never

- Commit `src/CMakeUserPresets.json`, secrets, or machine-specific paths.
- Edit vendored dependency sources under `deps/vendor/` by hand.
- Commit build output (`build-debug/`, `build-release/`, `example/build/`).
- Distribute locally built binaries; release artifacts come from CI only.
- Leave `example/` in a state that does not compile.
