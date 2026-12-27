// JSON values, and reading and writing them. Spliced into jet.rs by the generator.

/// A JSON value: what inputs, outputs and host functions use. Objects keep the order of their
/// members. Convert with your own JSON library through text ([`Json::parse`] and `to_string()`),
/// or by matching on the variants.
///
/// Equality compares numbers by value (3 equals 3.0) and objects whatever the order of their members.
#[derive(Debug, Clone, Default)]
pub enum Json {
    #[default]
    Null,
    Bool(bool),
    /// A number written without a fraction or an exponent that fits in 64 bits.
    Int(i64),
    /// Any other number. JSON has no NaN or infinity: those are written as null.
    Double(f64),
    String(String),
    Array(Vec<Json>),
    Object(Object),
}

static NULL: Json = Json::Null;

impl Json {
    /// Reads JSON text. It may nest at most 512 levels deep.
    pub fn parse(text: &str) -> Result<Json, JsonError> {
        let mut reader = JsonReader::new(text);
        let v = reader.value(1)?;
        reader.finish()?;
        Ok(v)
    }

    /// An object with these members: `Json::object([("total", 80.0.into()), ("vip", true.into())])`.
    pub fn object<K: Into<String>>(members: impl IntoIterator<Item = (K, Json)>) -> Json {
        Json::Object(members.into_iter().collect())
    }

    /// Whether this is null.
    pub fn is_null(&self) -> bool {
        matches!(self, Json::Null)
    }

    /// The bool, or None for anything else.
    pub fn as_bool(&self) -> Option<bool> {
        match self {
            Json::Bool(b) => Some(*b),
            _ => None,
        }
    }

    /// The number as an int, or None if it isn't a whole number that fits in 64 bits.
    pub fn as_i64(&self) -> Option<i64> {
        match self {
            Json::Int(i) => Some(*i),
            Json::Double(d) if whole_int(*d) => Some(*d as i64),
            _ => None,
        }
    }

    /// The number, or None for anything else.
    pub fn as_f64(&self) -> Option<f64> {
        match self {
            Json::Int(i) => Some(*i as f64),
            Json::Double(d) => Some(*d),
            _ => None,
        }
    }

    /// The string, or None for anything else.
    pub fn as_str(&self) -> Option<&str> {
        match self {
            Json::String(s) => Some(s),
            _ => None,
        }
    }

    /// The elements, or None if this isn't an array.
    pub fn as_array(&self) -> Option<&Vec<Json>> {
        match self {
            Json::Array(xs) => Some(xs),
            _ => None,
        }
    }

    /// The members, or None if this isn't an object.
    pub fn as_object(&self) -> Option<&Object> {
        match self {
            Json::Object(o) => Some(o),
            _ => None,
        }
    }

    /// The member `key`, or None if there is none or this isn't an object.
    pub fn get(&self, key: &str) -> Option<&Json> {
        self.as_object()?.get(key)
    }
}

/// The member `key`; null if there is none.
impl std::ops::Index<&str> for Json {
    type Output = Json;
    fn index(&self, key: &str) -> &Json {
        self.get(key).unwrap_or(&NULL)
    }
}

/// The element at `i`; null if there is none.
impl std::ops::Index<usize> for Json {
    type Output = Json;
    fn index(&self, i: usize) -> &Json {
        self.as_array().and_then(|xs| xs.get(i)).unwrap_or(&NULL)
    }
}

impl PartialEq for Json {
    fn eq(&self, other: &Json) -> bool {
        match (self, other) {
            (Json::Null, Json::Null) => true,
            (Json::Bool(a), Json::Bool(b)) => a == b,
            (Json::Int(a), Json::Int(b)) => a == b,
            (Json::Int(_) | Json::Double(_), Json::Int(_) | Json::Double(_)) => self.as_f64() == other.as_f64(),
            (Json::String(a), Json::String(b)) => a == b,
            (Json::Array(a), Json::Array(b)) => a == b,
            (Json::Object(a), Json::Object(b)) => a == b,
            _ => false,
        }
    }
}

