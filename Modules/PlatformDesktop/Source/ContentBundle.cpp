#include "ContentBundle.h"
#include "Common/Map.h"
#include "Platform/FileIO.h"
#include <cstring>
#include <filesystem>

static constexpr uint32_t s_EndRecordSignature = 0x06054b50;
static constexpr uint64_t s_EndRecordSize = 22;
static constexpr uint64_t s_DirectoryEntrySize = 46;
static constexpr uint64_t s_LocalHeaderSize = 30;

static String s_BundlePath;
static Map<String, ContentBundle::File> s_BundledFiles;

template<typename T>
static T ReadAt(const byte* InData, uint64_t InOffset) {
    T value;
    memcpy(&value, InData + InOffset, sizeof(T));
    return value;
}

static String NormalizePath(const String& InPath) {
    return std::filesystem::path(InPath).lexically_normal().generic_string();
}

void ContentBundle::Mount(const String& InBundlePath, const String& InMountDirectory) {
    const uint64_t bundleSize = FileIO::GetFileSize(InBundlePath);
    if (bundleSize < s_EndRecordSize) {
        return;
    }
    // TODO: Search backwards for the end record once executables are signed, the signature follows the zip.
    const SharedObjectPtr<ByteString> endRecord = FileIO::ReadFileRegion(InBundlePath, bundleSize - s_EndRecordSize, s_EndRecordSize);
    if (!endRecord || ReadAt<uint32_t>(endRecord->GetData(), 0) != s_EndRecordSignature) {
        return;
    }

    const uint16_t fileCount = ReadAt<uint16_t>(endRecord->GetData(), 10);
    const uint32_t directorySize = ReadAt<uint32_t>(endRecord->GetData(), 12);
    const uint32_t directoryOffset = ReadAt<uint32_t>(endRecord->GetData(), 16);
    const SharedObjectPtr<ByteString> directory = FileIO::ReadFileRegion(InBundlePath, directoryOffset, directorySize);
    if (!directory) {
        return;
    }

    const byte* entry = directory->GetData();
    for (uint16_t i = 0; i < fileCount; i++) {
        const uint32_t size = ReadAt<uint32_t>(entry, 24);
        const uint16_t nameLength = ReadAt<uint16_t>(entry, 28);
        const uint16_t extraLength = ReadAt<uint16_t>(entry, 30);
        const uint16_t commentLength = ReadAt<uint16_t>(entry, 32);
        const uint64_t headerOffset = ReadAt<uint32_t>(entry, 42);
        const String name(reinterpret_cast<const char*>(entry + s_DirectoryEntrySize), nameLength);

        s_BundledFiles[NormalizePath(InMountDirectory + "/" + name)] = { headerOffset + s_LocalHeaderSize + nameLength + extraLength, size };
        entry += s_DirectoryEntrySize + nameLength + extraLength + commentLength;
    }
    s_BundlePath = InBundlePath;
}

const String& ContentBundle::GetPath() {
    return s_BundlePath;
}

const ContentBundle::File* ContentBundle::Find(const String& InFilePath) {
    return s_BundledFiles.IsEmpty() ? nullptr : s_BundledFiles.Find(NormalizePath(InFilePath));
}

Array<String> ContentBundle::ListFiles(const String& InDirectoryPath, bool InRecursive) {
    Array<String> files;
    const String prefix = NormalizePath(InDirectoryPath + "/");
    for (const auto& [path, file] : s_BundledFiles) {
        if (path.compare(0, prefix.size(), prefix) == 0 && (InRecursive || path.find('/', prefix.size()) == String::npos)) {
            files.Add(path);
        }
    }
    return files;
}
