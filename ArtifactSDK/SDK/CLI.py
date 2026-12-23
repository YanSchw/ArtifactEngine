import argparse

from colorama import Fore, Style

from HeaderTool.HeaderTool import HeaderTool
from HeaderTool.CSharpBindings import generate_csharp_bindings
from BuildTool import DotNet
from IL2CPP.IL2CPP import transpile
from BuildTool.Generate import generate_cmake
from BuildTool.Build import build_cmake, clear_binaries, get_build_dir
from BuildTool.Prebuild import get_variant_name, remove_stale_prebuilds
from BuildTool.IDEGen import generate_ide_project
from SDK.Paths import get_engine_path, get_project_path
from SDK.Platforms import get_current_platform, get_platform, get_platform_names, is_cross_compiled, PlatformType
from SDK.Util import png_to_ico
from SDK.Job import Job, JobError
from SDK.Config import stage_packaged_config
from BuildTool.Project import ArtifactProject
from Lint.Lint import lint_files, lint_unity_modules
import itertools
import os
import sys
import subprocess
import shutil

def _generate(args):
    engine_path = get_engine_path()
    project_path = get_project_path()

    # Only clean the variant we're building, the others keep their objects
    if getattr(args, 'clean', False):
        shutil.rmtree(f"{project_path}/{get_build_dir(args)}", ignore_errors=True)

    with Job("Generating project files"):
        header_tool = HeaderTool(args.target, ArtifactProject.load(project_path).ExcludeModules)
        header_tool.collect_headers(f"{engine_path}/Modules", engine_path)
        header_tool.collect_headers(f"{project_path}/Modules", project_path)

        transpiled_modules = f"{project_path}/Build/Intermediate/IL2CPP/Modules"
        shutil.rmtree(transpiled_modules, ignore_errors=True)
        if DotNet.is_enabled(engine_path, project_path):
            generate_csharp_bindings(header_tool, DotNet.intermediate_dir(project_path))
            DotNet.generate_projects(engine_path, project_path)
            if getattr(args, "packaged", False):
                transpile(DotNet.build_for_package(engine_path, project_path), f"{DotNet.intermediate_dir(project_path)}/Reflection.json", transpiled_modules)
                header_tool.collect_headers(transpiled_modules, project_path)

        compiled_engine_modules = generate_cmake(project_path, args)
        header_tool.generate()

        png_to_ico(f"{project_path}/Content/Icons/Icon.png", f"{project_path}/Build/Intermediate/Resources/IconWin64.ico")

        if get_current_platform() == PlatformType.MacOS:
            from Package.MacOS import make_dev_icns
            make_dev_icns(project_path)

    # IDE-triggered builds pass --skip-ide-project: regenerating the .xcodeproj /
    # .vcxproj while the IDE is mid-build rewrites the project file under it,
    # failing the build phase and invalidating the index.
    if not getattr(args, "skip_ide_project", False) and get_platform(args.target) == get_current_platform():
        with Job("Generating IDE project files"):
            generate_ide_project(engine_path, project_path, args)

    from SDK.Create import generate_sdk_activation_scripts
    generate_sdk_activation_scripts(project_path, engine_path)
    return compiled_engine_modules

def cmd_generate(args):
    try:
        _generate(args)
    except KeyboardInterrupt:
        print("Generation cancelled by user.")
        sys.exit(1)
    except JobError as e:
        sys.exit(e.returncode)

def cmd_build(args):
    try:
        _generate(args)

        with Job("Building", dump_on_error=False) as job:
            build_cmake(get_build_dir(args), job, args.target, getattr(args, "simulator", False))

        if not getattr(args, "packaged", False) and DotNet.is_enabled(get_engine_path(), get_project_path()):
            with Job("Building scripting modules"):
                DotNet.build_for_editor(get_engine_path(), get_project_path())

        if get_platform(args.target) == PlatformType.MacOS == get_current_platform():
            from Package.MacOS import create_dev_bundle
            create_dev_bundle(get_project_path())
    except KeyboardInterrupt:
        print("Build cancelled by user.")
        sys.exit(1)
    except JobError as e:
        sys.exit(e.returncode)

