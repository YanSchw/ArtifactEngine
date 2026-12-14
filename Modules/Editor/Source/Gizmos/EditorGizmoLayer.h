#pragma once
#include "Object/Object.h"
#include "Object/Pointer.h"
#include "GizmoLayer.h"
#include "EditorGizmoLayer.gen.h"

class World;
class Mesh;
class CameraNode;
class DirectionalLightNode;
class PointLightNode;
class SpotLightNode;
class DecalNode;
class AudioSourceNode;
class AudioListenerNode;
class Node3D;
class SkeletonNode;
struct EditorGizmoSettings;

/** Decides what the editor overlays on a viewport. */
class EditorGizmoLayer : public GizmoLayer {
public:
    ARTIFACT_CLASS();

    EditorGizmoLayer();

    virtual void Collect(const GizmoContext& InContext, Array<GizmoDraw>& OutGizmos) override;

private:
    /** Gizmos hold a constant on-screen size, so they stay usable at any distance. */
    float ScaleForDistance(const Vec3& InGizmoPos, CameraNode* InViewCamera) const;

    void DrawShapeOutline(World* InWorld, Node3D* InNode) const;
    void DrawCharacterOutline(World* InWorld, Node3D* InNode) const;
    void DrawCameraFrustum(World* InWorld, CameraNode* InCamera, const Vec4& InColor) const;
    void DrawSunDirection(World* InWorld, DirectionalLightNode* InLight) const;
    void AddLightMesh(Mesh* InMesh, Node3D* InLight, const Quat& InRotation, float InMarkerScale, const Vec4& InColor, Array<GizmoDraw>& OutGizmos) const;
    void DrawPointLight(World* InWorld, PointLightNode* InLight, float InMarkerScale, bool InSelected, Array<GizmoDraw>& OutGizmos) const;
    void DrawSpotLight(World* InWorld, SpotLightNode* InLight, float InMarkerScale, bool InSelected, Array<GizmoDraw>& OutGizmos) const;
    void DrawSpotCone(World* InWorld, SpotLightNode* InLight, float InAngle, const Vec4& InColor, bool InWithEdges) const;
    void DrawDecal(World* InWorld, DecalNode* InDecal, float InMarkerScale, bool InSelected, Array<GizmoDraw>& OutGizmos) const;
    void DrawAudioSource(World* InWorld, AudioSourceNode* InSource, float InMarkerScale, bool InSelected) const;
    void DrawAudioListener(World* InWorld, AudioListenerNode* InListener, float InMarkerScale) const;
    void DrawMarker(World* InWorld, const Vec3& InCenter, float InSize, const Vec4& InColor, bool InInFront = false) const;
    void DrawSkeleton(World* InWorld, SkeletonNode* InSkeleton, const GizmoContext& InContext) const;
    void CollectNode(World* InWorld, Node3D* InNode, CameraNode* InViewCamera, bool InSelected,
                     const EditorGizmoSettings& InSettings, Array<GizmoDraw>& OutGizmos) const;

    WeakObjectPtr<Mesh> m_CameraMesh;
    WeakObjectPtr<Mesh> m_PointLightMesh;
    WeakObjectPtr<Mesh> m_SpotLightMesh;
    WeakObjectPtr<Mesh> m_DecalMesh;
};
