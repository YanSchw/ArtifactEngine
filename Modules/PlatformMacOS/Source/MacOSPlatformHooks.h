#pragma once
#include "Platform/PlatformHooks.h"
#include "MacOSPlatformHooks.gen.h"

class MacOSPlatformHooks : public PlatformHooks {
public:
    ARTIFACT_CLASS();

    virtual void SetApplicationIcon(const String& InImagePath) override;
    virtual void SetSystemShortcutsSuppressed(bool InSuppressed) override;
    virtual bool SetWindowFullscreen(void* InNativeWindow, bool InFullscreen) override;
    virtual Array<String> OpenFilesDialog(const String& InTitle, const String& InDirectory) override;
    virtual void RevealDirectory(const String& InDirectory) override;
};
