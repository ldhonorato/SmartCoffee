#pragma once
#include "coffee/network/WifiManager.h"
#include "coffee/services/ConfigStore.h"

// Console de bancada para exercitar o RF01 enquanto a API HTTP não existe.
void serialConsoleTick(coffee::WifiManager& wifi, coffee::ConfigStore& store);
