#pragma once
#include <cmath>
#include <cstdint>
#include <cstring>
#include <cstdio>
#include <string>
#include <algorithm>
#include <initializer_list>
typedef int32_t int32; typedef uint32_t uint32; typedef uint16_t uint16; typedef uint8_t uint8; typedef wchar_t TCHAR;
#define THIRD_PARTY_INCLUDES_START
#define THIRD_PARTY_INCLUDES_END
#define TEXT(x) L##x
#define PI 3.14159265358979323846f
#define UCLASS(...)
#define GENERATED_BODY() typedef USynthComponent Super;
#define SUNSETCITYGAME_API
#include <cstdarg>
#include <cwchar>
#include <memory>
#include <utility>
struct FString
{
  std::wstring S; FString() {} FString(const TCHAR* T) : S(T) {}
  bool IsEmpty() const { return S.empty(); }
  void Reset() { S.clear(); }
  const TCHAR* operator*() const { return S.c_str(); }
  friend FString operator+(const TCHAR* A, const FString& B) { FString R(A); R.S += B.S; return R; }
  static FString Printf(const TCHAR* Fmt, ...) { TCHAR Buf[1024]; va_list Args; va_start(Args, Fmt); std::vswprintf(Buf, 1024, Fmt, Args); va_end(Args); return FString(Buf); }
};
// (the rest: just enough of Unreal for SunsetCityPad.cpp and SunsetCityGameModule.cpp to compile, for tests/unrealcode.mjs)
struct FName { const char* N = ""; };
struct FColor { uint8 R = 0, G = 0, B = 0, A = 255; FColor() {} FColor(uint8 InR, uint8 InG, uint8 InB, uint8 InA = 255) : R(InR), G(InG), B(InB), A(InA) {} };
class UWorld; class FOutputDevice;
template<class T> struct TSharedPtr
{
  std::shared_ptr<T> P; TSharedPtr() {} TSharedPtr(std::nullptr_t) {}
  template<class U> TSharedPtr(const std::shared_ptr<U>& Q) : P(Q) {}
  T* Get() const { return P.get(); }
};
template<class T> struct TSharedRef
{
  std::shared_ptr<T> P; explicit TSharedRef(std::shared_ptr<T> Q) : P(std::move(Q)) {}
  template<class U> TSharedRef(const TSharedRef<U>& Q) : P(Q.P) {}
  T& Get() const { return *P; }
  template<class U> operator TSharedPtr<U>() const { return TSharedPtr<U>(P); }
};
template<class T, class... A> TSharedRef<T> MakeShared(A&&... Args) { return TSharedRef<T>(std::make_shared<T>(std::forward<A>(Args)...)); }
#define DEFINE_LOG_CATEGORY_STATIC(Name, Verbosity, Compile) static int Name = 0;
#define UE_LOG(Category, Verbosity, Fmt, ...) do { (void)Category; std::fwprintf(stderr, Fmt, ##__VA_ARGS__); } while (0)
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
  static int32 RoundToInt(float a) { return (int32)std::floor(a + 0.5f); }
};
struct FMemory { static void Memzero(void* p, size_t n) { std::memset(p, 0, n); } };
struct FObjectInitializer {};
