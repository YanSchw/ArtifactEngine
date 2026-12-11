
import os
from pathlib import Path

from colorama import Fore, Style


class LintError(Exception):
    def __init__(self, message):
        # A rule may raise a single LintError (with a message) or pass a list of
        # LintErrors / messages to report several problems from one invocation.
        if isinstance(message, (list, tuple)):
            self.errors = [
                e if isinstance(e, LintError) else LintError(e)
                for e in message
            ]
            super().__init__(f"{len(self.errors)} lint errors")
        else:
            self.errors = [self]
            super().__init__(message)

def lint(*exts):
    exts = {e.lower() for e in exts}

    def decorator(func):
        func._lint_exts = exts
        return func

    return decorator


def lint_unity_module(func):
    # Runs once per module with UseUnityBuild, with all of its .cpp files
    func._lint_unity_module = True
    return func


def fix_for_unity(rule):
    # fixer(content, file_scope) -> content
    def decorator(func):
        func._fixes_unity_rule = rule
        return func

    return decorator


def fix_for(rule):
    # Registers a fix function for a lint rule. A fixer takes the file content
    # and returns the corrected content. Rules without a fixer are simply not
    # auto-fixable; --fix leaves their errors to be reported as usual.
    def decorator(func):
        func._fixes_rule = rule
        return func

    return decorator


import importlib
import pkgutil
import inspect

def load_lint_functions(package_name="Lint.Rules"):
    lint_functions = []
    fix_functions = {}  # rule function -> fix function
    unity_functions = []

    package = importlib.import_module(package_name)

    for _, module_name, _ in pkgutil.walk_packages(package.__path__, package.__name__ + "."):
        module = importlib.import_module(module_name)

        for _, obj in inspect.getmembers(module, inspect.isfunction):
            if hasattr(obj, "_lint_exts"):
                lint_functions.append(obj)
            if hasattr(obj, "_fixes_rule"):
                fix_functions[obj._fixes_rule] = obj
            if hasattr(obj, "_lint_unity_module"):
                unity_functions.append(obj)
            if hasattr(obj, "_fixes_unity_rule"):
                fix_functions[obj._fixes_unity_rule] = obj

    return lint_functions, fix_functions, unity_functions


def lint_files(files: list[str], fix: bool = False) -> int:
    lint_functions, fix_functions, _ = load_lint_functions()
    error_count = 0

    for file in files:
        if "ThirdParty" in file:
            continue

        path = Path(file)
        ext = path.suffix.lstrip(".").lower()

        try:
            content = path.read_text(encoding="utf-8")
        except Exception as e:
            print(f"{file}: failed to read ({e})")
            error_count += 1
            continue

        if fix:
            original = content
            for func in lint_functions:
                if ext in func._lint_exts and func in fix_functions:
                    content = fix_functions[func](content)
            if content != original:
                path.write_text(content, encoding="utf-8")
                print(f"{Fore.YELLOW}[fixed] {file}{Style.RESET_ALL}")

        for func in lint_functions:
            if ext in func._lint_exts:
                try:
                    func(file, content)
                except LintError as e:
                    for err in e.errors:
                        print(f"{Fore.RED}[{func.__name__}] {err}{Style.RESET_ALL}")
                        error_count += 1

    return error_count


def _unity_batches(module, module_dir: str) -> list[list[str]]:
    """Per platform, the .cpp files that can share a unity batch."""
    from SDK.Platforms import get_platform_names

    batches = []
    for platform in module.TargetPlatforms or get_platform_names():
        files = []
        for directory in module.get_source_directories(platform):
            for root, dirs, names in os.walk(os.path.join(module_dir, directory)):
                dirs[:] = [d for d in dirs if d != "ThirdParty"]
                files += [os.path.join(root, name) for name in names if name.endswith(".cpp")]
        batches.append(sorted(set(files)))
    return batches


def _headers(directory: str) -> list[str]:
    headers = []
    for root, dirs, names in os.walk(directory):
        dirs[:] = [d for d in dirs if d != "ThirdParty"]
        headers += [os.path.join(root, name) for name in names if name.endswith((".h", ".hpp"))]
    return headers


def lint_unity_modules(modules_dirs: list[str], fix: bool = False) -> int:
    from BuildTool.Module import ArtifactModule, expand_indirect_module_dependencies
    from Lint.FileScope import scan_file_scope

    _, fix_functions, unity_functions = load_lint_functions()
    error_count = 0

    module_dirs = {}
    for modules_dir in modules_dirs:
        if os.path.isdir(modules_dir):
            for name in sorted(os.listdir(modules_dir)):
                if os.path.isfile(os.path.join(modules_dir, name, "Module.json")):
                    module_dirs.setdefault(name, os.path.join(modules_dir, name))

    header_scopes = {}
    for name, module_dir in module_dirs.items():
        module = ArtifactModule.load_from_json(module_dir)
        if not module.UseUnityBuild or module.IsScripting:
            continue

        batches = _unity_batches(module, module_dir)
        scopes = {file: scan_file_scope(Path(file).read_text(encoding="utf-8"))
                  for file in sorted({file for batch in batches for file in batch})}

        if fix:
            for file in scopes:
                original = Path(file).read_text(encoding="utf-8")
                content = original
                for func in unity_functions:
                    if func in fix_functions:
                        content = fix_functions[func](content, scan_file_scope(content))
                if content != original:
                    Path(file).write_text(content, encoding="utf-8")
                    scopes[file] = scan_file_scope(content)
                    print(f"{Fore.YELLOW}[fixed] {file}{Style.RESET_ALL}")

        headers = {}
        for visible in sorted(expand_indirect_module_dependencies(module_dirs, [name]) & module_dirs.keys()):
            for header in _headers(module_dirs[visible]):
                if header not in header_scopes:
                    header_scopes[header] = scan_file_scope(Path(header).read_text(encoding="utf-8"), everything=True)
                headers[header] = header_scopes[header]

        for func in unity_functions:
            try:
                func(name, scopes, batches, headers)
            except LintError as e:
                for err in e.errors:
                    print(f"{Fore.RED}[{func.__name__}] {err}{Style.RESET_ALL}")
                    error_count += 1

    return error_count
