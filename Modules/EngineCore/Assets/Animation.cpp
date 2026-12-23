#include "Animation.h"
#include "AssetManager.h"
#include "CollectionAsset.h"
#include "Skeleton.h"
#include "Animation/AnimationPose.h"
#include "NodeRecord.h"
#include "GameFramework/Node.h"
#include "Object/Property.h"
#include "Serialization/ChunkedBinary.h"
#include "Serialization/Json.h"
#include "Serialization/ThirdParty/nlohmann/json.hpp"
#include "Core/EngineConfig.h"
#include "Core/Log.h"
#include <algorithm>
#include <cmath>
#include <limits>
#include <unordered_map>

using json = nlohmann::json;

struct AnimationKeyCache {
    std::vector<json> Values;
};

static String TrackKey(const Array<int32_t>& InPath, const String& InPropertyName) {
    String key = InPropertyName + "@";
    for (int32_t index : InPath) {
        key += std::to_string(index) + "/";
    }
    return key;
}

static Vec3 ToVec3(const json& InValue) {
    return Vec3(InValue.value("X", 0.0f), InValue.value("Y", 0.0f), InValue.value("Z", 0.0f));
}

static String PathToString(const Array<int32_t>& InPath) {
    if (InPath.IsEmpty()) {
        return "root";
    }
    String text;
    for (int32_t index : InPath) {
        text += (text.empty() ? "" : "/") + std::to_string(index);
    }
    return text;
}

static float Ease(AnimationInterpolation InInterpolation, float InAlpha) {
    switch (InInterpolation) {
        case AnimationInterpolation::EaseIn:    return InAlpha * InAlpha;
        case AnimationInterpolation::EaseOut:   return 1.0f - (1.0f - InAlpha) * (1.0f - InAlpha);
        case AnimationInterpolation::EaseInOut: return InAlpha * InAlpha * (3.0f - 2.0f * InAlpha);
        default:                                return InAlpha;
    }
}

Animation* Animation::CreateEmpty(const String& InDirectory, const String& InName, const Class& InPlaceholderRoot) {
    Animation* animation = Cast<Animation>(AssetManager::Get().CreateAsset(StaticClass(), InDirectory, InName));
    if (!animation) {
        return nullptr;
    }

    NodeRecord* record = new NodeRecord();
    record->ClassName = InPlaceholderRoot.Name;
    animation->SetRoot(SharedObjectPtr<NodeRecord>(record));
    AssetManager::Get().SaveAsset(animation);
    return animation;
}

Node* Animation::ResolvePath(Node& InRoot, const Array<int32_t>& InPath) {
    Node* node = &InRoot;
    for (int32_t index : InPath) {
        if (index < 0 || index >= (int32_t)node->GetChildCount()) {
            return nullptr;
        }
        node = node->GetChild(index);
    }
    return node;
}

bool Animation::MakePath(Node& InRoot, Node& InTarget, Array<int32_t>& OutPath) {
    OutPath.Clear();
    for (Node* node = &InTarget; node != &InRoot; node = node->GetParent()) {
        if (!node->GetParent()) {
            OutPath.Clear();
            return false;
        }
        OutPath.Insert(0, node->GetSiblingIndex());
    }
    return true;
}

bool Animation::IsAnimatable(Property* InProperty) {
    return InProperty && !Cast<SharedObjectPtrProperty>(InProperty) && !InProperty->IsTransient();
}

float Animation::GetDuration() const {
    return m_FrameRate > 0.0f ? (float)m_FrameCount / m_FrameRate : 0.0f;
}

void Animation::SetFrameRate(float InFrameRate) {
    m_FrameRate = InFrameRate > 1.0f ? InFrameRate : 1.0f;
}

void Animation::SetFrameCount(int32_t InFrameCount) {
    m_FrameCount = InFrameCount > 1 ? InFrameCount : 1;
}

float Animation::FrameAtTime(float InTime) const {
    const float last = (float)m_FrameCount;
    const float frame = InTime * m_FrameRate;
    if (!m_Loop) {
        return frame < 0.0f ? 0.0f : (frame > last ? last : frame);
    }
    return frame - std::floor(frame / last) * last;
}

int32_t Animation::FindKey(const Array<int32_t>& InPath, const String& InPropertyName, int32_t InFrame) const {
    int32_t found = -1;
    for (int32_t i = 0; i < m_Keys.Size(); i++) {
        const AnimationKey& key = m_Keys[i];
        if (key.Frame == InFrame && key.PropertyName == InPropertyName && key.Path == InPath) {
            if (!key.Inherited) {
                return i;
            }
            found = i;
        }
    }
    return found;
}

