// Rust implementations of every Jet operator and method.
//
// Each function tagged `// jet:op <id>` implements the overload with that id
// in spec/jet.spec.json. The generator checks that every overload has exactly
// one tagged function and calls it with the arguments in signature order:
//
//   bool -> bool   int -> i64   double -> f64 (ints are converted first)
//   string -> Str (use it as a &str)   list<T> -> List (iter() gives each V), or anything with
//   Elements, for an operator that visits its list once, in order
//   json, or T (any element, a record too) -> V
//   lazy operand -> &dyn Fn() -> R<value>
//   fn<T, R> -> Lambda, called with one element, borrowed
//   and &Work, for overloads that count work themselves ("work": "own")
//
// Tagged functions are pub(super) so the evaluator can call them.
// A function returns its value, or R<value> when it can fail (fail("...")).
// A list<double> can hold V::Int (an int list widened to double), so read its
// elements with x.num(). Untagged helpers are fine. Everything here is private
// to the runtime: the generator places this file inside `mod ops`.
// jet:ide-only:begin
#![allow(dead_code)]
use super::*;
// jet:ide-only:end

use std::collections::HashSet;

// ---------------------------------------------------------------- helpers

const MAX_EXACT: i64 = (1i64 << 53) - 1; // ints are exact only up to 2^53 on every runtime (JS numbers are doubles)

/// ints are 64-bit; anything beyond is an overflow.
fn checked(r: Option<i64>) -> R<i64> {
    match r {
        Some(v) => Ok(v),
        None => fail(msg::integer_overflow()),
    }
}

fn list(xs: Vec<V<'_>>) -> List<'_> {
    List::Own(Rc::new(xs))
}

fn s(text: impl Into<Rc<str>>) -> Str<'static> {
    Str::Own(text.into())
}

/// A lambda argument.
type Lambda<'f, 'a> = &'f (dyn Fn(&V<'a>) -> R<V<'a>> + 'f);

// ---------------------------------------------------------------- logic

// jet:op logical_or
pub(super) fn logical_or(a: bool, b: &dyn Fn() -> R<bool>) -> R<bool> {
    Ok(a || b()?)
}
// jet:op logical_and
pub(super) fn logical_and(a: bool, b: &dyn Fn() -> R<bool>) -> R<bool> {
    Ok(a && b()?)
}
// jet:op logical_not
pub(super) fn logical_not(a: bool) -> bool {
    !a
}

// ---------------------------------------------------------------- equality and order
// Rust compares strings byte by byte in UTF-8, which is code point order, as the spec requires.

// jet:op eq_bool
pub(super) fn eq_bool(a: bool, b: bool) -> bool {
    a == b
}
// jet:op eq_int
pub(super) fn eq_int(a: i64, b: i64) -> bool {
    a == b
}
// jet:op eq_double
pub(super) fn eq_double(a: f64, b: f64) -> bool {
    a == b
}
// jet:op eq_string
pub(super) fn eq_string(a: Str, b: Str) -> bool {
    a == b
}

// jet:op ne_bool
pub(super) fn ne_bool(a: bool, b: bool) -> bool {
    a != b
}
// jet:op ne_int
pub(super) fn ne_int(a: i64, b: i64) -> bool {
    a != b
}
// jet:op ne_double
pub(super) fn ne_double(a: f64, b: f64) -> bool {
    a != b
}
// jet:op ne_string
pub(super) fn ne_string(a: Str, b: Str) -> bool {
    a != b
}

// jet:op lt_int
pub(super) fn lt_int(a: i64, b: i64) -> bool {
    a < b
}
// jet:op lt_double
pub(super) fn lt_double(a: f64, b: f64) -> bool {
    a < b
}
// jet:op lt_string
pub(super) fn lt_string(a: Str, b: Str) -> bool {
    a < b
}

// jet:op le_int
pub(super) fn le_int(a: i64, b: i64) -> bool {
    a <= b
}
// jet:op le_double
pub(super) fn le_double(a: f64, b: f64) -> bool {
    a <= b
}
// jet:op le_string
pub(super) fn le_string(a: Str, b: Str) -> bool {
    a <= b
}

// jet:op gt_int
pub(super) fn gt_int(a: i64, b: i64) -> bool {
    a > b
}
// jet:op gt_double
pub(super) fn gt_double(a: f64, b: f64) -> bool {
    a > b
}
// jet:op gt_string
pub(super) fn gt_string(a: Str, b: Str) -> bool {
    a > b
}

// jet:op ge_int
pub(super) fn ge_int(a: i64, b: i64) -> bool {
    a >= b
}
// jet:op ge_double
pub(super) fn ge_double(a: f64, b: f64) -> bool {
    a >= b
}
// jet:op ge_string
pub(super) fn ge_string(a: Str, b: Str) -> bool {
    a >= b
}

// jet:op in_bool
pub(super) fn in_bool(x: bool, xs: List) -> bool {
    xs.iter().any(|y| y.bool() == x)
}
// jet:op in_int
pub(super) fn in_int(x: i64, xs: List) -> bool {
    xs.iter().any(|y| y.int() == x)
}
// jet:op in_double
pub(super) fn in_double(x: f64, xs: List) -> bool {
    xs.iter().any(|y| y.num() == x)
}
// jet:op in_string
pub(super) fn in_string(x: Str, xs: List) -> bool {
    xs.iter().any(|y| *y.text() == *x)
}

