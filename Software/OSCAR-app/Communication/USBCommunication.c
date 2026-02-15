#include <node_api.h>
#include <libserialport.h>

napi_value GetLibStatus(napi_env env, napi_callback_info info) {
    napi_value status;
    // This string comes from your C backend
    const char* message = "Backend Connected (libserialport active)";
    napi_create_string_utf8(env, message, NAPI_AUTO_LENGTH, &status);
    return status;
}

napi_value Init(napi_env env, napi_value exports) {
    napi_property_descriptor desc = { "getLibStatus", 0, GetLibStatus, 0, 0, 0, napi_default, 0 };
    napi_define_properties(env, exports, 1, &desc);
    return exports;
}

NAPI_MODULE(NODE_GYP_MODULE_NAME, Init)
