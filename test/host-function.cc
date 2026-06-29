#include <assert.h>

#include "../include/jsi.h"
#include "helpers.h"

int
main() {
  jsi_platform_t platform;

  jsi_env_t env(platform);

  jsi_runtime_t runtime(env);

  jsi::Scope scope(runtime);

  bool called = false;

  auto host = [&called](jsi::Runtime &rt, const jsi::Value &receiver, const jsi::Value *args, size_t count) -> jsi::Value {
    called = true;

    return jsi::Value(42);
  };

  auto function = jsi::Function::createFromHostFunction(runtime, jsi::PropNameID::forAscii(runtime, "fn"), 0, host);

  assert(function.isHostFunction(runtime));
  assert(function.getHostFunction(runtime));

  auto result = function.call(runtime);

  assert(called);
  assert(result.isNumber());
  assert(result.getNumber() == 42);
}
