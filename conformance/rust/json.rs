//! Checks Json, the Rust runtime's own JSON values, reader and writer. The conformance cases and
//! the fuzzer (fuzz/rust, against serde_json) cover the reader; this covers the rest of its API.
use jet_lang_runtime::{Json, Object, Program};

/// What failed, one line for each.
pub fn check() -> Vec<String> {
    let mut failed = Vec::new();
    macro_rules! check {
        ($($x:expr),* $(,)?) => {$(
            if !$x {
                failed.push(format!("json.rs:{}: {}", line!(), stringify!($x)));
            }
        )*};
    }
    let parse = |text: &str| Json::parse(text).unwrap();
    let error = |text: &str| Json::parse(text).map_or_else(|e| e.to_string(), |v| format!("read {v}"));
    let rejects = |text: &str| Json::parse(text).is_err();
    let again = |text: &str| parse(text).to_string();

    // Making values and reading them
    let order = Json::object([("sku", "A-1".into()), ("tags", vec!["x", "y"].into()), ("at", Json::object([("x", 1.into()), ("y", 2.5.into())]))]);
    check!(
        order.to_string() == r#"{"sku":"A-1","tags":["x","y"],"at":{"x":1,"y":2.5}}"#,
        order["sku"].as_str() == Some("A-1") && order["at"]["y"].as_f64() == Some(2.5) && order["tags"][1].as_str() == Some("y"),
        order["nope"].is_null() && order["tags"][2].is_null() && order["sku"]["x"].is_null() && order.get("nope").is_none(),
        Json::default().is_null() && Json::from(None::<bool>).is_null() && Json::from(Some(true)).as_bool() == Some(true),
        Json::from(3.0).as_i64() == Some(3) && Json::from(3).as_f64() == Some(3.0) && Json::from(3.5).as_i64().is_none(),
        Json::from("3").as_f64().is_none() && Json::from(1).as_bool().is_none() && Json::from(1).as_str().is_none() && Json::from(1).as_array().is_none(),
        matches!(Json::from(u64::MAX), Json::Double(_)) && matches!(Json::from(7usize), Json::Int(7)),
        "[1]".parse::<Json>() == Ok(vec![1].into()),
    );

    // Comparing
    check!(
        Json::from(3) == Json::from(3.0) && Json::from(3) != Json::from("3") && Json::Null != Json::from(false),
        parse(r#"{"a":1,"b":[true]}"#) == parse(r#"{"b":[true],"a":1.0}"#),
        parse(r#"{"a":1}"#) != parse(r#"{"b":1}"#) && parse("[1]") != parse("[1,2]"),
    );

    // Objects keep their order; big ones are indexed and must behave as small ones.
    for n in [10, 16, 17, 1000] {
        let (mut o, mut text) = (Object::new(), String::from("{"));
        for i in 0..n {
            let key = format!("k{}", i * 7919 % n);
            check!(o.insert(key.as_str(), -1).is_none(), o.insert(key.as_str(), i) == Some((-1).into()));
            text += &format!("{}\"{key}\":-1,\"{key}\":{i}", if i > 0 { "," } else { "" });
        }
        text += "}";
        let read = parse(&text);
        check!(
            o.len() == n as usize && !o.is_empty() && Json::from(o.clone()) == read && o.to_string() == read.to_string(),
            o["k0"] == 0.into() && !o.contains_key("nope") && o["nope"].is_null() && o.keys().next().map(String::as_str) == Some("k0"),
            o.iter().map(|(k, _)| k.clone()).eq(o.clone().into_iter().map(|(k, _)| k)),
        );
        if let Some(v) = o.get_mut("k0") {
            *v = "changed".into();
        }
        check!(o["k0"].as_str() == Some("changed"));
    }

    // Numbers
    check!(
        again("9223372036854775807") == "9223372036854775807" && again("-9223372036854775808") == "-9223372036854775808",
        matches!(parse("9223372036854775808"), Json::Double(_)) && matches!(parse("1e2"), Json::Double(_)) && matches!(parse("-0"), Json::Int(0)),
        again("1.0") == "1.0" && again("-0.0") == "-0.0" && again("0.1") == "0.1" && again("1e23") == "1e23" && again("1E+2") == "100.0",
        again("1.7976931348623157e308") == "1.7976931348623157e308" && again("5e-324") == "5e-324" && again("1e-400") == "0.0",
        again("0.30000000000000004") == "0.30000000000000004" && again("9007199254740993.0") == "9007199254740992.0",
        Json::from(f64::NAN).to_string() == "null" && Json::from(f64::INFINITY).to_string() == "null",
    );
    for bad in ["1e999", "-1e999", "01", "-", "1.", ".5", "1e", "+1", "NaN", "0x1"] {
        check!(rejects(bad));
    }

    // Strings
    check!(
        parse(r#""\u00e6\ud83d\ude00\/\b\f\n\r\t\"\\""#).as_str() == Some("\u{e6}\u{1F600}/\u{8}\u{c}\n\r\t\"\\"),
        Json::from("\u{1}\u{1f}\"\\\n\r\t\0\u{e6}").to_string() == "\"\\u0001\\u001f\\\"\\\\\\n\\r\\t\\u0000\u{e6}\"",
    );
    for bad in ["\"a", "\"\\x\"", "\"\\", "\"\\u12\"", "\"\\ud800\"", "\"\\udc00\"", "\"\\ud800\\u0041\"", "\"\n\"", "\"\\\u{e6}\""] {
        check!(rejects(bad));
    }

    // Structure
    for bad in ["", " ", "[", "[1", "[1,]", "[1 2]", "{", "{a:1}", "{\"a\"}", "{\"a\":1,}", "tru", "nulll", "[] []", "'a'", "\u{feff}1"] {
        check!(rejects(bad));
    }
    let nested = |n: usize| format!("{}{}", "[".repeat(n), "]".repeat(n));
    check!(
        error("[1,") == "expected a value but found end of text at offset 3",
        error("{\"a\" 1}") == "expected ':' but found '1' at offset 5",
        error("[\u{e6}]") == "expected a value but found '\u{e6}' at offset 1",
        !rejects(&nested(512)) && rejects(&nested(513)),
    );

    // Inputs as text and as a value give the same, whatever their json holds.
    let program = Program::new(r#"{"jet":"0.1","inputs":{"j":"json"},"steps":{"a":"j","k":"j.keys()"},"outputs":["a","k"]}"#).unwrap();
    let many: Vec<String> = (0..40).map(|i| format!("\"k{}\":{i}", i % 39)).collect();
    for j in [r#"{"b":1,"a":[1.5,{"c":null}],"\u00e6":"\n"}"#, r#"{"a":1,"b":2,"a":3}"#, &format!("{{{}}}", many.join(","))] {
        let text = format!("{{\"j\":{j}}}");
        let (a, b) = (program.evaluate_text(&text).unwrap(), program.evaluate(&parse(&text)).unwrap());
        check!(a == b.to_string(), parse(&a)["a"] == parse(j));
    }
    failed
}
