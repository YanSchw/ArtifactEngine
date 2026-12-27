#pragma once
#include "Common/Types.h"

class MajorTab;
class Node;
class UINode;

void OpenNodeContextMenu(UINode& InAnchor, const Vec2& InCursorPos, MajorTab& InDocument, Node* InNode, const Vec3& InWorldPosition);
