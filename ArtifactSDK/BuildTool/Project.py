import os
import json
from typing import List, Optional

from SDK.Job import JobError

PROJECT_FILE_NAME = "ArtifactProject.json"
DEFAULT_PROJECT_NAME = "Artifact"
DEFAULT_PROJECT_VERSION = "1.0.0"
INVALID_NAME_CHARS = '/\\:*?"<>|'


def is_valid_project_name(name) -> bool:
    return isinstance(name, str) and bool(name) and name not in (".", "..") and not any(char in name for char in INVALID_NAME_CHARS)


class ArtifactProject:
    def __init__(
        self,
        path: str,
        Name: str = DEFAULT_PROJECT_NAME,
        Version: str = DEFAULT_PROJECT_VERSION,
        BundleIdentifier: Optional[str] = None,
        TargetPlatforms: Optional[List[str]] = None,
        ExcludeModules: Optional[List[str]] = None,
    ):
        self.path = path.replace("\\", "/").rstrip("/")
        self.Name = Name
        self.Version = Version
        self.BundleIdentifier = BundleIdentifier
        self.TargetPlatforms = TargetPlatforms if TargetPlatforms is not None else []
        self.ExcludeModules = ExcludeModules if ExcludeModules is not None else []
        self.validate()

    @staticmethod
    def get_json_path(project_path: str) -> str:
        return os.path.join(project_path, PROJECT_FILE_NAME)

    @classmethod
    def create_default(cls, project_path: str, name: Optional[str] = None) -> "ArtifactProject":
        return cls(path=project_path, Name=name or DEFAULT_PROJECT_NAME)

    @classmethod
    def load(cls, project_path: str) -> "ArtifactProject":
        json_path = cls.get_json_path(project_path)
        if not os.path.exists(json_path):
            return cls(path=project_path)
        with open(json_path, "r", encoding="utf-8") as f:
            try:
                data = json.load(f)
            except json.JSONDecodeError as e:
                raise JobError(f"{json_path} is not valid JSON: {e}")
        if not isinstance(data, dict):
            raise JobError(f"{json_path} must contain a JSON object")
        return cls(
            path=project_path,
            Name=data.get("Name", DEFAULT_PROJECT_NAME),
            Version=data.get("Version", DEFAULT_PROJECT_VERSION),
            BundleIdentifier=data.get("BundleIdentifier", None),
            TargetPlatforms=data.get("TargetPlatforms", None),
            ExcludeModules=data.get("ExcludeModules", None),
        )

    def validate(self):
        where = self.get_json_path(self.path)
        if not is_valid_project_name(self.Name):
            raise JobError(f"{where}: Name '{self.Name}' is not a valid file name")
        if not isinstance(self.Version, str) or not self.Version:
            raise JobError(f"{where}: Version must be a non-empty string")
        if self.BundleIdentifier is not None and not isinstance(self.BundleIdentifier, str):
            raise JobError(f"{where}: BundleIdentifier must be a string")
        for field in ("TargetPlatforms", "ExcludeModules"):
            value = getattr(self, field)
            if not isinstance(value, list) or not all(isinstance(item, str) for item in value):
                raise JobError(f"{where}: {field} must be an array of strings")
        if self.TargetPlatforms:
            from SDK.Platforms import get_platform
            try:
                self.TargetPlatforms = [get_platform(platform).name for platform in self.TargetPlatforms]
            except RuntimeError as e:
                raise JobError(f"{where}: TargetPlatforms: {e}")

    def supports_platform(self, platform: str) -> bool:
        return platform in self.TargetPlatforms if len(self.TargetPlatforms) > 0 else True

    def is_module_excluded(self, module_name: str) -> bool:
        return module_name in self.ExcludeModules

    def to_dict(self) -> dict:
        return {
            "Name": self.Name,
            "Version": self.Version,
            "BundleIdentifier": self.BundleIdentifier,
            "TargetPlatforms": self.TargetPlatforms,
            "ExcludeModules": self.ExcludeModules,
        }

    def write_to_json(self):
        from SDK.Util import smart_open
        self.validate()
        with smart_open(self.get_json_path(self.path)) as f:
            json.dump({k: v for k, v in self.to_dict().items() if v is not None}, f, indent=4)
            f.write("\n")
