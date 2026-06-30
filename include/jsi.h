#pragma once

#include <chrono>
#include <exception>
#include <functional>
#include <memory>
#include <ostream>
#include <string>
#include <unordered_map>
#include <vector>

#include <assert.h>
#include <js.h>
#include <utf.h>
#include <uv.h>

#include <jsi/instrumentation.h>
#include <jsi/jsi.h>

namespace jsi = facebook::jsi;

struct jsi_runtime_t : jsi::Runtime {
  js_env_t *env;

  jsi_runtime_t(js_env_t *env)
      : env(env) {}

  jsi_runtime_t(const jsi_runtime_t &) = delete;

  ~jsi_runtime_t() override {
    for (auto &entry : runtimeData) {
      auto data = entry.second.first;
      auto deleter = entry.second.second;

      deleter(data);
    }
  }

  jsi_runtime_t &
  operator=(const jsi_runtime_t &) = delete;

  jsi::Value
  evaluateJavaScript(
    const std::shared_ptr<const jsi::Buffer> &buffer,
    const std::string &file
  ) override {
    int err;

    js_value_t *source;
    err = js_create_string_utf8(env, buffer->data(), buffer->size(), &source);
    if (err < 0) throw lastException();

    js_value_t *result;
    err = js_run_script(env, file.data(), file.length(), 0, source, &result);
    if (err < 0) throw lastException();

    return as(result);
  }

  std::shared_ptr<const jsi::PreparedJavaScript>
  prepareJavaScript(
    const std::shared_ptr<const jsi::Buffer> &buffer,
    std::string file
  ) override {
    int err;

    js_value_t *source;
    err = js_create_string_utf8(env, buffer->data(), buffer->size(), &source);
    if (err < 0) throw lastException();

    js_script_t *script;
    err = js_prepare_script(env, file.data(), file.length(), 0, source, &script);
    if (err < 0) throw lastException();

    return std::make_shared<jsi_prepared_script_t>(env, script);
  }

  jsi::Value
  evaluatePreparedJavaScript(
    const std::shared_ptr<const jsi::PreparedJavaScript> &js
  ) override {
    int err;

    auto prepared = static_cast<const jsi_prepared_script_t *>(js.get());

    js_value_t *result;
    err = js_run_prepared_script(env, prepared->script, &result);
    if (err < 0) throw lastException();

    return as(result);
  }

  void
  queueMicrotask(const jsi::Function &callback) override {
    int err;

    err = js_queue_microtask(env, as(callback));
    if (err < 0) throw lastException();
  }

  bool
  drainMicrotasks(int maxMicrotasksHint = -1) override {
    return true; // Happens automatically at the JavaScript/C boundary
  }

  jsi::Object
  global() override {
    int err;

    js_value_t *global;
    err = js_get_global(env, &global);
    if (err < 0) throw lastException();

    return make<jsi::Object>(global);
  }

  std::string
  description() override {
    int err;

    js_platform_t *platform;
    err = js_get_env_platform(env, &platform);
    assert(err == 0);

    const char *identifier;
    err = js_get_platform_identifier(platform, &identifier);
    if (err < 0) throw lastException();

    return std::string(identifier);
  }

  bool
  isInspectable() override {
    return false;
  }

  jsi::Instrumentation &
  instrumentation() override {
    return jsi_instrumentation_t::instance;
  }

  PointerValue *
  cloneSymbol(const PointerValue *pv) override {
    return new jsi_pointer_value_t(env, as<jsi_pointer_value_t>(pv)->ref);
  }

  PointerValue *
  cloneBigInt(const PointerValue *pv) override {
    return new jsi_pointer_value_t(env, as<jsi_pointer_value_t>(pv)->ref);
  }

  PointerValue *
  cloneString(const PointerValue *pv) override {
    return new jsi_pointer_value_t(env, as<jsi_pointer_value_t>(pv)->ref);
  }

  PointerValue *
  cloneObject(const PointerValue *pv) override {
    return new jsi_pointer_value_t(env, as<jsi_pointer_value_t>(pv)->ref);
  }

  PointerValue *
  clonePropNameID(const PointerValue *pv) override {
    return new jsi_pointer_value_t(env, as<jsi_pointer_value_t>(pv)->ref);
  }

  jsi::PropNameID
  createPropNameIDFromAscii(const char *str, size_t len) override {
    int err;

    js_value_t *value;
    err = js_create_string_utf8(env, reinterpret_cast<const utf8_t *>(str), len, &value);
    if (err < 0) throw lastException();

    return make<jsi::PropNameID>(value);
  }

  jsi::PropNameID
  createPropNameIDFromUtf8(const uint8_t *str, size_t len) override {
    int err;

    js_value_t *value;
    err = js_create_string_utf8(env, str, len, &value);
    if (err < 0) throw lastException();

    return make<jsi::PropNameID>(value);
  }

  jsi::PropNameID
  createPropNameIDFromUtf16(const char16_t *str, size_t len) override {
    int err;

    js_value_t *value;
    err = js_create_string_utf16le(env, reinterpret_cast<const utf16_t *>(str), len, &value);
    if (err < 0) throw lastException();

    return make<jsi::PropNameID>(value);
  }

  jsi::PropNameID
  createPropNameIDFromString(const jsi::String &str) override {
    return Runtime::make<jsi::PropNameID>(cloneString(getPointerValue(str)));
  }

  jsi::PropNameID
  createPropNameIDFromSymbol(const jsi::Symbol &sym) override {
    return Runtime::make<jsi::PropNameID>(cloneSymbol(getPointerValue(sym)));
  }