macro_rules! json_from {
    ($($t:ty: $x:ident => $json:expr),* $(,)?) => {$(
        impl From<$t> for Json {
            fn from($x: $t) -> Json { $json }
        }
    )*};
}
json_from! {
    bool: x => Json::Bool(x),
    i8: x => Json::Int(x.into()),
    i16: x => Json::Int(x.into()),
    i32: x => Json::Int(x.into()),
    i64: x => Json::Int(x),
    u8: x => Json::Int(x.into()),
    u16: x => Json::Int(x.into()),
    u32: x => Json::Int(x.into()),
    u64: x => i64::try_from(x).map_or(Json::Double(x as f64), Json::Int),
    usize: x => Json::from(x as u64),
    f32: x => Json::Double(x.into()),
    f64: x => Json::Double(x),
    &str: x => Json::String(x.to_string()),
    String: x => Json::String(x),
    Object: x => Json::Object(x),
}

impl<T: Into<Json>> From<Vec<T>> for Json {
    fn from(xs: Vec<T>) -> Json {
        Json::Array(xs.into_iter().map(Into::into).collect())
    }
}

impl<T: Into<Json>> From<Option<T>> for Json {
    fn from(x: Option<T>) -> Json {
        x.map_or(Json::Null, Into::into)
    }
}

impl std::str::FromStr for Json {
    type Err = JsonError;
    fn from_str(text: &str) -> Result<Json, JsonError> {
        Json::parse(text)
    }
}

/// The members of a JSON object, in order. `to_string()` gives JSON text.
#[derive(Debug, Clone, Default)]
pub struct Object {
    members: Vec<(String, Json)>,
    /// Where each key is, once there are too many members to look through them.
    index: HashMap<String, usize>,
}

const SMALL_OBJECT: usize = 16;

impl Object {
    /// An object without members.
    pub fn new() -> Object {
        Object::default()
    }

    fn position(&self, key: &str) -> Option<usize> {
        if self.members.len() <= SMALL_OBJECT {
            self.members.iter().position(|(k, _)| k == key)
        } else {
            self.index.get(key).copied()
        }
    }

    /// The member `key`, if there is one.
    pub fn get(&self, key: &str) -> Option<&Json> {
        self.position(key).map(|i| &self.members[i].1)
    }

    /// The member `key`, to change it.
    pub fn get_mut(&mut self, key: &str) -> Option<&mut Json> {
        self.position(key).map(|i| &mut self.members[i].1)
    }

    /// Whether there is a member `key`.
    pub fn contains_key(&self, key: &str) -> bool {
        self.position(key).is_some()
    }

    /// Adds a member at the end, or replaces the value of the one with this key and returns the old one.
    pub fn insert(&mut self, key: impl Into<String>, value: impl Into<Json>) -> Option<Json> {
        let (key, value) = (key.into(), value.into());
        if let Some(old) = self.get_mut(&key) {
            return Some(std::mem::replace(old, value));
        }
        self.members.push((key, value));
        match self.members.len() {
            n if n <= SMALL_OBJECT => {}
            n if n == SMALL_OBJECT + 1 => self.index = self.members.iter().enumerate().map(|(i, (k, _))| (k.clone(), i)).collect(),
            n => {
                self.index.insert(self.members[n - 1].0.clone(), n - 1);
            }
        }
        None
    }

    /// The number of members.
    pub fn len(&self) -> usize {
        self.members.len()
    }

    /// Whether there are no members.
    pub fn is_empty(&self) -> bool {
        self.members.is_empty()
    }

    /// The keys, in order.
    pub fn keys(&self) -> impl Iterator<Item = &String> {
        self.members.iter().map(|(k, _)| k)
    }

    /// The members, in order.
    pub fn iter(&self) -> impl Iterator<Item = (&String, &Json)> {
        self.members.iter().map(|(k, v)| (k, v))
    }
}

impl PartialEq for Object {
    fn eq(&self, other: &Object) -> bool {
        self.len() == other.len() && self.iter().all(|(k, v)| other.get(k) == Some(v))
    }
}

/// The member `key`; null if there is none.
impl std::ops::Index<&str> for Object {
    type Output = Json;
    fn index(&self, key: &str) -> &Json {
        self.get(key).unwrap_or(&NULL)
    }
}

