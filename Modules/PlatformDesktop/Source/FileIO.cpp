#include "Platform/FileIO.h"
#include "ContentBundle.h"
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <vector>

#if defined(_WIN32)
    #include <io.h>
#else
    #include <fcntl.h>
    #include <unistd.h>
#endif

String FileIO::ReadFileToString(const String& InFilePath) {
    if (const ContentBundle::File* bundled = ContentBundle::Find(InFilePath)) {
        const SharedObjectPtr<ByteString> data = ReadFileRegion(ContentBundle::GetPath(), bundled->Offset, bundled->Size);
        return data ? String(reinterpret_cast<const char*>(data->GetData()), data->GetSizeInBytes()) : String();
    }

    std::ifstream file(InFilePath, std::ios::in | std::ios::binary);
    if (!file)
        return "";

    // Read entire file into string
    file.seekg(0, std::ios::end);
    std::streamsize size = file.tellg();
    file.seekg(0, std::ios::beg);

    if (size <= 0)
        return "";

    String result;
    result.resize(static_cast<size_t>(size));

    file.read(&result[0], size);
    return result;
}

SharedObjectPtr<ByteString> FileIO::ReadFileToBytes(const String& InFilePath) {
    if (const ContentBundle::File* bundled = ContentBundle::Find(InFilePath)) {
        return ReadFileRegion(ContentBundle::GetPath(), bundled->Offset, bundled->Size);
    }

    std::ifstream file(InFilePath, std::ios::in | std::ios::binary);
    if (!file)
        return nullptr;

    file.seekg(0, std::ios::end);
    std::streamsize size = file.tellg();
    file.seekg(0, std::ios::beg);

    if (size <= 0)
        return nullptr;

    byte* buffer = new byte[size];
    file.read(reinterpret_cast<char*>(buffer), size);

    return new ByteString(static_cast<size_t>(size), buffer);
}

bool FileIO::WriteStringToFile(const String& InFilePath, const String& InData) {
    std::ofstream file(InFilePath, std::ios::out | std::ios::binary);
    if (!file)
        return false;

    file.write(InData.data(), static_cast<std::streamsize>(InData.size()));
    return file.good();
}

bool FileIO::WriteBytesToFile(const String& InFilePath, const ByteString& InData) {
    std::ofstream file(InFilePath, std::ios::out | std::ios::binary);
    if (!file)
        return false;

    file.write(reinterpret_cast<const char*>(InData.GetData()),
               static_cast<std::streamsize>(InData.GetSizeInBytes()));

    return file.good();
}

bool FileIO::WriteBytesToFile(const String& InFilePath, const void* InData, uint64_t InSize) {
    std::ofstream file(InFilePath, std::ios::out | std::ios::binary);
    if (!file)
        return false;

    file.write(reinterpret_cast<const char*>(InData),
               static_cast<std::streamsize>(InSize));

    return file.good();
}

SharedObjectPtr<ByteString> FileIO::ReadFileRegion(
    const String& InFilePath,
    uint64_t InOffset,
    uint64_t InSize) {
    if (const ContentBundle::File* bundled = ContentBundle::Find(InFilePath)) {
        const uint64_t offset = std::min(InOffset, bundled->Size);
        return ReadFileRegion(ContentBundle::GetPath(), bundled->Offset + offset, std::min(InSize, bundled->Size - offset));
    }

    std::ifstream file(InFilePath, std::ios::in | std::ios::binary);
    if (!file)
        return nullptr;

    file.seekg(static_cast<std::streamoff>(InOffset), std::ios::beg);

    if (!file)
        return nullptr;

    byte* buffer = new byte[InSize];
    file.read(reinterpret_cast<char*>(buffer), static_cast<std::streamsize>(InSize));

    if (!file && file.gcount() == 0) {
        delete[] buffer;
        return nullptr;
    }

    // Resize buffer to actual bytes read in case of EOF
    uint64_t bytesRead = static_cast<uint64_t>(file.gcount());

    if (bytesRead != InSize) {
        byte* resizedBuffer = new byte[bytesRead];
        memcpy(resizedBuffer, buffer, bytesRead);
        delete[] buffer;
        buffer = resizedBuffer;
    }

    return new ByteString(bytesRead, buffer);
}

