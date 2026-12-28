// Shared helpers for the Rust runtime. Spliced into jet.rs by the generator.
// jet:ide-only:begin
use std::cell::Cell;
use std::rc::Rc;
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

type R<T> = Result<T, Box<Fail>>;

#[cold]
fn fail<T>(msg: impl Into<String>) -> R<T> {
    Err(Box::new(Fail { msg: msg.into(), missing: false }))
}

#[cold]
fn fail_missing<T>(msg: impl Into<String>) -> R<T> {
    Err(Box::new(Fail { msg: msg.into(), missing: true }))
}

// ------------------------------------------------------------------ work

const WORK_TEXT: i64 = @@WORK_TEXT@@; // characters that count as one

/// What an evaluation may still do (SPEC.md, "Work"), and what is counted for each kind of thing.
struct Work {
    left: Cell<i64>,
    limit: i64,
    chains: Cell<Chains>,
}

/// How chains of map and filter are evaluated: see direct().
#[derive(Clone, Copy, PartialEq)]
enum Chains {
    Direct,
    InDirect,
    WithLists,
}

impl Work {
    fn new(limit: i64) -> Self {
        Work { left: Cell::new(limit), limit, chains: Cell::new(Chains::Direct) }
    }

    #[inline]
    fn spend(&self, n: i64) -> R<()> {
        let left = self.left.get() - n;
        self.left.set(left);
        if left < 0 {
            return fail(msg::too_much_work(self.limit));
        }
        Ok(())
    }

    /// What a text counts.
    #[inline]
    fn of(text: &str) -> i64 {
        match text.len() < WORK_TEXT as usize {
            true => 0,
            false => text.chars().count() as i64 / WORK_TEXT,
        }
    }

    // Each counts an operator's argument and returns it.
    fn text<'a>(&self, text: Str<'a>) -> R<Str<'a>> {
        self.spend(Self::of(&text))?;
        Ok(text)
    }
    fn items<'a>(&self, xs: List<'a>) -> R<List<'a>> {
        self.spend(xs.len() as i64)?;
        Ok(xs)
    }
    fn texts<'a>(&self, xs: List<'a>) -> R<List<'a>> {
        self.spend(xs.len() as i64)?;
        xs.iter().try_for_each(|x| self.spend(Self::of(x.text())))?;
        Ok(xs)
    }

    /// For the operators that catch an error, `??`: one that comes out of a chain of map and filter in
    /// `f` must be the right one, even in the middle of another chain. See direct().
    fn catching<T>(&self, f: impl FnOnce() -> R<T>) -> R<T> {
        let inside = self.chains.get() == Chains::InDirect;
        if inside {
            self.chains.set(Chains::Direct);
        }
        let result = f();
        if inside && self.chains.get() == Chains::Direct {
            self.chains.set(Chains::InDirect);
        }
        result
    }
}

// ------------------------------------------------------------------ values
// One evaluation runs on one thread and its values never leave it, so what it makes is counted
// with Rc. What it is given is borrowed: text from the inputs and the program, and the inputs'
// lists, records and objects from the arena they were read into.

/// An input value. Lists, records and objects are parts of [`Arena::values`], so reading a
/// thousand records allocates no more than reading one.
#[derive(Debug, Clone)]
enum Raw<'a> {
    /// A record's field or an input that hasn't been given (yet).
    Unset,
    Null,
    Bool(bool),
    Int(i64),
    Double(f64),
    Str(&'a str),
    /// Text with escapes, decoded.
    Text(Rc<str>),
    List(Range),
    Rec(Range),
    /// The keys and values of a json object, in turn.
    Obj(Range),
}

/// Where in [`Arena::values`] the elements of a list or object are.
#[derive(Debug, Clone, Copy)]
struct Range {
    start: u32,
    len: u32,
}

/// All the lists, records and objects in the inputs, one after another.
#[derive(Default)]
struct Arena<'a> {
    values: Vec<Raw<'a>>,
}