bool Animation::IsKeyInherited(int32_t InKey) const {
    return InKey >= 0 && InKey < m_Keys.Size() && m_Keys[InKey].Inherited;
}

bool Animation::HasInheritedKeys() const {
    for (const AnimationKey& key : m_Keys) {
        if (key.Inherited) {
            return true;
        }
    }
    return false;
}

void Animation::SetInheritedKeys(const Array<AnimationKey>& InKeys) {
    Array<AnimationKey> keys;
    for (const AnimationKey& key : InKeys) {
        keys.Add(key);
        keys.LastItem().Inherited = true;
    }
    for (const AnimationKey& key : m_Keys) {
        if (!key.Inherited) {
            keys.Add(key);
        }
    }
    m_Keys = keys;
    RebuildTracks();
}

Skeleton* Animation::GetSkeleton() const {
    return m_Skeleton.Get();
}

void Animation::SetSkeleton(Skeleton* InSkeleton) {
    m_Skeleton = InSkeleton;
}

int32_t Animation::FindTrack(const Array<int32_t>& InPath, const String& InPropertyName) const {
    for (int32_t i = 0; i < m_Tracks.Size(); i++) {
        if (m_Tracks[i].PropertyName == InPropertyName && m_Tracks[i].Path == InPath) {
            return i;
        }
    }
    return -1;
}

void Animation::SetKey(const Array<int32_t>& InPath, const String& InPropertyName, int32_t InFrame, const String& InValue) {
    const int32_t existing = FindKey(InPath, InPropertyName, InFrame);
    if (existing >= 0 && !m_Keys[existing].Inherited) {
        m_Keys[existing].Value = InValue;
        if (m_KeyCache && existing < (int32_t)m_KeyCache->Values.size()) {
            m_KeyCache->Values[existing] = json::parse(InValue, nullptr, false);
        }
        return;
    }

    AnimationKey key;
    key.Path = InPath;
    key.PropertyName = InPropertyName;
    key.Frame = InFrame;
    key.Value = InValue;
    m_Keys.Add(key);
    RebuildTracks();
}

void Animation::MoveKeys(const Array<int32_t>& InKeys, int32_t InFrame) {
    for (int32_t key : InKeys) {
        if (key >= 0 && key < m_Keys.Size() && !m_Keys[key].Inherited) {
            m_Keys[key].Frame = std::clamp(InFrame, 0, m_FrameCount);
        }
    }
    RebuildTracks();
}

Array<int32_t> Animation::MergeKeys(const Array<int32_t>& InKeys) {
    const auto covered = [this, &InKeys](const AnimationKey& InKey) {
        for (int32_t winner : InKeys) {
            if (winner >= m_Keys.Size()) {
                continue;
            }
            const AnimationKey& other = m_Keys[winner];
            if (other.Frame == InKey.Frame && other.PropertyName == InKey.PropertyName && other.Path == InKey.Path) {
                return true;
            }
        }
        return false;
    };

    Array<int32_t> remapped;
    for (int32_t i = 0; i < InKeys.Size(); i++) {
        remapped.Add(-1);
    }
    Array<AnimationKey> kept;
    for (int32_t i = 0; i < m_Keys.Size(); i++) {
        const int32_t moved = InKeys.IndexOf(i);
        if (moved < 0 && !m_Keys[i].Inherited && covered(m_Keys[i])) {
            continue;
        }
        if (moved >= 0) {
            remapped[moved] = kept.Size();
        }
        kept.Add(m_Keys[i]);
    }
    m_Keys = kept;
    RebuildTracks();
    return remapped;
}

void Animation::SetKeyInterpolation(int32_t InKey, AnimationInterpolation InInterpolation) {
    if (InKey >= 0 && InKey < m_Keys.Size() && !m_Keys[InKey].Inherited) {
        m_Keys[InKey].Interpolation = InInterpolation;
    }
}

void Animation::RemoveKey(int32_t InKey) {
    if (InKey >= 0 && InKey < m_Keys.Size() && !m_Keys[InKey].Inherited) {
        m_Keys.RemoveAt(InKey);
        RebuildTracks();
    }
}

void Animation::RemoveTrack(const Array<int32_t>& InPath, const String& InPropertyName) {
    for (int32_t i = m_Keys.Size() - 1; i >= 0; i--) {
        if (!m_Keys[i].Inherited && m_Keys[i].PropertyName == InPropertyName && m_Keys[i].Path == InPath) {
            m_Keys.RemoveAt(i);
        }
    }
    RebuildTracks();
}

