#pragma once
#include "Object/Object.h"
#include "Common/Types.h"
#include "EditorPlayFromHereHook.gen.h"

class GameInstance;
class World;

/** An entry of the editor's "Play From Here" menu. Subclass it in a project module that imports Editor and is
 *  IsNonPackageOnly, and override the stages of the Play In Editor startup to hook into, e.g. to spawn the
 *  player at InPosition in OnPreBeginPlay. The hook lives until play in editor stops. */
class EditorPlayFromHereHook : public Object {
public:
    ARTIFACT_CLASS();

    virtual String GetDisplayName() const { return GetClass().GetDisplayName(); }

    /** The GameInstance has no World yet. */
    virtual void OnGameInstanceCreated(GameInstance& InGame, const Vec3& InPosition) { (void)InGame; (void)InPosition; }
    /** The World and its subsystems exist, the scene is not loaded yet. */
    virtual void OnWorldCreated(World& InWorld, const Vec3& InPosition) { (void)InWorld; (void)InPosition; }
    /** The scene is loaded, no Node had its BeginPlay yet. */
    virtual void OnPreBeginPlay(World& InWorld, const Vec3& InPosition) { (void)InWorld; (void)InPosition; }
    /** Every Node had its BeginPlay, the first update is still to come. */
    virtual void OnPostBeginPlay(World& InWorld, const Vec3& InPosition) { (void)InWorld; (void)InPosition; }

protected:
    EditorPlayFromHereHook() = default;
};