impl<'a> Arena<'a> {
    /// The place of the `len` values added last. Positions are 32 bits to keep values small; more
    /// than 4 billion values (100 GB of them) are refused.
    fn last(&self, len: usize) -> R<Range> {
        match u32::try_from(self.values.len()) {
            Ok(end) => Ok(Range { start: end - len as u32, len: len as u32 }),
            Err(_) => fail(msg::inputs_not_json("too many values")),
        }
    }

    /// Room for n values in a row, such as a record's fields, and where they start.
    fn room(&mut self, n: usize) -> R<(usize, Range)> {
        let start = self.values.len();
        self.values.resize(start + n, Raw::Unset);
        Ok((start, self.last(n)?))
    }

    /// The value `raw` stands for.
    fn get(&'a self, raw: &Raw<'a>) -> V<'a> {
        let span = |r: &Range| Span { arena: self, range: *r };
        match raw {
            Raw::Unset | Raw::Null => V::Null,
            Raw::Bool(b) => V::Bool(*b),
            Raw::Int(i) => V::Int(*i),
            Raw::Double(d) => V::Double(*d),
            Raw::Str(s) => V::Str(s),
            Raw::Text(s) => V::Text(s.clone()),
            Raw::List(r) => V::In(span(r)),
            Raw::Rec(r) => V::InRec(span(r)),
            Raw::Obj(r) => V::InObj(span(r)),
        }
    }
}

/// A list, record or object of the inputs.
#[derive(Clone, Copy)]
struct Span<'a> {
    arena: &'a Arena<'a>,
    range: Range,
}

impl<'a> Span<'a> {
    fn raws(&self) -> &'a [Raw<'a>] {
        let start = self.range.start as usize;
        &self.arena.values[start..start + self.range.len as usize]
    }
    fn get(&self, i: usize) -> V<'a> {
        self.arena.get(&self.raws()[i])
    }
}

