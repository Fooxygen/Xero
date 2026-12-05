# AGENTS.zh.md

## 项目概览

Xero 是一门静态类型编程语言。本仓库包含其编译器、标准库（`lib/xero/`）与示例项目（`example/`）。

语言规范、类型参考、标准库文档与发布说明都在 [Wiki](https://github.com/Fooxygen/Xero/wiki)。仓库负责实现语言，不承担文档职责。

## 架构

编译器由五个阶段组成，每个阶段消费上一阶段的产物，错误统一通过 `LogErr` 报告。

| 阶段 | 目录 | 输入 | 输出 |
| - | - | - | - |
| Context | `src/context/` | 项目配置文件 | 模块集合 |
| Lexer | `src/lexer/` | `.xe` 源码 | Token 流 |
| Parser | `src/parser/` | Token 流 | 抽象语法树 |
| Sema | `src/sema/` | 抽象语法树 | 带语义类型的抽象语法树与全局作用域 |
| Xcompiler | `src/xcompiler/` | 带语义类型的抽象语法树 | 中间表示、目标文件、可执行文件 |

`src/common/` 存放跨阶段共享的定义：抽象语法树、Token、源码位置、访问路径、作用域、项目配置与日志。

## 依赖

| 包 | 用途 | 版本 |
| - | - | - |
| LLVM | 中间表示、IR 优化、目标代码 | 22.1.8 |
| toml++ | 项目配置解析 | 3.4.0 |
| CMake | 构建配置 | 3.21+ |
| Ninja | 构建工具 | 1.13.2 |
| MinGW-w64 | 工具链 | 16.1.0 |

第三方依赖以源码形式放在 `deps/vendor/`，经 `deps/fetch/` 的流程引入，不要手工修改。

## 执行流水线

编译器以 `xero.exe <xero.project.toml>` 启动，基于 Common 模块，依次执行 Context、Lexer、Parser、Sema、Xcompiler 阶段。

### Common

被多个阶段共用的基础定义，不反向依赖任何阶段。

### Context

上下文模块，负责项目模块加载与模块依赖加载。

项目模块加载读取配置文件中的模块集合；每个模块读入后立即进入词法分析与语法分析，随后模块依赖加载，并通过 `Declare` 扫描其抽象语法树，把新出现的访问路径解析为模块文件并继续加载，直到模块集合不再增长。

访问路径的解析规则：第一段匹配包集合中的包文件夹，其余段逐层进入命名空间文件夹，最终落到模块文件。包文件夹是含包配置文件的目录。

### Lexer

词法分析模块。它逐字符读取 `.xe` 源码，跳过空白与注释，切出 Token 并记录源码位置；遇到无法识别的字符时以 `LogErr` 报告。

### Parser

语法分析模块。它用符号栈与语法规则消费 Token 流，按移入与规约推进，在规约回调中构建抽象语法树；只校验纯语法结构，无法构成合法规则的 Token 序列以 `LogErr` 报告。

### Sema

语义分析模块。在模块集合上通过两阶段扫描 Ast，先执行 `Declare` 收集全部全局声明，再执行 `Process` 进行如解析类型、选择函数重载、检查模式与常量表达式等步骤，并把结果写回抽象语法树。产出的函数作用域、类型定义表与类型转换图由下一阶段直接复用。

### Xcompiler

代码生成模块，负责代码生成与优化。先声明函数与类型，再为每个模块的函数体做 IR 生成，随后 IR 优化，输出目标代码并完成链接。目前是把整个项目生成到同一个中间表示中。

## 标准库

`lib/xero/` 是标准库，本身是一个普通包，带自己的包配置文件。

它随编译器分发：项目配置文件中**不需要**列出标准库，编译器在 `xero.exe` 同级目录查找 `lib/xero`。因此发布包必须同时包含 `xero.exe` 与 `lib/xero/`，并保持该相对位置。

版本号需随 Xero 同步变更。

## 构建

构建命令在 `src/` 下执行。

- 复制 `src/CMakeUserPresets.json.example` 为 `src/CMakeUserPresets.json`，填入本机的 `CMAKE_CXX_COMPILER` 与 `LLVM_DIR`。该文件与机器相关，不纳入版本控制。

- 配置并构建：

  ```sh
  cmake --preset mingw-debug-x64      # 或 mingw-release-x64
  cmake --build --preset mingw-debug-x64
  ```

- 编译器产物位于仓库根目录的 `build-debug/bin/xero.exe`（或 `build-release/`）。

- 编译并运行示例项目：

  ```sh
  .\build-debug\bin\xero.exe .\example\xero.project.toml
  .\example\build\debug\example.exe
  ```

项目配置文件的预设决定被编译程序的优化等级与产物目录，与构建工具链时使用的预设无关。

## Wiki

Wiki 是语言的门面：语法、类型参考、标准库页面、发布说明与命名规范。影响语言行为或对外能力的改动应同步更新 Wiki。实现细节不写入 Wiki，语言规则不写入本文件。

## 代码风格

### C++

- 标准 C++23，四空格缩进，左花括号不换行；
- 每个文件以许可证头开始，并使用 `#pragma once`；
- 命名空间小写（`lexer`、`parser`、`sema`、`xcompiler`、`context`），内容缩进一层；
- 类型名是 PascalCase 的名词：`Lexer`、`AstNode`、`BasicType`；
- 函数名是 PascalCase，遵循“主语在前、动作在后”：`FileRead`、`WhitespaceSkip`、`OverloadLookup`、`CastRecompute`，而不是 `readFile` 这类动词在前的写法；
- 局部变量与参数是 snake_case；成员变量是 snake_case 加尾随下划线（`code_`、`tokens_`、`pos_`）；
- 编译期辅助函数优先用 `constexpr`；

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

仓库没有格式化或静态检查配置，写代码时对齐周围的风格即可。

### Xero

`.xe` 源码遵循 Wiki 上的 [Naming-Specification](https://github.com/Fooxygen/Xero/wiki/Naming-Specification)。

## 维护流程

测试套件位于 `tests/`，构建工具链后用 `py tests/run.py` 运行：它会编译 `tests/cases/` 下的每个用例，并与对应的 `main.golden` 比对。CI 不运行它。端到端行为仍需编译并运行示例项目。

```sh
cmake --build --preset mingw-debug-x64
.\build-debug\bin\xero.exe .\example\xero.project.toml
.\example\build\debug\example.exe
```

分析或改动行为前，先看 `tests/cases/` 中是否已有用例覆盖，并运行 `py tests/run.py` 观察实际行为，而不是凭推断。行为变化或尚无覆盖时，新增或更新用例；一个失败的用例通常比通读实现更快定位问题。

新增或改变语言特性时，同步扩展 `example/main.xe`，让新行为被真正执行。词法分析、语法分析、语义分析的改动，可通过项目配置文件中的 `diag.print_tokens` 与 `diag.print_ast` 查看中间产物。

推送版本 tag 触发 `release-windows.yml`：在 Windows 上构建，打包 `xero-windows-x64.zip` 与 `.tar.gz`（含 `lib/xero/`），创建草稿 Release；也可手动运行（`workflow_dispatch`）而不打 tag。发布说明位于 Wiki，需与草稿 Release 正文一并更新。

### 动手前先确认

- 改动语言语法、语义或类型系统。
- 增删依赖，或修改 CMake 文件。
- 修改 CI 或发布流程。
- 改动 `deps/` 下的任何内容。

### 绝对不要

- 提交 `src/CMakeUserPresets.json`、密钥或本机路径。
- 手工修改 `deps/vendor/` 里的依赖源码。
- 提交构建产物（`build-debug/`、`build-release/`、`example/build/`）。
- 分发本地构建的二进制；发布产物只来自 CI。
- 让 `example/` 处于编译不过的状态。
