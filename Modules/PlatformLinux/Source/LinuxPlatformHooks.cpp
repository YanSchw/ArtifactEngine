#include "LinuxPlatformHooks.h"
#include "CoreMinimal.h"
#include "Platform/Subprocess.h"

static constexpr int s_CommandNotFound = 127;

Array<String> LinuxPlatformHooks::OpenFilesDialog(const String& InTitle, const String& InDirectory) {
    const String zenityStart = InDirectory.empty() ? "" : " --filename=\"" + InDirectory + "/\"";
    const String kdialogStart = InDirectory.empty() ? "" : " \"" + InDirectory + "\"";
    const Array<String> commands = {
        "zenity --file-selection --multiple --separator='|' --title='" + InTitle + "'" + zenityStart,
        "kdialog --multiple --separate-output --title '" + InTitle + "' --getopenfilename" + kdialogStart,
    };

    Array<String> files;
    for (const String& command : commands) {
        const SubprocessResult result = Subprocess::Run(command);
        if (result.ExitCode == s_CommandNotFound) {
            continue;
        }
        String current;
        for (char c : result.StdOut) {
            if (c == '|' || c == '\n') {
                if (!current.empty()) {
                    files.Add(current);
                }
                current.clear();
            } else {
                current += c;
            }
        }
        if (!current.empty()) {
            files.Add(current);
        }
        return files;
    }

    AE_WARN("Picking files needs zenity or kdialog to be installed");
    return files;
}

void LinuxPlatformHooks::RevealDirectory(const String& InDirectory) {
    // xdg-open can block until the file manager closes.
    Subprocess::Run("xdg-open \"" + InDirectory + "\" > /dev/null 2>&1 &");
}
