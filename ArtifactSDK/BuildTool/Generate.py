import os
import json

from SDK.Version import VERSION_MAJOR, VERSION_MINOR, get_patch_version
from SDK.Platforms import PlatformType, get_platform, get_cpp_platform_macro
from SDK.Paths import get_engine_path
from BuildTool.Target import TargetType, get_compile_flags, get_cpp_target_macro
from BuildTool.Module import ArtifactModule, expand_indirect_module_dependencies
from BuildTool.Prebuild import get_prebuilt_library
from BuildTool.Project import ArtifactProject
from SDK.Util import smart_open
from SDK.Job import JobError
from SDK.Config import generate_frozen_config_vars, generate_project_config_vars

def discover_modules(engine_path: str, project_path: str, target_platform: str, is_packaged: bool = False):
    """Every module the build should include, resolved across the engine and the project.

    Returns a list of (name, module_dir, ArtifactModule, owning_root). Engine modules come
    first; a project module with the same name as an engine one is not overridden (engine-first).
    `owning_root` is the engine or project directory the module lives under. A packaged build
    leaves out the modules marked IsNonPackageOnly, and every build the ones the project's
    ArtifactProject.json excludes. Scripting modules are never native modules; a packaged build gets
    their IL2CPP translation instead."""
    engine_path = engine_path.replace("\\", "/").rstrip("/")
    project_path = project_path.replace("\\", "/").rstrip("/")
    project = ArtifactProject.load(project_path)
    same_repo = os.path.normcase(os.path.normpath(engine_path)) == os.path.normcase(os.path.normpath(project_path))

    modules = []
    seen = set()

    def add(modules_dir: str, owning_root: str):
        if not os.path.isdir(modules_dir):
            return
        for name in sorted(os.listdir(modules_dir)):
            module_dir = f"{modules_dir}/{name}"
            if not os.path.isdir(module_dir) or not os.path.exists(f"{module_dir}/Module.json"):
                continue
            if name in seen or project.is_module_excluded(name):
                continue
            module = ArtifactModule.load_from_json(module_dir)
            if not module.supports_platform(target_platform):
                continue
            if module.IsScripting or (is_packaged and module.IsNonPackageOnly):
                continue
            seen.add(name)
            modules.append((name, module_dir, module, owning_root))

    add(f"{engine_path}/Modules", engine_path)
    if not same_repo:
        add(f"{project_path}/Modules", project_path)
    if is_packaged:
        add(f"{project_path}/Build/Intermediate/IL2CPP/Modules", project_path)

    if project.ExcludeModules:
        module_dirs = {name: module_dir for name, module_dir, _, _ in modules}
        for name, _, module, _ in modules:
            excluded = sorted(dependency for dependency in expand_indirect_module_dependencies(module_dirs, module.ImportModules)
                              if project.is_module_excluded(dependency))
            if excluded:
                raise JobError(f"Module '{name}' imports {', '.join(excluded)}, which {ArtifactProject.get_json_path(project_path)} excludes")

    return modules

def get_content_mounts(engine_path: str, project_path: str, target_platform: str) -> list[tuple[str, str, bool]]:
    """Content directories to mount by key: EngineContent, ProjectContent, and one per module that
    declares a MountContentDir in its Module.json (keyed by module name).

    Returns (key, directory, packaged) triples
    """
    engine_path = engine_path.replace("\\", "/").rstrip("/")
    project_path = project_path.replace("\\", "/").rstrip("/")
    mounts = [("EngineContent", f"{engine_path}/Content", True), ("ProjectContent", f"{project_path}/Content", True)]
    for module_name, module_dir, module, _ in discover_modules(engine_path, project_path, target_platform):
        if module.MountContentDir:
            mounts.append((module_name, f"{module_dir}/{module.MountContentDir}", not module.IsNonPackageOnly))
    return mounts