impl<K: Into<String>, V: Into<Json>> FromIterator<(K, V)> for Object {
    fn from_iter<I: IntoIterator<Item = (K, V)>>(members: I) -> Object {
        let mut o = Object::new();
        for (k, v) in members {
            o.insert(k, v);
        }
        o
    }
}

impl IntoIterator for Object {
    type Item = (String, Json);
    type IntoIter = std::vec::IntoIter<(String, Json)>;
    fn into_iter(self) -> Self::IntoIter {
        self.members.into_iter()
    }
}

// ------------------------------------------------------------------ writing JSON

/// Writes JSON text, without spaces.
impl std::fmt::Display for Json {
    fn fmt(&self, f: &mut std::fmt::Formatter<'_>) -> std::fmt::Result {
        match self {
            Json::Null => f.write_str("null"),
            Json::Bool(b) => f.write_str(if *b { "true" } else { "false" }),
            Json::Int(i) => write!(f, "{i}"),
            // The shortest text that reads back as the same double, always with a fraction or an exponent.
            Json::Double(d) if d.is_finite() => write!(f, "{d:?}"),
            Json::Double(_) => f.write_str("null"),
            Json::String(s) => write_string(f, s),
            Json::Array(xs) => {
                f.write_str("[")?;
                for (i, x) in xs.iter().enumerate() {
                    if i > 0 {
                        f.write_str(",")?;
                    }
                    x.fmt(f)?;
                }
                f.write_str("]")
            }
            Json::Object(o) => o.fmt(f),
        }
    }
}

/// Writes JSON text, without spaces.
impl std::fmt::Display for Object {
    fn fmt(&self, f: &mut std::fmt::Formatter<'_>) -> std::fmt::Result {
        f.write_str("{")?;
        for (i, (k, v)) in self.iter().enumerate() {
            if i > 0 {
                f.write_str(",")?;
            }
            write_string(f, k)?;
            f.write_str(":")?;
            v.fmt(f)?;
        }
        f.write_str("}")
    }
}

fn write_string(f: &mut std::fmt::Formatter<'_>, s: &str) -> std::fmt::Result {
    f.write_str("\"")?;
    let mut from = 0;
    for (i, c) in s.bytes().enumerate() {
        if c >= 0x20 && c != b'"' && c != b'\\' {
            continue;
        }
        f.write_str(&s[from..i])?;
        from = i + 1;
        match c {
            b'"' => f.write_str("\\\"")?,
            b'\\' => f.write_str("\\\\")?,
            b'\n' => f.write_str("\\n")?,
            b'\r' => f.write_str("\\r")?,
            b'\t' => f.write_str("\\t")?,
            _ => write!(f, "\\u{c:04x}")?,
        }
    }
    f.write_str(&s[from..])?;
    f.write_str("\"")
}

// ------------------------------------------------------------------ reading JSON

/// Text that isn't JSON: what is wrong and where, e.g. "expected ':' but found '1' at offset 5".
#[derive(Debug, Clone, PartialEq, Eq)]
pub struct JsonError {
    /// What is wrong, and the offset in bytes.
    pub message: String,
}

impl std::fmt::Display for JsonError {
    fn fmt(&self, f: &mut std::fmt::Formatter<'_>) -> std::fmt::Result {
        f.write_str(&self.message)
    }
}

impl std::error::Error for JsonError {}

type J<T> = Result<T, JsonError>;

/// JSON nests at most this deep, so that no text can exhaust the stack.
const MAX_JSON_DEPTH: usize = 512;

enum Number {
    Int(i64),
    Double(f64),
}

/// Reads JSON text piece by piece.
struct JsonReader<'t> {
    text: &'t str,
    i: usize,
}

impl<'t> JsonReader<'t> {
    fn new(text: &'t str) -> Self {
        JsonReader { text, i: 0 }
    }

    fn at(&self, i: usize) -> u8 {
        self.text.as_bytes().get(i).copied().unwrap_or(0)
    }

    /// The next character that isn't white space, or 0 at the end.
    fn peek(&mut self) -> u8 {
        while matches!(self.at(self.i), b' ' | b'\n' | b'\r' | b'\t') {
            self.i += 1;
        }
        self.at(self.i)
    }

