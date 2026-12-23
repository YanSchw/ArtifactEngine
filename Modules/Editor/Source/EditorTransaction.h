#pragma once
#include "Object/Object.h"
#include "Object/Pointer.h"
#include "Common/Array.h"
#include "Common/String.h"
#include <functional>
#include <memory>
#include "EditorTransaction.gen.h"

class MajorTab;
class Node;
class NodeRecord;

/** One recorded object: its property values and the sub-objects it owns. */
class ObjectSnapshot {
public:
    explicit ObjectSnapshot(Object* InObject) : m_Target(InObject) {}
    virtual ~ObjectSnapshot() = default;

    virtual std::shared_ptr<ObjectSnapshot> Clone() const { return std::make_shared<ObjectSnapshot>(*this); }
    virtual Object* Resolve() const { return m_Target.Get(); }
    virtual void Locate(Object& InObject) { m_Target = &InObject; }
    virtual void Capture(Object& InObject);
    virtual void Apply(Object& InObject) const;
    virtual bool IsUnchanged(Object& InObject) const;

private:
    WeakObjectPtr<Object> m_Target;
    String m_Values;
    Array<SharedObjectPtr<Object>> m_Owned;
};

class LocatedSnapshot : public ObjectSnapshot {
public:
    LocatedSnapshot(Object* InObject, std::function<Object*()> InLocator) : ObjectSnapshot(InObject), m_Locator(std::move(InLocator)) {}

    virtual std::shared_ptr<ObjectSnapshot> Clone() const override { return std::make_shared<LocatedSnapshot>(*this); }
    virtual Object* Resolve() const override;

protected:
    std::function<Object*()> m_Locator;
};

class SceneNodeSnapshot : public LocatedSnapshot {
public:
    explicit SceneNodeSnapshot(Node* InNode);

    virtual std::shared_ptr<ObjectSnapshot> Clone() const override { return std::make_shared<SceneNodeSnapshot>(*this); }
    virtual void Locate(Object& InObject) override;
    virtual void Capture(Object& InObject) override;
    virtual void Apply(Object& InObject) const override;
    virtual bool IsUnchanged(Object& InObject) const override;

private:
    SharedObjectPtr<NodeRecord> m_Children;
};

/** One undo step of a MajorTab; never built directly use MajorTab::BeginTransaction instead */
class EditorTransaction : public Object {
public:
    ARTIFACT_CLASS();

    explicit EditorTransaction(const String& InTitle) : Title(InTitle) {}

    String Title;
    bool RecordedInPreview = false;

    void Record(Object* InObject, std::function<Object*()> InLocator = nullptr);
    void Relocate();
    bool IsUnchanged() const;
    bool Restore(MajorTab& InTab);

private:
    Array<std::shared_ptr<ObjectSnapshot>> m_Snapshots;
};
