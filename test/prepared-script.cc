#include <assert.h>
#include <memory>

#include "../include/jsi.h"
#include "helpers.h"

int
main() {
  jsi_platform_t platform;

  jsi_env_t env(platform);

  jsi_runtime_t runtime(env);

  jsi::Scope scope(runtime);

  auto buffer = std::make_shared<jsi::StringBuffer>("var counter = (counter || 0) + 1; counter");

  auto prepared = runtime.prepareJavaScript(buffer, "prepared-script.js");

  // The same prepared script can be evaluated more than once, reusing the
  // compiled handle each time.

  auto first = runtime.evaluatePreparedJavaScript(prepared);
  assert(first.asNumber() == 1);

  auto second = runtime.evaluatePreparedJavaScript(prepared);
  assert(second.asNumber() == 2);
}