bool Animation::KeyProperty(Node& InRoot, Node& InNode, const String& InPropertyName, int32_t InFrame) {
    Array<int32_t> path;
    if (!MakePath(InRoot, InNode, path)) {
        AE_WARN("'{0}' is not below the animated root; no key was recorded", InNode.GetName());
        return false;
    }

    Property* property = Property::FindTypeProperty(InNode.GetClass(), InPropertyName);
    if (!IsAnimatable(property)) {
        AE_WARN("'{0}' of '{1}' cannot be animated", InPropertyName, InNode.GetClass().Name);
        return false;
    }

    SetKey(path, InPropertyName, InFrame,
           JsonSerializer::SerializeProperty(property, property->GetValuePtr(&InNode)).dump());
    return true;
}

void Animation::RebuildTracks() {
    if (!m_KeyCache) {
        m_KeyCache = std::make_shared<AnimationKeyCache>();
    }
    m_KeyCache->Values.clear();
    m_KeyCache->Values.reserve(m_Keys.Size());

    m_Tracks.Clear();
    std::unordered_map<String, int32_t> trackIndices;
    for (int32_t i = 0; i < m_Keys.Size(); i++) {
        const AnimationKey& key = m_Keys[i];
        m_KeyCache->Values.push_back(json::parse(key.Value, nullptr, false));

        const auto [found, added] = trackIndices.try_emplace(TrackKey(key.Path, key.PropertyName), m_Tracks.Size());
        if (added) {
            AnimationTrack track;
            track.Path = key.Path;
            track.PropertyName = key.PropertyName;
            m_Tracks.Add(track);
        }
        m_Tracks[found->second].Keys.Add(i);
    }

    for (AnimationTrack& track : m_Tracks) {
        track.Keys.Sort([this](const int32_t& InA, const int32_t& InB) {
            const AnimationKey& a = m_Keys[InA];
            const AnimationKey& b = m_Keys[InB];
            return a.Frame != b.Frame ? a.Frame < b.Frame : (!a.Inherited && b.Inherited);
        });
        for (int32_t i = track.Keys.Size() - 1; i > 0; i--) {
            if (m_Keys[track.Keys[i]].Frame == m_Keys[track.Keys[i - 1]].Frame) {
                track.Keys.RemoveAt(i);
            }
        }
    }
    m_RootMotionRevision = 0;
}

void Animation::ApplyTo(Node* InRootNode, float InTime) {
    ApplyAtFrame(InRootNode, FrameAtTime(InTime));
}

void Animation::ApplyAtFrame(Node* InRootNode, float InFrame) {
    if (!InRootNode) {
        return;
    }
    AnimationPose pose;
    Sample(*InRootNode, InFrame, pose);
    pose.Apply();
}

void Animation::Sample(Node& InRootNode, float InFrame, AnimationPose& OutPose) {
    const float frame = std::clamp(InFrame, 0.0f, (float)m_FrameCount);
    const int32_t rootMotion = m_ConsumeRootMotion ? ResolveRootMotion().Track : -1;
    for (int32_t i = 0; i < m_Tracks.Size(); i++) {
        SampleTrack(m_Tracks[i], InRootNode, frame, i == rootMotion, OutPose);
    }
}

void Animation::SampleTrack(AnimationTrack& OutTrack, Node& InRoot, float InFrame, bool InIsRootMotion, AnimationPose& OutPose) {
    // A hierarchy that no longer matches is reported once, not once per frame.
    const auto warn = [this, &OutTrack](const String& InReason) {
        if (!OutTrack.Warned) {
            OutTrack.Warned = true;
            AE_WARN("Animation '{0}': {1} ({2} -> {3})", GetDisplayName(), InReason,
                    PathToString(OutTrack.Path), OutTrack.PropertyName);
        }
    };

    if (OutTrack.Keys.IsEmpty()) {
        return;
    }

    Node* node = ResolvePath(InRoot, OutTrack.Path);
    if (!node) {
        warn("no node at this path");
        return;
    }

    Property* property = Property::FindTypeProperty(node->GetClass(), OutTrack.PropertyName);
    if (!property) {
        warn("'" + node->GetClass().Name + "' has no such property");
        return;
    }

    json value;
    if (!SampleTrackValue(OutTrack, *property, InFrame, value)) {
        warn("the stored value is not valid JSON");
        return;
    }

    if (InIsRootMotion && value.is_object()) {
        json origin;
        if (SampleTrackValue(OutTrack, *property, 0.0f, origin) && origin.is_object()) {
            Vec3 moved = m_RootMotion.ToSkeleton * (ToVec3(value) - ToVec3(origin));
            moved.y = 0.0f;
            const Vec3 kept = ToVec3(value) - m_RootMotion.FromSkeleton * moved;
            value["X"] = kept.x;
            value["Y"] = kept.y;
            value["Z"] = kept.z;
        }
    }
    OutPose.Set(*node, *property, std::move(value));
}

