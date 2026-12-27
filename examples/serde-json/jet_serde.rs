//! Maps Jet's `Json` to and from anything serde can handle, value by value. Copy this file into your app.
use jet_lang_runtime::{Json, Object};
use serde::{de::DeserializeOwned, Serialize};
use serde_json::Value;

/// A struct, map or `serde_json::Value` as Jet inputs.
pub fn to_jet(inputs: &impl Serialize) -> serde_json::Result<Json> {
    serde_json::to_value(inputs).map(json)
}

/// Jet outputs as a struct, map or `serde_json::Value`.
pub fn from_jet<T: DeserializeOwned>(outputs: Object) -> serde_json::Result<T> {
    serde_json::from_value(value(&Json::Object(outputs)))
}

pub fn json(v: Value) -> Json {
    match v {
        Value::Null => Json::Null,
        Value::Bool(b) => Json::Bool(b),
        Value::Number(n) => n.as_i64().map_or_else(|| n.as_f64().into(), Json::Int),
        Value::String(s) => Json::String(s),
        Value::Array(xs) => Json::Array(xs.into_iter().map(json).collect()),
        Value::Object(o) => Json::object(o.into_iter().map(|(k, x)| (k, json(x)))),
    }
}

pub fn value(v: &Json) -> Value {
    match v {
        Json::Null => Value::Null,
        Json::Bool(b) => (*b).into(),
        Json::Int(i) => (*i).into(),
        Json::Double(d) => (*d).into(),
        Json::String(s) => s.as_str().into(),
        Json::Array(xs) => xs.iter().map(value).collect(),
        Json::Object(o) => o.iter().map(|(k, x)| (k.to_string(), value(x))).collect(),
    }
}