def cmd_prebuild(args):
    args.prebuild = True
    args.skip_ide_project = True
    try:
        remove_stale_prebuilds()
        for args.configuration, args.packaged in args.variant or itertools.product(args.configurations, [packaging == "Packaged" for packaging in args.packagings]):
            stale_modules = _generate(args)
            with Job(f"Prebuilding {get_variant_name(args)} ({len(stale_modules)} modules)", dump_on_error=False) as job:
                if stale_modules:
                    build_cmake(get_build_dir(args), job, args.target, args.simulator, stale_modules)
    except KeyboardInterrupt:
        print("Prebuild cancelled by user.")
        sys.exit(1)
    except JobError as e:
        sys.exit(e.returncode)

def cmd_clean(args):
    shutil.rmtree(f"{get_project_path()}/Build", ignore_errors=True)
    clear_binaries()

def cmd_run(args):
    args.target = get_current_platform().name
    cmd_build(args)  # Ensure the engine is built before running
    project_path = os.getcwd()
    binary = f"{project_path}/Binaries/Artifact"

    # MacOS only:
    # Launching through the .app shim gives the process a bundle identity, so the
    # Dock and Cmd-Tab switcher show the project icon instead of the generic binary one.
    bundled = f"{project_path}/Binaries/Artifact.app/Contents/MacOS/Artifact"
    if get_current_platform() == PlatformType.MacOS and os.path.exists(bundled):
        binary = bundled
    engine_args = [f"-{arg}" if "=" in arg and not arg.startswith("-") else arg for arg in args.engine_args]
    try:
        subprocess.run([binary, *engine_args], check=True)
    except KeyboardInterrupt:
        pass  # Allow graceful exit on Ctrl+C
    except subprocess.CalledProcessError as e:
        print(f"Error occurred while running the engine: {e}")

def _cook(args, cook_platform: str):
    """Cook the project's content for a target platform.

    The cooker is the engine itself, so this always builds and runs a host binary; only the assets
    and shaders it produces belong to the target.
    """
    args.target = get_current_platform().name
    args.configuration = "Dev"
    args.packaged = False
    args.clean = getattr(args, "clean", False)
    cmd_build(args)  # Ensure the engine is built before running the AssetCooker
    project_path = os.getcwd()
    cook_dir = f"{project_path}/Build/Intermediate/Cooked"
    os.makedirs(cook_dir, exist_ok=True)
    with Job(f"Cooking for {cook_platform}") as job:
        job.run([
            f"{project_path}/Binaries/Artifact",
            "-EngineClass=AssetCookerEngine",
            f"-CookDirectory={cook_dir}",
            f"-CookPlatform={cook_platform}",
        ], check=True,  # non-zero exit fails the job
           # AssetCooker logs "[current/total] Cooking asset: ..." (see AssetCooker.cpp).
           progress_pattern=r"\[(\d+)/(\d+)\]")


def cmd_cook(args):
    try:
        _cook(args, get_platform(args.target).name)
    except KeyboardInterrupt:
        pass  # Allow graceful exit on Ctrl+C
    except JobError as e:
        sys.exit(e.returncode)

PACKAGERS = {
    PlatformType.MacOS: ("Package.MacOS", "package_for_macos"),
    PlatformType.Win64: ("Package.Win64", "package_for_win64"),
    PlatformType.Linux: ("Package.Linux", "package_for_linux"),
    PlatformType.Web: ("Package.Web", "package_for_web"),
    PlatformType.iOS: ("Package.iOS", "package_for_ios"),
}

