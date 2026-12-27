// The mapping in jet_nlohmann.hpp gives the same values as going through text.
#include <iostream>

#include "jet_nlohmann.hpp"

template <class J>
bool same(const char* text) {
    const J j = J::parse(text);
    const jet::Json mapped = j.template get<jet::Json>();
    const bool ok = mapped == jet::Json::parse(j.dump()) && J(mapped) == J::parse(mapped.dump());
    if (!ok) std::cout << "FAIL " << text << " became " << mapped.dump() << "\n";
    return ok;
}

int main() {
    bool ok = true;
    for (const char* text : {
             "null", "true", "\"\"", R"("\u00e6\n\u0000\ud83d\ude00")", "[]", "{}", "0", "-1", "2.0", "0.1", "1e300",
             "9223372036854775807", "-9223372036854775808", "18446744073709551615",
             R"({"a": [1, 2.5, {"b": null}], "c": {"d": [[], {}], "e": false}})",
         })
        ok = same<nlohmann::json>(text) && same<nlohmann::ordered_json>(text) && ok;
    // ordered_json keeps the members' order, as jet::Json does.
    ok = nlohmann::ordered_json(jet::Json{{"b", 1}, {"a", 2}}).dump() == R"({"b":1,"a":2})" && ok;
    std::cout << (ok ? "ok" : "failed") << "\n";
    return ok ? 0 : 1;
}
