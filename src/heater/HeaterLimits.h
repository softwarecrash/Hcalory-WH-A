#pragma once
namespace WhA {
// WH-A manual, section 11.6: temperature settings, not measured temperatures.
constexpr int MinTemperatureC=30;
constexpr int MaxTemperatureC=85;
inline bool validTemperatureSetting(int value){return value>=MinTemperatureC&&value<=MaxTemperatureC;}
}
