#pragma once

class MajorTab;
class Node;

Node* ResolvePickedNode(const MajorTab& InDocument, Node* InPicked);
Node* FindOwningBlueprint(const MajorTab& InDocument, const Node& InNode);
void SelectPickedNode(MajorTab& InDocument, Node* InPicked, bool InToggle);
