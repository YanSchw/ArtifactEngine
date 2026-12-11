import re
from dataclasses import dataclass, field

# Rough scanner for the file-scope declarations of a .cpp, good enough for the unity build rules.

RAW_STRING = re.compile(r'R"([^()\\\s]{0,16})\(')
DIRECTIVE = re.compile(r'^\s*#\s*(\w+)\s*(.*?)\s*(?://.*|/\*.*)?$')
ANON_NAMESPACE = re.compile(r'^(?:inline\s+)?namespace$')
NAMED_NAMESPACE = re.compile(r'^(?:inline\s+)?namespace\s+([\w:]+)$')
EXTERN_C = re.compile(r'^extern\s*"\s*"$')
TYPE_DEFINITION = re.compile(r'^(?:(?:static|inline|constexpr|const)\s+)*(?:struct|class|union|enum(?:\s+(?:class|struct))?)\s+(\w+)')
USING_NAMESPACE = re.compile(r'^using\s+namespace\s+([\w:]+)$')
USING_ALIAS = re.compile(r'^using\s+(\w+)\s*=')
IDENTIFIER_BEFORE = re.compile(r'(~?\w+)\s*$')


@dataclass
class Declaration:
    name: str
    line: int
    namespace: str
    alias_of: str = ""


@dataclass
class Directive:
    kind: str
    argument: str
    line: int


@dataclass
class FileScope:
    local_names: list[Declaration] = field(default_factory=list)
    external_functions: list[Declaration] = field(default_factory=list)
    using_namespaces: list[tuple[str, int]] = field(default_factory=list)
    leaked_defines: list[tuple[str, int]] = field(default_factory=list)
    directives: list[Directive] = field(default_factory=list)


def macro_name(directive: Directive) -> str:
    match = re.match(r"\w+", directive.argument)
    return match.group(0) if match else ""


def include_target(directive: Directive) -> str:
    match = re.match(r'[<"]([^>"]+)[>"]', directive.argument)
    return match.group(1) if match else ""


def _blank(text: str) -> str:
    """Keeps the newlines, so line numbers don't shift."""
    return re.sub(r'[^\n]', ' ', text)


def _strip_comments_and_literals(content: str) -> str:
    out = []
    i = 0
    n = len(content)
    while i < n:
        c = content[i]
        if content.startswith("//", i):
            end = content.find("\n", i)
            end = n if end == -1 else end
            out.append(_blank(content[i:end]))
            i = end
        elif content.startswith("/*", i):
            end = content.find("*/", i + 2)
            end = n if end == -1 else end + 2
            out.append(_blank(content[i:end]))
            i = end
        elif c == "R" and (raw := RAW_STRING.match(content, i)) and (i == 0 or not (content[i - 1].isalnum() or content[i - 1] == "_")):
            terminator = f'){raw.group(1)}"'
            end = content.find(terminator, raw.end())
            end = n if end == -1 else end + len(terminator)
            out.append('""' + _blank(content[i + 2:end]))
            i = end
        elif c in "\"'":
            j = i + 1
            while j < n and content[j] != c and content[j] != "\n":
                j += 2 if content[j] == "\\" else 1
            out.append(c + _blank(content[i + 1:j]) + c)
            i = j + 1
        else:
            out.append(c)
            i += 1
    return "".join(out)


def _split_directives(code: str, original: str) -> tuple[str, list[Directive]]:
    """Directives are read from the original, the code has its string literals blanked."""
    lines = code.split("\n")
    original_lines = original.split("\n")
    directives = []
    in_directive = False
    for index, line in enumerate(lines):
        if in_directive or line.lstrip().startswith("#"):
            if not in_directive and (match := DIRECTIVE.match(original_lines[index])):
                directives.append(Directive(match.group(1), match.group(2), index + 1))
            in_directive = line.rstrip().endswith("\\")
            lines[index] = ""
    return "\n".join(lines), directives


def _declared_name(statement: str) -> str | None:
    """None for out-of-line member definitions."""
    depth = 0
    for index, c in enumerate(statement):
        if c == "<":
            depth += 1
        elif c == ">":
            depth = max(0, depth - 1)
        elif depth == 0 and c in "(=[{":
            head = statement[:index]
            break
    else:
        head = statement
    match = IDENTIFIER_BEFORE.search(head)
    if not match or head[:match.start()].rstrip().endswith("::") or "operator" in head.split():
        return None
    return match.group(1)


