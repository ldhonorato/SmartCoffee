#pragma once
#include "coffee/network/WifiManager.h"

// Console física de bancada: somente diagnóstico; não provisiona nem executa preparo.
void serialConsoleTick(coffee::WifiManager& wifi);
