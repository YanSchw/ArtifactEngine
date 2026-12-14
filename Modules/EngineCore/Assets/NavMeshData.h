#pragma once
#include "Asset.h"
#include "Navigation/NavMesh.h"
#include <memory>
#include "NavMeshData.gen.h"

/** A baked NavMesh. */
class NavMeshData : public Asset {
public:
    ARTIFACT_CLASS();

    static String GetObjPath(const String& InAssetPath);

    const NavMesh* GetNavMesh() const { return m_NavMesh.get(); }
    void SetNavMesh(std::shared_ptr<const NavMesh> InNavMesh) { m_NavMesh = std::move(InNavMesh); }

    virtual bool IsLoaded() const override;
    virtual bool SaveExternalFiles(const String& InAssetPath) const override;
    virtual bool MoveExternalFiles(const String& InOldPath, const String& InNewPath) override;

protected:
    virtual void Load() override;
    virtual void Unload() override;
    virtual void Cook(class ChunkedBinary& OutChunkedBinary) override;

private:
    std::shared_ptr<const NavMesh> m_NavMesh;
};
