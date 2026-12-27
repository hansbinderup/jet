// Jet with nlohmann/json: your own structs in and out.
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>
#include <vector>

#include <jet/jet.hpp>
#include <nlohmann/json.hpp>

#include "jet_nlohmann.hpp"

using nlohmann::json;

struct Order {
    double price;
    int qty;
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(Order, price, qty)

struct Basket {
    std::vector<Order> orders;
    std::string country;
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(Basket, orders, country)

struct Shipping {
    int fee;
    double total;
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(Shipping, fee, total)

// Mapped directly, with jet_nlohmann.hpp. A little faster for small inputs.
// Both functions throw jet::RuntimeError if the inputs don't fit the rule.
Shipping shipping(const jet::Program& rules, const Basket& basket) {
    const json outputs = rules.evaluate(json(basket).get<jet::Json>());
    return outputs.get<Shipping>();
}

// Through JSON text, which needs no mapping. Faster for long lists.
Shipping shipping_text(const jet::Program& rules, const Basket& basket) {
    return json::parse(rules.evaluate_text(json(basket).dump())).get<Shipping>();
}

int main() {
    std::ifstream file("shipping.jet.json");
    const std::string text{std::istreambuf_iterator<char>(file), {}};
    const jet::Program rules = jet::Program::parse(text);   // throws jet::Error if the rule is broken

    const Basket basket{{{120.5, 2}, {30, 1}}, "SE"};
    for (const Shipping& s : {shipping(rules, basket), shipping_text(rules, basket)})
        std::cout << "fee " << s.fee << ", total " << s.total << "\n";   // fee 39, total 271
}