// ---------------------------------------------------------------- arithmetic

// jet:op add_int
pub(super) fn add_int(a: i64, b: i64) -> R<i64> {
    checked(a.checked_add(b))
}
// jet:op add_double
pub(super) fn add_double(a: f64, b: f64) -> f64 {
    a + b
}
// jet:op concat_string
pub(super) fn concat_string(a: Str, b: Str) -> Str<'static> {
    s([&*a, &*b].concat())
}
// jet:op concat_list
pub(super) fn concat_list<'a>(a: List<'a>, b: List<'a>) -> List<'a> {
    list(a.iter().chain(b.iter()).collect())
}

// jet:op sub_int
pub(super) fn sub_int(a: i64, b: i64) -> R<i64> {
    checked(a.checked_sub(b))
}
// jet:op sub_double
pub(super) fn sub_double(a: f64, b: f64) -> f64 {
    a - b
}

// jet:op mul_int
pub(super) fn mul_int(a: i64, b: i64) -> R<i64> {
    checked(a.checked_mul(b))
}
// jet:op mul_double
pub(super) fn mul_double(a: f64, b: f64) -> f64 {
    a * b
}

// jet:op div_int
pub(super) fn div_int(a: i64, b: i64) -> R<i64> {
    if b == 0 {
        return fail(msg::division_by_zero());
    }
    checked(a.checked_div(b)) // Rust division truncates toward zero, as Jet's does
}

// jet:op div_double
pub(super) fn div_double(a: f64, b: f64) -> f64 {
    a / b // IEEE: x / 0 is +-inf, 0 / 0 is nan
}

// jet:op mod_int
pub(super) fn mod_int(a: i64, b: i64) -> R<i64> {
    if b == 0 {
        return fail(msg::modulo_by_zero());
    }
    Ok(if b == -1 { 0 } else { a % b }) // sign follows a; i64::MIN % -1 would overflow
}

// jet:op mod_double
pub(super) fn mod_double(a: f64, b: f64) -> f64 {
    a % b // fmod: x % 0 and inf % x are nan
}

// jet:op neg_int
pub(super) fn neg_int(a: i64) -> R<i64> {
    checked(a.checked_neg())
}
// jet:op neg_double
pub(super) fn neg_double(a: f64) -> f64 {
    -a
}

// ---------------------------------------------------------------- lists

// jet:op index
pub(super) fn index(xs: List, i: i64) -> R<V> {
    if i < 0 || i >= xs.len() as i64 {
        return fail(msg::index_out_of_range(i, xs.len()));
    }
    Ok(xs.get(i as usize))
}

// jet:op size
pub(super) fn size(xs: List) -> i64 {
    xs.len() as i64
}

/// [`size`] of elements that aren't in a list.
pub(super) fn size_of<'a>(xs: impl Elements<'a>) -> R<i64> {
    let mut n = 0;
    xs.each(&mut |_| {
        n += 1;
        Ok(())
    })?;
    Ok(n)
}

// jet:op sum_int
pub(super) fn sum_int<'a>(xs: impl Elements<'a>) -> R<i64> {
    let mut s = 0i64;
    xs.each(&mut |x| {
        s = add_int(s, x.int())?;
        Ok(())
    })?;
    Ok(s)
}

// jet:op sum_double
pub(super) fn sum_double<'a>(xs: impl Elements<'a>) -> R<f64> {
    let mut s = 0.0;
    xs.each(&mut |x| {
        s += x.num(); // plain left-to-right addition, like every other runtime
        Ok(())
    })?;
    Ok(s)
}

// jet:op map
pub(super) fn map<'a>(xs: List<'a>, f: Lambda<'_, 'a>) -> R<List<'a>> {
    let mut out = Vec::with_capacity(xs.len());
    for x in xs.iter() {
        out.push(f(&x)?);
    }
    Ok(list(out))
}

// jet:op filter
pub(super) fn filter<'a>(xs: List<'a>, f: Lambda<'_, 'a>) -> R<List<'a>> {
    let mut out = Vec::new();
    for x in xs.iter() {
        if f(&x)?.bool() {
            out.push(x);
        }
    }
    Ok(list(out))
}

// jet:op all
pub(super) fn all<'a>(xs: List<'a>, f: Lambda<'_, 'a>) -> R<bool> {
    for x in xs.iter() {
        if !f(&x)?.bool() {
            return Ok(false);
        }
    }
    Ok(true)
}

// jet:op any
pub(super) fn any<'a>(xs: List<'a>, f: Lambda<'_, 'a>) -> R<bool> {
    for x in xs.iter() {
        if f(&x)?.bool() {
            return Ok(true);
        }
    }
    Ok(false)
}

// ---------------------------------------------------------------- list helpers

fn non_empty(xs: &List, what: &str) -> R<()> {
    if xs.is_empty() {
        return fail(msg::empty_list(what));
    }
    Ok(())
}

fn count_ok(n: i64, what: &str) -> R<usize> {
    if n < 0 {
        return fail(msg::negative_count(what, n));
    }
    Ok(usize::try_from(n).unwrap_or(usize::MAX))
}

