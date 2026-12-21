#pragma once
#include "driver/gpio.h"
namespace board {
constexpr auto relayGreen = GPIO_NUM_32, relayRedNC = GPIO_NUM_33;
constexpr auto irTx = GPIO_NUM_12, button = GPIO_NUM_34;
constexpr auto canTx = GPIO_NUM_5, canRx = GPIO_NUM_35;
constexpr int mdc = 23, mdio = 18, phyAddress = 0, phyReset = -1, rmiiInput = 0;
constexpr char name[] = "Olimex ESP32-EVB-IND Rev L";
} // namespace board
