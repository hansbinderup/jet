//! Jet with serde_json: your own structs in and out.
mod jet_serde;

use jet_lang_runtime::Program;
use jet_serde::{from_jet, to_jet};
use serde::{Deserialize, Serialize};
use std::error::Error;

#[derive(Serialize)]
struct Order {
    price: f64,
    qty: i64,
}

#[derive(Serialize)]
struct Basket {
    orders: Vec<Order>,
    country: String,
}

#[derive(Deserialize, Debug, PartialEq)]
struct Shipping {
    fee: i64,
    total: f64,
}

/// Mapped directly, with jet_serde.rs. A little faster for small inputs.
fn shipping(rules: &Program, basket: &Basket) -> Result<Shipping, Box<dyn Error>> {
    let outputs = rules.evaluate(&to_jet(basket)?)?;   // an error if the inputs don't fit the rule
    Ok(from_jet(outputs)?)
}

/// Through JSON text, which needs no mapping. Faster for long lists.
fn shipping_text(rules: &Program, basket: &Basket) -> Result<Shipping, Box<dyn Error>> {
    let outputs = rules.evaluate_text(&serde_json::to_string(basket)?)?;
    Ok(serde_json::from_str(&outputs)?)
}

fn main() -> Result<(), Box<dyn Error>> {
    let rules = Program::new(include_str!("../shipping.jet.json"))?;   // an error if the rule is broken
    let orders = vec![Order { price: 120.5, qty: 2 }, Order { price: 30.0, qty: 1 }];
    let basket = Basket { orders, country: "SE".into() };

    for s in [shipping(&rules, &basket)?, shipping_text(&rules, &basket)?] {
        println!("fee {}, total {}", s.fee, s.total);   // fee 39, total 271
    }
    Ok(())
}

#[cfg(test)]
mod tests {
    use super::*;
    use jet_lang_runtime::Json;

    #[test]
    fn structs_in_and_out() {
        let rules = Program::new(include_str!("../shipping.jet.json")).unwrap();
        let orders = vec![Order { price: 120.5, qty: 2 }, Order { price: 30.0, qty: 1 }];
        let basket = Basket { orders, country: "SE".into() };
        assert_eq!(shipping(&rules, &basket).unwrap(), Shipping { fee: 39, total: 271.0 });
        assert_eq!(shipping_text(&rules, &basket).unwrap(), Shipping { fee: 39, total: 271.0 });
    }

    /// The mapping gives the same values as going through text.
    #[test]
    fn mapping_matches_text() {
        for text in [
            "null", "true", r#""""#, r#""\u00e6\n\u0000\ud83d\ude00""#, "[]", "{}", "0", "-1", "2.0", "0.1", "1e300",
            "9223372036854775807", "-9223372036854775808", "18446744073709551615",
            r#"{"a": [1, 2.5, {"b": null}], "c": {"d": [[], {}], "e": false}}"#,
        ] {
            let v: serde_json::Value = serde_json::from_str(text).unwrap();
            let mapped = jet_serde::json(v.clone());
            assert_eq!(mapped, Json::parse(&v.to_string()).unwrap());
            assert_eq!(jet_serde::value(&mapped), serde_json::from_str::<serde_json::Value>(&mapped.to_string()).unwrap());
        }
    }
}