uint64_t FileIO::GetFileSize(const String& InFilePath) {
    if (const ContentBundle::File* bundled = ContentBundle::Find(InFilePath)) {
        return bundled->Size;
    }

    namespace fs = std::filesystem;

    std::error_code ec;

    uint64_t size = fs::file_size(InFilePath, ec);

    if (ec)
        return 0;

    return size;
}

bool FileIO::FileExists(const String& InFilePath) {
    if (ContentBundle::Find(InFilePath)) {
        return true;
    }

    namespace fs = std::filesystem;

    std::error_code ec;

    return fs::exists(InFilePath, ec) && !ec;
}

Array<String> FileIO::ListFilesInDirectory(const String& InDirectoryPath, bool InRecursive) {
    Array<String> files = ContentBundle::ListFiles(InDirectoryPath, InRecursive);

    namespace fs = std::filesystem;

    std::error_code ec;

    if (!fs::exists(InDirectoryPath, ec) || !fs::is_directory(InDirectoryPath, ec)) {
        return files;
    }

    if (InRecursive) {
        fs::recursive_directory_iterator it(
            InDirectoryPath,
            fs::directory_options::skip_permission_denied,
            ec);

        fs::recursive_directory_iterator end;

        while (!ec && it != end) {
            std::error_code entryEc;

            if (it->is_regular_file(entryEc) && !entryEc) {
                files.Add(it->path().string());
            }

            it.increment(ec);
        }
    } else {
        fs::directory_iterator it(
            InDirectoryPath,
            fs::directory_options::skip_permission_denied,
            ec);

        fs::directory_iterator end;

        while (!ec && it != end) {
            std::error_code entryEc;

            if (it->is_regular_file(entryEc) && !entryEc) {
                files.Add(it->path().string());
            }

            it.increment(ec);
        }
    }

    return files;
}

static bool WriteAndFlushToDisk(const std::filesystem::path& InPath, const void* InData, uint64_t InSize) {
#if defined(_WIN32)
    FILE* file = _wfopen(InPath.c_str(), L"wb");
#else
    FILE* file = std::fopen(InPath.c_str(), "wb");
#endif
    if (!file) {
        return false;
    }
    bool written = std::fwrite(InData, 1, (size_t)InSize, file) == InSize;
    written = std::fflush(file) == 0 && written;
#if defined(_WIN32)
    written = _commit(_fileno(file)) == 0 && written;
#else
    written = fsync(fileno(file)) == 0 && written;
#endif
    return std::fclose(file) == 0 && written;
}

static void SyncDirectory(const std::filesystem::path& InDirectory) {
#if !defined(_WIN32)
    const int directory = open(InDirectory.c_str(), O_RDONLY);
    if (directory >= 0) {
        fsync(directory);
        close(directory);
    }
#else
    (void)InDirectory;
#endif
}

bool FileIO::WriteFileAtomically(const String& InFilePath, const void* InData, uint64_t InSize) {
    const std::filesystem::path path(InFilePath);
    std::filesystem::path temp = path;
    temp += ".tmp";
    std::error_code error;

    if (!WriteAndFlushToDisk(temp, InData, InSize) || ReadFileToString(temp.string()) != String((const char*)InData, (size_t)InSize)) {
        std::filesystem::remove(temp, error);
        return false;
    }
    std::filesystem::rename(temp, path, error);
    if (error) {
        std::filesystem::remove(temp, error);
        return false;
    }
    SyncDirectory(path.has_parent_path() ? path.parent_path() : std::filesystem::current_path());
    return true;
}