def _record(scope: FileScope, statement: str, terminator: str, line: int, stack: list, everything: bool):
    statement = re.sub(r"\[\[.*?\]\]", " ", statement)
    statement = " ".join(statement.split())
    if not statement or statement.startswith(("template", "extern", "friend", "static_assert")):
        return

    namespace = "::".join(name for kind, name in stack if kind == "namespace")
    in_anonymous_namespace = any(kind == "anonymous" for kind, _ in stack)

    if match := USING_NAMESPACE.match(statement):
        scope.using_namespaces.append((match.group(1), line))
        return
    if match := USING_ALIAS.match(statement):
        alias_of = " ".join(statement[match.end():].split())
        scope.local_names.append(Declaration(match.group(1), line, namespace, alias_of))
        return
    if statement.startswith("typedef"):
        match = re.search(r"\(\s*\*\s*(\w+)\s*\)", statement) or re.search(r"(\w+)$", statement)
        if match:
            scope.local_names.append(Declaration(match.group(1), line, namespace))
        return
    if match := TYPE_DEFINITION.match(statement):
        rest = statement[match.end():].lstrip()
        is_definition = terminator == "{" or ":" in rest
        if is_definition and not rest.startswith("::"):
            scope.local_names.append(Declaration(match.group(1), line, namespace))
        return
    if statement.startswith("using"):
        return

    name = _declared_name(statement)
    if name is None:
        return
    before_name = re.split(rf"\b{re.escape(name)}\b", statement, maxsplit=1)[0]
    words = set(re.findall(r"\w+", before_name))
    is_function = re.search(rf"\b{re.escape(name)}\s*\(", statement) is not None and "=" not in before_name
    internal = (
        in_anonymous_namespace
        or {"static", "inline", "constexpr"} & words
        or (not is_function and "const" in words)
    )
    if internal or everything:
        scope.local_names.append(Declaration(name, line, namespace))
    elif is_function and terminator == "{":
        scope.external_functions.append(Declaration(name, line, namespace))


def scan_file_scope(content: str, everything: bool = False) -> FileScope:
    """everything=False collects only file-local names, everything=True every namespace-scope name."""
    scope = FileScope()
    code, scope.directives = _split_directives(_strip_comments_and_literals(content), content)

    undefined_after = {}
    for directive in scope.directives:
        if directive.kind == "undef":
            undefined_after.setdefault(macro_name(directive), []).append(directive.line)
    for directive in scope.directives:
        name = macro_name(directive)
        if directive.kind == "define" and not any(undef > directive.line for undef in undefined_after.get(name, [])):
            scope.leaked_defines.append((name, directive.line))

    stack = []  # (kind, name): "namespace", "anonymous", "extern" or "block"
    statement = []
    statement_line = 1
    line = 1
    for c in code:
        at_file_scope = all(kind != "block" for kind, _ in stack)
        if c == "\n":
            line += 1
        if not at_file_scope and c not in "{}":
            continue
        if c == "{":
            if at_file_scope:
                text = " ".join("".join(statement).split())
                if ANON_NAMESPACE.match(text):
                    stack.append(("anonymous", ""))
                elif match := NAMED_NAMESPACE.match(text):
                    if everything:
                        namespace = "::".join(name for kind, name in stack if kind == "namespace")
                        scope.local_names.append(Declaration(match.group(1).split("::")[0], statement_line, namespace))
                    stack.append(("namespace", match.group(1)))
                elif EXTERN_C.match(text):
                    stack.append(("extern", ""))
                else:
                    _record(scope, text, "{", statement_line, stack, everything)
                    stack.append(("block", ""))
            else:
                stack.append(("block", ""))
            statement = []
        elif c == "}":
            if stack:
                stack.pop()
            statement = []
        elif c == ";":
            _record(scope, "".join(statement), ";", statement_line, stack, everything)
            statement = []
        else:
            if not statement and c.isspace():
                continue
            if not statement:
                statement_line = line
            statement.append(c)
    return scope
