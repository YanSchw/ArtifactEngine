import os
from collections import defaultdict

import re

from Lint.Lint import lint_unity_module, fix_for_unity, LintError
from Lint.FileScope import macro_name, include_target

# Which files share a unity batch changes whenever one is added, so these check the whole module.

def _relative(file: str) -> str:
    return os.path.relpath(file).replace(os.sep, "/")


def _qualified(namespace: str, name: str) -> str:
    return f"{namespace}::{name}" if namespace else name


@lint_unity_module
def check_unique_file_local_names(module_name, scopes, batches, headers):
    header_names = {}
    for header, scope in headers.items():
        for declaration in scope.local_names:
            header_names.setdefault((declaration.namespace, declaration.name), (header, declaration))

    errors = []
    reported = set()
    for batch in batches:
        definitions = defaultdict(list)
        for file in batch:
            seen_in_file = set()
            for declaration in scopes[file].local_names + scopes[file].external_functions:
                key = (declaration.namespace, declaration.name)
                if key not in seen_in_file:
                    seen_in_file.add(key)
                    definitions[key].append((file, declaration))

        for (namespace, name), places in definitions.items():
            if len(places) < 2:
                continue
            # e.g. using json = nlohmann::json; in several files
            aliases = {declaration.alias_of for _, declaration in places}
            if len(aliases) == 1 and "" not in aliases:
                continue
            # overloads declared in a header are visible everywhere anyway
            externals = [declaration for file, declaration in places if declaration in scopes[file].external_functions]
            if len(externals) == len(places) and (namespace, name) in header_names:
                continue
            first_file, first = places[0]
            for file, declaration in places[1:]:
                if (file, declaration.line) in reported:
                    continue
                reported.add((file, declaration.line))
                errors.append(LintError(
                    f"{_relative(file)}:{declaration.line}: '{_qualified(namespace, name)}' is also declared in "
                    f"{_relative(first_file)}:{first.line}, rename one of them"
                ))

    for file, scope in scopes.items():
        for declaration in scope.local_names:
            match = header_names.get((declaration.namespace, declaration.name))
            if match is None or (file, declaration.line) in reported:
                continue
            header, header_declaration = match
            if declaration.alias_of and declaration.alias_of == header_declaration.alias_of:
                continue
            reported.add((file, declaration.line))
            errors.append(LintError(
                f"{_relative(file)}:{declaration.line}: '{_qualified(declaration.namespace, declaration.name)}' "
                f"clashes with {_relative(header)}:{header_declaration.line} once another file in the batch includes it"
            ))

    if errors:
        raise LintError(errors)


@lint_unity_module
def check_no_leaking_defines(module_name, scopes, batches, headers):
    errors = [
        LintError(f"{_relative(file)}:{line}: #define {name} is never #undef'd")
        for file, scope in scopes.items()
        for name, line in scope.leaked_defines
    ]
    if errors:
        raise LintError(errors)


@lint_unity_module
def check_no_file_scope_using_namespace(module_name, scopes, batches, headers):
    errors = [
        LintError(f"{_relative(file)}:{line}: 'using namespace {namespace}' at file scope")
        for file, scope in scopes.items()
        for namespace, line in scope.using_namespaces
    ]
    if errors:
        raise LintError(errors)


@fix_for_unity(check_no_leaking_defines)
def fix_leaking_defines(content, scope):
    if not scope.leaked_defines:
        return content
    undefs = "".join(f"#undef {name}\n" for name in dict.fromkeys(name for name, _ in scope.leaked_defines))
    return content.rstrip("\n") + "\n\n" + undefs


@lint_unity_module
def check_header_configuring_macros(module_name, scopes, batches, headers):
    # GLFW_INCLUDE_VULKAN before glfw3.h only works for the first file in the batch including it
    def configured_includes(scope):
        defined = {}
        for directive in scope.directives:
            if directive.kind == "define":
                defined[macro_name(directive)] = directive.line
            elif directive.kind == "undef":
                defined.pop(macro_name(directive), None)
            elif directive.kind == "include" and include_target(directive):
                yield include_target(directive), dict(defined)

    errors = []
    reported = set()
    for batch in batches:
        includes = defaultdict(list)
        for file in batch:
            for target, defined in configured_includes(scopes[file]):
                includes[target].append((file, defined))

        for target, users in includes.items():
            for file, defined in users:
                for macro, line in defined.items():
                    others = [other for other, other_defined in users if other != file and macro not in other_defined]
                    if not others or (file, macro, target) in reported:
                        continue
                    reported.add((file, macro, target))
                    errors.append(LintError(
                        f"{_relative(file)}:{line}: #define {macro} before {target}, but "
                        f"{_relative(others[0])} includes it without, move both into a shared header"
                    ))
    if errors:
        raise LintError(errors)


PRAGMA_STACKS = {
    "pack": (re.compile(r"^pack\s*\(\s*push"), re.compile(r"^pack\s*\(\s*pop")),
    "diagnostic": (re.compile(r"^(?:clang|GCC)\s+diagnostic\s+push"), re.compile(r"^(?:clang|GCC)\s+diagnostic\s+pop")),
    "warning": (re.compile(r"^warning\s*\(\s*push"), re.compile(r"^warning\s*\(\s*pop")),
}
PRAGMA_CHANGES = {
    "pack": re.compile(r"^pack\s*\(\s*(?!push|pop)"),
    "diagnostic": re.compile(r"^(?:clang|GCC)\s+diagnostic\s+(?:ignored|warning|error)"),
    "warning": re.compile(r"^warning\s*\(\s*(?:disable|default|error|once|\d)"),
}


@lint_unity_module
def check_balanced_pragmas(module_name, scopes, batches, headers):
    errors = []
    for file, scope in scopes.items():
        depth = dict.fromkeys(PRAGMA_STACKS, 0)
        pushed_at = {}
        optimize_off = None
        for directive in scope.directives:
            if directive.kind != "pragma":
                continue
            text = directive.argument
            for kind, (push, pop) in PRAGMA_STACKS.items():
                if push.match(text):
                    depth[kind] += 1
                    pushed_at.setdefault(kind, (directive.line, text))
                elif pop.match(text):
                    depth[kind] -= 1
                elif PRAGMA_CHANGES[kind].match(text) and depth[kind] <= 0:
                    errors.append(LintError(
                        f"{_relative(file)}:{directive.line}: #pragma {text} outside of a push/pop"
                    ))
            if re.match(r"^optimize\s*\(.*\boff\b", text):
                optimize_off = directive.line
            elif re.match(r"^optimize\s*\(.*\bon\b", text):
                optimize_off = None
        for kind, count in depth.items():
            if count > 0:
                errors.append(LintError(
                    f"{_relative(file)}:{pushed_at[kind][0]}: #pragma {pushed_at[kind][1]} without a pop"
                ))
        if optimize_off is not None:
            errors.append(LintError(
                f"{_relative(file)}:{optimize_off}: #pragma optimize(\"\", off) is never turned back on"
            ))
    if errors:
        raise LintError(errors)