bool Animation::SampleTrackValue(const AnimationTrack& InTrack, Property& InProperty, float InFrame, json& OutValue) const {
    if (InTrack.Keys.IsEmpty() || !m_KeyCache || m_KeyCache->Values.size() != (size_t)m_Keys.Size()) {
        return false;
    }

    const std::vector<int32_t>& keys = InTrack.Keys.GetData();
    const auto after = std::upper_bound(keys.begin(), keys.end(), InFrame,
        [this](float InValue, int32_t InKey) { return InValue < (float)m_Keys[InKey].Frame; });
    const int32_t next = after == keys.end() ? -1 : *after;
    const int32_t previous = after == keys.begin() ? -1 : *(after - 1);

    if (previous < 0) {
        OutValue = m_KeyCache->Values[next];
    } else if (next < 0 || m_Keys[previous].Interpolation == AnimationInterpolation::None) {
        OutValue = m_KeyCache->Values[previous];
    } else {
        const AnimationKey& from = m_Keys[previous];
        const AnimationKey& to = m_Keys[next];
        const float span = (float)(to.Frame - from.Frame);
        const float alpha = Ease(from.Interpolation, span > 0.0f ? (InFrame - (float)from.Frame) / span : 1.0f);
        OutValue = AnimationPose::Blend(InProperty, m_KeyCache->Values[previous], m_KeyCache->Values[next], alpha);
    }
    return !OutValue.is_discarded();
}

bool Animation::IsPositionAnimated(const AnimationTrack& InTrack) const {
    if (InTrack.Keys.IsEmpty() || !m_KeyCache || m_KeyCache->Values.size() != (size_t)m_Keys.Size()) {
        return false;
    }
    const Vec3 first = ToVec3(m_KeyCache->Values[InTrack.Keys[0]]);
    for (int32_t key : InTrack.Keys) {
        if (glm::any(glm::greaterThan(glm::abs(ToVec3(m_KeyCache->Values[key]) - first), Vec3(1e-5f)))) {
            return true;
        }
    }
    return false;
}

const AnimationRootMotion& Animation::ResolveRootMotion() {
    Skeleton* skeleton = m_Skeleton.Get();
    const uint32_t revision = skeleton ? skeleton->GetRevision() + 1 : 0;
    if (revision != 0 && revision == m_RootMotionRevision) {
        return m_RootMotion;
    }
    m_RootMotion = AnimationRootMotion();
    m_RootMotionRevision = revision;
    if (!skeleton) {
        return m_RootMotion;
    }

    const Array<SkeletonBone>& bones = skeleton->GetBones();
    Array<int32_t> depths;
    Array<Mat4> toSkeleton;
    int32_t bestDepth = std::numeric_limits<int32_t>::max();
    for (int32_t i = 0; i < bones.Size(); i++) {
        const SkeletonBone& bone = bones[i];
        const Mat4 parent = bone.Parent >= 0 ? toSkeleton[bone.Parent] : Mat4(1.0f);
        const int32_t depth = bone.Parent >= 0 ? depths[bone.Parent] + 1 : 0;
        depths.Add(depth);
        toSkeleton.Add(parent * glm::translate(Mat4(1.0f), bone.Position) * glm::mat4_cast(bone.Rotation) * glm::scale(Mat4(1.0f), bone.Scale));
        if (depth >= bestDepth) {
            continue;
        }
        const int32_t track = FindTrack(skeleton->GetBonePath(i), "m_LocalPosition");
        if (track >= 0 && IsPositionAnimated(m_Tracks[track])) {
            bestDepth = depth;
            m_RootMotion.Track = track;
            m_RootMotion.ToSkeleton = Mat3(parent);
            m_RootMotion.FromSkeleton = glm::inverse(m_RootMotion.ToSkeleton);
        }
    }
    return m_RootMotion;
}

Vec3 Animation::SampleRootMotion(float InFrame) {
    const AnimationRootMotion& rootMotion = ResolveRootMotion();
    Property* position = Property::FindTypeProperty(Class("Node3D"), "m_LocalPosition");
    json origin;
    json current;
    if (rootMotion.Track < 0 || !position || !SampleTrackValue(m_Tracks[rootMotion.Track], *position, 0.0f, origin)
        || !SampleTrackValue(m_Tracks[rootMotion.Track], *position, InFrame, current) || !origin.is_object() || !current.is_object()) {
        return Vec3(0.0f);
    }
    const Vec3 moved = rootMotion.ToSkeleton * (ToVec3(current) - ToVec3(origin));
    return Vec3(moved.x, 0.0f, moved.z);
}

