#pragma once
#include "common.h"

void CoversInit();
void CoversQueue(const ws& id, const ws& url, const ws& altUrl);
int CoversPending();
void CoversClear();
