// Stand-in for Unreal's Async/Async.h: enough for SunsetCityPad.cpp to compile (the work runs at once here).
#pragma once
#include "CoreMinimal.h"
enum class EAsyncExecution { TaskGraph, TaskGraphMainThread, Thread, ThreadIfForkSafe, ThreadPool, LargeThreadPool };
template<class T> class TFuture
{
public:
  TFuture() {}
  explicit TFuture(std::shared_ptr<T> InValue) : Value(std::move(InValue)) {}
  TFuture(TFuture&&) = default;
  TFuture& operator=(TFuture&&) = default;
  bool IsValid() const { return Value != nullptr; }
  bool IsReady() const { return Value != nullptr; }
  const T& Get() const { return *Value; }
private:
  std::shared_ptr<T> Value;
};
template<class F> auto Async(EAsyncExecution, F&& Callable) -> TFuture<decltype(Callable())>
{
  return TFuture<decltype(Callable())>(std::make_shared<decltype(Callable())>(Callable()));
}
