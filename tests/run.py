
#   Xero
#   Copyright (c) 2026 Fooxygen.
#   Licensed under the MIT License.

import io
import pathlib
import subprocess
import sys
import time
from itertools import count
from typing import Final

if isinstance(sys.stdout, io.TextIOWrapper):
    sys.stdout.reconfigure(encoding="utf-8")

# Paths
PATH_ROOT:  Final[pathlib.Path] = pathlib.Path(__file__).resolve().parent.parent
PATH_XERO:  Final[pathlib.Path] = PATH_ROOT / "build-debug" / "bin" / "xero.exe"
PATH_CASES: Final[pathlib.Path] = PATH_ROOT / "tests" / "cases"

# Terminal
SPINNER_FRAMES: Final[str]       = "⠋⠙⠹⠸⠼⠴⠦⠧⠇⠏"
ACTION_NAMES:   Final[list[str]] = ["compiling", "running", "done"]
ACTION_WIDTH:   Final[int]       = max(len(action_name) for action_name in ACTION_NAMES)
BAR_WIDTH:      Final[int]       = 16
CELL_WIDTH:     Final[int]       = 60
FRAME                            = count()

def draw(
    completed: int,
    total: int,
    action: str,
    case_name: str,
) -> None:
    frame        = next(FRAME)
    filled_width = completed * BAR_WIDTH // total
    count_width  = len(str(total))
    bar          = "█" * filled_width + "░" * (BAR_WIDTH - filled_width)

    sys.stdout.write(
        f"\r{SPINNER_FRAMES[frame % len(SPINNER_FRAMES)]} [{bar}] "
        f"{completed:>{count_width}}/{total}  {action:<{ACTION_WIDTH}}\t{case_name}"
        "\x1b[K"
    )
    sys.stdout.flush()

def run_animated(
    command: list[pathlib.Path | str],
    completed: int,
    total: int,
    action: str,
    case_name: str,
    stdin_text: str | None = None,
) -> tuple[int, str, str]:
    process = subprocess.Popen(
        command,
        stdin=subprocess.PIPE if stdin_text is not None else subprocess.DEVNULL,
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
        text=True,
        encoding="utf-8",
    )

    if stdin_text is not None:
        process.stdin.write(stdin_text)
        process.stdin.flush()
        process.stdin.close()

    while process.poll() is None:
        draw(completed, total, action, case_name)
        time.sleep(0.1)

    stdout, stderr = process.communicate()
    returncode     = process.returncode if process.returncode is not None else -1

    return returncode, stdout, stderr

# Compare
def extract_errors(stderr: str) -> list[str]:
    errors = []
    for line in stderr.splitlines():
        if " | " not in line or "error: " not in line:
            continue

        stage, rest = line.split(" | ", 1)
        errors.append(f"{stage.strip()} | {rest.replace('\t', ' ')}")

    return errors

def first_mismatch(
    actual_lines: list[str],
    golden_lines: list[str],
) -> tuple[int, str, str] | None:
    for index in range(max(len(actual_lines), len(golden_lines))):
        actual   = actual_lines[index] if index < len(actual_lines) else "(missing)"
        expected = golden_lines[index] if index < len(golden_lines) else "(missing)"

        if actual != expected:
            return index + 1, actual, expected

    return None

def clip(text: str, width: int) -> str:
    if len(text) <= width:
        return text
    return text[: width - 3] + "..."

def column_width(header: str, values: list[str]) -> int:
    return min(CELL_WIDTH, max([len(header), *(len(value) for value in values)]))

# Discover
case_directories = sorted(
    (path for path in PATH_CASES.iterdir() if path.is_dir()),
    key=lambda path: (0 if path.name.startswith("fail_") else 1, path.name),
)
total = len(case_directories)

if total == 0:
    print("no cases found")
    sys.exit(1)

# Run
failures: list[tuple[str, int, str, str]] = []

for number, case_directory in enumerate(case_directories, start=1):
    case_name    = case_directory.name
    completed    = number - 1
    golden_lines = (case_directory / "main.golden").read_text(encoding="utf-8").splitlines()
    stdin_path   = case_directory / "main.stdin"
    stdin_text   = stdin_path.read_text(encoding="utf-8") if stdin_path.exists() else None

    # Compile
    returncode, _, stderr = run_animated(
        [PATH_XERO, "--no-banner", "--no-highlight", case_directory / "xero.project.toml"],
        completed, total, "compiling", case_name,
    )

    if returncode != 0:
        actual_lines = extract_errors(stderr)

    else:
        # Execute
        executable = case_directory / "build" / "debug" / "test.exe"
        returncode, stdout, stderr = run_animated(
            [executable],
            completed, total, "running", case_name, stdin_text,
        )

        if returncode != 0:
            actual_lines = [f"program exited {returncode}"]
        else:
            actual_lines = stdout.splitlines()

    # Compare
    mismatch = first_mismatch(actual_lines, golden_lines)
    if mismatch is not None:
        failures.append((case_name, *mismatch))

    draw(number, total, "running", case_name)

# Summary
draw(total, total, "done", "")
print()

if failures:
    print(f"✗ {len(failures)} failed")
    print()

    case_width     = column_width("case",     [case_name for case_name, _, _, _ in failures])
    line_width     = max(len("line"), *(len(str(line)) for _, line, _, _ in failures))
    actual_width   = column_width("actual",   [actual    for _, _, actual, _ in failures])
    expected_width = column_width("expected", [expected  for _, _, _, expected in failures])

    print(
        f"  {'case':<{case_width}}  "
        f"{'line':<{line_width}}  "
        f"{'actual':<{actual_width}}  "
        f"{'expected':<{expected_width}}"
    )

    for case_name, line, actual, expected in failures:
        print(
            f"  {case_name:<{case_width}}  "
            f"{str(line):<{line_width}}  "
            f"{clip(actual, actual_width):<{actual_width}}  "
            f"{clip(expected, expected_width):<{expected_width}}"
        )

    sys.exit(1)

print(f"{total} passed")
