from enum import Enum, auto

class TargetType(Enum):
    Debug = auto()
    Dev = auto()
    Dist = auto()

def get_cpp_target_macro(target: TargetType) -> str:
    if target == TargetType.Debug or target == "Debug":
        return "AE_TARGET_DEBUG"
    elif target == TargetType.Dev or target == "Dev":
        return "AE_TARGET_DEV"
    elif target == TargetType.Dist or target == "Dist":
        return "AE_TARGET_DIST"
    else:
        raise RuntimeError(f"Unsupported target: {target}")


# MSVC stays on /MDd everywhere so prebuilt libraries share one runtime.
COMPILE_FLAGS = {
    "Debug": {"Clang": "-O0 -g", "MSVC": "/MDd /Od /Ob0 /RTC1"},
    "Dev": {"Clang": "-O2 -g", "MSVC": "/MDd /O2 /Ob2"},
    "Dist": {"Clang": "-O3", "MSVC": "/MDd /O2 /Ob2"},
}

def get_compile_flags(target) -> dict[str, str]:
    name = target.name if isinstance(target, TargetType) else target
    if name not in COMPILE_FLAGS:
        raise RuntimeError(f"Unsupported target: {target}")
    return COMPILE_FLAGS[name]
