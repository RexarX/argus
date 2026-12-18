#include "json_reflect.hpp"

#include <argus/detail/nostd_types.hpp>
#include <argus/error.hpp>
#include <argus/types.hpp>

#include "resource_files.hpp"

#include <nostd/filesystem.hpp>
#include <nostd/math.hpp>
#include <nostd/mem/temporary_storage.hpp>
#include <nostd/slice.hpp>
#include <nostd/string.hpp>
#include <nostd/string_view.hpp>

#include <yyjson.h>

namespace argus::json_reflect {

namespace {

template <typename T>
yyjson_mut_val* transfer_unsigned(Codec* codec, yyjson_val* node,
                                  T* value) noexcept {
    if (codec->output != nullptr) return yyjson_mut_uint(codec->output, *value);
    const auto number = yyjson_get_uint(node);
    if (!yyjson_is_uint(node) || number > static_cast<u64>(~T{0})) {
        invalid(codec, "Expected an unsigned integer in range!");
    } else {
        *value = static_cast<T>(number);
    }
    return nullptr;
}

}

yyjson_mut_val* transfer(Codec* codec, yyjson_val* node, u8* value) noexcept {
    return transfer_unsigned(codec, node, value);
}

yyjson_mut_val* transfer(Codec* codec, yyjson_val* node, u16* value) noexcept {
    return transfer_unsigned(codec, node, value);
}

yyjson_mut_val* transfer(Codec* codec, yyjson_val* node, u32* value) noexcept {
    return transfer_unsigned(codec, node, value);
}

yyjson_mut_val* transfer(Codec* codec, yyjson_val* node, u64* value) noexcept {
    return transfer_unsigned(codec, node, value);
}

template <typename T>
yyjson_mut_val* transfer_signed(Codec* codec, yyjson_val* node,
                                T* value) noexcept {
    if (codec->output != nullptr) return yyjson_mut_sint(codec->output, *value);

    const auto number = yyjson_get_sint(node);
    const auto maximum =
        static_cast<s64>(nostd::U64_MAX >> (65 - sizeof(T) * 8));
    const auto minimum = -maximum - 1;
    if (!yyjson_is_int(node) || number < minimum || number > maximum) {
        invalid(codec, "Expected a signed integer in range!");
    } else {
        *value = static_cast<T>(number);
    }
    return nullptr;
}

yyjson_mut_val* transfer(Codec* codec, yyjson_val* node, s8* value) noexcept {
    return transfer_signed(codec, node, value);
}

yyjson_mut_val* transfer(Codec* codec, yyjson_val* node, s16* value) noexcept {
    return transfer_signed(codec, node, value);
}

yyjson_mut_val* transfer(Codec* codec, yyjson_val* node, s32* value) noexcept {
    return transfer_signed(codec, node, value);
}

yyjson_mut_val* transfer(Codec* codec, yyjson_val* node, s64* value) noexcept {
    return transfer_signed(codec, node, value);
}

yyjson_mut_val* transfer(Codec* codec, yyjson_val* node, bool* value) noexcept {
    if (codec->output != nullptr) return yyjson_mut_bool(codec->output, *value);
    if (!yyjson_is_bool(node)) invalid(codec, "Expected a JSON boolean!");
    *value = yyjson_get_bool(node);
    return nullptr;
}

yyjson_mut_val* transfer(Codec* codec, yyjson_val* node, f32* value) noexcept {
    if (codec->output != nullptr) return yyjson_mut_real(codec->output, *value);

    const auto number = yyjson_get_num(node);
    if (!yyjson_is_num(node) || !nostd::isfinite(number) ||
        nostd::abs(number) > nostd::F32_MAX) {
        invalid(codec, "Expected a finite scene number in range!");
    } else {
        *value = static_cast<f32>(number);
    }
    return nullptr;
}

yyjson_mut_val* transfer(Codec* codec, yyjson_val* node, f64* value) noexcept {
    if (codec->output != nullptr) return yyjson_mut_real(codec->output, *value);

    const auto number = yyjson_get_num(node);
    if (!yyjson_is_num(node) || !nostd::isfinite(number)) {
        invalid(codec, "Expected a finite scene number!");
    } else {
        *value = number;
    }
    return nullptr;
}

yyjson_mut_val* transfer(Codec* codec, yyjson_val* node,
                         nostd::String* value) noexcept {
    if (codec->output != nullptr) {
        return yyjson_mut_strncpy(codec->output, value->data, value->size);
    }

    const auto view = string_value(node);
    if (resource_files::valid_string(view)) {
        codec->error = resource_files::copy(view, codec->allocator, value);
    } else {
        invalid(codec, "Expected a nonempty string without NUL bytes!");
    }
    return nullptr;
}

yyjson_mut_val* transfer(Codec* codec, yyjson_val* node,
                         Float3* value) noexcept {
    f32 components[] = {value->x, value->y, value->z};
    auto* output = sequence(codec, node, nostd::create_slice(components, 3));
    if (codec->output == nullptr) {
        *value = {.x = components[0], .y = components[1], .z = components[2]};
    }
    return output;
}

yyjson_mut_val* transfer(Codec* codec, yyjson_val* node,
                         Uint3* value) noexcept {
    u32 components[] = {value->x, value->y, value->z};
    auto* output = sequence(codec, node, nostd::create_slice(components, 3));
    if (codec->output == nullptr) {
        *value = {.x = components[0], .y = components[1], .z = components[2]};
    }
    return output;
}

yyjson_mut_val* transfer(Codec* codec, yyjson_val* node,
                         Orientation* value) noexcept {
    Float3 angles = {.x = value->yaw, .y = value->pitch, .z = value->roll};
    auto* output  = transfer(codec, node, &angles);
    if (codec->output == nullptr) {
        *value = {.yaw = angles.x, .pitch = angles.y, .roll = angles.z};
    }
    return output;
}

yyjson_mut_val* asset(Codec* codec, yyjson_val* node,
                      nostd::String* path) noexcept {
    if (codec->output == nullptr) {
        codec->error = resource_files::resolve_asset(
            codec->directory, string_value(node), codec->allocator, path);
        return nullptr;
    }

    nostd::String relative;
    codec->error = resource_files::rebase_asset(
        codec->directory, *path, nostd::get_temporary_allocator(), &relative);
    auto* value = codec->error == Error::NONE
                      ? transfer(codec, nullptr, &relative)
                      : nullptr;
    nostd::destroy(&relative);
    return value;
}

auto read_document(nostd::String_View path) noexcept -> Result<yyjson_doc*> {
    nostd::Mapped_File file;
    if (nostd::map_file(&file, path) != nostd::File_Error::NONE) {
        return {.error = fail(Error::INVALID, "Could not read scene JSON at %!",
                              path)};
    }

    yyjson_read_err error = {};
    auto* document = yyjson_read_opts(const_cast<char*>(file.data), file.size,
                                      0, nullptr, &error);
    nostd::unmap_file(&file);
    if (document == nullptr) {
        return {.error = fail(error.code == YYJSON_READ_ERROR_MEMORY_ALLOCATION
                                  ? Error::OUT_OF_MEMORY
                                  : Error::INVALID,
                              "Invalid scene JSON at byte %!", error.pos)};
    }
    return {.value = document};
}

}
