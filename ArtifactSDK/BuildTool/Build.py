import os
import shutil
import subprocess
from colorama import Fore, Style
from SDK.Platforms import *
from SDK.Job import JobError
from BuildTool.Prebuild import PREBUILT_DIR_NAME
import re

MSVC_PATTERN = re.compile(
    r'^(.*)\((\d+)(?:,(\d+))?\):\s+(error|warning)\s+([A-Z0-9]+):\s+(.*)$'
)

GCC_CLANG_PATTERN = re.compile(
    r'^(.*?):(\d+)(?::(\d+))?:\s+(?:fatal\s+)?(error|warning):\s+(.*)$'
)

FAILURE_HINT_PATTERN = re.compile(r'FAILED:|undefined reference|multiple definition|ld returned|(?<![\w-])(?:fatal )?error\b|cannot find|No such file', re.IGNORECASE)

def parse_output(output: str):
    errors = []
    warnings = []

    for line in output.splitlines():
        line = line.strip()

        msvc = MSVC_PATTERN.match(line)
        if msvc:
            file, line_no, col, level, code, msg = msvc.groups()
            entry = {
                "compiler": "msvc",
                "file": file,
                "line": int(line_no),
                "col": int(col) if col else None,
                "level": level,
                "code": code,
                "message": msg.strip()
            }
            (errors if level == "error" else warnings).append(entry)
            continue

        gcc = GCC_CLANG_PATTERN.match(line)
        if gcc:
            file, line_no, col, level, msg = gcc.groups()
            entry = {
                "compiler": "gcc/clang",
                "file": file,
                "line": int(line_no),
                "col": int(col) if col else None,
                "level": level,
                "message": msg.strip()
            }
            (errors if level == "error" else warnings).append(entry)
            continue

    return errors, warnings

# A single multi-config generator across every platform. "Multi-Config" keeps
# the config-specific CMAKE_RUNTIME_OUTPUT_DIRECTORY_<CONFIG> variables (used in
# the generated CMakeLists) working, so the binary still lands in Binaries/.
CMAKE_GENERATOR = "Ninja Multi-Config"

# Ninja prints "[finished/total] description" for every completed build edge.
NINJA_PROGRESS_PATTERN = re.compile(r'^\s*\[(\d+)/(\d+)\]\s*(.*)$')


BUILD_ROOT = "Build"

def get_build_dir(args) -> str:
    """e.g. Build/MacOS-Dev, Build/MacOS-Dist-Packaged or Build/MacOS-Dev-NoUnity"""
    target = f"{args.target}Simulator" if getattr(args, "simulator", False) else args.target
    packaged = "-Packaged" if getattr(args, "packaged", False) else ""
    no_unity = "-NoUnity" if getattr(args, "no_unity_builds", False) else ""
    return f"{BUILD_ROOT}/{target}-{args.configuration}{packaged}{no_unity}"


class BuildError(JobError):
    """Raised when the CMake build fails; carries the process return code."""

    def __init__(self, returncode: int):
        super().__init__(f"Build failed with return code {returncode}", returncode)


def build_environment(target=None):
    """Return the environment used for CMake/Ninja invocations.

    Building for the Web replaces the host toolchain with emscripten's. Otherwise, on macOS and
    Linux this is just the current environment (Ninja finds clang/gcc on PATH); on Windows the
    Ninja generator needs the MSVC toolchain on PATH, so if cl.exe isn't already available we
    source vcvarsall.bat and merge in the resulting environment.
    """
    env = os.environ.copy()
    if target is not None and get_platform(target) == PlatformType.Web:
        from SetupTool.Emscripten import get_build_environment
        return get_build_environment(env)
    if get_current_platform() != PlatformType.Win64:
        return env
    from SetupTool.VulkanSDK import windows_sdk_root
    vulkan_sdk = windows_sdk_root()
    if vulkan_sdk:
        env["VULKAN_SDK"] = str(vulkan_sdk)
    if shutil.which("cl"):
        return env  # already inside a Developer Command Prompt
    from SetupTool.Toolchain import find_vcvarsall
    vcvars = find_vcvarsall()
    if not vcvars:
        return env  # fall back and let CMake try whatever compiler it finds
    result = subprocess.run(f'"{vcvars}" x64 && set', capture_output=True,
                            text=True, errors="replace", shell=True, env=env)
    for line in result.stdout.splitlines():
        key, sep, value = line.partition("=")
        if sep:
            env[key] = value
    return env