/// Sort order: numbers ascending with NaN last, strings by code point.
fn ascending(a: &V, b: &V) -> std::cmp::Ordering {
    use std::cmp::Ordering;
    match (a, b) {
        (V::Str(_) | V::Text(_), _) => a.text().cmp(b.text()),
        (V::Int(x), V::Int(y)) => x.cmp(y),
        _ => {
            let (p, q) = (a.num(), b.num());
            match (p.is_nan(), q.is_nan()) {
                (true, true) => Ordering::Equal,
                (true, false) => Ordering::Greater,
                (false, true) => Ordering::Less,
                _ => p.partial_cmp(&q).unwrap_or(Ordering::Equal),
            }
        }
    }
}

/// A stable sort.
fn stable_sort(mut xs: Vec<V<'_>>) -> List<'_> {
    xs.sort_by(ascending);
    list(xs)
}

/// Keeps the first of equal values; 0.0 equals -0.0 and every NaN equals every other NaN.
fn unique<'a>(xs: impl Iterator<Item = V<'a>>) -> List<'a> {
    #[derive(PartialEq, Eq, Hash)]
    enum Key<'a> {
        B(bool),
        I(i64),
        D(u64),
        S(Str<'a>),
    }
    let mut seen = HashSet::new();
    let mut out = Vec::new();
    for x in xs {
        let key = match &x {
            V::Bool(b) => Key::B(*b),
            V::Int(i) => Key::I(*i),
            V::Double(d) if d.is_nan() => Key::D(f64::NAN.to_bits()),
            V::Double(d) => Key::D(if *d == 0.0 { 0 } else { d.to_bits() }),
            V::Str(_) | V::Text(_) => Key::S(x.clone().into_str()),
            _ => unreachable!("distinct() of a non-primitive"),
        };
        if seen.insert(key) {
            out.push(x);
        }
    }
    list(out)
}

/// The element that wins from all others, or an error if there are none.
fn extreme<'a, T: Copy>(xs: impl Elements<'a>, what: &str, get: impl Fn(&V<'a>) -> T, pick: impl Fn(T, T) -> T) -> R<T> {
    let mut m = None;
    xs.each(&mut |x| {
        let x = get(&x);
        m = Some(m.map_or(x, |m| pick(m, x)));
        Ok(())
    })?;
    m.map_or_else(|| fail(msg::empty_list(what)), Ok)
}

/// Visits the elements and returns how many there are, for an average: an error if there are none.
fn averaged<'a>(xs: impl Elements<'a>, mut add: impl FnMut(&V<'a>) -> R<()>) -> R<f64> {
    let mut n = 0i64;
    xs.each(&mut |x| {
        n += 1;
        add(&x)
    })?;
    if n == 0 {
        return fail(msg::empty_list("avg()"));
    }
    Ok(n as f64)
}

// jet:op count
pub(super) fn count<'a>(xs: impl Elements<'a>, f: Lambda<'_, 'a>) -> R<i64> {
    let mut n = 0;
    xs.each(&mut |x| {
        n += i64::from(f(&x)?.bool());
        Ok(())
    })?;
    Ok(n)
}

// jet:op first
pub(super) fn first(xs: List) -> R<V> {
    non_empty(&xs, "first()")?;
    Ok(xs.get(0))
}
// jet:op last
pub(super) fn last(xs: List) -> R<V> {
    non_empty(&xs, "last()")?;
    Ok(xs.get(xs.len() - 1))
}
// jet:op reverse
pub(super) fn reverse(xs: List) -> List {
    list(xs.iter().rev().collect())
}
// jet:op take
pub(super) fn take(xs: List, n: i64) -> R<List> {
    Ok(list(xs.iter().take(count_ok(n, "take()")?).collect()))
}
// jet:op skip
pub(super) fn skip(xs: List, n: i64) -> R<List> {
    Ok(list(xs.iter().skip(count_ok(n, "skip()")?).collect()))
}

// jet:op sort_int
pub(super) fn sort_int(xs: List) -> List {
    stable_sort(xs.iter().collect())
}
// jet:op sort_double
pub(super) fn sort_double(xs: List) -> List {
    stable_sort(xs.iter().map(|x| V::Double(x.num())).collect())
}
// jet:op sort_string
pub(super) fn sort_string(xs: List) -> List {
    stable_sort(xs.iter().collect())
}

// jet:op sort_by
pub(super) fn sort_by<'a>(xs: List<'a>, f: Lambda<'_, 'a>, work: &Work) -> R<List<'a>> {
    let mut keyed = Vec::with_capacity(xs.len());
    for x in xs.iter() {
        let key = f(&x)?;
        if let V::Str(_) | V::Text(_) = key {
            work.spend(Work::of(key.text()))?;
        }
        keyed.push((key, x));
    }
    // Ints among doubles compare as doubles, all of them: with some exact, there would be no one order.
    if keyed.iter().any(|(k, _)| matches!(k, V::Double(_))) {
        for (k, _) in &mut keyed {
            *k = V::Double(k.num());
        }
    }
    keyed.sort_by(|a, b| ascending(&a.0, &b.0));
    Ok(list(keyed.into_iter().map(|(_, x)| x).collect()))
}

// jet:op distinct_bool
pub(super) fn distinct_bool(xs: List) -> List {
    unique(xs.iter())
}
// jet:op distinct_int
pub(super) fn distinct_int(xs: List) -> List {
    unique(xs.iter())
}
// jet:op distinct_double
pub(super) fn distinct_double(xs: List) -> List {
    unique(xs.iter().map(|x| V::Double(x.num())))
}
// jet:op distinct_string
pub(super) fn distinct_string(xs: List) -> List {
    unique(xs.iter())
}

