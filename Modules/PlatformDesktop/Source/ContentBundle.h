#pragma once
#include "Common/Array.h"
#include "Common/Types.h"

/* Reads the cooked content that `artifact package --force-single-bundle` appends to the executable as a zip */
class ContentBundle {
public:
    struct File {
        uint64_t Offset;
        uint64_t Size;
    };

    static void Mount(const String& InBundlePath, const String& InMountDirectory);

    static const String& GetPath();
    static const File* Find(const String& InFilePath);
    static Array<String> ListFiles(const String& InDirectoryPath, bool InRecursive);
};