  std::string
  utf8(const jsi::PropNameID &prop) override {
    return as<jsi_pointer_value_t>(prop)->toString(*this);
  }

  std::u16string
  utf16(const jsi::PropNameID &prop) override {
    return toUtf16(as(prop));
  }

  void
  getPropNameIdData(const jsi::PropNameID &prop, void *ctx, void (*cb)(void *ctx, bool ascii, const void *data, size_t num)) override {
    auto str = toUtf16(as(prop));

    cb(ctx, false, str.data(), str.size());
  }

  bool
  compare(const jsi::PropNameID &a, const jsi::PropNameID &b) override {
    return strictEquals(static_cast<const jsi::Pointer &>(a), b);
  }

  std::string
  symbolToString(const jsi::Symbol &sym) override {
    return global()
      .getPropertyAsFunction(*this, "String")
      .call(*this, jsi::Value(*this, sym))
      .asString(*this)
      .utf8(*this);
  }

  jsi::BigInt
  createBigIntFromInt64(int64_t n) override {
    int err;

    js_value_t *value;
    err = js_create_bigint_int64(env, n, &value);
    if (err < 0) throw lastException();

    return make<jsi::BigInt>(value);
  }

  jsi::BigInt
  createBigIntFromUint64(uint64_t n) override {
    int err;

    js_value_t *value;
    err = js_create_bigint_uint64(env, n, &value);
    if (err < 0) throw lastException();

    return make<jsi::BigInt>(value);
  }

  bool
  bigintIsInt64(const jsi::BigInt &bigint) override {
    int err;

    bool lossless;
    err = js_get_value_bigint_int64(env, as(bigint), nullptr, &lossless);
    if (err < 0) throw lastException();

    return lossless;
  }

  bool
  bigintIsUint64(const jsi::BigInt &bigint) override {
    int err;

    bool lossless;
    err = js_get_value_bigint_uint64(env, as(bigint), nullptr, &lossless);
    if (err < 0) throw lastException();

    return lossless;
  }

  uint64_t
  truncate(const jsi::BigInt &bigint) override {
    int err;

    uint64_t value;
    err = js_get_value_bigint_uint64(env, as(bigint), &value, nullptr);
    if (err < 0) throw lastException();

    return value;
  }

  jsi::String
  bigintToString(const jsi::BigInt &bigint, int radix) override {
    return global()
      .getPropertyAsFunction(*this, "String")
      .call(*this, jsi::Value(*this, bigint))
      .asString(*this);
  }

  jsi::String
  createStringFromAscii(const char *str, size_t len) override {
    int err;

    js_value_t *value;
    err = js_create_string_utf8(env, reinterpret_cast<const utf8_t *>(str), len, &value);
    if (err < 0) throw lastException();

    return make<jsi::String>(value);
  }

  jsi::String
  createStringFromUtf8(const uint8_t *str, size_t len) override {
    int err;

    js_value_t *value;
    err = js_create_string_utf8(env, str, len, &value);
    if (err < 0) throw lastException();

    return make<jsi::String>(value);
  }

  jsi::String
  createStringFromUtf16(const char16_t *str, size_t len) override {
    int err;

    js_value_t *value;
    err = js_create_string_utf16le(env, reinterpret_cast<const utf16_t *>(str), len, &value);
    if (err < 0) throw lastException();

    return make<jsi::String>(value);
  }

  std::string
  utf8(const jsi::String &string) override {
    return as<jsi_pointer_value_t>(string)->toString(*this);
  }

  std::u16string
  utf16(const jsi::String &string) override {
    return toUtf16(as(string));
  }

  size_t
  length(const jsi::String &string) override {
    int err;

    size_t len;
    err = js_get_value_string_utf16le(env, as(string), nullptr, 0, &len);
    if (err < 0) throw lastException();

    return len;
  }

  void
  getStringData(const jsi::String &string, void *ctx, void (*cb)(void *ctx, bool ascii, const void *data, size_t num)) override {
    auto str = toUtf16(as(string));

    cb(ctx, false, str.data(), str.size());
  }

  jsi::Value
  createValueFromJsonUtf8(const uint8_t *json, size_t length) override {
    return global()
      .getPropertyAsObject(*this, "JSON")
      .getPropertyAsFunction(*this, "parse")
      .call(*this, jsi::String::createFromUtf8(*this, json, length));
  }

  jsi::Object
  createObject() override {
    int err;

    js_value_t *result;
    err = js_create_object(env, &result);
    if (err < 0) throw lastException();

    return make<jsi::Object>(result);
  }

  jsi::Object
  createObjectWithPrototype(const jsi::Value &prototype) override {
    int err;

    js_value_t *result;
    err = js_create_object_with_prototype(env, as(prototype), &result);
    if (err < 0) throw lastException();

    return make<jsi::Object>(result);
  }

  jsi::Object
  createObject(std::shared_ptr<jsi::HostObject> object) override {
    int err;

    auto ref = new jsi_host_object_reference_t(*this, std::move(object));

    js_delegate_callbacks_t callbacks = {
      .get = jsi_host_object_reference_t::get,
      .set = jsi_host_object_reference_t::set,
      .own_keys = jsi_host_object_reference_t::ownKeys,
    };

    js_value_t *result;
    err = js_create_delegate(env, &callbacks, ref, finalize<jsi_host_object_reference_t>, ref, &result);
    if (err < 0) throw lastException();

    err = js_wrap(env, result, ref, nullptr, nullptr, nullptr);
    assert(err == 0);

    err = js_add_type_tag(env, result, &jsi_host_object_reference_t::tag);
    assert(err == 0);

    return make<jsi::Object>(result);
  }