/// A runtime value. A list<double> may hold `Int`s (an int list widened to double), so read
/// numbers with `num()`.
#[derive(Clone)]
enum V<'a> {
    Null,
    Bool(bool),
    Int(i64),
    Double(f64),
    Str(&'a str),
    Text(Rc<str>),
    /// A list or json array: of the inputs, or made while evaluating.
    In(Span<'a>),
    List(Rc<Vec<V<'a>>>),
    /// A list of literals in the program.
    Const(&'a [TNode]),
    /// A record, its fields in the order its type declares them: of the inputs, or from a host function.
    InRec(Span<'a>),
    Rec(Rc<Vec<V<'a>>>),
    /// A json object: of the inputs, or from a host function.
    InObj(Span<'a>),
    Obj(Rc<Vec<(Rc<str>, V<'a>)>>),
}

// The checker guarantees every value has its static type, so these never see the wrong variant.
impl<'a> V<'a> {
    fn bool(&self) -> bool {
        match self {
            V::Bool(b) => *b,
            _ => unreachable!("expected bool"),
        }
    }
    fn int(&self) -> i64 {
        match self {
            V::Int(i) => *i,
            _ => unreachable!("expected int"),
        }
    }
    fn num(&self) -> f64 {
        match self {
            V::Int(i) => *i as f64,
            V::Double(d) => *d,
            _ => unreachable!("expected a number"),
        }
    }
    fn text(&self) -> &str {
        match self {
            V::Str(s) => s,
            V::Text(s) => s,
            _ => unreachable!("expected string"),
        }
    }
    fn into_str(self) -> Str<'a> {
        match self {
            V::Str(s) => Str::Ref(s),
            V::Text(s) => Str::Own(s),
            _ => unreachable!("expected string"),
        }
    }
    fn into_list(self) -> List<'a> {
        match self {
            V::In(s) => List::In(s),
            V::List(xs) => List::Own(xs),
            V::Const(items) => List::Const(items),
            _ => unreachable!("expected list"),
        }
    }
    /// Field i of a record.
    fn field(&self, i: usize) -> V<'a> {
        match self {
            V::InRec(s) => s.get(i),
            V::Rec(o) => o[i].clone(),
            _ => unreachable!("expected a record"),
        }
    }
    /// The number of members of a json object, or None for any other json value.
    fn members(&self) -> Option<usize> {
        match self {
            V::InObj(s) => Some(s.range.len as usize / 2),
            V::Obj(o) => Some(o.len()),
            _ => None,
        }
    }
    /// The key and value of member i of a json object.
    fn member(&self, i: usize) -> (Str<'a>, V<'a>) {
        match self {
            V::InObj(s) => (s.get(2 * i).into_str(), s.get(2 * i + 1)),
            V::Obj(o) => (Str::Own(o[i].0.clone()), o[i].1.clone()),
            _ => unreachable!("expected an object"),
        }
    }
    /// The member `key` of a json object.
    fn find(&self, key: &str) -> Option<V<'a>> {
        match self {
            V::InObj(s) => {
                let is = |raw: &Raw| match raw {
                    Raw::Str(k) => *k == key,
                    Raw::Text(k) => **k == *key,
                    _ => false,
                };
                s.raws().chunks_exact(2).find(|m| is(&m[0])).map(|m| s.arena.get(&m[1]))
            }
            V::Obj(o) => o.iter().find(|(k, _)| **k == *key).map(|(_, v)| v.clone()),
            _ => None,
        }
    }
}

/// Text: borrowed, or made while evaluating. Use it as a `&str`.
#[derive(Clone)]
enum Str<'a> {
    Ref(&'a str),
    Own(Rc<str>),
}

impl<'a> Str<'a> {
    /// The text in these bytes of this one, borrowed if this is.
    fn part(&self, bytes: std::ops::Range<usize>) -> Str<'a> {
        match self {
            Str::Ref(s) => Str::Ref(&s[bytes]),
            Str::Own(s) => Str::Own(s[bytes].into()),
        }
    }
}

impl std::ops::Deref for Str<'_> {
    type Target = str;
    fn deref(&self) -> &str {
        match self {
            Str::Ref(s) => s,
            Str::Own(s) => s,
        }
    }
}

impl PartialEq for Str<'_> {
    fn eq(&self, other: &Self) -> bool {
        **self == **other
    }
}
impl Eq for Str<'_> {}
impl PartialOrd for Str<'_> {
    fn partial_cmp(&self, other: &Self) -> Option<std::cmp::Ordering> {
        Some(self.cmp(other))
    }
}
impl Ord for Str<'_> {
    fn cmp(&self, other: &Self) -> std::cmp::Ordering {
        (**self).cmp(&**other)
    }
}
impl std::hash::Hash for Str<'_> {
    fn hash<H: std::hash::Hasher>(&self, state: &mut H) {
        (**self).hash(state);
    }
}

impl std::fmt::Display for Str<'_> {
    fn fmt(&self, f: &mut std::fmt::Formatter<'_>) -> std::fmt::Result {
        f.write_str(self)
    }
}

