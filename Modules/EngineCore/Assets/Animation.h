#pragma once
#include "NodeAsset.h"
#include "Common/Array.h"
#include "Common/Types.h"
#include "Serialization/ThirdParty/nlohmann/json_fwd.hpp"
#include <memory>
#include "Animation.gen.h"

class Node;
class AnimationPose;
class Skeleton;
struct AnimationKeyCache;
struct Property;

ARTIFACT_ENUM();
enum class AnimationInterpolation : uint8_t {
    None = 0,
    Linear,
    EaseIn,
    EaseOut,
    EaseInOut
};

/** One property edit at one frame. */
struct AnimationKey {
    ARTIFACT_STRUCT();

    PROPERTY()
    Array<int32_t> Path;

    PROPERTY()
    String PropertyName;

    PROPERTY()
    int32_t Frame = 0;

    PROPERTY()
    AnimationInterpolation Interpolation = AnimationInterpolation::Linear;

    PROPERTY()
    String Value;

    PROPERTY()
    bool Inherited = false;
};

struct AnimationEvent {
    ARTIFACT_STRUCT();

    PROPERTY()
    int32_t Frame = 0;

    PROPERTY()
    String Name;
};

/** Every key of one property in frame order. */
struct AnimationTrack {
    Array<int32_t> Path;
    String PropertyName;
    Array<int32_t> Keys;
    bool Warned = false;
};

struct AnimationRootMotion {
    int32_t Track = -1;
    Mat3 ToSkeleton = Mat3(1.0f);
    Mat3 FromSkeleton = Mat3(1.0f);
};

/** A list of keyframes over a node hierarchy. */
class Animation : public NodeAsset {
public:
    ARTIFACT_CLASS();

    static Animation* CreateEmpty(const String& InDirectory, const String& InName, const Class& InPlaceholderRoot);

    void ApplyTo(Node* InRootNode, float InTime);
    void ApplyAtFrame(Node* InRootNode, float InFrame);
    void Sample(Node& InRootNode, float InFrame, AnimationPose& OutPose);
    float FrameAtTime(float InTime) const;

    FUNCTION(Pure)
    float GetFrameRate() const { return m_FrameRate; }
    void SetFrameRate(float InFrameRate);
    FUNCTION(Pure)
    int32_t GetFrameCount() const { return m_FrameCount; }
    void SetFrameCount(int32_t InFrameCount);
    FUNCTION(Pure)
    float GetDuration() const;

    FUNCTION(Pure)
    bool IsLooping() const { return m_Loop; }
    FUNCTION()
    void SetLooping(bool InLooping) { m_Loop = InLooping; }

    const Array<AnimationEvent>& GetEvents() const { return m_Events; }
    int32_t FindEvent(int32_t InFrame) const;
    int32_t AddEvent(int32_t InFrame, const String& InName);
    void SetEventFrame(int32_t InEvent, int32_t InFrame);
    void SetEventName(int32_t InEvent, const String& InName);
    void RemoveEvent(int32_t InEvent);
    void CollectEventsBetween(float InFromFrame, float InToFrame, Array<String>& OutNames) const;

    const Array<AnimationKey>& GetKeys() const { return m_Keys; }
    const Array<AnimationTrack>& GetTracks() const { return m_Tracks; }

    int32_t FindKey(const Array<int32_t>& InPath, const String& InPropertyName, int32_t InFrame) const;
    bool IsKeyInherited(int32_t InKey) const;
    bool HasInheritedKeys() const;
    void SetInheritedKeys(const Array<AnimationKey>& InKeys);
    int32_t FindTrack(const Array<int32_t>& InPath, const String& InPropertyName) const;
    void SetKey(const Array<int32_t>& InPath, const String& InPropertyName, int32_t InFrame, const String& InValue);
    /** Keys may share a frame with others of their track until MergeKeys settles the move. */
    void MoveKeys(const Array<int32_t>& InKeys, int32_t InFrame);
    /** InKeys win over every other key of their track on the same frame; returns their new indices. */
    Array<int32_t> MergeKeys(const Array<int32_t>& InKeys);
    void SetKeyInterpolation(int32_t InKey, AnimationInterpolation InInterpolation);
    void RemoveKey(int32_t InKey);
    void RemoveTrack(const Array<int32_t>& InPath, const String& InPropertyName);

    /** Captures what InNode currently holds in InPropertyName as a key at InFrame. */
    bool KeyProperty(Node& InRoot, Node& InNode, const String& InPropertyName, int32_t InFrame);

    static Node* ResolvePath(Node& InRoot, const Array<int32_t>& InPath);
    static bool MakePath(Node& InRoot, Node& InTarget, Array<int32_t>& OutPath);
    static bool IsAnimatable(Property* InProperty);

    const Array<int32_t>& GetRootPath() const { return m_RootPath; }
    void SetRootPath(const Array<int32_t>& InPath) { m_RootPath = InPath; }

    FUNCTION(Pure)
    Skeleton* GetSkeleton() const;
    void SetSkeleton(Skeleton* InSkeleton);
    void SetSourceAnimation(const String& InName) { m_SourceAnimation = InName; }
    void ReimportInheritedKeys();

    FUNCTION(Pure)
    bool ConsumesRootMotion() const { return m_ConsumeRootMotion; }
    void SetConsumeRootMotion(bool InConsume) { m_ConsumeRootMotion = InConsume; }
    Vec3 SampleRootMotion(float InFrame);

    virtual String SerializeToJson() const override;
    virtual void DeserializeFromJson(const String& InJson) override;

protected:
    virtual void Load() override;
    virtual void Cook(class ChunkedBinary& OutChunkedBinary) override;

    PROPERTY(Range = (1, 240))
    float m_FrameRate = 30.0f;

    PROPERTY(Range = (1, 100000))
    int32_t m_FrameCount = 60;

    PROPERTY()
    bool m_Loop = false;

    PROPERTY(OnChanged = RebuildTracks)
    Array<AnimationKey> m_Keys;

    PROPERTY()
    Array<AnimationEvent> m_Events;

    PROPERTY()
    WeakObjectPtr<Skeleton> m_Skeleton;

    PROPERTY()
    bool m_ConsumeRootMotion = false;

    PROPERTY()
    String m_SourceAnimation;

private:
    void RebuildTracks();
    void SampleTrack(AnimationTrack& OutTrack, Node& InRoot, float InFrame, bool InIsRootMotion, AnimationPose& OutPose);
    bool SampleTrackValue(const AnimationTrack& InTrack, Property& InProperty, float InFrame, nlohmann::json& OutValue) const;
    const AnimationRootMotion& ResolveRootMotion();
    bool IsPositionAnimated(const AnimationTrack& InTrack) const;

    Array<AnimationTrack> m_Tracks;
    AnimationRootMotion m_RootMotion;
    uint32_t m_RootMotionRevision = 0;
    Array<int32_t> m_RootPath;
    std::shared_ptr<AnimationKeyCache> m_KeyCache;
};