  std::shared_ptr<jsi::HostObject>
  getHostObject(const jsi::Object &object) override {
    int err;

    jsi_host_object_reference_t *ref;
    err = js_unwrap(env, as(object), reinterpret_cast<void **>(&ref));
    assert(err == 0);

    return ref->object;
  }

  jsi::HostFunctionType &
  getHostFunction(const jsi::Function &function) override {
    int err;

    jsi_host_function_reference_t *ref;
    err = js_unwrap(env, as(function), reinterpret_cast<void **>(&ref));
    assert(err == 0);

    return ref->function;
  }

  bool
  hasNativeState(const jsi::Object &object) override {
    int err;

    bool result;
    err = js_check_type_tag(env, as(object), &jsi_native_state_reference_t::tag, &result);
    assert(err == 0);

    return result;
  }

  std::shared_ptr<jsi::NativeState>
  getNativeState(const jsi::Object &object) override {
    int err;

    jsi_native_state_reference_t *ref;
    err = js_unwrap(env, as(object), reinterpret_cast<void **>(&ref));
    assert(err == 0);

    return ref->state;
  }

  void
  setNativeState(const jsi::Object &object, std::shared_ptr<jsi::NativeState> state) override {
    int err;

    auto ref = new jsi_native_state_reference_t(std::move(state));

    auto result = as(object);

    err = js_wrap(env, result, ref, finalize<jsi_native_state_reference_t>, ref, nullptr);
    if (err < 0) throw lastException();

    err = js_add_type_tag(env, result, &jsi_native_state_reference_t::tag);
    assert(err == 0);
  }

  jsi::Value
  getProperty(const jsi::Object &object, const jsi::PropNameID &key) override {
    int err;

    js_value_t *value;
    err = js_get_property(env, as(object), as(key), &value);
    if (err < 0) throw lastException();

    return as(value);
  }

  jsi::Value
  getProperty(const jsi::Object &object, const jsi::String &key) override {
    int err;

    js_value_t *value;
    err = js_get_property(env, as(object), as(key), &value);
    if (err < 0) throw lastException();

    return as(value);
  }

  jsi::Value
  getProperty(const jsi::Object &object, const jsi::Value &key) override {
    int err;

    js_value_t *value;
    err = js_get_property(env, as(object), as(key), &value);
    if (err < 0) throw lastException();

    return as(value);
  }

  bool
  hasProperty(const jsi::Object &object, const jsi::PropNameID &key) override {
    int err;

    bool result;
    err = js_has_property(env, as(object), as(key), &result);
    if (err < 0) throw lastException();

    return result;
  }

  bool
  hasProperty(const jsi::Object &object, const jsi::String &key) override {
    int err;

    bool result;
    err = js_has_property(env, as(object), as(key), &result);
    if (err < 0) throw lastException();

    return result;
  }

  bool
  hasProperty(const jsi::Object &object, const jsi::Value &key) override {
    int err;

    bool result;
    err = js_has_property(env, as(object), as(key), &result);
    if (err < 0) throw lastException();

    return result;
  }

  void
  setPropertyValue(const jsi::Object &object, const jsi::PropNameID &key, const jsi::Value &value) override {
    int err;

    bool result;
    err = js_set_property(env, as(object), as(key), as(value));
    if (err < 0) throw lastException();
  }

  void
  setPropertyValue(const jsi::Object &object, const jsi::String &key, const jsi::Value &value) override {
    int err;

    bool result;
    err = js_set_property(env, as(object), as(key), as(value));
    if (err < 0) throw lastException();
  }

  void
  setPropertyValue(const jsi::Object &object, const jsi::Value &key, const jsi::Value &value) override {
    int err;

    err = js_set_property(env, as(object), as(key), as(value));
    if (err < 0) throw lastException();
  }

  void
  deleteProperty(const jsi::Object &object, const jsi::PropNameID &key) override {
    int err;

    bool result;
    err = js_delete_property(env, as(object), as(key), &result);
    if (err < 0) throw lastException();
  }

  void
  deleteProperty(const jsi::Object &object, const jsi::String &key) override {
    int err;

    bool result;
    err = js_delete_property(env, as(object), as(key), &result);
    if (err < 0) throw lastException();
  }

  void
  deleteProperty(const jsi::Object &object, const jsi::Value &key) override {
    int err;

    bool result;
    err = js_delete_property(env, as(object), as(key), &result);
    if (err < 0) throw lastException();
  }

  bool
  isArray(const jsi::Object &object) const override {
    int err;

    bool result;
    err = js_is_array(env, as(object), &result);
    assert(err == 0);

    return result;
  }

  bool
  isArrayBuffer(const jsi::Object &object) const override {
    int err;

    bool result;
    err = js_is_arraybuffer(env, as(object), &result);
    assert(err == 0);

    return result;
  }

  bool
  isTypedArray(const jsi::Object &object) const override {
    int err;

    bool result;
    err = js_is_typedarray(env, as(object), &result);
    assert(err == 0);

    return result;
  }

  bool
  isUint8Array(const jsi::Object &object) const override {
    int err;

    bool result;
    err = js_is_uint8array(env, as(object), &result);
    assert(err == 0);

    return result;
  }

  bool
  isFunction(const jsi::Object &object) const override {
    int err;

    bool result;
    err = js_is_function(env, as(object), &result);
    assert(err == 0);

    return result;
  }

