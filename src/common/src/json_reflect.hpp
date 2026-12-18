#pragma once
#include <argus/scene_config.hpp>

#include <argus/detail/nostd_types.hpp>

#include <argus/error.hpp>
#include <argus/lidar.hpp>
#include <argus/math.hpp>
#include <argus/types.hpp>
#include <argus/utils/array.hpp>

#include <nostd/array.hpp>
#include <nostd/math.hpp>
#include <nostd/mem/allocator.hpp>
#include <nostd/mem/temporary_storage.hpp>
#include <nostd/meta.hpp>
#include <nostd/slice.hpp>
#include <nostd/string.hpp>
#include <nostd/string_view.hpp>

#include <yyjson.h>

namespace argus::json_reflect {

auto read_document(nostd::String_View path) noexcept -> Result<yyjson_doc*>;

auto load_device_config(nostd::String_View, nostd::Allocator,
                        Scene_Device_Kind) noexcept
    -> Result<Scene_Device_Config>;

struct Codec {
    nostd::Allocator allocator;
    nostd::String_View directory;
    yyjson_mut_doc* output = nullptr;
    Error error            = Error::NONE;
};

struct Object {
    yyjson_val* input      = nullptr;
    yyjson_mut_val* output = nullptr;
    usize remaining        = 0;
};

void reflect_lidar(Codec* codec, Object* object, Lidar_Config* config) noexcept;
void reflect_mirror(Codec* codec, Object* object,
                    Mirror_Config* config) noexcept;

inline void invalid(Codec* codec, nostd::String_View reason) noexcept {
    if (codec->error == Error::NONE) {
        codec->error = fail(Error::INVALID, reason);
    }
}

inline void no_memory(Codec* codec) noexcept {
    if (codec->error == Error::NONE) {
        codec->error =
            fail(Error::OUT_OF_MEMORY, "Could not allocate scene JSON!");
    }
}

yyjson_mut_val* transfer(Codec* codec, yyjson_val* node, bool* value) noexcept;

yyjson_mut_val* transfer(Codec* codec, yyjson_val* node, u8* value) noexcept;
yyjson_mut_val* transfer(Codec* codec, yyjson_val* node, u16* value) noexcept;
yyjson_mut_val* transfer(Codec* codec, yyjson_val* node, u32* value) noexcept;
yyjson_mut_val* transfer(Codec* codec, yyjson_val* node, u64* value) noexcept;

yyjson_mut_val* transfer(Codec* codec, yyjson_val* node, s8* value) noexcept;
yyjson_mut_val* transfer(Codec* codec, yyjson_val* node, s16* value) noexcept;
yyjson_mut_val* transfer(Codec* codec, yyjson_val* node, s32* value) noexcept;
yyjson_mut_val* transfer(Codec* codec, yyjson_val* node, s64* value) noexcept;

yyjson_mut_val* transfer(Codec* codec, yyjson_val* node, f32* value) noexcept;
yyjson_mut_val* transfer(Codec* codec, yyjson_val* node, f64* value) noexcept;

inline nostd::String_View string_value(yyjson_val* node) noexcept {
    if (!yyjson_is_str(node)) return {};
    return nostd::create_string_view(yyjson_get_str(node),
                                     yyjson_get_len(node));
}

yyjson_mut_val* transfer(Codec* codec, yyjson_val* node,
                         nostd::String* value) noexcept;

yyjson_mut_val* asset(Codec* codec, yyjson_val* node,
                      nostd::String* path) noexcept;

template <typename Enum>
yyjson_mut_val* enumeration(
    Codec* codec, yyjson_val* node, Enum* value,
    nostd::Slice<const nostd::String_View> names) noexcept {
    if (codec->output != nullptr) {
        return yyjson_mut_strncpy(codec->output,
                                  names[static_cast<usize>(*value)].data,
                                  names[static_cast<usize>(*value)].size);
    }
    const auto name = string_value(node);
    for (usize index = 0; index < names.size; ++index) {
        if (name == names[index]) {
            *value = static_cast<Enum>(index);
            return nullptr;
        }
    }
    invalid(codec, "Unrecognized scene value!");
    return nullptr;
}

template <typename F>
bool member(Codec* codec, Object* object, const char* key, F transfer_value,
            bool required = true, bool emit = true) noexcept {
    if (codec->error != Error::NONE) return false;
    if (codec->output != nullptr) {
        if (!emit) return false;
        auto* value = transfer_value(nullptr);
        if (!yyjson_mut_obj_add_val(codec->output, object->output, key,
                                    value)) {
            no_memory(codec);
        }
        return true;
    }
    auto* node = yyjson_obj_get(object->input, key);
    if (node == nullptr) {
        if (required) {
            codec->error = fail(Error::INVALID, "Missing JSON member %!", key);
        }
        return false;
    }
    --object->remaining;
    transfer_value(node);
    return true;
}

template <typename F>
yyjson_mut_val* record(Codec* codec, yyjson_val* node, F members) noexcept {
    Object object{.input = node, .output = nullptr, .remaining = 0};
    if (codec->output != nullptr) {
        object.output = yyjson_mut_obj(codec->output);
        if (object.output == nullptr) no_memory(codec);
    } else {
        if (!yyjson_is_obj(node)) invalid(codec, "Expected a JSON object!");
        object.remaining = yyjson_obj_size(node);
    }
    if (codec->error == Error::NONE) members(&object);
    if (object.remaining != 0) {
        invalid(codec, "Unknown or duplicate JSON member!");
    }
    return object.output;
}

yyjson_mut_val* transfer(Codec*, yyjson_val*, Scene_Search*) noexcept;
yyjson_mut_val* transfer(Codec*, yyjson_val*, Scene_Coverage*) noexcept;
yyjson_mut_val* transfer(Codec*, yyjson_val*, Scene_Pattern*) noexcept;
yyjson_mut_val* transfer(Codec*, yyjson_val*, Scene_Display*) noexcept;
yyjson_mut_val* transfer(Codec*, yyjson_val*, Scene_Collider*) noexcept;
yyjson_mut_val* transfer(Codec*, yyjson_val*, Scene_Device_Config*) noexcept;
yyjson_mut_val* transfer(Codec*, yyjson_val*, Scene_Mount*) noexcept;
yyjson_mut_val* transfer(Codec*, yyjson_val*, Scene_Device*) noexcept;
yyjson_mut_val* transfer(Codec*, yyjson_val*, Scene_Config*) noexcept;

template <typename T>
yyjson_mut_val* sequence(Codec* codec, yyjson_val* node,
                         nostd::Slice<T> values) noexcept {
    if (codec->output != nullptr) {
        auto* output = yyjson_mut_arr(codec->output);
        for (auto value : values) {
            if (codec->error != Error::NONE) break;
            auto* element = transfer(codec, nullptr, &value);
            if (!yyjson_mut_arr_append(output, element)) no_memory(codec);
        }
        return output;
    }
    if (!yyjson_is_arr(node) || yyjson_arr_size(node) != values.size) {
        invalid(codec, "Unexpected JSON array size or type!");
        return nullptr;
    }
    usize index         = 0;
    usize count         = 0;
    yyjson_val* element = nullptr;
    yyjson_arr_foreach(node, index, count, element) {
        if (codec->error != Error::NONE) break;
        transfer(codec, element, &values[index]);
    }
    return nullptr;
}

yyjson_mut_val* transfer(Codec* codec, yyjson_val* node,
                         Float3* value) noexcept;
yyjson_mut_val* transfer(Codec* codec, yyjson_val* node, Uint3* value) noexcept;
yyjson_mut_val* transfer(Codec* codec, yyjson_val* node,
                         Orientation* value) noexcept;

template <typename T>
inline yyjson_mut_val* transfer(Codec* codec, yyjson_val* node,
                                nostd::Array<T>* values) noexcept {
    if (codec->output == nullptr) {
        values->allocator = codec->allocator;
        if (!try_resize(values, yyjson_arr_size(node))) {
            no_memory(codec);
            return nullptr;
        }
    }
    return sequence(codec, node,
                    nostd::create_slice(values->data, values->size));
}

template <typename T>
bool field(Codec* codec, Object* object, const char* name, T* value,
           bool required = true, bool emit = true) noexcept {
    return member(
        codec, object, name,
        [codec, value](yyjson_val* node) {
            return transfer(codec, node, value);
        },
        required, emit);
}

inline void asset_field(Codec* codec, Object* object, const char* key,
                        nostd::String* path, bool required = true) noexcept {
    member(
        codec, object, key,
        [codec, path](yyjson_val* node) { return asset(codec, node, path); },
        required, path->size != 0 || required);
}

}