def cmd_package(args):
    project_path = os.getcwd()
    target = get_platform(args.target)
    if target not in PACKAGERS:
        print(f"Packaging for {target.name} is not implemented yet")
        sys.exit(1)
    project = ArtifactProject.load(project_path)
    if not project.supports_platform(target.name):
        print(f"{project.Name} does not package for {target.name}; its {ArtifactProject.get_json_path(project_path)} lists TargetPlatforms {', '.join(project.TargetPlatforms)}")
        sys.exit(1)
    if target != get_current_platform() and not is_cross_compiled(target):
        print(f"Packaging for {target.name} has to run on {target.name}; only Web (any host) and iOS (macOS host) cross-compile.")
        sys.exit(1)

    if args.force_single_bundle and target == PlatformType.Web:
        print(f"{Fore.YELLOW}Warning: --force-single-bundle is ignored: Web packages do not support a single bundle{Style.RESET_ALL}")
    elif args.force_single_bundle and target != PlatformType.Win64:
        print(f"{Fore.YELLOW}Warning: --force-single-bundle is redundant: {target.name} packages are always a single bundle{Style.RESET_ALL}")

    module_name, function_name = PACKAGERS[target]
    packager = __import__(module_name, fromlist=[function_name])
    try:
        if hasattr(packager, "prepare_package"):
            with Job("Preparing signing"):
                packager.prepare_package(project_path, args)
        _cook(args, target.name)  # Ensure assets are cooked before packaging
    except JobError as e:
        print(f"{Fore.RED}{e}{Style.RESET_ALL}")
        sys.exit(e.returncode)

    # copy cooked assets to Content directory so they get included in the package
    cooked_src = f"{project_path}/Build/Intermediate/Cooked"
    content_dest = f"{project_path}/Dist/Cooked"
    if os.path.exists(content_dest):
        shutil.rmtree(content_dest)
    shutil.copytree(cooked_src, content_dest)
    stage_packaged_config(project_path, content_dest)

    args.target = target.name
    args.configuration = "Dist"  # Always package the Dist configuration
    args.packaged = True  # Ensure the AE_PACKAGED macro is defined for packaging
    cmd_build(args)

    os.makedirs(f"{project_path}/Dist", exist_ok=True)

    package = getattr(packager, function_name)
    try:
        with Job("Packaging"):
            package(project_path, args)
    except JobError as e:
        print(f"{Fore.RED}{e}{Style.RESET_ALL}")
        sys.exit(e.returncode)

def cmd_docs(args):
    from DocsGen.DocsGen import generate_docs_json
    engine_path = get_engine_path()
    project_path = get_project_path()
    output_dir = args.output or f"{project_path}/Docs/public/generated"
    try:
        with Job("Generating API docs"):
            output_path = generate_docs_json(engine_path, project_path, output_dir)
        print(f"API docs written to {output_path}")
    except JobError as e:
        sys.exit(e.returncode)

LINT_EXCLUDED_DIRS = {"node_modules", "venv", "dist", ".git", ".angular", "Intermediate", "Build", "Binaries", "Saved"}

def _collect_lint_files(root_path):
    files = []
    for root, dirs, filenames in os.walk(root_path):
        dirs[:] = [d for d in dirs if d not in LINT_EXCLUDED_DIRS]
        for name in filenames:
            if name.endswith((".cpp", ".h", ".glsl")):
                files.append(os.path.join(root, name))
    return files

def cmd_lint(args):
    files = _collect_lint_files(get_engine_path())
    files += _collect_lint_files(get_project_path())
    lint_errors = lint_files(files, fix=args.fix)
    lint_errors += lint_unity_modules(list(dict.fromkeys([f"{get_engine_path()}/Modules", f"{get_project_path()}/Modules"])), fix=args.fix)
    if lint_errors > 0:
        print(f"{Fore.RED}Found {lint_errors} linting errors!{Style.RESET_ALL}")
    else:
        print(f"{Fore.GREEN}No linting errors found.{Style.RESET_ALL}")
    sys.exit(lint_errors)

def cmd_setup(args):
    from SetupTool.Setup import run_setup
    try:
        run_setup(args.dependencies, force=args.force)
    except KeyboardInterrupt:
        print("Setup cancelled by user.")
        sys.exit(1)
    except JobError as e:
        print(f"{Fore.RED}{e}{Style.RESET_ALL}")
        sys.exit(e.returncode)

def cmd_version(args):
    from SDK.Version import get_version_string
    print(f"Artifact SDK version {get_version_string()}")

def cmd_location(args):
    from SDK.Paths import get_engine_path
    print(get_engine_path())

def cmd_create_project(args):
    from SDK.Create import create_project
    create_project(args.name)

def cmd_link(args):
    from SDK.Create import link_project
    link_project(args.path)

def cmd_create_module(args):
    from SDK.Create import create_module
    create_module(args.name, module_type=args.type)

def cmd_create_type(args):
    from SDK.Create import create_reflected_type
    create_reflected_type(args.kind, args.name, args.parent, args.module)

def _target_platform(value: str) -> str:
    try:
        return get_platform(value).name
    except RuntimeError:
        raise argparse.ArgumentTypeError(f"unknown platform '{value}'")

