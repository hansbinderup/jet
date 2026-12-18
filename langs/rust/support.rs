// Shared helpers for the Rust runtime. Spliced into jet.rs by the generator.
// jet:ide-only:begin
use std::sync::Arc;
// jet:ide-only:end

/// Evaluation failed (invalid input, division by zero, index out of range, a host function failed, ...).
#[derive(Debug, Clone, PartialEq, Eq)]
pub struct JetRuntimeError {
    /// What went wrong, e.g. "division by zero".
    pub message: String,
}

impl std::fmt::Display for JetRuntimeError {
    fn fmt(&self, f: &mut std::fmt::Formatter<'_>) -> std::fmt::Result {
        f.write_str(&self.message)
    }
}

impl std::error::Error for JetRuntimeError {}

impl JetRuntimeError {
    /// An evaluation failure with a message. A host function may return one to fail with exactly this message.
    pub fn new(message: impl Into<String>) -> Self {
        JetRuntimeError { message: message.into() }
    }
}

/// An evaluation failure inside the runtime. `missing` marks missing data in a json access
/// chain (no such key, index out of range, null on the way), which `??` catches.
#[derive(Debug)]
struct Fail {
    msg: String,
    missing: bool,
}

type R<T> = Result<T, Fail>;

fn fail<T>(msg: impl Into<String>) -> R<T> {
    Err(Fail { msg: msg.into(), missing: false })
}

fn fail_missing<T>(msg: impl Into<String>) -> R<T> {
    Err(Fail { msg: msg.into(), missing: true })
}

type Str = Arc<str>;
type List = Arc<Vec<V>>;
type Obj = Arc<Vec<(Str, V)>>;

/// A runtime value. Records and json objects are both `Obj` (records keep their declared field
/// order); lists and json arrays are both `List`. A list<double> may hold `Int`s (an int list
/// widened to double), so read numbers with `num()`.
#[derive(Debug, Clone)]
enum V {
    Null,
    Bool(bool),
    Int(i64),
    Double(f64),
    Str(Str),
    List(List),
    Obj(Obj),
}

// The checker guarantees every value has its static type, so these never see the wrong variant.
impl V {
    fn bool(self) -> bool {
        match self {
            V::Bool(b) => b,
            _ => unreachable!("expected bool"),
        }
    }
    fn int(self) -> i64 {
        match self {
            V::Int(i) => i,
            _ => unreachable!("expected int"),
        }
    }
    fn num(self) -> f64 {
        match self {
            V::Int(i) => i as f64,
            V::Double(d) => d,
            _ => unreachable!("expected a number"),
        }
    }
    fn into_str(self) -> Str {
        match self {
            V::Str(s) => s,
            _ => unreachable!("expected string"),
        }
    }
    fn into_list(self) -> List {
        match self {
            V::List(xs) => xs,
            _ => unreachable!("expected list"),
        }
    }
}

impl From<bool> for V {
    fn from(b: bool) -> V {
        V::Bool(b)
    }
}
impl From<i64> for V {
    fn from(i: i64) -> V {
        V::Int(i)
    }
}
impl From<f64> for V {
    fn from(d: f64) -> V {
        V::Double(d)
    }
}
impl From<Str> for V {
    fn from(s: Str) -> V {
        V::Str(s)
    }
}
impl From<List> for V {
    fn from(xs: List) -> V {
        V::List(xs)
    }
}

/// An operator's result as a runtime value: ops return plain values or `R<value>`.
trait Ret {
    fn ret(self) -> R<V>;
}

macro_rules! ret_impls {
    ($($t:ty),*) => {$(
        impl Ret for $t {
            fn ret(self) -> R<V> { Ok(self.into()) }
        }
        impl Ret for R<$t> {
            fn ret(self) -> R<V> { self.map(Into::into) }
        }
    )*};
}
ret_impls!(bool, i64, f64, Str, List, V);

/// A double holding a whole number that fits in a 64-bit int.
fn whole_int(d: f64) -> bool {
    d.is_finite() && d.floor() == d && (-9223372036854775808.0..9223372036854775808.0).contains(&d)
}

/// Shortest text that reads back exactly, formatted like JavaScript (3.0 -> "3", 1e21 -> "1e+21").
fn string_of_number(d: f64) -> String {
    if d.is_nan() {
        return "NaN".into();
    }
    if d.is_infinite() {
        return if d > 0.0 { "Infinity".into() } else { "-Infinity".into() };
    }
    if d == 0.0 {
        return "0".into();
    }
    let sign = if d < 0.0 { "-" } else { "" };
    let text = format!("{:e}", d.abs()); // shortest round-trip, e.g. "1.5e-7"
    let (mantissa, exp) = text.split_once('e').unwrap_or((&text, "0"));
    let exp: i64 = exp.parse().unwrap_or(0);
    let digits: String = mantissa.chars().filter(|c| *c != '.').collect();
    let whole = mantissa.split('.').next().unwrap_or("").len() as i64;
    let digits = digits.trim_end_matches('0');
    let n = whole + exp; // value = 0.digits * 10^n
    let k = digits.len() as i64;
    let out = if k <= n && n <= 21 {
        format!("{}{}", digits, "0".repeat((n - k) as usize))
    } else if 0 < n && n <= 21 {
        format!("{}.{}", &digits[..n as usize], &digits[n as usize..])
    } else if -6 < n && n <= 0 {
        format!("0.{}{}", "0".repeat((-n) as usize), digits)
    } else {
        let x = n - 1;
        let rest = if k > 1 { format!(".{}", &digits[1..]) } else { String::new() };
        format!("{}{}e{}{}", &digits[..1], rest, if x >= 0 { "+" } else { "-" }, x.abs())
    };
    format!("{sign}{out}")
}
