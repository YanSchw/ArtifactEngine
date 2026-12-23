#include "Win64PlatformHooks.h"
#include "Win64FileDialog.h"

Array<String> Win64PlatformHooks::OpenFilesDialog(const String& InTitle, const String& InDirectory) {
    Array<String> files;
    for (const std::filesystem::path& file : Win64OpenFilesDialog(std::wstring(InTitle.begin(), InTitle.end()), InDirectory)) {
        const std::u8string utf8 = file.u8string();
        files.Add(String(utf8.begin(), utf8.end()));
    }
    return files;
}

void Win64PlatformHooks::RevealDirectory(const String& InDirectory) {
    Win64RevealDirectory(InDirectory);
}
