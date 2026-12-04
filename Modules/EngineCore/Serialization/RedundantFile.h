#pragma once
#include "Common/Types.h"
#include <functional>

/** Two checksummed copies take turns. */
class RedundantFile {
public:
    using Validator = std::function<bool(const String&)>;

    explicit RedundantFile(const String& InBasePath);

    bool Write(const String& InContents) const;
    bool Read(String& OutContents, const Validator& InAccept = {}) const;
    bool Exists() const;

private:
    struct Copy {
        bool Intact = false;
        uint64_t Generation = 0;
        String Contents;
    };

    String GetCopyPath(int32_t InIndex) const;
    Copy ReadCopy(const String& InPath) const;

    String m_BasePath;
};