def get_toolchain_file(target, simulator: bool = False):
    """The CMake toolchain a cross-compiled target needs, or None to build for the host."""
    if target is not None and get_platform(target) == PlatformType.iOS:
        from BuildTool.iOS import write_toolchain
        return write_toolchain(os.getcwd().replace("\\", "/"), simulator)
    if target is None or get_platform(target) != PlatformType.Web:
        return None
    from SetupTool.Emscripten import get_emsdk_root, get_toolchain_file as get_emscripten_toolchain
    root = get_emsdk_root()
    if root is None:
        raise JobError("No emscripten SDK found. Run `artifact setup emscripten` to install one.", 1)
    return str(get_emscripten_toolchain(root)).replace("\\", "/")


def build_cmake(build_dir: str, job=None, target=None, simulator: bool = False, cmake_targets: list[str] = ()):
    """Configure and build via CMake + Ninja.

    When a ``job`` is supplied, subprocess output is streamed into the job's
    live tail and ninja's [N/M] progress drives the spinner's progress bar and
    ETA. On success a warning summary (if any) is shown; on failure the parsed
    errors/warnings are reported and ``BuildError`` is raised.
    """
    if not cmake_targets:
        clear_binaries()

    env = build_environment(target)
    toolchain = get_toolchain_file(target, simulator)
    _clear_stale_cache(build_dir, toolchain)

    configure_cmd = ["cmake", "-S", ".", "-G", CMAKE_GENERATOR, "-B", build_dir, "-DCMAKE_EXPORT_COMPILE_COMMANDS=ON"]
    if toolchain is not None:
        configure_cmd.append(f"-DCMAKE_TOOLCHAIN_FILE={toolchain}")
    build_cmd = ["cmake", "--build", build_dir, "--config", "Debug"]
    if cmake_targets:
        build_cmd += ["--target", *cmake_targets]

    if job is not None:
        rc, configure_out = _run_streamed(configure_cmd, env, job)
        if rc != 0:
            _report_configure_failure(job, configure_out)
            raise BuildError(rc)
        returncode, combined = _run_streamed(build_cmd, env, job, parse_progress=True)
    else:
        subprocess.run(configure_cmd, check=True, env=env)
        proc = subprocess.run(build_cmd, stdout=subprocess.PIPE,
                              stderr=subprocess.STDOUT, text=True,
                              encoding="utf-8", errors="replace", env=env)
        returncode, combined = proc.returncode, proc.stdout

    log_path = os.path.join(build_dir, "CMakeBuild.log")
    with open(log_path, "w", encoding="utf-8", errors="replace") as log_file:
        log_file.write(combined)

    errors, warnings = parse_output(combined)
    _report_diagnostics(job, errors, warnings, returncode, combined, log_path)

    if returncode != 0:
        # Surface the failure through the job's error handling so the spinner
        # region is torn down before the diagnostics are shown.
        raise BuildError(returncode)


def clear_binaries():
    for entry in os.scandir("Binaries") if os.path.isdir("Binaries") else []:
        if entry.name == PREBUILT_DIR_NAME:
            continue
        if entry.is_dir(follow_symlinks=False):
            shutil.rmtree(entry.path)
        else:
            os.remove(entry.path)


def _clear_stale_cache(build_dir: str, toolchain=None):
    """Wipe the CMake cache if it was configured for a different generator or toolchain.

    Switching generators (e.g. the old Xcode/VS setup -> Ninja) or targets (host <-> Web) leaves a
    CMakeCache.txt that CMake refuses to reuse. Only the cache and CMakeFiles are removed; the
    generated Intermediate sources are kept.
    """
    cache = os.path.join(build_dir, "CMakeCache.txt")
    if not os.path.exists(cache):
        return
    entries = {}
    with open(cache) as f:
        for line in f:
            name, separator, value = line.partition(":")
            if separator:
                entries[name] = value.split("=", 1)[-1].strip()

    generator_changed = entries.get("CMAKE_GENERATOR", CMAKE_GENERATOR) != CMAKE_GENERATOR
    toolchain_changed = entries.get("CMAKE_TOOLCHAIN_FILE", "") != (toolchain or "")
    if generator_changed or toolchain_changed:
        os.remove(cache)
        cmake_files = os.path.join(build_dir, "CMakeFiles")
        if os.path.isdir(cmake_files):
            shutil.rmtree(cmake_files)