// jet:op avg_int
pub(super) fn avg_int<'a>(xs: impl Elements<'a>) -> R<f64> {
    let mut s = 0;
    let n = averaged(xs, |x| {
        s = add_int(s, x.int())?;
        Ok(())
    })?;
    Ok(s as f64 / n)
}
// jet:op avg_double
pub(super) fn avg_double<'a>(xs: impl Elements<'a>) -> R<f64> {
    let mut s = 0.0;
    let n = averaged(xs, |x| {
        s += x.num();
        Ok(())
    })?;
    Ok(s / n)
}

// jet:op min_list_int
pub(super) fn min_list_int<'a>(xs: impl Elements<'a>) -> R<i64> {
    extreme(xs, "min()", V::int, i64::min)
}
// jet:op min_list_double
pub(super) fn min_list_double<'a>(xs: impl Elements<'a>) -> R<f64> {
    extreme(xs, "min()", V::num, min2)
}
// jet:op max_list_int
pub(super) fn max_list_int<'a>(xs: impl Elements<'a>) -> R<i64> {
    extreme(xs, "max()", V::int, i64::max)
}
// jet:op max_list_double
pub(super) fn max_list_double<'a>(xs: impl Elements<'a>) -> R<f64> {
    extreme(xs, "max()", V::num, max2)
}

// jet:op join
pub(super) fn join(xs: List, sep: Str, work: &Work) -> R<Str<'static>> {
    work.spend(xs.len() as i64 * Work::of(&sep))?;
    join_each(xs, &sep, &|x, out| {
        out.push_str(x.text());
        Ok(())
    })
}

/// The texts that `add` appends for each element, with `sep` in between.
pub(super) fn join_each<'a>(xs: impl Elements<'a>, sep: &str, add: &dyn Fn(&V<'a>, &mut String) -> R<()>) -> R<Str<'static>> {
    let mut out = String::new();
    let mut first = true;
    xs.each(&mut |x| {
        if !std::mem::take(&mut first) {
            out.push_str(sep);
        }
        add(&x, &mut out)
    })?;
    Ok(s(out))
}

// ---------------------------------------------------------------- strings
// Positions and lengths count Unicode code points (Rust chars), not bytes.

fn is_space(c: char) -> bool {
    matches!(c, ' ' | '\t' | '\n' | '\r' | '\x0C' | '\x0B')
}

// jet:op length
pub(super) fn length(s: Str) -> i64 {
    s.chars().count() as i64
}
/// A changed copy of a text.
fn ascii(text: &str, change: fn(&mut str)) -> Str<'static> {
    let mut copy: Rc<str> = text.into();
    if let Some(copy) = Rc::get_mut(&mut copy) {
        change(copy);
    }
    Str::Own(copy)
}

// jet:op upper
pub(super) fn upper(text: Str) -> Str<'static> {
    ascii(&text, str::make_ascii_uppercase) // ASCII only, like every runtime
}
// jet:op lower
pub(super) fn lower(text: Str) -> Str<'static> {
    ascii(&text, str::make_ascii_lowercase)
}
// jet:op trim
pub(super) fn trim(text: Str) -> Str {
    let start = text.len() - text.trim_start_matches(is_space).len();
    let end = text.trim_end_matches(is_space).len();
    text.part(start.min(end)..end)
}
/// Counts looking for a text in another, on top of reading both.
fn search(text: &str, part: &str, work: &Work) -> R<()> {
    work.spend(Work::of(text) * Work::of(part))
}

// jet:op contains
pub(super) fn contains(text: Str, part: Str, work: &Work) -> R<bool> {
    search(&text, &part, work)?;
    Ok(text.contains(&*part))
}
// jet:op starts_with
pub(super) fn starts_with(text: Str, prefix: Str) -> bool {
    text.starts_with(&*prefix)
}
// jet:op ends_with
pub(super) fn ends_with(text: Str, suffix: Str) -> bool {
    text.ends_with(&*suffix)
}
// jet:op index_of
pub(super) fn index_of(text: Str, part: Str, work: &Work) -> R<i64> {
    search(&text, &part, work)?;
    Ok(match text.find(&*part) {
        Some(i) => text[..i].chars().count() as i64,
        None => -1,
    })
}

// jet:op substring_from
pub(super) fn substring_from(text: Str, start: i64) -> R<Str> {
    let end = length(text.clone());
    substring(text, start, end)
}

// jet:op substring
pub(super) fn substring(text: Str, start: i64, end: i64) -> R<Str> {
    let n = length(text.clone());
    if start < 0 || end > n || start > end {
        return fail(msg::substring_range(start, end, n));
    }
    // The byte where character `n` of `t` starts.
    let byte = |t: &str, n: i64| t.char_indices().nth(n as usize).map_or(t.len(), |(i, _)| i);
    let from = byte(&text, start);
    let to = from + byte(&text[from..], end - start);
    Ok(text.part(from..to))
}

// jet:op replace
pub(super) fn replace(text: Str, from: Str, to: Str, work: &Work) -> R<Str<'static>> {
    if from.is_empty() {
        return fail(msg::empty_search());
    }
    search(&text, &from, work)?;
    work.spend(text.matches(&*from).count() as i64 * (1 + Work::of(&to)))?;
    Ok(s(text.replace(&*from, &to)))
}

