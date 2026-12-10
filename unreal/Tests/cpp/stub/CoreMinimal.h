#pragma once
#include <cmath>
#include <cstdint>
#include <cstring>
#include <string>
#include <algorithm>
#include <initializer_list>
typedef int32_t int32; typedef uint32_t uint32; typedef uint8_t uint8; typedef wchar_t TCHAR;
#define TEXT(x) L##x
#define PI 3.14159265358979323846f
#define UCLASS(...)
#define GENERATED_BODY() typedef USynthComponent Super;
#define SUNSETCITYGAME_API
struct FString { std::wstring S; FString() {} FString(const TCHAR* T) : S(T) {} };
struct FMath {
  template<class T> static T Max(T a, T b) { return a > b ? a : b; }
  template<class T> static T Min(T a, T b) { return a < b ? a : b; }
  template<class T> static T Clamp(T x, T a, T b) { return x < a ? a : x > b ? b : x; }
  static float Abs(float x) { return std::fabs(x); }
  static float Pow(float a, float b) { return std::pow(a, b); }
  static float Exp(float a) { return std::exp(a); }
  static float Sin(float a) { return std::sin(a); }
  static int32 FloorToInt(float a) { return (int32)std::floor(a); }
  static float FloorToFloat(float a) { return std::floor(a); }
};
struct FMemory { static void Memzero(void* p, size_t n) { std::memset(p, 0, n); } };
struct FObjectInitializer {};