  bool
  isHostObject(const jsi::Object &object) const override {
    int err;

    bool result;
    err = js_check_type_tag(env, as(object), &jsi_host_object_reference_t::tag, &result);
    assert(err == 0);

    return result;
  }

  bool
  isHostFunction(const jsi::Function &function) const override {
    int err;

    bool result;
    err = js_check_type_tag(env, as(function), &jsi_host_function_reference_t::tag, &result);
    assert(err == 0);

    return result;
  }

  jsi::Array
  getPropertyNames(const jsi::Object &object) override {
    int err;

    js_value_t *value;
    err = js_get_property_names(env, as(object), &value);
    if (err < 0) throw lastException();

    return make<jsi::Array>(value);
  }

  jsi::WeakObject
  createWeakObject(const jsi::Object &object) override {
    return make<jsi::WeakObject>(as(object));
  }

  jsi::Value
  lockWeakObject(const jsi::WeakObject &object) override {
    return make<jsi::Object>(as(object));
  }

  jsi::Array
  createArray(size_t len) override {
    int err;

    js_value_t *value;
    err = js_create_array_with_length(env, len, &value);
    if (err < 0) throw lastException();

    return make<jsi::Array>(value);
  }

  jsi::ArrayBuffer
  createArrayBuffer(std::shared_ptr<jsi::MutableBuffer> buffer) override {
    int err;

    auto ref = new jsi_arraybuffer_reference(std::move(buffer));

    js_value_t *value;
    err = js_create_external_arraybuffer(env, ref->buffer->data(), ref->buffer->size(), finalize<jsi_arraybuffer_reference>, ref, &value);
    if (err < 0) throw lastException();

    return make<jsi::ArrayBuffer>(value);
  }

  size_t
  size(const jsi::Array &array) override {
    int err;

    uint32_t len;
    err = js_get_array_length(env, as(array), &len);
    if (err < 0) throw lastException();

    return len;
  }

  size_t
  size(const jsi::ArrayBuffer &arraybuffer) override {
    int err;

    size_t len;
    err = js_get_arraybuffer_info(env, as(arraybuffer), nullptr, &len);
    if (err < 0) throw lastException();

    return len;
  }

  uint8_t *
  data(const jsi::ArrayBuffer &arraybuffer) override {
    int err;

    uint8_t *data;
    err = js_get_arraybuffer_info(env, as(arraybuffer), reinterpret_cast<void **>(&data), nullptr);
    if (err < 0) throw lastException();

    return data;
  }

  bool
  detached(const jsi::ArrayBuffer &arraybuffer) override {
    int err;

    bool result;
    err = js_is_detached_arraybuffer(env, as(arraybuffer), &result);
    if (err < 0) throw lastException();

    return result;
  }

  std::shared_ptr<jsi::MutableBuffer>
  tryGetMutableBuffer(const jsi::ArrayBuffer &arraybuffer) override {
    return std::make_shared<jsi_arraybuffer_view_t>(env, as(arraybuffer));
  }

  jsi::Value
  getValueAtIndex(const jsi::Array &array, size_t i) override {
    int err;

    js_value_t *value;
    err = js_get_element(env, as(array), i, &value);
    if (err < 0) throw lastException();

    return as(value);
  }

  void
  setValueAtIndexImpl(const jsi::Array &array, size_t i, const jsi::Value &value) override {
    int err;

    err = js_set_element(env, as(array), i, as(value));
    if (err < 0) throw lastException();
  }

  size_t
  push(const jsi::Array &array, const jsi::Value *elements, size_t count) override {
    int err;

    uint32_t len;
    err = js_get_array_length(env, as(array), &len);
    if (err < 0) throw lastException();

    for (size_t i = 0; i < count; i++) {
      err = js_set_element(env, as(array), len + i, as(elements[i]));
      if (err < 0) throw lastException();
    }

    return len + count;
  }

  jsi::ArrayBuffer
  buffer(const jsi::TypedArray &typedarray) override {
    int err;

    js_value_t *arraybuffer;
    err = js_get_typedarray_info(env, as(typedarray), nullptr, nullptr, nullptr, &arraybuffer, nullptr);
    if (err < 0) throw lastException();

    return make<jsi::ArrayBuffer>(arraybuffer);
  }

  size_t
  byteOffset(const jsi::TypedArray &typedarray) override {
    int err;

    size_t offset;
    err = js_get_typedarray_info(env, as(typedarray), nullptr, nullptr, nullptr, nullptr, &offset);
    if (err < 0) throw lastException();

    return offset;
  }

  size_t
  byteLength(const jsi::TypedArray &typedarray) override {
    int err;

    js_typedarray_type_t type;
    size_t len;
    err = js_get_typedarray_info(env, as(typedarray), &type, nullptr, &len, nullptr, nullptr);
    if (err < 0) throw lastException();

    return len * elementSize(type);
  }

  size_t
  length(const jsi::TypedArray &typedarray) override {
    int err;

    size_t len;
    err = js_get_typedarray_info(env, as(typedarray), nullptr, nullptr, &len, nullptr, nullptr);
    if (err < 0) throw lastException();

    return len;
  }

  jsi::Uint8Array
  createUint8Array(size_t length) override {
    int err;

    void *data;
    js_value_t *arraybuffer;
    err = js_create_arraybuffer(env, length, &data, &arraybuffer);
    if (err < 0) throw lastException();

    js_value_t *value;
    err = js_create_typedarray(env, js_uint8array, length, arraybuffer, 0, &value);
    if (err < 0) throw lastException();

    return make<jsi::Uint8Array>(value);
  }

