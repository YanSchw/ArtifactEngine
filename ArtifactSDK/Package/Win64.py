import shutil
import zipfile
from pathlib import Path

from SDK.Config import get_project_name
from SDK.Job import JobError
from SDK.Paths import get_project_path

APP_NAME = get_project_name(get_project_path())
BINARY_PATH = Path("Binaries/Artifact.exe")
OUTPUT_DIR = Path("Dist")
PACKAGE_DIR = OUTPUT_DIR / APP_NAME

EXECUTABLE_NAME = f"{APP_NAME}.exe"

def create_structure():
    PACKAGE_DIR.mkdir(parents=True, exist_ok=True)

def copy_binary():
    shutil.copy2(BINARY_PATH, PACKAGE_DIR / EXECUTABLE_NAME)

def copy_content(project_path):
    # Packaged builds collapse every content mount into one directory next to the executable.
    # Everything shipped is cooked: assets plus the compiled ShaderLibrary.
    content_dest = PACKAGE_DIR / "Content"
    if content_dest.exists():
        shutil.rmtree(content_dest)
    content_dest.mkdir(parents=True, exist_ok=True)

    cooked_src = OUTPUT_DIR / "Cooked"
    shutil.copytree(cooked_src, content_dest, dirs_exist_ok=True)

# TODO: Code signing appends its signature after the zip, so ContentBundle::Mount has to search backwards for the zip's end record before signed bundles can work.
def staple_content():
    cooked_src = OUTPUT_DIR / "Cooked"
    try:
        with zipfile.ZipFile(PACKAGE_DIR / EXECUTABLE_NAME, "a", zipfile.ZIP_STORED, allowZip64=False) as bundle:
            for path in sorted(cooked_src.rglob("*")):
                if path.is_file():
                    bundle.write(path, path.relative_to(cooked_src))
    except zipfile.LargeZipFile as error:
        raise JobError(f"The content is too large for a single bundle ({error}); package without --force-single-bundle.")

def package_for_win64(project_path, args):
    if PACKAGE_DIR.exists():
        shutil.rmtree(PACKAGE_DIR)

    create_structure()
    copy_binary()
    if args.force_single_bundle:
        staple_content()
    else:
        copy_content(project_path)

    print(f"\n✅ Package created: {PACKAGE_DIR}")