def _run_streamed(command, env, job, parse_progress: bool = False):
    """Run a subprocess, streaming output into the job and capturing it.

    When ``parse_progress`` is set, ninja's [N/M] lines drive the job's
    progress bar. Returns ``(returncode, combined_output)``.
    """
    proc = subprocess.Popen(command, stdout=subprocess.PIPE,
                            stderr=subprocess.STDOUT, text=True,
                            encoding="utf-8", errors="replace", bufsize=1, env=env)
    captured = []
    for line in proc.stdout:
        captured.append(line)
        match = NINJA_PROGRESS_PATTERN.match(line) if parse_progress else None
        if match:
            current, total, description = match.groups()
            job.set_progress(int(current), int(total))
            job.log(description)
        else:
            job.log(line)
    proc.wait()
    return proc.returncode, "".join(captured)


def _report_configure_failure(job, output):
    """Persist the tail of a failed CMake configure step."""
    tail = [line for line in output.splitlines() if line.strip()][-12:]
    for line in tail:
        _persist(job, f"{Style.DIM}{line}{Style.RESET_ALL}")
    _persist(job, f"{Fore.RED}✖ CMake configuration failed.{Style.RESET_ALL}")


def _format_diagnostic(level: str, diag: dict, project_path: str) -> str:
    """Format one compiler diagnostic as a coloured, project-relative line."""
    file = diag["file"]
    try:
        file = os.path.relpath(file, project_path)
    except ValueError:
        pass  # different drive on Windows; keep the absolute path
    location = f"{file}:{diag['line']}"
    if diag.get("col"):
        location += f":{diag['col']}"
    code = f" {Style.DIM}[{diag['code']}]{Style.RESET_ALL}" if diag.get("code") else ""
    colour = Fore.RED if level == "error" else Fore.YELLOW
    return (f"{colour}{level}{Style.RESET_ALL} "
            f"{Style.BRIGHT}{location}{Style.RESET_ALL}  {diag['message']}{code}")


def _dedupe(diagnostics: list[dict]) -> list[dict]:
    """Drop duplicate diagnostics (the same warning across many translation units)."""
    seen = set()
    unique = []
    for diag in diagnostics:
        key = (diag.get("file"), diag.get("line"), diag.get("col"), diag.get("message"))
        if key not in seen:
            seen.add(key)
            unique.append(diag)
    return unique


def _report_diagnostics(job, errors, warnings, returncode, combined, log_path):
    """Persist a readable warning/error report past the job's live region."""
    project_path = os.getcwd()
    log_path = os.path.abspath(log_path)

    errors = _dedupe(errors)
    warnings = _dedupe(warnings)

    for warning in warnings:
        _persist(job, _format_diagnostic("warning", warning, project_path))
    for error in errors:
        _persist(job, _format_diagnostic("error", error, project_path))

    if returncode == 0:
        if warnings:
            _persist(job, f"{Fore.GREEN}✔ Build succeeded{Style.RESET_ALL} "
                          f"{Fore.YELLOW}with {len(warnings)} warning(s){Style.RESET_ALL}")
        return

    # Build failed: if no diagnostics were recognised (e.g. a linker error that
    # doesn't match the compiler patterns), show the tail of the raw output so
    # the actual failure is still visible.
    if not errors:
        lines = [ln for ln in combined.splitlines() if ln.strip()]
        hints = [ln for ln in lines if FAILURE_HINT_PATTERN.search(ln)]
        for line in (hints[:30] or lines[-12:]):
            _persist(job, f"{Style.DIM}{line}{Style.RESET_ALL}")

    summary = f"{Fore.RED}✖ Build failed{Style.RESET_ALL} with {len(errors)} error(s)"
    if warnings:
        summary += f" and {len(warnings)} warning(s)"
    _persist(job, summary)
    _persist(job, f"{Style.DIM}See {log_path} for the full log.{Style.RESET_ALL}")


def _persist(job, message: str):
    """Show build diagnostics so they survive past the job's live region."""
    if job is not None:
        job.persist(message)
    else:
        print(message)