  jsi::Uint8Array
  createUint8Array(const jsi::ArrayBuffer &buffer, size_t offset, size_t length) override {
    int err;

    js_value_t *value;
    err = js_create_typedarray(env, js_uint8array, length, as(buffer), offset, &value);
    if (err < 0) throw lastException();

    return make<jsi::Uint8Array>(value);
  }

  jsi::Function
  createFunctionFromHostFunction(const jsi::PropNameID &name, unsigned int argc, jsi::HostFunctionType function) override {
    int err;

    auto ref = new jsi_host_function_reference_t(*this, function);

    auto str = as<jsi_pointer_value_t>(name)->toString(*this);

    js_value_t *result;
    err = js_create_function(env, str.data(), str.length(), jsi_host_function_reference_t::call, ref, &result);
    if (err < 0) throw lastException();

    err = js_wrap(env, result, ref, finalize<jsi_host_function_reference_t>, ref, nullptr);
    assert(err == 0);

    err = js_add_type_tag(env, result, &jsi_host_function_reference_t::tag);
    assert(err == 0);

    return make<jsi::Function>(result);
  }

  jsi::Value
  call(const jsi::Function &function, const jsi::Value &receiver, const jsi::Value *args, size_t count) override {
    int err;

    std::vector<js_value_t *> argv;

    argv.reserve(count);

    for (size_t i = 0; i < count; i++) {
      argv.push_back(as(args[i]));
    }

    js_value_t *result;
    err = js_call_function(env, as(receiver), as(function), count, argv.data(), &result);
    if (err < 0) throw lastException();

    return as(result);
  }

  jsi::Value
  callAsConstructor(const jsi::Function &constructor, const jsi::Value *args, size_t count) override {
    int err;

    std::vector<js_value_t *> argv;

    argv.reserve(count);

    for (size_t i = 0; i < count; i++) {
      argv.push_back(as(args[i]));
    }

    js_value_t *result;
    err = js_new_instance(env, as(constructor), count, argv.data(), &result);
    if (err < 0) throw lastException();

    return as(result);
  }

  ScopeState *
  pushScope() override {
    int err;

    js_handle_scope_t *scope;
    err = js_open_handle_scope(env, &scope);
    if (err < 0) throw lastException();

    return reinterpret_cast<ScopeState *>(scope);
  }

  void
  popScope(ScopeState *state) override {
    int err;

    auto scope = reinterpret_cast<js_handle_scope_t *>(state);
    err = js_close_handle_scope(env, scope);
    assert(err == 0);

    return;
  }

  bool
  strictEquals(const jsi::Symbol &a, const jsi::Symbol &b) const override {
    return strictEquals(static_cast<const jsi::Pointer &>(a), b);
  }

  bool
  strictEquals(const jsi::BigInt &a, const jsi::BigInt &b) const override {
    return strictEquals(static_cast<const jsi::Pointer &>(a), b);
  }

  bool
  strictEquals(const jsi::String &a, const jsi::String &b) const override {
    return strictEquals(static_cast<const jsi::Pointer &>(a), b);
  }

  bool
  strictEquals(const jsi::Object &a, const jsi::Object &b) const override {
    return strictEquals(static_cast<const jsi::Pointer &>(a), b);
  }

  inline bool
  strictEquals(const jsi::Pointer &a, const jsi::Pointer &b) const {
    int err;

    bool result;
    err = js_strict_equals(env, as(a), as(b), &result);
    assert(err == 0);

    return result;
  }

  bool
  instanceOf(const jsi::Object &object, const jsi::Function &constructor) override {
    int err;

    bool result;
    err = js_instanceof(env, as(object), as(constructor), &result);
    if (err < 0) throw lastException();

    return result;
  }

  void
  setExternalMemoryPressure(const jsi::Object &obj, size_t amount) override {}

  void
  setPrototypeOf(const jsi::Object &object, const jsi::Value &prototype) override {
    int err;

    err = js_set_prototype(env, as(object), as(prototype));
    if (err < 0) throw lastException();
  }

  jsi::Value
  getPrototypeOf(const jsi::Object &object) override {
    int err;

    js_value_t *value;
    err = js_get_prototype(env, as(object), &value);
    if (err < 0) throw lastException();

    return as(value);
  }

  jsi::Value
  createError(const jsi::String &message) override {
    int err;

    js_value_t *value;
    err = js_create_error(env, nullptr, as(message), &value);
    if (err < 0) throw lastException();

    return as(value);
  }

  jsi::Value
  createRangeError(const jsi::String &message) override {
    int err;

    js_value_t *value;
    err = js_create_range_error(env, nullptr, as(message), &value);
    if (err < 0) throw lastException();

    return as(value);
  }

  jsi::Value
  createReferenceError(const jsi::String &message) override {
    int err;

    js_value_t *value;
    err = js_create_reference_error(env, nullptr, as(message), &value);
    if (err < 0) throw lastException();

    return as(value);
  }

  jsi::Value
  createSyntaxError(const jsi::String &message) override {
    int err;

    js_value_t *value;
    err = js_create_syntax_error(env, nullptr, as(message), &value);
    if (err < 0) throw lastException();

    return as(value);
  }

  jsi::Value
  createTypeError(const jsi::String &message) override {
    int err;

    js_value_t *value;
    err = js_create_type_error(env, nullptr, as(message), &value);
    if (err < 0) throw lastException();

    return as(value);
  }

