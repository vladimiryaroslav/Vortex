#pragma once
#include "app.h"

void UIBuildVisible(App& a);
void UIDraw(App& a);
void UIMouseMove(App& a, float x, float y);
void UIMouseDown(App& a, float x, float y, bool right);
void UIWheel(App& a, float x, float y, int delta);
bool UIKey(App& a, int vk, bool ctrl, bool shift);
bool UIChar(App& a, wchar_t ch);
bool UITick(App& a, float dt);
bool UIInCaption(App& a, float x, float y);
void UIScrollToCard(App& a, int gameIdx);