// jet:op split
pub(super) fn split<'a>(text: Str<'a>, sep: Str, work: &Work) -> R<List<'a>> {
    search(&text, &sep, work)?;
    let mut out = Vec::new();
    let mut start = 0;
    if sep.is_empty() {
        for c in text.chars() {
            out.push(text.part(start..start + c.len_utf8()).into());
            start += c.len_utf8();
        }
        return work.items(list(out));
    }
    for part in text.split(&*sep) {
        out.push(text.part(start..start + part.len()).into());
        start += part.len() + sep.len();
    }
    work.items(list(out))
}

// ---------------------------------------------------------------- dates
// Times are Unix seconds (int), always read in UTC. Dates use the proleptic Gregorian
// calendar, years 0000-9999. Conversions follow Howard Hinnant's days_from_civil.

const DAY: i64 = 86400;
const MIN_TIME: i64 = -62167219200; // 0000-01-01T00:00:00Z
const MAX_TIME: i64 = 253402300799; // 9999-12-31T23:59:59Z

fn is_leap(y: i64) -> bool {
    y % 4 == 0 && (y % 100 != 0 || y % 400 == 0)
}

fn month_days(y: i64, m: i64) -> i64 {
    [31, if is_leap(y) { 29 } else { 28 }, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31][(m - 1) as usize]
}

fn days_from_civil(y: i64, m: i64, d: i64) -> i64 {
    let y = if m <= 2 { y - 1 } else { y };
    let era = y.div_euclid(400);
    let yoe = y - era * 400;
    let doy = (153 * (m + if m > 2 { -3 } else { 9 }) + 2) / 5 + d - 1;
    let doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    era * 146097 + doe - 719468
}

fn civil_from_days(z: i64) -> (i64, i64, i64) {
    let z = z + 719468;
    let era = z.div_euclid(146097);
    let doe = z - era * 146097;
    let yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    let doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    let mp = (5 * doy + 2) / 153;
    let d = doy - (153 * mp + 2) / 5 + 1;
    let m = if mp < 10 { mp + 3 } else { mp - 9 };
    (yoe + era * 400 + if m <= 2 { 1 } else { 0 }, m, d)
}

fn civil(t: i64, what: &str) -> R<(i64, i64, i64)> {
    if !(MIN_TIME..=MAX_TIME).contains(&t) {
        return fail(msg::time_range(what, t));
    }
    Ok(civil_from_days(t.div_euclid(DAY)))
}

/// Date and time fields (year, month, day, hour, minute, second) and the zone: (sign, hours, minutes).
type IsoParts = ([i64; 6], Option<(i64, i64, i64)>);

/// Reads "YYYY-MM-DD", optionally followed by "THH:MM", ":SS", ".fraction" and "Z" or "+HH:MM".
/// Returns the fields and the zone offset in seconds, or None if the text doesn't have that shape.
fn parse_iso(text: &str) -> Option<IsoParts> {
    let b = text.as_bytes();
    let mut i = 0;
    let num = |i: &mut usize, n: usize| -> Option<i64> {
        let part = b.get(*i..*i + n)?;
        if !part.iter().all(u8::is_ascii_digit) {
            return None;
        }
        *i += n;
        std::str::from_utf8(part).ok()?.parse().ok()
    };
    let lit = |i: &mut usize, c: u8| -> Option<()> {
        if b.get(*i) == Some(&c) {
            *i += 1;
            Some(())
        } else {
            None
        }
    };
    let mut f = [0i64; 6];
    f[0] = num(&mut i, 4)?;
    lit(&mut i, b'-')?;
    f[1] = num(&mut i, 2)?;
    lit(&mut i, b'-')?;
    f[2] = num(&mut i, 2)?;
    let mut zone = None;
    if i < b.len() {
        if b[i] != b'T' && b[i] != b' ' {
            return None;
        }
        i += 1;
        f[3] = num(&mut i, 2)?;
        lit(&mut i, b':')?;
        f[4] = num(&mut i, 2)?;
        if lit(&mut i, b':').is_some() {
            f[5] = num(&mut i, 2)?;
            if lit(&mut i, b'.').is_some() {
                let start = i;
                while i < b.len() && b[i].is_ascii_digit() {
                    i += 1;
                }
                if i == start {
                    return None;
                }
            }
        }
        if lit(&mut i, b'Z').is_some() {
            zone = Some((1, 0, 0));
        } else if i < b.len() && (b[i] == b'+' || b[i] == b'-') {
            let sign = if b[i] == b'-' { -1 } else { 1 };
            i += 1;
            let oh = num(&mut i, 2)?;
            lit(&mut i, b':')?;
            let om = num(&mut i, 2)?;
            zone = Some((sign, oh, om));
        }
    }
    if i != b.len() {
        return None;
    }
    Some((f, zone))
}

fn pad(n: i64, w: usize) -> String {
    format!("{n:0w$}")
}