  jsi::Value
  createEvalError(const jsi::String &message) override {
    return global()
      .getPropertyAsFunction(*this, "EvalError")
      .call(*this, jsi::Value(*this, message));
  }

  jsi::Value
  createURIError(const jsi::String &message) override {
    return global()
      .getPropertyAsFunction(*this, "URIError")
      .call(*this, jsi::Value(*this, message));
  }

  jsi::ICast *
  castInterface(const jsi::UUID &) override {
    return nullptr;
  }

  void
  setRuntimeDataImpl(const jsi::UUID &uuid, const void *data, void (*deleter)(const void *data)) override {
    auto it = runtimeData.find(uuid);

    if (it != runtimeData.end()) {
      auto old = it->second.first;
      auto oldDeleter = it->second.second;

      oldDeleter(old);

      it->second = {data, deleter};
    } else {
      runtimeData.emplace(uuid, std::make_pair(data, deleter));
    }
  }

  const void *
  getRuntimeDataImpl(const jsi::UUID &uuid) override {
    auto it = runtimeData.find(uuid);

    if (it == runtimeData.end()) return nullptr;

    return it->second.first;
  }

private:
  std::unordered_map<jsi::UUID, std::pair<const void *, void (*)(const void *)>, jsi::UUID::Hash> runtimeData;

  static constexpr size_t
  elementSize(js_typedarray_type_t type) {
    switch (type) {
    case js_int8array:
    case js_uint8array:
    case js_uint8clampedarray:
      return 1;
    case js_int16array:
    case js_uint16array:
    case js_float16array:
      return 2;
    case js_int32array:
    case js_uint32array:
    case js_float32array:
      return 4;
    case js_float64array:
    case js_bigint64array:
    case js_biguint64array:
      return 8;
    }

    return 1;
  }

  inline std::u16string
  toUtf16(js_value_t *value) {
    int err;

    size_t len;
    err = js_get_value_string_utf16le(env, value, nullptr, 0, &len);
    if (err < 0) throw lastException();

    std::u16string str(len, 0);

    err = js_get_value_string_utf16le(env, value, reinterpret_cast<utf16_t *>(str.data()), len, nullptr);
    assert(err == 0);

    return std::move(str);
  }

  template <typename T>
  static void
  finalize(js_env_t *, void *data, void *finalize_hint) {
    delete static_cast<T *>(finalize_hint);
  }

  template <typename T>
  inline T
  make(js_value_t *value) const {
    return Runtime::make<T>(new jsi_pointer_value_t(env, value));
  }

  template <>
  inline jsi::WeakObject
  make(js_value_t *value) const {
    return Runtime::make<jsi::WeakObject>(new jsi_weak_pointer_value_t(env, value));
  }

  template <typename T>
  inline const T *
  as(const jsi::Pointer &p) const {
    return as<T>(getPointerValue(p));
  }

  template <typename T>
  inline const T *
  as(const PointerValue *pv) const {
    return static_cast<const T *>(pv);
  }

  inline js_value_t *
  as(const jsi::Pointer &p) const {
    return as(getPointerValue(p));
  }

  inline js_value_t *
  as(const PointerValue *pv) const {
    return as<jsi_pointer_value_t>(pv)->value();
  }

  inline js_value_t *
  as(const jsi::Value &v) const {
    int err;

    js_value_t *value;

    if (v.isUndefined()) {
      err = js_get_undefined(env, &value);
      assert(err == 0);

      return value;
    }

    if (v.isNull()) {
      err = js_get_null(env, &value);
      assert(err == 0);

      return value;
    }

    if (v.isBool()) {
      err = js_get_boolean(env, v.getBool(), &value);
      assert(err == 0);

      return value;
    }

    if (v.isNumber()) {
      err = js_create_double(env, v.getNumber(), &value);
      assert(err == 0);

      return value;
    }

    js_escapable_handle_scope_t *scope;
    err = js_open_escapable_handle_scope(env, &scope);
    assert(err == 0);

    err = js_escape_handle(env, scope, as(getPointerValue(v)), &value);
    assert(err == 0);

    err = js_close_escapable_handle_scope(env, scope);
    assert(err == 0);

    return value;
  }

  inline js_value_t *
  as(const jsi::JSError &err) {
    return as(err.value());
  }

  jsi::Value
  as(js_value_t *v) const {
    int err;

    js_value_type_t type;
    err = js_typeof(env, v, &type);
    assert(err == 0);

    switch (type) {
    case js_undefined:
      return jsi::Value::undefined();

    case js_null:
    default:
      return jsi::Value::null();

    case js_boolean: {
      bool value;
      err = js_get_value_bool(env, v, &value);
      assert(err == 0);

      return jsi::Value(value);
    }

    case js_number: {
      double value;
      err = js_get_value_double(env, v, &value);
      assert(err == 0);

      return jsi::Value(value);
    }

    case js_string:
      return make<jsi::String>(v);

    case js_symbol:
      return make<jsi::Symbol>(v);

    case js_object:
    case js_external:
      return make<jsi::Object>(v);

    case js_function:
      return make<jsi::Function>(v);

    case js_bigint:
      return make<jsi::BigInt>(v);
    }
  }

  inline jsi::JSError
  lastException() {
    int err;

    js_value_t *error;
    err = js_get_and_clear_last_exception(env, &error);
    assert(err == 0);

    return jsi::JSError(*this, as(error));
  }

  struct jsi_prepared_script_t : jsi::PreparedJavaScript {
    js_env_t *env;
    js_script_t *script;