def main():
    parser = argparse.ArgumentParser(description="Artifact Engine Build Tool")
    subparsers = parser.add_subparsers(dest="command", required=True)

    generate_args_parser = argparse.ArgumentParser(add_help=False)
    generate_args_parser.add_argument("--target", type=_target_platform, choices=get_platform_names(), default=get_current_platform().name, help="Target platform to generate/build for")
    generate_args_parser.add_argument("--configuration", choices=["Debug", "Dev", "Dist"], default="Dev", help="Build configuration")
    generate_args_parser.add_argument("--packaged", action="store_true", default=False, help="Whether to build a packaged version (binary may be embedded into an application bundle)")
    generate_args_parser.add_argument("--clean", action="store_true", default=False, help="Clean build artifacts before generating/building")
    generate_args_parser.add_argument("--simulator", action="store_true", default=False, help="iOS: build for the iOS Simulator instead of a device")
    generate_args_parser.add_argument("--no-unity-builds", action="store_true", default=False, help="Turn off unity builds for every module")
    generate_args_parser.add_argument("--skip-ide-project", action="store_true", default=False, help="Skip regenerating the native IDE project (used by IDE-triggered builds so the project file isn't rewritten mid-build)")

    generate_parser = subparsers.add_parser("generate", parents=[generate_args_parser], help="Generate project files (CMake + native IDE project) without building")
    generate_parser.set_defaults(func=cmd_generate)

    build_parser = subparsers.add_parser("build", parents=[generate_args_parser], help="Build the engine")
    build_parser.set_defaults(func=cmd_build)

    prebuild_parser = subparsers.add_parser("prebuild", help="Prebuild every engine module for each configuration, packaged and non-packaged, so later builds link them instead of compiling")
    prebuild_parser.add_argument("--target", type=_target_platform, choices=get_platform_names(), default=get_current_platform().name, help="Target platform to prebuild for")
    prebuild_parser.add_argument("--simulator", action="store_true", default=False, help="iOS: prebuild for the iOS Simulator instead of a device")
    prebuild_parser.add_argument("--configuration", dest="configurations", nargs="+", choices=["Debug", "Dev", "Dist"], default=["Debug", "Dev", "Dist"], help="Configurations to prebuild (defaults to all of them)")
    prebuild_parser.add_argument("--packaging", dest="packagings", nargs="+", choices=["NonPackaged", "Packaged"], default=["NonPackaged", "Packaged"], help="Packaging variants to prebuild (defaults to both)")
    prebuild_variant = prebuild_parser.add_mutually_exclusive_group()
    prebuild_variant.add_argument("--debug", dest="variant", action="store_const", const=[("Debug", False)], help="Only prebuild Debug, non-packaged")
    prebuild_variant.add_argument("--dev", dest="variant", action="store_const", const=[("Dev", False)], help="Only prebuild Dev, non-packaged")
    prebuild_variant.add_argument("--package", dest="variant", action="store_const", const=[("Dist", True)], help="Only prebuild Dist, packaged")
    prebuild_parser.set_defaults(func=cmd_prebuild)

    clean_parser = subparsers.add_parser("clean", help="Remove Build/ and Binaries/, keeping the prebuilt engine modules")
    clean_parser.set_defaults(func=cmd_clean)

    run_parser = subparsers.add_parser("run", help="Run the engine")
    run_parser.add_argument("--configuration", choices=["Debug", "Dev", "Dist"], default="Dev", help="Select Build configuration")
    run_parser.add_argument("--clean", action="store_true", default=False, help="Clean build artifacts before running")
    run_parser.add_argument("--args", dest="engine_args", nargs=argparse.REMAINDER, default=[], metavar="ARG", help="Pass everything after --args to the engine, e.g. --args EngineClass=GameEngine CapFPS=30 (must come last)")
    run_parser.set_defaults(func=cmd_run)

    cook_parser = subparsers.add_parser("cook", parents=[generate_args_parser], help="Cook assets")
    cook_parser.set_defaults(func=cmd_cook)

    package_parser = subparsers.add_parser("package", parents=[generate_args_parser], help="Package project")
    package_parser.add_argument("--force-single-bundle", action="store_true", default=False, help="Win64: append the content to the executable instead of shipping a Content directory next to it")
    package_parser.add_argument("--sign", action="store_true", default=False, help="Sign the package (Linux: embeds a GPG signature in the AppImage)")
    package_parser.add_argument("--sign-key", default=None, metavar="KEY", help="Key to sign with; implies --sign and defaults to the default GPG key (iOS: the codesigning identity, defaults to your Apple Development certificate)")
    package_parser.add_argument("--bundle-id", default=None, metavar="ID", help="iOS: bundle identifier; defaults to com.artifact.<team id>")
    package_parser.add_argument("--team", default=None, metavar="TEAM_ID", help="iOS: development team; defaults to the team of the Apple ID signed in to Xcode")
    package_parser.add_argument("--provisioning-profile", default=None, metavar="PATH", help="iOS: .mobileprovision to embed instead of creating one through Xcode")
    package_parser.add_argument("--install", action="store_true", default=False, help="iOS: install and launch the package on the connected iPhone (or the booted simulator with --simulator)")
    package_parser.set_defaults(func=cmd_package)

    docs_parser = subparsers.add_parser("docs", help="Dump reflection data (classes, structs, enums, modules) as JSON for the Docs frontend")
    docs_parser.add_argument("--output", default=None, help="Output directory (defaults to <project>/Docs/public/generated)")
    docs_parser.set_defaults(func=cmd_docs)

    lint_parser = subparsers.add_parser("lint", help="Lint C++/Header files")
    lint_parser.add_argument("--fix", action="store_true", default=False, help="Automatically fix fixable lint errors in place")
    lint_parser.set_defaults(func=cmd_lint)

    setup_parser = subparsers.add_parser("setup", help="Check (and install) the development dependencies of this machine")
    setup_parser.add_argument("dependencies", nargs="*", metavar="dependency",
                              help="Dependencies to install, or 'all' for every one. Without arguments the dependencies are only checked.")
    setup_parser.add_argument("--force", action="store_true", default=False, help="Reinstall dependencies that are already present")
    setup_parser.set_defaults(func=cmd_setup)

    version_parser = subparsers.add_parser("version", help="Show engine version")
    version_parser.set_defaults(func=cmd_version)

    location_parser = subparsers.add_parser("location", help="Print the engine path to the terminal")
    location_parser.set_defaults(func=cmd_location)

    link_parser = subparsers.add_parser("link", help="Write a project's SDK activation scripts, e.g. after cloning it")
    link_parser.add_argument("path", nargs="?", default=".", help="Project directory (defaults to the current directory)")
    link_parser.set_defaults(func=cmd_link)

    create_parser = subparsers.add_parser("create",help="Scaffold a project, module, or reflected type")
    create_subparsers = create_parser.add_subparsers(dest="create_command", required=True)

    create_project_parser = create_subparsers.add_parser("project", help="Create a new project in a subdirectory")
    create_project_parser.add_argument("name", help="Project name (also the subdirectory it is created in)")
    create_project_parser.set_defaults(func=cmd_create_project)

    create_module_parser = create_subparsers.add_parser("module", help="Create a new module in the current engine/project")
    create_module_parser.add_argument("name", help="Module name")
    create_module_parser.add_argument("--type", choices=["Native", "Scripting"], default="Native", help="Native (C++) or Scripting (C#) module")
    create_module_parser.set_defaults(func=cmd_create_module)

    for kind in ("class", "struct", "node", "component"):
        type_parser = create_subparsers.add_parser(kind, help=f"Create a new reflected {kind}")
        type_parser.add_argument("name", help=f"{kind.capitalize()} name")
        if kind != "struct":
            type_parser.add_argument("parent", nargs="?", default=None, help="Parent class (defaults per kind)")
        type_parser.add_argument("--module", default=None, help="Module to create the type in (required if ambiguous)")
        type_parser.set_defaults(func=cmd_create_type, kind=kind, parent=None)

    args = parser.parse_args()
    if get_current_platform() == PlatformType.Win64:
        from SetupTool.VulkanSDK import expose_windows_sdk
        expose_windows_sdk()
    try:
        args.func(args)
    except JobError as e:
        print(f"{Fore.RED}{e}{Style.RESET_ALL}")
        sys.exit(e.returncode)

if __name__ == "__main__":
    main()