// jet:op time_of_string
pub(super) fn time_of_string(text: Str) -> R<i64> {
    let bad = || fail(msg::invalid_time(&text));
    let Some(([y, mo, d, h, mi, sec], zone)) = parse_iso(&text) else { return bad() };
    if !(1..=12).contains(&mo) || d < 1 || d > month_days(y, mo) || h > 23 || mi > 59 || sec > 59 {
        return bad();
    }
    let mut offset = 0;
    if let Some((sign, oh, om)) = zone {
        if oh > 23 || om > 59 {
            return bad();
        }
        offset = sign * (oh * 3600 + om * 60);
    }
    Ok(days_from_civil(y, mo, d) * DAY + h * 3600 + mi * 60 + sec - offset)
}

// jet:op date_of_time
pub(super) fn date_of_time(t: i64) -> R<Str<'static>> {
    let (y, m, d) = civil(t, "date()")?;
    Ok(s(format!("{}-{}-{}", pad(y, 4), pad(m, 2), pad(d, 2))))
}

// jet:op datetime_of_time
pub(super) fn datetime_of_time(t: i64) -> R<Str<'static>> {
    let sec = t.rem_euclid(DAY);
    let date = date_of_time(t)?;
    Ok(s(format!("{date}T{}:{}:{}Z", pad(sec / 3600, 2), pad(sec / 60 % 60, 2), pad(sec % 60, 2))))
}

// jet:op year
pub(super) fn year(t: i64) -> R<i64> {
    Ok(civil(t, "year()")?.0)
}
// jet:op month
pub(super) fn month(t: i64) -> R<i64> {
    Ok(civil(t, "month()")?.1)
}
// jet:op day
pub(super) fn day(t: i64) -> R<i64> {
    Ok(civil(t, "day()")?.2)
}
// jet:op hour
pub(super) fn hour(t: i64) -> i64 {
    t.rem_euclid(DAY) / 3600
}
// jet:op minute
pub(super) fn minute(t: i64) -> i64 {
    t.rem_euclid(3600) / 60
}
// jet:op second
pub(super) fn second(t: i64) -> i64 {
    t.rem_euclid(60)
}
// jet:op weekday
pub(super) fn weekday(t: i64) -> i64 {
    (t.div_euclid(DAY) + 3).rem_euclid(7) + 1 // 1970-01-01 was a Thursday
}
// jet:op add_days
pub(super) fn add_days(t: i64, n: i64) -> R<i64> {
    add_int(t, mul_int(n, DAY)?)
}

// jet:op add_months
pub(super) fn add_months(t: i64, n: i64) -> R<i64> {
    let (y, m, d) = civil(t, "add_months()")?;
    let out_of_range = || fail(msg::add_months_range());
    let Some(total) = (y * 12 + (m - 1)).checked_add(n) else { return out_of_range() };
    let (ny, nm) = (total.div_euclid(12), total.rem_euclid(12) + 1);
    if !(0..=9999).contains(&ny) {
        return out_of_range();
    }
    Ok(days_from_civil(ny, nm, d.min(month_days(ny, nm))) * DAY + t.rem_euclid(DAY))
}

// jet:op days_between
pub(super) fn days_between(a: i64, b: i64) -> i64 {
    b.div_euclid(DAY) - a.div_euclid(DAY)
}

// ---------------------------------------------------------------- json

fn kind(j: &V) -> &'static str {
    match j {
        V::Null => "null",
        V::Bool(_) => "boolean",
        V::Int(_) | V::Double(_) => "number",
        V::Str(_) | V::Text(_) => "string",
        V::In(_) | V::List(_) | V::Const(_) => "array",
        V::InRec(_) | V::Rec(_) | V::InObj(_) | V::Obj(_) => "object",
    }
}

// jet:op json_at
pub(super) fn json_at(j: V, i: i64) -> R<V> {
    match &j {
        V::Null => fail_missing(msg::json_index_null(i)),
        V::In(_) | V::List(_) | V::Const(_) => {
            let xs = j.into_list();
            if i < 0 || i >= xs.len() as i64 {
                return fail_missing(msg::index_out_of_range(i, xs.len()));
            }
            Ok(xs.get(i as usize))
        }
        _ => fail(msg::json_index_type(i, kind(&j))),
    }
}

// jet:op json_key
pub(super) fn json_key<'a>(j: V<'a>, k: Str) -> R<V<'a>> {
    match j.find(&k) {
        Some(v) => Ok(v),
        None if matches!(j, V::Null) => fail_missing(msg::json_member_null(k)),
        None if j.members().is_some() => fail_missing(msg::json_no_key(k)),
        None => fail(msg::json_member_type(k, kind(&j))),
    }
}

// jet:op size_json
pub(super) fn size_json(j: V) -> R<i64> {
    match (&j, j.members()) {
        (_, Some(n)) => Ok(n as i64),
        (V::In(_) | V::List(_) | V::Const(_), _) => Ok(size(j.into_list())),
        _ => fail(msg::json_size_type(kind(&j))),
    }
}

// jet:op json_get
pub(super) fn json_get<'a>(j: V<'a>, k: Str) -> R<V<'a>> {
    match j.members() {
        Some(_) => Ok(j.find(&k).unwrap_or(V::Null)),
        None => fail(msg::json_get_type(k, kind(&j))),
    }
}

// jet:op json_has
pub(super) fn json_has(j: V, k: Str) -> bool {
    j.find(&k).is_some()
}

