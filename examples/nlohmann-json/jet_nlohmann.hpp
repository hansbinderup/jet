// Maps jet::Json to and from nlohmann::json, value by value. Copy this file into your app:
//   jet::Json inputs = j.get<jet::Json>();   // from nlohmann::json
//   nlohmann::json j = outputs;              // from jet::Json
#pragma once

#include <cstdint>
#include <string>

#include <jet/jet.hpp>
#include <nlohmann/json.hpp>

template <>
struct nlohmann::adl_serializer<jet::Json> {
    template <class J>
    static void from_json(const J& j, jet::Json& out) {
        if (j.is_null()) out = nullptr;
        else if (j.is_boolean()) out = j.template get<bool>();
        else if (j.is_number_unsigned()) out = j.template get<std::uint64_t>();
        else if (j.is_number_integer()) out = j.template get<std::int64_t>();
        else if (j.is_number()) out = j.template get<double>();
        else if (j.is_string()) out = j.template get_ref<const std::string&>();
        else if (j.is_array()) {
            out = jet::Json::array();
            for (const auto& x : j) out.push_back(x.template get<jet::Json>());
        } else {
            out = jet::Json::object();
            for (const auto& [key, x] : j.items()) out[key] = x.template get<jet::Json>();
        }
    }

    template <class J>
    static void to_json(J& j, const jet::Json& in) {
        if (in.is_null()) j = nullptr;
        else if (in.is_bool()) j = in.get<bool>();
        else if (in.is_int()) j = in.get<std::int64_t>();
        else if (in.is_double()) j = in.get<double>();
        else if (in.is_string()) j = in.string();
        else if (in.is_array()) {
            j = J::array();
            for (const auto& x : in) j.push_back(J(x));
        } else {
            j = J::object();
            for (const auto& [key, x] : in.items()) j[key] = J(x);
        }
    }
};