    jsi_prepared_script_t(js_env_t *env, js_script_t *script)
        : env(env),
          script(script) {}

    jsi_prepared_script_t(const jsi_prepared_script_t &) = delete;

    ~jsi_prepared_script_t() override {
      int err;

      err = js_delete_script(env, script);
      assert(err == 0);
    }

    jsi_prepared_script_t &
    operator=(const jsi_prepared_script_t &) = delete;
  };

  struct jsi_pointer_value_t : jsi::IRuntime::PointerValue {
    js_env_t *env;
    js_ref_t *ref;

    jsi_pointer_value_t(js_env_t *env, js_value_t *value)
        : env(env) {
      int err;

      err = js_create_reference(env, value, 1, &ref);
      assert(err == 0);
    }

    jsi_pointer_value_t(js_env_t *env, js_ref_t *ref)
        : env(env),
          ref(ref) {
      int err;

      err = js_reference_ref(env, ref, nullptr);
      assert(err == 0);
    }

    jsi_pointer_value_t(const jsi_pointer_value_t &) = delete;

    ~jsi_pointer_value_t() override {
      int err;

      uint32_t refs;
      err = js_reference_unref(env, ref, &refs);
      assert(err == 0);

      if (refs == 0) {
        err = js_delete_reference(env, ref);
        assert(err == 0);
      }
    }

    jsi_pointer_value_t &
    operator=(const jsi_pointer_value_t &) = delete;

    inline js_value_t *
    value() const {
      int err;

      js_value_t *value;
      err = js_get_reference_value(env, ref, &value);
      assert(err == 0);

      return value;
    }

    inline std::string
    toString(jsi_runtime_t &runtime) const {
      int err;

      auto value = this->value();

      err = js_coerce_to_string(env, value, &value);
      if (err < 0) throw runtime.lastException();

      size_t len;
      err = js_get_value_string_utf8(env, value, nullptr, 0, &len);
      if (err < 0) throw runtime.lastException();

      std::string str(len, 0);

      err = js_get_value_string_utf8(env, value, reinterpret_cast<utf8_t *>(str.data()), len, nullptr);
      assert(err == 0);

      return std::move(str);
    }

  protected:
    void
    invalidate() noexcept override {
      delete this;
    }
  };

  struct jsi_weak_pointer_value_t : jsi::IRuntime::PointerValue {
    js_env_t *env;
    js_ref_t *ref;

    jsi_weak_pointer_value_t(js_env_t *env, js_value_t *value)
        : env(env) {
      int err;

      err = js_create_reference(env, value, 0, &ref);
      assert(err == 0);
    }

    jsi_weak_pointer_value_t(const jsi_weak_pointer_value_t &) = delete;

    ~jsi_weak_pointer_value_t() override {
      int err;

      err = js_delete_reference(env, ref);
      assert(err == 0);
    }

    jsi_weak_pointer_value_t &
    operator=(const jsi_weak_pointer_value_t &) = delete;

    inline js_value_t *
    value() const {
      int err;

      js_value_t *value;
      err = js_get_reference_value(env, ref, &value);
      assert(err == 0);

      return value;
    }

  protected:
    void
    invalidate() noexcept override {
      delete this;
    }
  };

  struct jsi_arraybuffer_reference {
    std::shared_ptr<jsi::MutableBuffer> buffer;

    jsi_arraybuffer_reference(std::shared_ptr<jsi::MutableBuffer> &&buffer)
        : buffer(std::move(buffer)) {}

    jsi_arraybuffer_reference(const jsi_arraybuffer_reference &) = delete;

    jsi_arraybuffer_reference &
    operator=(const jsi_arraybuffer_reference &) = delete;
  };

  struct jsi_arraybuffer_view_t : jsi::MutableBuffer {
    js_env_t *env;
    js_ref_t *ref;
    uint8_t *data_;
    size_t size_;

    jsi_arraybuffer_view_t(js_env_t *env, js_value_t *arraybuffer)
        : env(env) {
      int err;

      err = js_create_reference(env, arraybuffer, 1, &ref);
      assert(err == 0);

      err = js_get_arraybuffer_info(env, arraybuffer, reinterpret_cast<void **>(&data_), &size_);
      assert(err == 0);
    }

    jsi_arraybuffer_view_t(const jsi_arraybuffer_view_t &) = delete;

    ~jsi_arraybuffer_view_t() override {
      int err;

      err = js_delete_reference(env, ref);
      assert(err == 0);
    }

    jsi_arraybuffer_view_t &
    operator=(const jsi_arraybuffer_view_t &) = delete;

    size_t
    size() const override {
      return size_;
    }

    uint8_t *
    data() override {
      return data_;
    }
  };

  struct jsi_native_state_reference_t {
    static constexpr js_type_tag_t tag = {0x5a84bf0d0e22401b, 0x858564a9aca352c2};

    std::shared_ptr<jsi::NativeState> state;

    jsi_native_state_reference_t(std::shared_ptr<jsi::NativeState> &&state)
        : state(std::move(state)) {}

    jsi_native_state_reference_t(const jsi_native_state_reference_t &) = delete;

    jsi_native_state_reference_t &
    operator=(const jsi_native_state_reference_t &) = delete;
  };

  struct jsi_host_object_reference_t {
    static constexpr js_type_tag_t tag = {0xc7096ad6f55c4256, 0x8083785f64f282fc};

    jsi_runtime_t &runtime;
    std::shared_ptr<jsi::HostObject> object;

    jsi_host_object_reference_t(jsi_runtime_t &runtime, std::shared_ptr<jsi::HostObject> &&object)
        : runtime(runtime),
          object(std::move(object)) {}