// jet:op json_keys
pub(super) fn json_keys<'a>(j: V<'a>, work: &Work) -> R<List<'a>> {
    let Some(n) = j.members() else { return fail(msg::json_keys_type(kind(&j))) };
    work.spend(n as i64)?;
    let mut keys = (0..n).map(|i| work.text(j.member(i).0)).collect::<R<Vec<Str>>>()?;
    keys.sort();
    Ok(list(keys.into_iter().map(V::from).collect()))
}

// jet:op json_is_null
pub(super) fn json_is_null(j: V) -> bool {
    matches!(j, V::Null)
}

// jet:op json_as_bool
pub(super) fn json_as_bool(j: V) -> R<bool> {
    match j {
        V::Bool(b) => Ok(b),
        _ => fail(msg::json_conversion("as_bool", kind(&j))),
    }
}

// jet:op json_as_int
pub(super) fn json_as_int(j: V) -> R<i64> {
    match j {
        V::Int(i) => Ok(i),
        V::Double(d) if whole_int(d) => Ok(d as i64), // whole numbers such as 3.0
        V::Double(d) => fail(msg::json_conversion("as_int", string_of_number(d))),
        _ => fail(msg::json_conversion("as_int", kind(&j))),
    }
}

// jet:op json_as_double
pub(super) fn json_as_double(j: V) -> R<f64> {
    match j {
        V::Int(_) | V::Double(_) => Ok(j.num()),
        _ => fail(msg::json_conversion("as_double", kind(&j))),
    }
}

// jet:op json_as_string
pub(super) fn json_as_string<'a>(j: V<'a>, work: &Work) -> R<Str<'a>> {
    match j {
        V::Str(_) | V::Text(_) => work.text(j.into_str()),
        _ => fail(msg::json_conversion("as_string", kind(&j))),
    }
}

// jet:op json_as_list
pub(super) fn json_as_list<'a>(j: V<'a>, work: &Work) -> R<List<'a>> {
    match j {
        V::In(_) | V::List(_) | V::Const(_) => work.items(j.into_list()),
        _ => fail(msg::json_conversion("as_list", kind(&j))),
    }
}

// ---------------------------------------------------------------- ?? (fallback)

/// The left json value, or None if it is null or missing (a missing-data failure from a json access).
fn present<'a>(left: &dyn Fn() -> R<V<'a>>) -> R<Option<V<'a>>> {
    match left() {
        Ok(V::Null) => Ok(None),
        Ok(v) => Ok(Some(v)),
        Err(e) if e.missing => Ok(None),
        Err(e) => Err(e),
    }
}

// jet:op coalesce_json
pub(super) fn coalesce_json<'a>(left: &dyn Fn() -> R<V<'a>>, right: &dyn Fn() -> R<V<'a>>) -> R<V<'a>> {
    match present(left)? {
        Some(v) => Ok(v),
        None => right(),
    }
}
// jet:op coalesce_bool
pub(super) fn coalesce_bool<'a>(left: &dyn Fn() -> R<V<'a>>, right: &dyn Fn() -> R<bool>) -> R<bool> {
    match present(left)? {
        Some(v) => json_as_bool(v),
        None => right(),
    }
}
// jet:op coalesce_int
pub(super) fn coalesce_int<'a>(left: &dyn Fn() -> R<V<'a>>, right: &dyn Fn() -> R<i64>) -> R<i64> {
    match present(left)? {
        Some(v) => json_as_int(v),
        None => right(),
    }
}
// jet:op coalesce_double
pub(super) fn coalesce_double<'a>(left: &dyn Fn() -> R<V<'a>>, right: &dyn Fn() -> R<f64>) -> R<f64> {
    match present(left)? {
        Some(v) => json_as_double(v),
        None => right(),
    }
}
// jet:op coalesce_string
pub(super) fn coalesce_string<'a>(left: &dyn Fn() -> R<V<'a>>, right: &dyn Fn() -> R<Str<'a>>, work: &Work) -> R<Str<'a>> {
    match present(left)? {
        Some(v) => json_as_string(v, work),
        None => work.text(right()?),
    }
}

// ---------------------------------------------------------------- math

/// A double that must become an int: finite and within the exact int range.
fn to_int(d: f64, what: &str) -> R<i64> {
    if !d.is_finite() || d.abs() > MAX_EXACT as f64 {
        return fail(msg::int_range(what, string_of_number(d)));
    }
    Ok(d as i64)
}

/// Round half away from zero: round(2.5) = 3, round(-2.5) = -3.
fn round_half_away(x: f64) -> f64 {
    x.round()
}

fn min2(a: f64, b: f64) -> f64 {
    if a.is_nan() || b.is_nan() {
        f64::NAN
    } else if b < a {
        b
    } else {
        a
    }
}

fn max2(a: f64, b: f64) -> f64 {
    if a.is_nan() || b.is_nan() {
        f64::NAN
    } else if b > a {
        b
    } else {
        a
    }
}

// jet:op abs_int
pub(super) fn abs_int(a: i64) -> R<i64> {
    checked(a.checked_abs())
}
// jet:op abs_double
pub(super) fn abs_double(a: f64) -> f64 {
    a.abs()
}

// jet:op min_int
pub(super) fn min_int(a: i64, b: i64) -> i64 {
    a.min(b)
}
// jet:op min_double
pub(super) fn min_double(a: f64, b: f64) -> f64 {
    min2(a, b)
}
// jet:op max_int
pub(super) fn max_int(a: i64, b: i64) -> i64 {
    a.max(b)
}
// jet:op max_double
pub(super) fn max_double(a: f64, b: f64) -> f64 {
    max2(a, b)
}