/// A list: of the inputs, made while evaluating, or of literals in the program.
#[derive(Clone)]
enum List<'a> {
    In(Span<'a>),
    Own(Rc<Vec<V<'a>>>),
    Const(&'a [TNode]),
}

/// The value of a literal in [`V::Const`].
fn literal(n: &TNode) -> V<'_> {
    match &n.k {
        N::Lit(v) => v.value(),
        _ => unreachable!("expected a literal"),
    }
}

/// What an operator that visits its list once, in order, needs of it: the list itself, or a
/// [`Stream`] of elements that are never put in one.
trait Elements<'a> {
    fn each(self, f: &mut dyn FnMut(V<'a>) -> R<()>) -> R<()>;
}

impl<'a> Elements<'a> for List<'a> {
    fn each(self, f: &mut dyn FnMut(V<'a>) -> R<()>) -> R<()> {
        self.iter().try_for_each(f)
    }
}

impl<'a> List<'a> {
    fn len(&self) -> usize {
        match self {
            List::In(s) => s.range.len as usize,
            List::Own(xs) => xs.len(),
            List::Const(items) => items.len(),
        }
    }
    fn is_empty(&self) -> bool {
        self.len() == 0
    }
    fn get(&self, i: usize) -> V<'a> {
        match self {
            List::In(s) => s.get(i),
            List::Own(xs) => xs[i].clone(),
            List::Const(items) => literal(&items[i]),
        }
    }
    fn iter(&self) -> ListIter<'_, 'a> {
        match self {
            List::In(s) => ListIter::In(s.arena, s.raws().iter()),
            List::Own(xs) => ListIter::Own(xs.iter()),
            List::Const(items) => ListIter::Const(items.iter()),
        }
    }
}

/// The elements of a list.
enum ListIter<'l, 'a> {
    In(&'a Arena<'a>, std::slice::Iter<'a, Raw<'a>>),
    Own(std::slice::Iter<'l, V<'a>>),
    Const(std::slice::Iter<'a, TNode>),
}

impl<'a> Iterator for ListIter<'_, 'a> {
    type Item = V<'a>;
    #[inline]
    fn next(&mut self) -> Option<V<'a>> {
        match self {
            ListIter::In(arena, raws) => raws.next().map(|r| arena.get(r)),
            ListIter::Own(xs) => xs.next().cloned(),
            ListIter::Const(items) => items.next().map(literal),
        }
    }
    fn size_hint(&self) -> (usize, Option<usize>) {
        match self {
            ListIter::In(_, raws) => raws.size_hint(),
            ListIter::Own(xs) => xs.size_hint(),
            ListIter::Const(items) => items.size_hint(),
        }
    }
}

impl DoubleEndedIterator for ListIter<'_, '_> {
    fn next_back(&mut self) -> Option<Self::Item> {
        match self {
            ListIter::In(arena, raws) => raws.next_back().map(|r| arena.get(r)),
            ListIter::Own(xs) => xs.next_back().cloned(),
            ListIter::Const(items) => items.next_back().map(literal),
        }
    }
}

impl From<bool> for V<'_> {
    fn from(b: bool) -> Self {
        V::Bool(b)
    }
}
impl From<i64> for V<'_> {
    fn from(i: i64) -> Self {
        V::Int(i)
    }
}
impl From<f64> for V<'_> {
    fn from(d: f64) -> Self {
        V::Double(d)
    }
}
impl<'a> From<Str<'a>> for V<'a> {
    fn from(s: Str<'a>) -> Self {
        match s {
            Str::Ref(s) => V::Str(s),
            Str::Own(s) => V::Text(s),
        }
    }
}
impl<'a> From<List<'a>> for V<'a> {
    fn from(xs: List<'a>) -> Self {
        match xs {
            List::In(s) => V::In(s),
            List::Own(xs) => V::List(xs),
            List::Const(items) => V::Const(items),
        }
    }
}

/// An operator's result as a runtime value: ops return plain values or `R<value>`.
trait Ret<'a> {
    fn ret(self) -> R<V<'a>>;
}

macro_rules! ret_impls {
    ($($t:ty),*) => {$(
        impl<'a> Ret<'a> for $t {
            fn ret(self) -> R<V<'a>> { Ok(self.into()) }
        }
        impl<'a> Ret<'a> for R<$t> {
            fn ret(self) -> R<V<'a>> { self.map(Into::into) }
        }
    )*};
}
ret_impls!(bool, i64, f64, Str<'a>, List<'a>, V<'a>);

/// A double holding a whole number that fits in a 64-bit int. Not -2^63, which is also what -2^63 - 1 is rounded to.
fn whole_int(d: f64) -> bool {
    d.is_finite() && d.floor() == d && d.abs() < 9223372036854775808.0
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
    let mut text = format!("{:e}", d.abs()); // shortest round-trip, e.g. "1.5e-7"
    // Of two shortest texts that are equally close, Rust takes the higher one and JavaScript the even one,
    // as rounding to that many digits does.
    if let Some(digits) = text.find('e').filter(|&e| e > 16) {
        let even = format!("{:.*e}", digits - 2, d.abs());
        if even.parse() == Ok(d.abs()) {
            text = even;
        }
    }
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
