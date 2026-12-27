#pragma once
#include "Object/Pointer.h"

class Node;
class OutlinerTab;
class UIMenuModel;

void BuildAddChildMenu(UIMenuModel& OutMenu, const WeakObjectPtr<OutlinerTab>& InOwner, const WeakObjectPtr<Node>& InParent);