    #[cold]
    fn fail<T>(&self, what: &str, at: usize) -> J<T> {
        Err(JsonError { message: format!("{what} at offset {at}") })
    }

    #[cold]
    fn unexpected<T>(&self, wanted: &str) -> J<T> {
        let found = match self.text.get(self.i..).and_then(|rest| rest.chars().next()) {
            Some(c) => format!("'{c}'"),
            None => "end of text".into(),
        };
        self.fail(&format!("expected {wanted} but found {found}"), self.i)
    }

    /// Checks that nothing follows.
    fn finish(&mut self) -> J<()> {
        self.peek();
        if self.i < self.text.len() {
            return self.unexpected("the end");
        }
        Ok(())
    }

    /// Reads c if it is next.
    fn accept(&mut self, c: u8) -> bool {
        let found = self.peek() == c;
        self.i += usize::from(found);
        found
    }

    /// After an element: whether a comma follows, or else the list or object ends.
    fn more(&mut self, close: u8) -> J<bool> {
        if self.accept(b',') {
            return Ok(true);
        }
        if self.accept(close) {
            return Ok(false);
        }
        self.unexpected(if close == b']' { "',' or ']'" } else { "',' or '}'" })
    }

    /// Opens a list or object.
    fn nest(&mut self, depth: usize) -> J<()> {
        if depth > MAX_JSON_DEPTH {
            return self.fail(&format!("nested more than {MAX_JSON_DEPTH} levels deep"), self.i);
        }
        self.i += 1;
        Ok(())
    }