// jet:op clamp_int
pub(super) fn clamp_int(x: i64, lo: i64, hi: i64) -> R<i64> {
    if lo > hi {
        return fail(msg::clamp_range(lo, hi));
    }
    Ok(x.max(lo).min(hi))
}

// jet:op clamp_double
pub(super) fn clamp_double(x: f64, lo: f64, hi: f64) -> R<f64> {
    if lo > hi {
        return fail(msg::clamp_range(string_of_number(lo), string_of_number(hi)));
    }
    Ok(min2(max2(x, lo), hi))
}

// jet:op floor_to_int
pub(super) fn floor_to_int(x: f64) -> R<i64> {
    to_int(x.floor(), "floor")
}
// jet:op ceil_to_int
pub(super) fn ceil_to_int(x: f64) -> R<i64> {
    to_int(x.ceil(), "ceil")
}
// jet:op round_to_int
pub(super) fn round_to_int(x: f64) -> R<i64> {
    to_int(round_half_away(x), "round")
}

// jet:op round_digits
pub(super) fn round_digits(x: f64, n: i64) -> R<f64> {
    if !(-15..=15).contains(&n) {
        return fail(msg::round_places(n));
    }
    let f = 10f64.powi(n.abs() as i32);
    let r = if n >= 0 { round_half_away(x * f) / f } else { round_half_away(x / f) * f };
    Ok(if r == 0.0 { 0.0 } else { r })
}

// jet:op pow_int
pub(super) fn pow_int(a: i64, b: i64) -> R<i64> {
    if b < 0 {
        return fail(msg::pow_exponent(b, a));
    }
    let (mut r, mut base, mut e) = (1i64, a, b);
    while e > 0 {
        if e % 2 == 1 {
            r = mul_int(r, base)?;
        }
        if e > 1 {
            base = mul_int(base, base)?;
        }
        e /= 2;
    }
    Ok(r)
}

// jet:op pow_double
pub(super) fn pow_double(a: f64, b: f64) -> f64 {
    // As in JavaScript: a nan exponent, or 1 to an infinite power, is nan (C's pow gives 1).
    if b.is_nan() || (a.abs() == 1.0 && b.is_infinite()) {
        return f64::NAN;
    }
    a.powf(b)
}

// jet:op sqrt_double
pub(super) fn sqrt_double(a: f64) -> R<f64> {
    if a < 0.0 {
        return fail(msg::sqrt_negative(string_of_number(a)));
    }
    Ok(a.sqrt())
}

// ---------------------------------------------------------------- conversions

/// [+-]?[0-9]+
fn int_text(t: &str) -> bool {
    let digits = t.strip_prefix(['+', '-']).unwrap_or(t);
    !digits.is_empty() && digits.bytes().all(|c| c.is_ascii_digit())
}

/// [+-]?([0-9]+\.?[0-9]*|\.[0-9]+)([eE][+-]?[0-9]+)?
fn double_text(t: &str) -> bool {
    let t = t.strip_prefix(['+', '-']).unwrap_or(t);
    let (mantissa, exp) = match t.find(['e', 'E']) {
        Some(i) => (&t[..i], Some(&t[i + 1..])),
        None => (t, None),
    };
    let (whole, frac) = mantissa.split_once('.').unwrap_or((mantissa, ""));
    let digits = |x: &str| x.bytes().all(|c| c.is_ascii_digit());
    let mantissa_ok = digits(whole) && digits(frac) && !(whole.is_empty() && frac.is_empty());
    let exp_ok = exp.map_or(true, int_text);
    mantissa_ok && exp_ok
}

// jet:op int_of_int
pub(super) fn int_of_int(a: i64) -> i64 {
    a
}
// jet:op int_of_double
pub(super) fn int_of_double(d: f64) -> R<i64> {
    to_int(d.trunc(), "int")
}

// jet:op int_of_string
pub(super) fn int_of_string(text: Str) -> R<i64> {
    if !int_text(&text) {
        return fail(msg::not_an_integer(text));
    }
    match text.parse::<i64>() {
        Ok(v) if (-MAX_EXACT..=MAX_EXACT).contains(&v) => Ok(v),
        _ => fail(msg::integer_text_range(text)),
    }
}

// jet:op double_of_double
pub(super) fn double_of_double(d: f64) -> f64 {
    d
}

// jet:op double_of_string
pub(super) fn double_of_string(text: Str) -> R<f64> {
    if !double_text(&text) {
        return fail(msg::not_a_number(text));
    }
    match text.parse::<f64>() {
        Ok(v) if v.is_finite() => Ok(v),
        _ => fail(msg::number_text_range(text)),
    }
}

// jet:op string_of_bool
pub(super) fn string_of_bool(b: bool) -> Str<'static> {
    s(if b { "true" } else { "false" })
}
// jet:op string_of_int
pub(super) fn string_of_int(i: i64) -> Str<'static> {
    s(i.to_string())
}

// jet:op string_of_double
pub(super) fn string_of_double(d: f64) -> R<Str<'static>> {
    if !d.is_finite() {
        return fail(msg::string_not_finite(string_of_number(d)));
    }
    Ok(s(string_of_number(d)))
}

// jet:op string_of_string
pub(super) fn string_of_string(text: Str) -> Str {
    text
}