def get_emscripten_setup(project_path: str, target_configuration: str, is_packaged: bool) -> str:
    """Compile settings the whole tree needs under emscripten, including the vendored projects.

    The binary is emitted as Artifact.js (plus the .wasm and .data next to it); `artifact package`
    turns those into the hostable Dist/Artifact directory.
    """
    # The build always drives the Debug CMake configuration, whose -g would otherwise leave the
    # DWARF for the whole engine in the shipped wasm.
    optimization = "-O3 -g0" if target_configuration == "Dist" else "-O1"
    return f"""set(CMAKE_EXECUTABLE_SUFFIX ".js")
# Wasm exceptions rather than the JavaScript emulation: the engine throws, and every object in the
# link has to agree on the model.
add_compile_options(-fwasm-exceptions {optimization})
"""


def get_emscripten_link_options(project_path: str, target_configuration: str, is_packaged: bool) -> str:
    options = [
        "-fwasm-exceptions",
        "-O3 -g0" if target_configuration == "Dist" else "-O1",
        "-sMIN_WEBGL_VERSION=2",
        "-sMAX_WEBGL_VERSION=2",
        "-sALLOW_MEMORY_GROWTH=1",
        "-sINITIAL_MEMORY=134217728",
        "-sSTACK_SIZE=4194304",
        "-sENVIRONMENT=web",
        "-sEXIT_RUNTIME=0",
    ]
    if is_packaged:
        # Everything the package ships is cooked; emscripten bakes it into Artifact.data and mounts
        # it at the path Platform::GetContentDirectory() resolves to.
        options.append(f'--preload-file "{project_path}/Dist/Cooked@/Content"')
    return "target_link_options(Artifact PRIVATE\n    " + "\n    ".join(options) + "\n)\n"


def get_ios_setup() -> str:
    return """enable_language(OBJCXX)
add_compile_options($<$<COMPILE_LANGUAGE:OBJCXX>:-fobjc-arc>)
"""


def get_ios_link_options() -> str:
    return 'target_link_options(Artifact PRIVATE "-Wl,-rpath,@executable_path/Frameworks")\n'


