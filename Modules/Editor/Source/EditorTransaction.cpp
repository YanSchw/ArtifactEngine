#include "EditorTransaction.h"
#include "Tabs/MajorTab.h"
#include "Assets/NodeRecord.h"
#include "GameFramework/Node.h"
#include "GameFramework/World.h"
#include "Serialization/Json.h"

static void VisitOwned(Object* InObject, const std::function<void(SharedObjectPtr<Object>&)>& InVisit) {
    for (Property* property : Property::GetAllTypeProperties(InObject->GetClass())) {
        ArrayProperty* array = Cast<ArrayProperty>(property);
        if (property->IsTransient() || !Cast<SharedObjectPtrProperty>(array ? array->InnerProperty : property)) {
            continue;
        }
        void* value = property->GetValuePtr(InObject);
        for (size_t i = 0; i < (array ? array->GetSize(value) : 1); i++) {
            SharedObjectPtr<Object>& slot = *(SharedObjectPtr<Object>*)(array ? array->GetElementPtr(value, i) : value);
            if (slot) {
                InVisit(slot);
                VisitOwned(slot.Get(), InVisit);
            }
        }
    }
}

static void DestroyAttached(Node& InNode) {
    for (int32_t i = (int32_t)InNode.GetChildCount() - 1; i >= 0; i--) {
        Node* child = InNode.GetChild(i);
        if (child->IsInherited()) {
            DestroyAttached(*child);
        } else {
            child->Destroy();
        }
    }
}

void ObjectSnapshot::Capture(Object& InObject) {
    m_Values = JsonSerializer::SerializeObject(&InObject);
    m_Owned.Clear();
    VisitOwned(&InObject, [&](SharedObjectPtr<Object>& InSlot) { m_Owned.Add(InSlot); });
}

void ObjectSnapshot::Apply(Object& InObject) const {
    JsonSerializer::DeserializeObject(&InObject, m_Values);

    int32_t owned = 0;
    VisitOwned(&InObject, [&](SharedObjectPtr<Object>& InSlot) {
        const SharedObjectPtr<Object> previous = owned < m_Owned.Size() ? m_Owned[owned++] : nullptr;
        if (previous && previous->GetClass() == InSlot->GetClass()) {
            JsonSerializer::DeserializeObject(previous.Get(), JsonSerializer::SerializeObject(InSlot.Get()));
            InSlot = previous;
        }
    });
}

bool ObjectSnapshot::IsUnchanged(Object& InObject) const {
    return JsonSerializer::SerializeObject(&InObject) == m_Values;
}

Object* LocatedSnapshot::Resolve() const {
    Object* target = ObjectSnapshot::Resolve();
    return target || !m_Locator ? target : m_Locator();
}

SceneNodeSnapshot::SceneNodeSnapshot(Node* InNode) : LocatedSnapshot(InNode, nullptr) {}

void SceneNodeSnapshot::Locate(Object& InObject) {
    LocatedSnapshot::Locate(InObject);
    Node* node = Cast<Node>(&InObject);
    WeakObjectPtr<World> world = node->GetWorld();
    Array<String> path;
    for (Node* current = node; current; current = current->GetParent()) {
        path.Add(current->GetName());
    }
    m_Locator = [world, path]() -> Object* {
        if (!world.Get()) {
            return nullptr;
        }
        for (Node* found : world.Get()->GetAllNodes()) {
            if (found->GetParent() || found->GetName() != path[path.Last()]) {
                continue;
            }
            for (int32_t i = path.Size() - 2; i >= 0 && found; i--) {
                found = found->GetDirectChildByName(path[i]);
            }
            return found;
        }
        return nullptr;
    };
}

void SceneNodeSnapshot::Capture(Object& InObject) {
    LocatedSnapshot::Capture(InObject);
    m_Children = NodeRecord::Capture(*Cast<Node>(&InObject));
}

void SceneNodeSnapshot::Apply(Object& InObject) const {
    LocatedSnapshot::Apply(InObject);

    Node* node = Cast<Node>(&InObject);
    World* world = node->GetWorld();
    if (!world) {
        return;
    }

    node->SetName(m_Children->Name);
    node->ClearAllPropertyOverrides();
    for (const auto& [name, value] : m_Children->Values.items()) {
        node->MarkPropertyOverridden(name);
    }
    if (NodeRecord::Capture(*node)->ToJson() == m_Children->ToJson()) {
        return;
    }

    DestroyAttached(*node);
    world->ResolvePendingKills();
    m_Children->Apply(*node);
}

bool SceneNodeSnapshot::IsUnchanged(Object& InObject) const {
    return LocatedSnapshot::IsUnchanged(InObject) && NodeRecord::Capture(*Cast<Node>(&InObject))->ToJson() == m_Children->ToJson();
}

void EditorTransaction::Record(Object* InObject, std::function<Object*()> InLocator) {
    for (const std::shared_ptr<ObjectSnapshot>& snapshot : m_Snapshots) {
        if (snapshot->Resolve() == InObject) {
            return;
        }
    }

    std::shared_ptr<ObjectSnapshot> snapshot = std::make_shared<ObjectSnapshot>(InObject);
    if (InLocator) {
        snapshot = std::make_shared<LocatedSnapshot>(InObject, InLocator);
    } else if (Node* node = Cast<Node>(InObject)) {
        snapshot = std::make_shared<SceneNodeSnapshot>(node);
    }
    snapshot->Capture(*InObject);
    snapshot->Locate(*InObject);
    m_Snapshots.Add(snapshot);
}

void EditorTransaction::Relocate() {
    for (const std::shared_ptr<ObjectSnapshot>& snapshot : m_Snapshots) {
        if (Object* target = snapshot->Resolve()) {
            snapshot->Locate(*target);
        }
    }
}

bool EditorTransaction::IsUnchanged() const {
    for (const std::shared_ptr<ObjectSnapshot>& snapshot : m_Snapshots) {
        Object* target = snapshot->Resolve();
        if (!target || !snapshot->IsUnchanged(*target)) {
            return false;
        }
    }
    return true;
}

bool EditorTransaction::Restore(MajorTab& InTab) {
    Array<std::shared_ptr<ObjectSnapshot>> live;
    for (const std::shared_ptr<ObjectSnapshot>& snapshot : m_Snapshots) {
        live.Add(snapshot->Clone());
        if (Object* target = snapshot->Resolve()) {
            live[live.Last()]->Capture(*target);
        }
    }

    bool restored = false;
    for (int32_t i = 0; i < m_Snapshots.Size(); i++) {
        if (Object* target = m_Snapshots[i]->Resolve()) {
            m_Snapshots[i]->Apply(*target);
            live[i]->Locate(*target);
            InTab.OnObjectEdited(target);
            restored = true;
        }
    }
    m_Snapshots = live;
    Relocate();
    return restored;
}
