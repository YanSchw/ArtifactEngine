#include "Serialization/RedundantFile.h"

#include "Common/Hash.h"
#include "Core/Log.h"
#include "Platform/FileIO.h"

#include <cstring>
#include <filesystem>

static constexpr int32_t s_CopyCount = 2;
static constexpr char s_Magic[8] = { 'A', 'R', 'T', 'R', 'E', 'D', 'U', '1' };
static constexpr size_t s_HeaderSize = sizeof(s_Magic) + 3 * sizeof(uint64_t);
static constexpr uint64_t s_MaxContentsSize = 256ull * 1024ull * 1024ull;

template <typename T>
static void Put(String& OutBytes, T InValue) {
    for (size_t i = 0; i < sizeof(T); i++) {
        OutBytes.push_back((char)(uint8_t)((uint64_t)InValue >> (8 * i)));
    }
}

template <typename T>
static T Get(const String& InBytes, size_t InOffset) {
    uint64_t value = 0;
    for (size_t i = 0; i < sizeof(T); i++) {
        value |= (uint64_t)(uint8_t)InBytes[InOffset + i] << (8 * i);
    }
    return (T)value;
}

static uint64_t Checksum(uint64_t InGeneration, const char* InContents, uint64_t InSize) {
    uint64_t hash = Hash::Fnv1a64(&InGeneration, sizeof(InGeneration));
    hash = Hash::Fnv1a64(&InSize, sizeof(InSize), hash);
    return Hash::Fnv1a64(InContents, (size_t)InSize, hash);
}

RedundantFile::RedundantFile(const String& InBasePath) : m_BasePath(InBasePath) {}

String RedundantFile::GetCopyPath(int32_t InIndex) const {
    return m_BasePath + "." + std::to_string(InIndex);
}

RedundantFile::Copy RedundantFile::ReadCopy(const String& InPath) const {
    Copy copy;
    if (!FileIO::FileExists(InPath)) {
        return copy;
    }
    const String bytes = FileIO::ReadFileToString(InPath);
    if (bytes.size() < s_HeaderSize || std::memcmp(bytes.data(), s_Magic, sizeof(s_Magic)) != 0) {
        return copy;
    }
    const uint64_t generation = Get<uint64_t>(bytes, 8);
    const uint64_t size = Get<uint64_t>(bytes, 16);
    const uint64_t checksum = Get<uint64_t>(bytes, 24);
    if (size > s_MaxContentsSize || size != bytes.size() - s_HeaderSize || Checksum(generation, bytes.data() + s_HeaderSize, size) != checksum) {
        return copy;
    }
    copy.Intact = true;
    copy.Generation = generation;
    copy.Contents = bytes.substr(s_HeaderSize);
    return copy;
}

bool RedundantFile::Write(const String& InContents) const {
    std::error_code error;
    const std::filesystem::path directory = std::filesystem::path(m_BasePath).parent_path();
    if (!directory.empty()) {
        std::filesystem::create_directories(directory, error);
    }

    int32_t newest = -1;
    uint64_t generation = 0;
    for (int32_t i = 0; i < s_CopyCount; i++) {
        const Copy copy = ReadCopy(GetCopyPath(i));
        if (copy.Intact && (newest < 0 || copy.Generation > generation)) {
            newest = i;
            generation = copy.Generation;
        }
    }
    const int32_t target = newest < 0 ? 0 : (newest + 1) % s_CopyCount;
    generation++;

    String bytes;
    bytes.reserve(s_HeaderSize + InContents.size());
    bytes.append(s_Magic, sizeof(s_Magic));
    Put<uint64_t>(bytes, generation);
    Put<uint64_t>(bytes, InContents.size());
    Put<uint64_t>(bytes, Checksum(generation, InContents.data(), InContents.size()));
    bytes += InContents;

    if (!FileIO::WriteFileAtomically(GetCopyPath(target), bytes.data(), bytes.size())) {
        AE_ERROR("RedundantFile: writing {0} failed", GetCopyPath(target));
        return false;
    }
    return true;
}

bool RedundantFile::Read(String& OutContents, const Validator& InAccept) const {
    Copy copies[s_CopyCount];
    for (int32_t i = 0; i < s_CopyCount; i++) {
        copies[i] = ReadCopy(GetCopyPath(i));
        if (!copies[i].Intact && FileIO::FileExists(GetCopyPath(i))) {
            AE_WARN("RedundantFile: {0} is damaged", GetCopyPath(i));
        }
    }
    const int32_t first = copies[1].Intact && (!copies[0].Intact || copies[1].Generation > copies[0].Generation) ? 1 : 0;
    for (const int32_t i : { first, 1 - first }) {
        if (!copies[i].Intact) {
            continue;
        }
        if (!InAccept || InAccept(copies[i].Contents)) {
            OutContents = copies[i].Contents;
            return true;
        }
        AE_WARN("RedundantFile: {0} was rejected", GetCopyPath(i));
    }
    return false;
}

bool RedundantFile::Exists() const {
    for (int32_t i = 0; i < s_CopyCount; i++) {
        if (ReadCopy(GetCopyPath(i)).Intact) {
            return true;
        }
    }
    return false;
}