def generate_cmake(project_path: str, args) -> list[str]:
    target_platform = args.target
    target_configuration = args.configuration
    is_packaged = args.packaged if hasattr(args, "packaged") else False
    if project_path == ".":
        project_path = os.getcwd()
    project_path = project_path.replace("\\", "/").rstrip("/")

    engine_path = get_engine_path().replace("\\", "/").rstrip("/")
    modules = discover_modules(engine_path, project_path, target_platform, is_packaged)
    module_dirs = {name: module_dir for name, module_dir, _, _ in modules}
    prebuilt_stub = f"{project_path}/Build/Intermediate/Modules/__PrebuiltModule.gen.cpp"
    compiled_engine_modules = []

    global_definitions = [get_cpp_platform_macro(target_platform), get_cpp_target_macro(target_configuration)]
    if is_packaged:
        global_definitions.append("AE_PACKAGED")
    
    compile_flags = get_compile_flags(target_configuration)
    configuration_flags = (
        "if (MSVC)\n"
        f'    set(AE_CONFIGURATION_FLAGS "{compile_flags["MSVC"]}")\n'
        "else()\n"
        f'    set(AE_CONFIGURATION_FLAGS "{compile_flags["Clang"]}")\n'
        "endif()\n"
        "foreach(lang C CXX OBJC OBJCXX)\n"
        '    set(CMAKE_${lang}_FLAGS_DEBUG "${AE_CONFIGURATION_FLAGS}")\n'
        "endforeach()\n"
    )

    __LinkModules = """#include <vector>
#include <string>

void __LinkModules(std::vector<std::string>& modules) {
"""

    with smart_open(f"{project_path}/CMakeLists.txt") as f:
        f.write(f"""# Generated using Artifact Build Tool
cmake_minimum_required(VERSION 3.5)
set(CMAKE_POLICY_DEFAULT_CMP0141 NEW)
set(CMAKE_MSVC_DEBUG_INFORMATION_FORMAT {'""' if target_configuration == "Dist" else "Embedded"})
project(ArtifactEngine LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
                
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY_RELEASE "${{CMAKE_SOURCE_DIR}}/Binaries")
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY_DEBUG "${{CMAKE_SOURCE_DIR}}/Binaries")
                
if (MSVC)
    add_compile_options(/utf-8 /bigobj)
    add_compile_definitions(
        _UNICODE
        UNICODE
        NOMINMAX
        WIN32_LEAN_AND_MEAN
    )
endif()

add_compile_definitions({" ".join(global_definitions)})
{configuration_flags}
{get_emscripten_setup(project_path, target_configuration, is_packaged) if get_platform(target_platform) == PlatformType.Web else ""}{get_ios_setup() if get_platform(target_platform) in (PlatformType.iOS, PlatformType.MacOS) else ""}
add_executable(Artifact {project_path}/Build/Intermediate/Modules/__LinkModules.gen.cpp)

{get_emscripten_link_options(project_path, target_configuration, is_packaged) if get_platform(target_platform) == PlatformType.Web else ""}{get_ios_link_options() if get_platform(target_platform) == PlatformType.iOS else ""}
if (WIN32)
    set(APP_ICON_RESOURCE "{project_path}/Build/Intermediate/Resources/Win64IconResource.rc")
    target_sources(Artifact PRIVATE ${{APP_ICON_RESOURCE}})
{"    set_target_properties(Artifact PROPERTIES WIN32_EXECUTABLE TRUE)" if is_packaged else ""}
endif()

""")
        f.write("if (UNIX AND NOT APPLE)\n")
        f.write('    target_link_libraries(Artifact PUBLIC "-Wl,--start-group")\n')
        f.write("endif()\n\n")

        for module_name, module_dir, module, owning_root in modules:
            is_engine_module = module_dir.startswith(f"{engine_path}/Modules/")
            prebuilt_library = get_prebuilt_library(module_name, module_dir, args) if is_engine_module else None
            is_prebuilt = prebuilt_library is not None and os.path.exists(prebuilt_library)
            with smart_open(f"{module_dir}/CMakeLists.txt") as mf:
                mf.write(f"# Generated using Artifact Build Tool for {module_name}\n")
                if is_prebuilt:
                    mf.write(f"add_library({module_name} STATIC {prebuilt_stub})\n")
                else:
                    mf.write(f'file(GLOB_RECURSE cpp_src {" ".join(module.get_source_files_pattern(target_platform))})\n')
                    mf.write(f"add_library({module_name} ${{cpp_src}} {owning_root}/Build/Intermediate/Modules/{module_name}.gen.cpp)\n")
                    if module.UseUnityBuild and not getattr(args, "no_unity_builds", False):
                        mf.write(f"set_target_properties({module_name} PROPERTIES UNITY_BUILD ON UNITY_BUILD_BATCH_SIZE {module.UnityBuildBatchSize})\n")
                    if is_engine_module:
                        compiled_engine_modules.append(module_name)
                        if getattr(args, "prebuild", False):
                            mf.write(f'set_target_properties({module_name} PROPERTIES ARCHIVE_OUTPUT_DIRECTORY_DEBUG "{os.path.dirname(prebuilt_library)}")\n')
                for include_dir in module.IncludePaths:
                    mf.write(f"target_include_directories({module_name} PUBLIC {include_dir})\n")
                for import_module_name in sorted(expand_indirect_module_dependencies(module_dirs, module.ImportModules)):
                    if import_module_name == module_name:
                        continue
                    import_module_dir = module_dirs.get(import_module_name)
                    if import_module_dir is None:
                        continue
                    import_module = ArtifactModule.load_from_json(import_module_dir)
                    for include_dir in import_module.ExportIncludePaths:
                        mf.write(f"target_include_directories({module_name} PUBLIC {import_module_dir}/{include_dir})\n")
                    for include_dir in import_module.IncludePaths:
                        mf.write(f"target_include_directories({module_name} PUBLIC {import_module_dir}/{include_dir})\n")
                    # Declaring the link dependency lets CMake compute correct
                    # static-library link order/repetition, instead of relying on alphabetical add_subdirectory order.
                    mf.write(f"target_link_libraries({module_name} PUBLIC {import_module_name})\n")
                for additional_project in module.AddAdditionalCMakeProjects:
                    mf.write(f"add_subdirectory({additional_project})\n")
                for link_library in module.LinkLibraries:
                    mf.write(f'target_link_libraries({module_name} PUBLIC "{link_library}")\n')


                for classes_root in dict.fromkeys([owning_root, engine_path]):
                    mf.write(f"target_include_directories({module_name} PUBLIC {classes_root}/Build/Intermediate/Classes)\n")

                mf.write(f"""
if(MSVC)
  target_compile_options({module_name} PRIVATE /W4) # /WX
else()
  target_compile_options({module_name} PRIVATE -Wall -Wextra -Wpedantic) # -Werror
endif()
""")
                __LinkModules += f'    extern void __LinkModule_{module_name}(std::vector<std::string>&); __LinkModule_{module_name}(modules);\n'

            # Engine modules live outside the project tree, so add_subdirectory needs an explicit binary dir.
            if module_dir.startswith(f"{project_path}/"):
                f.write(f"add_subdirectory({module_dir[len(project_path) + 1:]})\n")
            else:
                f.write(f"add_subdirectory({module_dir} ${{CMAKE_BINARY_DIR}}/ModuleBuild/{module_name})\n")
            f.write(f"target_link_libraries(Artifact PUBLIC {module_name})\n")
            if is_prebuilt:
                f.write(f'target_link_libraries(Artifact PUBLIC "{prebuilt_library}")\n')

        f.write("\nif (UNIX AND NOT APPLE)\n")
        f.write('    target_link_libraries(Artifact PUBLIC "-Wl,--end-group")\n')
        f.write("endif()\n")

    __LinkModules += "}\n"

    # Content directories are mounted by key at runtime (non-packaged).
    content_mounts = get_content_mounts(engine_path, project_path, target_platform)

    __MountContent = "#include <vector>\n#include <string>\n#include <tuple>\n#include <utility>\n\n#if !defined(AE_PACKAGED)\n\n"
    __MountContent += "void __MountContentDirs(std::vector<std::tuple<std::string, std::string, bool>>& mounts) {\n"
    for key, directory, packaged in content_mounts:
        escaped = directory.replace("\\", "\\\\")
        __MountContent += f'    mounts.push_back({{"{key}", "{escaped}", {"true" if packaged else "false"}}});\n'
    __MountContent += "}\n#endif\n"

    __ProjectConfigVars = generate_project_config_vars(project_path)
    __FrozenConfigVars = generate_frozen_config_vars(project_path, is_packaged)

    os.makedirs(f"{project_path}/Build/Intermediate/Modules", exist_ok=True)
    with smart_open(prebuilt_stub) as f:
        f.write("")
    with smart_open(f"{project_path}/Build/Intermediate/Modules/__LinkModules.gen.cpp") as f:
        f.write(__LinkModules)
        f.write("\n" + __MountContent)
        f.write("\n" + __ProjectConfigVars)
        f.write("\n" + __FrozenConfigVars)
        f.write(f"""
int __VERSION_MAJOR() {{ return {VERSION_MAJOR}; }}
int __VERSION_MINOR() {{ return {VERSION_MINOR}; }}
int __VERSION_PATCH() {{ return {get_patch_version() if get_patch_version() is not None else '-1'}; }}
""")
    return compiled_engine_modules