int32_t Animation::FindEvent(int32_t InFrame) const {
    for (int32_t i = 0; i < m_Events.Size(); i++) {
        if (m_Events[i].Frame == InFrame) {
            return i;
        }
    }
    return -1;
}

int32_t Animation::AddEvent(int32_t InFrame, const String& InName) {
    const int32_t existing = FindEvent(InFrame);
    if (existing >= 0) {
        return existing;
    }
    AnimationEvent event;
    event.Frame = InFrame;
    event.Name = InName;
    m_Events.Add(event);
    return m_Events.Last();
}

void Animation::SetEventFrame(int32_t InEvent, int32_t InFrame) {
    const int32_t frame = std::clamp(InFrame, 0, m_FrameCount);
    if (InEvent >= 0 && InEvent < m_Events.Size() && FindEvent(frame) < 0) {
        m_Events[InEvent].Frame = frame;
    }
}

void Animation::SetEventName(int32_t InEvent, const String& InName) {
    if (InEvent >= 0 && InEvent < m_Events.Size()) {
        m_Events[InEvent].Name = InName;
    }
}

void Animation::RemoveEvent(int32_t InEvent) {
    if (InEvent >= 0 && InEvent < m_Events.Size()) {
        m_Events.RemoveAt(InEvent);
    }
}

void Animation::CollectEventsBetween(float InFromFrame, float InToFrame, Array<String>& OutNames) const {
    if (InToFrame <= InFromFrame) {
        return;
    }
    const float length = (float)m_FrameCount;
    const float from = m_Loop ? std::max(InFromFrame, InToFrame - length) : InFromFrame;
    const int64_t firstCycle = m_Loop ? std::max<int64_t>(0, (int64_t)std::floor(from / length)) : 0;
    const int64_t lastCycle = m_Loop ? (int64_t)std::floor(InToFrame / length) : 0;

    Array<std::pair<float, String>> passed;
    for (int64_t cycle = firstCycle; cycle <= lastCycle; cycle++) {
        for (const AnimationEvent& event : m_Events) {
            const float position = (float)cycle * length + (float)event.Frame;
            if (position > from && position <= InToFrame) {
                passed.Add({ position, event.Name });
            }
        }
    }
    passed.Sort([](const auto& InA, const auto& InB) { return InA.first < InB.first; });
    for (const auto& [position, name] : passed) {
        OutNames.Add(name);
    }
}

String Animation::SerializeToJson() const {
    json asset = json::parse(Super::SerializeToJson());
    asset["RootPath"] = m_RootPath.GetData();
    if (asset.contains("m_Keys") && asset["m_Keys"].is_array()) {
        json keys = json::array();
        for (const json& key : asset["m_Keys"]) {
            if (!key.value("Inherited", false)) {
                keys.push_back(key);
            }
        }
        asset["m_Keys"] = keys;
    }
    return asset.dump(4);
}

void Animation::DeserializeFromJson(const String& InJson) {
    Super::DeserializeFromJson(InJson);

    m_RootPath.Clear();
    const json asset = json::parse(InJson, nullptr, false);
    if (!asset.is_discarded() && asset.contains("RootPath") && asset["RootPath"].is_array()) {
        for (const json& index : asset["RootPath"]) {
            m_RootPath.Add(index.get<int32_t>());
        }
    }
}

void Animation::ReimportInheritedKeys() {
    CollectionAsset* collection = Cast<CollectionAsset>(GetOwner());
    Skeleton* skeleton = m_Skeleton.Get();
    if (!collection || m_SourceAnimation.empty()) {
        return;
    }
    if (!skeleton) {
        AE_WARN("Animation '{0}' has no skeleton to import '{1}' onto", GetDisplayName(), m_SourceAnimation);
        return;
    }
    Array<AnimationKey> keys;
    if (!collection->ImportAnimationKeys(m_SourceAnimation, *skeleton, m_FrameRate, keys)) {
        AE_WARN("'{0}' has no animation '{1}'", collection->GetSourcePath(), m_SourceAnimation);
        return;
    }
    SetInheritedKeys(keys);
}

void Animation::Load() {
    if (!EngineConfig::IsPackagedBuild()) {
        ReimportInheritedKeys();
    }
    Super::Load();
    RebuildTracks();
}

void Animation::Cook(ChunkedBinary& OutChunkedBinary) {
    ReimportInheritedKeys();
    // Deliberately not NodeAsset::Cook: the placeholder hierarchy never ships.
    Asset::Cook(OutChunkedBinary);
}