    /// A member's key and the colon.
    fn key(&mut self) -> J<Cow<'t, str>> {
        if self.peek() != b'"' {
            return self.unexpected("a string key");
        }
        let key = self.string()?;
        if !self.accept(b':') {
            return self.unexpected("':'");
        }
        Ok(key)
    }

    /// The string that starts here, borrowed from the text if it has no escapes.
    fn string(&mut self) -> J<Cow<'t, str>> {
        let start = self.i + 1;
        self.i = start;
        self.plain()?;
        if self.at(self.i) == b'"' {
            self.i += 1;
            return Ok(Cow::Borrowed(&self.text[start..self.i - 1]));
        }
        let mut out = self.text[start..self.i].to_string();
        while self.at(self.i) != b'"' {
            out.push(self.escape()?);
            let from = self.i;
            self.plain()?;
            out.push_str(&self.text[from..self.i]);
        }
        self.i += 1;
        Ok(Cow::Owned(out))
    }

    /// Skips the characters of a string up to its end or an escape.
    fn plain(&mut self) -> J<()> {
        match self.text.as_bytes()[self.i..].iter().position(|&c| c == b'"' || c == b'\\' || c < 0x20) {
            None => self.fail("unterminated string", self.text.len()),
            Some(n) => {
                self.i += n;
                if self.at(self.i) < 0x20 {
                    return self.fail("control character in a string", self.i);
                }
                Ok(())
            }
        }
    }

    /// The character an escape stands for.
    fn escape(&mut self) -> J<char> {
        let start = self.i;
        self.i += 2;
        let mut code = match self.at(start + 1) {
            c @ (b'"' | b'\\' | b'/') => return Ok(c as char),
            b'b' => return Ok('\u{8}'),
            b'f' => return Ok('\u{c}'),
            b'n' => return Ok('\n'),
            b'r' => return Ok('\r'),
            b't' => return Ok('\t'),
            b'u' => self.hex()?,
            _ => return self.fail("invalid escape", start),
        };
        if (0xD800..0xDC00).contains(&code) && self.at(self.i) == b'\\' && self.at(self.i + 1) == b'u' {
            self.i += 2;
            let low = self.hex()?;
            if !(0xDC00..0xE000).contains(&low) {
                return self.fail("invalid \\u escape", start);
            }
            code = 0x10000 + ((code - 0xD800) << 10) + (low - 0xDC00);
        }
        match char::from_u32(code) {
            Some(c) => Ok(c),
            None => self.fail("invalid \\u escape", start), // half a surrogate pair
        }
    }

    fn hex(&mut self) -> J<u32> {
        let mut v = 0;
        for _ in 0..4 {
            match (self.at(self.i) as char).to_digit(16) {
                Some(d) => v = v * 16 + d,
                None => return self.fail("invalid \\u escape", self.i),
            }
            self.i += 1;
        }
        Ok(v)
    }

    /// One or more digits; the value is only right for up to 18.
    fn digits(&mut self) -> J<i64> {
        let start = self.i;
        let mut v = 0i64;
        while self.at(self.i).is_ascii_digit() {
            v = v.wrapping_mul(10).wrapping_add(i64::from(self.at(self.i) - b'0'));
            self.i += 1;
        }
        if self.i == start {
            return self.unexpected("a digit");
        }
        Ok(v)
    }

    /// The number that starts here.
    fn number(&mut self) -> J<Number> {
        let start = self.i;
        let negative = self.at(start) == b'-';
        self.i += usize::from(negative);
        if start == self.i && !self.at(start).is_ascii_digit() {
            return self.unexpected("a value");
        }
        let first = self.i;
        let mut v = 0;
        if self.at(first) == b'0' {
            self.i += 1;
        } else {
            v = self.digits()?;
        }
        let count = self.i - first;
        let mut int = true;
        if self.at(self.i) == b'.' {
            int = false;
            self.i += 1;
            self.digits()?;
        }
        if matches!(self.at(self.i), b'e' | b'E') {
            int = false;
            self.i += 1;
            if matches!(self.at(self.i), b'+' | b'-') {
                self.i += 1;
            }
            self.digits()?;
        }
        if int && count <= 18 {
            return Ok(Number::Int(if negative { -v } else { v }));
        }
        let text = &self.text[start..self.i];
        if int {
            if let Ok(i) = text.parse() {
                return Ok(Number::Int(i));
            }
        }
        match text.parse::<f64>() {
            Ok(d) if d.is_finite() => Ok(Number::Double(d)),
            _ => self.fail("number out of range", start),
        }
    }

    /// true, false or null: checks the whole word.
    fn word(&mut self, word: &str) -> J<()> {
        if !self.text.as_bytes()[self.i..].starts_with(word.as_bytes()) {
            return self.unexpected("a value");
        }
        self.i += word.len();
        Ok(())
    }

    /// A value that is not a list or object.
    fn scalar(&mut self) -> J<Json> {
        match self.peek() {
            b'"' => Ok(Json::String(self.string()?.into_owned())),
            b't' => self.word("true").map(|()| Json::Bool(true)),
            b'f' => self.word("false").map(|()| Json::Bool(false)),
            b'n' => self.word("null").map(|()| Json::Null),
            _ => Ok(match self.number()? {
                Number::Int(i) => Json::Int(i),
                Number::Double(d) => Json::Double(d),
            }),
        }
    }

    fn value(&mut self, depth: usize) -> J<Json> {
        match self.peek() {
            b'{' => {
                self.nest(depth)?;
                let mut o = Object::new();
                if !self.accept(b'}') {
                    loop {
                        let key = self.key()?;
                        o.insert(key, self.value(depth + 1)?);
                        if !self.more(b'}')? {
                            break;
                        }
                    }
                }
                Ok(Json::Object(o))
            }
            b'[' => {
                self.nest(depth)?;
                let mut xs = Vec::new();
                if !self.accept(b']') {
                    loop {
                        xs.push(self.value(depth + 1)?);
                        if !self.more(b']')? {
                            break;
                        }
                    }
                }
                Ok(Json::Array(xs))
            }
            _ => self.scalar(),
        }
    }

    /// Reads a value without keeping it.
    fn skip(&mut self, depth: usize) -> J<()> {
        let close = match self.peek() {
            b'{' => b'}',
            b'[' => b']',
            b'"' => return self.string().map(|_| ()),
            _ => return self.scalar().map(|_| ()),
        };
        self.nest(depth)?;
        if self.accept(close) {
            return Ok(());
        }
        loop {
            if close == b'}' {
                self.key()?;
            }
            self.skip(depth + 1)?;
            if !self.more(close)? {
                return Ok(());
            }
        }
    }
}