    jsi_host_object_reference_t(const jsi_host_object_reference_t &) = delete;

    jsi_host_object_reference_t &
    operator=(const jsi_host_object_reference_t &) = delete;

    static js_value_t *
    get(js_env_t *env, js_value_t *property, void *data) {
      int err;

      auto ref = static_cast<jsi_host_object_reference_t *>(data);

      jsi::Value value;

      try {
        value = ref->object->get(ref->runtime, ref->runtime.make<jsi::PropNameID>(property));
      } catch (const jsi::JSError &error) {
        err = js_throw(env, ref->runtime.as(error));
        assert(err == 0);

        return nullptr;
      } catch (const std::exception &error) {
        err = js_throw_error(env, NULL, error.what());
        assert(err == 0);

        return nullptr;
      }

      return ref->runtime.as(value);
    }

    static bool
    set(js_env_t *env, js_value_t *property, js_value_t *value, void *data) {
      int err;

      auto ref = static_cast<jsi_host_object_reference_t *>(data);

      try {
        ref->object->set(ref->runtime, ref->runtime.make<jsi::PropNameID>(property), ref->runtime.as(value));
      } catch (const jsi::JSError &error) {
        err = js_throw(env, ref->runtime.as(error));
        assert(err == 0);

        return false;
      } catch (const std::exception &error) {
        err = js_throw_error(env, NULL, error.what());
        assert(err == 0);

        return false;
      }

      return true;
    }

    static js_value_t *
    ownKeys(js_env_t *env, void *data) {
      int err;

      auto ref = static_cast<jsi_host_object_reference_t *>(data);

      std::vector<jsi::PropNameID> keys;

      try {
        keys = ref->object->getPropertyNames(ref->runtime);
      } catch (const jsi::JSError &error) {
        err = js_throw(env, ref->runtime.as(error));
        assert(err == 0);

        return nullptr;
      } catch (const std::exception &error) {
        err = js_throw_error(env, NULL, error.what());
        assert(err == 0);

        return nullptr;
      }

      js_value_t *result;
      err = js_create_array_with_length(env, keys.size(), &result);
      assert(err == 0);

      for (size_t i = 0, n = keys.size(); i < n; i++) {
        err = js_set_element(env, result, i, ref->runtime.as(keys[i]));
        assert(err == 0);
      }

      return result;
    }
  };

  struct jsi_host_function_reference_t {
    static constexpr js_type_tag_t tag = {0xfab8af594a3d4e86, 0xbedeafddfc1ef064};

    jsi_runtime_t &runtime;
    jsi::HostFunctionType function;

    jsi_host_function_reference_t(jsi_runtime_t &runtime, jsi::HostFunctionType function)
        : runtime(runtime),
          function(function) {}

    jsi_host_function_reference_t(const jsi_host_function_reference_t &) = delete;

    jsi_host_function_reference_t &
    operator=(const jsi_host_function_reference_t &) = delete;

    static js_value_t *
    call(js_env_t *env, js_callback_info_t *info) {
      int err;

      jsi_host_function_reference_t *ref;

      size_t argc;
      err = js_get_callback_info(env, info, &argc, nullptr, nullptr, nullptr);
      assert(err == 0);

      std::vector<js_value_t *> argv;

      argv.reserve(argc);

      js_value_t *receiver;
      err = js_get_callback_info(env, info, &argc, argv.data(), &receiver, reinterpret_cast<void **>(&ref));
      assert(err == 0);

      std::vector<jsi::Value> args;

      args.reserve(argc);

      for (size_t i = 0; i < argc; i++) {
        args.push_back(ref->runtime.as(argv[i]));
      }

      jsi::Value value;

      try {
        value = ref->function(ref->runtime, ref->runtime.as(receiver), args.data(), argc);
      } catch (const jsi::JSError &error) {
        err = js_throw(env, ref->runtime.as(error));
        assert(err == 0);

        return nullptr;
      } catch (const std::exception &error) {
        err = js_throw_error(env, NULL, error.what());
        assert(err == 0);

        return nullptr;
      }

      return ref->runtime.as(value);
    }
  };

  struct jsi_instrumentation_t : jsi::Instrumentation {
    static jsi_instrumentation_t instance;

    std::string
    getRecordedGCStats() override {
      return "";
    }

    std::unordered_map<std::string, int64_t>
    getHeapInfo(bool) override {
      return std::unordered_map<std::string, int64_t>{};
    }

    void
    collectGarbage(std::string) override {}

    void
    startTrackingHeapObjectStackTraces(
      std::function<void(
        uint64_t,
        std::chrono::microseconds,
        std::vector<HeapStatsUpdate>
      )>
    ) override {}

    void
    stopTrackingHeapObjectStackTraces() override {}

    void
    startHeapSampling(size_t) override {}

    void
    stopHeapSampling(std::ostream &) override {}

    void
    createSnapshotToFile(const std::string &, const HeapSnapshotOptions &options = {false}) override {}

    void
    createSnapshotToStream(std::ostream &, const HeapSnapshotOptions &options = {false}) override {}

    std::string
    flushAndDisableBridgeTrafficTrace() override {
      std::abort();
    }

    void
    writeBasicBlockProfileTraceToFile(const std::string &) const override {
      std::abort();
    }

    void
    dumpOpcodeStats(std::ostream &os) const override {
      std::abort();
    }

    void
    dumpProfilerSymbolsToFile(const std::string &) const override {
      std::abort();
    }
  };
};
