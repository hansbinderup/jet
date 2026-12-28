// Dart implementations of every Jet operator and method.
//
// Each function tagged `// jet:op <id>` implements the overload with that id
// in spec/jet.spec.json. The generator checks that every overload has exactly
// one tagged function and calls it with the arguments in signature order:
//
//   bool -> bool   int -> int   double -> double (ints are converted first)
//   string -> String   list<T> -> List<Object?>   record -> _Rec
//   json -> Object? holding null, bool, int, double, String, List<Object?> or
//           Map<String, Object?>
//   T (any element) -> Object?
//   lazy operand -> a function returning the value
//   fn<T, R> -> _Fn, called with one element
//   _Work, for overloads that count work themselves ("work": "own")
//
// A list<double> can hold ints (an int list widened to double), so read its
// elements with _num(x). Untagged helpers are fine. Everything here is private to
// the runtime: the generator places this file inside the class `_Ops`.
//
// The same code runs natively and as JavaScript (Flutter web), where an int is a
// double: never tell ints and doubles apart with `is`, use bitwise operators only
// where `_js` is false, and pass int results that may be -0 or too large
// through _checked.
// jet:ide-only:begin
part of 'jet.dart';

abstract final class _Ops {
// jet:ide-only:end

// ---------------------------------------------------------------- helpers

static const int _minInt = -9223372036854775808;

static Never _overflow() => _fail(_Msg.integer_overflow());

/// An int computed in JavaScript: exact, and not -0.
static int _checked(int v) {
  if (v > _maxExact || v < -_maxExact) _overflow();
  return v == 0 ? 0 : v;
}

// ---------------------------------------------------------------- logic

// jet:op logical_or
@pragma('vm:prefer-inline')
static bool logical_or(bool a, bool Function() b) => a || b();
// jet:op logical_and
@pragma('vm:prefer-inline')
static bool logical_and(bool a, bool Function() b) => a && b();
// jet:op logical_not
static bool logical_not(bool a) => !a;

// ---------------------------------------------------------------- equality and order

// jet:op eq_bool
static bool eq_bool(bool a, bool b) => a == b;
// jet:op eq_int
static bool eq_int(int a, int b) => a == b;
// jet:op eq_double
static bool eq_double(double a, double b) => a == b;
// jet:op eq_string
static bool eq_string(String a, String b) => a == b;

// jet:op ne_bool
static bool ne_bool(bool a, bool b) => a != b;
// jet:op ne_int
static bool ne_int(int a, int b) => a != b;
// jet:op ne_double
static bool ne_double(double a, double b) => a != b;
// jet:op ne_string
static bool ne_string(String a, String b) => a != b;

// Strings compare by code point (_compareStrings), as the spec requires.
// jet:op lt_int
static bool lt_int(int a, int b) => a < b;
// jet:op lt_double
static bool lt_double(double a, double b) => a < b;
// jet:op lt_string
static bool lt_string(String a, String b) => _compareStrings(a, b) < 0;

// jet:op le_int
static bool le_int(int a, int b) => a <= b;
// jet:op le_double
static bool le_double(double a, double b) => a <= b;
// jet:op le_string
static bool le_string(String a, String b) => _compareStrings(a, b) <= 0;

// jet:op gt_int
static bool gt_int(int a, int b) => a > b;
// jet:op gt_double
static bool gt_double(double a, double b) => a > b;
// jet:op gt_string
static bool gt_string(String a, String b) => _compareStrings(a, b) > 0;

// jet:op ge_int
static bool ge_int(int a, int b) => a >= b;
// jet:op ge_double
static bool ge_double(double a, double b) => a >= b;
// jet:op ge_string
static bool ge_string(String a, String b) => _compareStrings(a, b) >= 0;

// Dart's == compares numbers by value, so 3 == 3.0.
// jet:op in_bool
static bool in_bool(bool x, List<Object?> xs) => xs.contains(x);
// jet:op in_int
static bool in_int(int x, List<Object?> xs) => xs.contains(x);
// jet:op in_double
static bool in_double(double x, List<Object?> xs) => xs.any((y) => _num(y) == x);
// jet:op in_string
static bool in_string(String x, List<Object?> xs) => xs.contains(x);

// ---------------------------------------------------------------- arithmetic

// jet:op add_int
static int add_int(int a, int b) {
  final r = a + b;
  if (_js) return _checked(r);
  if ((a ^ r) & (b ^ r) < 0) _overflow();
  return r;
}
// jet:op add_double
static double add_double(double a, double b) => a + b;
// jet:op concat_string
static String concat_string(String a, String b) => a + b;
// jet:op concat_list
static List<Object?> concat_list(List<Object?> a, List<Object?> b) => [...a, ...b];

// jet:op sub_int
static int sub_int(int a, int b) {
  final r = a - b;
  if (_js) return _checked(r);
  if ((a ^ b) & (a ^ r) < 0) _overflow();
  return r;
}
// jet:op sub_double
static double sub_double(double a, double b) => a - b;

// jet:op mul_int
static int mul_int(int a, int b) {
  final r = a * b;
  if (_js) return _checked(r);
  // Only operands beyond 31 bits can overflow; then check by dividing back.
  if ((a.abs() | b.abs()) >>> 31 != 0 && ((b != 0 && r ~/ b != a) || (a == _minInt && b == -1))) _overflow();
  return r;
}
// jet:op mul_double
static double mul_double(double a, double b) => a * b;

// jet:op div_int
static int div_int(int a, int b) {
  if (b == 0) _fail(_Msg.division_by_zero());
  if (_js) return _checked(a ~/ b);
  if (a == _minInt && b == -1) _overflow();
  return a ~/ b; // truncates toward zero, as Jet's does
}
// jet:op div_double
static double div_double(double a, double b) => a / b; // IEEE: x / 0 is +-inf, 0 / 0 is nan

// jet:op mod_int
static int mod_int(int a, int b) {
  if (b == 0) _fail(_Msg.modulo_by_zero());
  final r = a.remainder(b); // sign follows a, unlike Dart's %
  return r == 0 ? 0 : r;
}
// jet:op mod_double
static double mod_double(double a, double b) => a.remainder(b); // fmod: x % 0 and inf % x are nan

// jet:op neg_int
static int neg_int(int a) {
  if (_js) return a == 0 ? 0 : -a;
  return a == _minInt ? _overflow() : -a;
}
// jet:op neg_double
static double neg_double(double a) => -a;

// ---------------------------------------------------------------- lists

// jet:op index
static Object? index(List<Object?> xs, int i) {
  if (i < 0 || i >= xs.length) _fail(_Msg.index_out_of_range(i, xs.length));
  return xs[i];
}

// jet:op size
static int size(List<Object?> xs) => xs.length;

// jet:op sum_int
static int sum_int(List<Object?> xs) {
  var s = 0;
  for (final x in xs) {
    s = add_int(s, x as int);
  }
  return s;
}

// jet:op sum_double
static double sum_double(List<Object?> xs) {
  var s = 0.0;
  for (final x in xs) {
    s += _num(x); // plain left-to-right addition, like every other runtime
  }
  return s;
}

// jet:op map
static List<Object?> map(List<Object?> xs, _Fn f) => [for (final x in xs) f(x)];
// jet:op filter
static List<Object?> filter(List<Object?> xs, _Fn f) => [
      for (final x in xs)
        if (f(x) as bool) x
    ];
// jet:op all
static bool all(List<Object?> xs, _Fn f) => xs.every((x) => f(x) as bool);
// jet:op any
static bool any(List<Object?> xs, _Fn f) => xs.any((x) => f(x) as bool);

// ---------------------------------------------------------------- list helpers

static List<Object?> _nonEmpty(List<Object?> xs, String what) => xs.isEmpty ? _fail(_Msg.empty_list(what)) : xs;

/// How many of the elements [n] asks for.
static int _countOk(int n, List<Object?> xs, String what) {
  if (n < 0) _fail(_Msg.negative_count(what, n));
  return n > xs.length ? xs.length : n;
}

/// Numbers ascending with NaN last; 0.0 and -0.0 are equal (num.compareTo says otherwise).
static int _compareNumbers(num a, num b) {
  if (a < b) return -1;
  if (a > b) return 1;
  if (a == b) return 0;
  return (a.isNaN ? 1 : 0) - (b.isNaN ? 1 : 0);
}

static int _compareKeys(Object? a, Object? b) =>
    a is String ? _compareStrings(a, b as String) : _compareNumbers(a as num, b as num);

/// The elements ordered by [keys]. List.sort isn't stable, so equal keys compare by position.
static List<Object?> _sorted(List<Object?> xs, List<Object?> keys) {
  final order = List<int>.generate(xs.length, (i) => i, growable: false);
  order.sort((i, j) {
    final c = _compareKeys(keys[i], keys[j]);
    return c != 0 ? c : i - j;
  });
  return [for (final i in order) xs[i]];
}

/// The elements of a list<double> as doubles: it may hold promoted ints, which Dart would compare with
/// doubles exactly.
static List<double> _doubles(List<Object?> xs) => [for (final x in xs) _num(x)];

/// Drops repeats, keeping the first of each. All NaNs count as one value, as do 0.0 and -0.0.
static List<Object?> _unique(List<Object?> xs) {
  final seen = <Object?>{};
  var nan = false;
  final out = <Object?>[];
  for (final x in xs) {
    if (x is double && x.isNaN) {
      if (!nan) out.add(x);
      nan = true;
    } else if (seen.add(x == 0 ? 0 : x)) {
      out.add(x);
    }
  }
  return out;
}

static double _smallest(List<Object?> xs, String what, int sign) {
  var m = _num(_nonEmpty(xs, what)[0]);
  for (final o in xs) {
    final x = _num(o);
    if (m.isNaN || x.isNaN) return double.nan;
    if (sign * x < sign * m) m = x;
  }
  return m;
}

// jet:op count
static int count(List<Object?> xs, _Fn f) {
  var n = 0;
  for (final x in xs) {
    if (f(x) as bool) n++;
  }
  return n;
}

// jet:op first
static Object? first(List<Object?> xs) => _nonEmpty(xs, 'first()').first;
// jet:op last
static Object? last(List<Object?> xs) => _nonEmpty(xs, 'last()').last;
// jet:op reverse
static List<Object?> reverse(List<Object?> xs) => xs.reversed.toList();
// jet:op take
static List<Object?> take(List<Object?> xs, int n) => xs.sublist(0, _countOk(n, xs, 'take()'));
// jet:op skip
static List<Object?> skip(List<Object?> xs, int n) => xs.sublist(_countOk(n, xs, 'skip()'));

// jet:op sort_int
static List<Object?> sort_int(List<Object?> xs) => [...xs]..sort(_compareKeys);
// jet:op sort_double
static List<Object?> sort_double(List<Object?> xs) {
  final doubles = _doubles(xs);
  return _sorted(doubles, doubles);
}
// jet:op sort_string
static List<Object?> sort_string(List<Object?> xs) => [...xs]..sort(_compareKeys);
// jet:op sort_by
static List<Object?> sort_by(List<Object?> xs, _Fn f, _Work work) {
  final keys = map(xs, (x) {
    final key = f(x); // once per element, in order
    return key is String ? work.text(key) : key;
  });
  return _sorted(xs, keys.any((k) => k is double) ? _doubles(keys) : keys);
}

// jet:op distinct_bool
static List<Object?> distinct_bool(List<Object?> xs) => _unique(xs);
// jet:op distinct_int
static List<Object?> distinct_int(List<Object?> xs) => _unique(xs);
// jet:op distinct_double
static List<Object?> distinct_double(List<Object?> xs) => _unique(_doubles(xs));
// jet:op distinct_string
static List<Object?> distinct_string(List<Object?> xs) => _unique(xs);

// jet:op avg_int
static double avg_int(List<Object?> xs) => sum_int(_nonEmpty(xs, 'avg()')) / xs.length;
// jet:op avg_double
static double avg_double(List<Object?> xs) => sum_double(_nonEmpty(xs, 'avg()')) / xs.length;

// jet:op min_list_int
static int min_list_int(List<Object?> xs) => _nonEmpty(xs, 'min()').fold(xs[0] as int, (m, x) => min_int(m, x as int));
// jet:op min_list_double
static double min_list_double(List<Object?> xs) => _smallest(xs, 'min()', 1);
// jet:op max_list_int
static int max_list_int(List<Object?> xs) => _nonEmpty(xs, 'max()').fold(xs[0] as int, (m, x) => max_int(m, x as int));
// jet:op max_list_double
static double max_list_double(List<Object?> xs) => _smallest(xs, 'max()', -1);

// jet:op join
static String join(List<Object?> xs, String sep, _Work work) {
  work.spend(xs.length * _Work.of(sep));
  return xs.join(sep);
}

// ---------------------------------------------------------------- strings
// Positions and lengths count Unicode code points (runes), not UTF-16 units.

static bool _isSpace(int c) => c == 0x20 || (c >= 0x09 && c <= 0x0D); // \t \n \v \f \r

/// The UTF-16 offset of the code point [n] places after offset [from].
static int _offset(String s, int from, int n) {
  var i = from;
  for (var k = 0; k < n; k++) {
    i += _charAt(s, i).length;
  }
  return i;
}

/// [s] with the ASCII letters from [first] to [first] + 25 moved by [by]; the rest stays, like in every runtime.
static String _shiftLetters(String s, int first, int by) => String.fromCharCodes([
      for (final c in s.codeUnits) c >= first && c < first + 26 ? c + by : c,
    ]);

// jet:op length
static int length(String s) => s.runes.length;
// jet:op upper
static String upper(String s) => _shiftLetters(s, 0x61, -32);
// jet:op lower
static String lower(String s) => _shiftLetters(s, 0x41, 32);
// jet:op trim
static String trim(String s) {
  var a = 0, b = s.length;
  while (a < b && _isSpace(s.codeUnitAt(a))) {
    a++;
  }
  while (b > a && _isSpace(s.codeUnitAt(b - 1))) {
    b--;
  }
  return s.substring(a, b);
}
/// Counts looking for a text in [s], on top of reading both.
static void _search(String s, String part, _Work work) => work.spend(_Work.of(s) * _Work.of(part));

// jet:op contains
static bool contains(String s, String part, _Work work) {
  _search(s, part, work);
  return s.contains(part);
}
// jet:op starts_with
static bool starts_with(String s, String prefix) => s.startsWith(prefix);
// jet:op ends_with
static bool ends_with(String s, String suffix) => s.endsWith(suffix);
// jet:op index_of
static int index_of(String s, String part, _Work work) {
  _search(s, part, work);
  final i = s.indexOf(part);
  return i < 0 ? -1 : length(s.substring(0, i));
}

// jet:op substring_from
static String substring_from(String s, int start) => substring(s, start, length(s));
// jet:op substring
static String substring(String s, int start, int end) {
  final n = length(s);
  if (start < 0 || end > n || start > end) _fail(_Msg.substring_range(start, end, n));
  final from = _offset(s, 0, start);
  return s.substring(from, _offset(s, from, end - start));
}

// jet:op replace
static String replace(String s, String from, String to, _Work work) {
  if (from.isEmpty) _fail(_Msg.empty_search());
  _search(s, from, work);
  final each = 1 + _Work.of(to);
  for (var i = s.indexOf(from); i >= 0; i = s.indexOf(from, i + from.length)) {
    work.spend(each);
  }
  return s.replaceAll(from, to);
}
// jet:op split
static List<Object?> split(String s, String sep, _Work work) {
  _search(s, sep, work);
  return work.items(<Object?>[...sep.isEmpty ? s.runes.map(String.fromCharCode) : s.split(sep)]);
}

// ---------------------------------------------------------------- dates
// Times are Unix seconds (int), always read in UTC. Dates use the proleptic Gregorian
// calendar, years 0000-9999. Conversions follow Howard Hinnant's days_from_civil.

static const int _day = 86400;
static const int _minTime = -62167219200; // 0000-01-01T00:00:00Z
static const int _maxTime = 253402300799; // 9999-12-31T23:59:59Z

/// Rounds down, for a positive [b]. Dart's % is never negative, so it is the matching remainder.
static int _floorDiv(int a, int b) => a % b == 0 || a > 0 ? a ~/ b : a ~/ b - 1;

static String _pad(int n, int width) => n.toString().padLeft(width, '0');

static bool _isLeap(int y) => y % 4 == 0 && (y % 100 != 0 || y % 400 == 0);

static int _monthDays(int y, int m) => m == 2 ? (_isLeap(y) ? 29 : 28) : (m == 4 || m == 6 || m == 9 || m == 11 ? 30 : 31);

static int _daysFromCivil(int year, int m, int d) {
  final y = m <= 2 ? year - 1 : year;
  final era = _floorDiv(y, 400);
  final yoe = y - era * 400;
  final doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) ~/ 5 + d - 1;
  final doe = yoe * 365 + yoe ~/ 4 - yoe ~/ 100 + doy;
  return era * 146097 + doe - 719468;
}

static (int, int, int) _civil(int t, String what) {
  if (t < _minTime || t > _maxTime) _fail(_Msg.time_range(what, t));
  final z = _floorDiv(t, _day) + 719468;
  final era = _floorDiv(z, 146097);
  final doe = z - era * 146097;
  final yoe = (doe - doe ~/ 1460 + doe ~/ 36524 - doe ~/ 146096) ~/ 365;
  final doy = doe - (365 * yoe + yoe ~/ 4 - yoe ~/ 100);
  final mp = (5 * doy + 2) ~/ 153;
  final m = mp < 10 ? mp + 3 : mp - 9;
  return (yoe + era * 400 + (m <= 2 ? 1 : 0), m, doy - (153 * mp + 2) ~/ 5 + 1);
}

static final RegExp _iso = RegExp(
    r'^([0-9]{4})-([0-9]{2})-([0-9]{2})(?:[T ]([0-9]{2}):([0-9]{2})(?::([0-9]{2})(?:\.[0-9]+)?)?(Z|[+-][0-9]{2}:[0-9]{2})?)?$');

// jet:op time_of_string
static int time_of_string(String s) {
  Never bad() => _fail(_Msg.invalid_time(s));
  final match = _iso.firstMatch(s) ?? bad();
  int part(int i) => int.parse(match[i] ?? '0');
  final y = part(1), mo = part(2), d = part(3), h = part(4), mi = part(5), sec = part(6);
  if (mo < 1 || mo > 12 || d < 1 || d > _monthDays(y, mo) || h > 23 || mi > 59 || sec > 59) bad();
  var offset = 0;
  final zone = match[7] ?? 'Z';
  if (zone != 'Z') {
    final oh = int.parse(zone.substring(1, 3)), om = int.parse(zone.substring(4, 6));
    if (oh > 23 || om > 59) bad();
    offset = (zone.startsWith('-') ? -1 : 1) * (oh * 3600 + om * 60);
  }
  return _daysFromCivil(y, mo, d) * _day + h * 3600 + mi * 60 + sec - offset;
}

// jet:op date_of_time
static String date_of_time(int t) {
  final (y, m, d) = _civil(t, 'date()');
  return '${_pad(y, 4)}-${_pad(m, 2)}-${_pad(d, 2)}';
}

// jet:op datetime_of_time
static String datetime_of_time(int t) =>
    '${date_of_time(t)}T${_pad(hour(t), 2)}:${_pad(minute(t), 2)}:${_pad(second(t), 2)}Z';

// jet:op year
static int year(int t) => _civil(t, 'year()').$1;
// jet:op month
static int month(int t) => _civil(t, 'month()').$2;
// jet:op day
static int day(int t) => _civil(t, 'day()').$3;
// jet:op hour
static int hour(int t) => t % _day ~/ 3600;
// jet:op minute
static int minute(int t) => t % 3600 ~/ 60;
// jet:op second
static int second(int t) => t % 60;
// jet:op weekday
static int weekday(int t) => (_floorDiv(t, _day) + 3) % 7 + 1; // 1970-01-01 was a Thursday
// jet:op add_days
static int add_days(int t, int n) => add_int(t, mul_int(n, _day));

// jet:op add_months
static int add_months(int t, int n) {
  final (y, m, d) = _civil(t, 'add_months()');
  // Beyond 10000 years either way the result is out of range; checking first avoids an overflow below.
  if (n < -120000 || n > 120000) _fail(_Msg.add_months_range());
  final total = y * 12 + (m - 1) + n;
  final toYear = _floorDiv(total, 12);
  final toMonth = total % 12 + 1;
  if (toYear < 0 || toYear > 9999) _fail(_Msg.add_months_range());
  return _daysFromCivil(toYear, toMonth, min_int(d, _monthDays(toYear, toMonth))) * _day + t % _day;
}

// jet:op days_between
static int days_between(int a, int b) => _floorDiv(b, _day) - _floorDiv(a, _day);

// ---------------------------------------------------------------- json

static String _kind(Object? j) => switch (j) {
      null => 'null',
      bool() => 'boolean',
      num() => 'number',
      String() => 'string',
      List() => 'array',
      _ => 'object',
    };

// jet:op json_at
static Object? json_at(Object? j, int i) {
  if (j == null) _failMissing(_Msg.json_index_null(i));
  if (j is! List) _fail(_Msg.json_index_type(i, _kind(j)));
  if (i < 0 || i >= j.length) _failMissing(_Msg.index_out_of_range(i, j.length));
  return j[i];
}

// jet:op json_key
static Object? json_key(Object? j, String k) {
  if (j == null) _failMissing(_Msg.json_member_null(k));
  if (j is! Map) _fail(_Msg.json_member_type(k, _kind(j)));
  return j[k] ?? (j.containsKey(k) ? null : _failMissing(_Msg.json_no_key(k)));
}

// jet:op size_json
static int size_json(Object? j) => switch (j) {
      List() => j.length,
      Map() => j.length,
      _ => _fail(_Msg.json_size_type(_kind(j))),
    };

// jet:op json_get
static Object? json_get(Object? j, String k) => j is Map ? j[k] : _fail(_Msg.json_get_type(k, _kind(j)));

// jet:op json_has
static bool json_has(Object? j, String k) => j is Map && j.containsKey(k);

// jet:op json_keys
static List<Object?> json_keys(Object? j, _Work work) =>
    j is Map ? sort_string(work.texts([...j.keys])) : _fail(_Msg.json_keys_type(_kind(j)));

// jet:op json_is_null
static bool json_is_null(Object? j) => j == null;

// jet:op json_as_bool
static bool json_as_bool(Object? j) => j is bool ? j : _fail(_Msg.json_conversion('as_bool', _kind(j)));

// jet:op json_as_int
static int json_as_int(Object? j) {
  if (j is! num) _fail(_Msg.json_conversion('as_int', _kind(j)));
  return _wholeInt(j) ?? _fail(_Msg.json_conversion('as_int', _numberText(j.toDouble()))); // whole numbers such as 3.0
}

// jet:op json_as_double
static double json_as_double(Object? j) => j is num ? j.toDouble() : _fail(_Msg.json_conversion('as_double', _kind(j)));

// jet:op json_as_string
static String json_as_string(Object? j, _Work work) =>
    j is String ? work.text(j) : _fail(_Msg.json_conversion('as_string', _kind(j)));

// jet:op json_as_list
static List<Object?> json_as_list(Object? j, _Work work) =>
    j is List ? work.items(j) : _fail(_Msg.json_conversion('as_list', _kind(j)));

// ---------------------------------------------------------------- ?? (fallback)

/// The left json value, or null if it is null or missing (_JetMissing from a json access).
static Object? _present(Object? Function() left) {
  try {
    return left();
  } on _JetMissing {
    return null;
  }
}

// jet:op coalesce_json
static Object? coalesce_json(Object? Function() left, Object? Function() right) => _present(left) ?? right();
// jet:op coalesce_bool
static bool coalesce_bool(Object? Function() left, bool Function() right) {
  final v = _present(left);
  return v == null ? right() : json_as_bool(v);
}
// jet:op coalesce_int
static int coalesce_int(Object? Function() left, int Function() right) {
  final v = _present(left);
  return v == null ? right() : json_as_int(v);
}
// jet:op coalesce_double
static double coalesce_double(Object? Function() left, double Function() right) {
  final v = _present(left);
  return v == null ? right() : json_as_double(v);
}
// jet:op coalesce_string
static String coalesce_string(Object? Function() left, String Function() right, _Work work) {
  final v = _present(left);
  return v == null ? work.text(right()) : json_as_string(v, work);
}

// ---------------------------------------------------------------- math

/// A double that must become an int: finite and within the exact int range.
static int _toInt(double d, String what) {
  if (!d.isFinite || d.abs() > _maxExact) _fail(_Msg.int_range(what, _numberText(d)));
  return d == 0 ? 0 : d.toInt();
}

/// Rounds half away from zero: round(2.5) = 3, round(-2.5) = -3.
static double _roundHalfAway(double x) {
  if (!x.isFinite) return x;
  final t = x.truncateToDouble();
  return (x - t).abs() >= 0.5 ? t + (x < 0 ? -1 : 1) : t; // x - t is exact
}

// jet:op abs_int
static int abs_int(int a) => a < 0 ? neg_int(a) : a;
// jet:op abs_double
static double abs_double(double a) => a.abs();

// jet:op min_int
static int min_int(int a, int b) => b < a ? b : a;
// jet:op min_double
static double min_double(double a, double b) => a.isNaN || b.isNaN ? double.nan : (b < a ? b : a);
// jet:op max_int
static int max_int(int a, int b) => b > a ? b : a;
// jet:op max_double
static double max_double(double a, double b) => a.isNaN || b.isNaN ? double.nan : (b > a ? b : a);

// jet:op clamp_int
static int clamp_int(int x, int lo, int hi) {
  if (lo > hi) _fail(_Msg.clamp_range(lo, hi));
  return min_int(max_int(x, lo), hi);
}
// jet:op clamp_double
static double clamp_double(double x, double lo, double hi) {
  if (lo > hi) _fail(_Msg.clamp_range(_numberText(lo), _numberText(hi)));
  return min_double(max_double(x, lo), hi);
}

// jet:op floor_to_int
static int floor_to_int(double x) => _toInt(x.floorToDouble(), 'floor');
// jet:op ceil_to_int
static int ceil_to_int(double x) => _toInt(x.ceilToDouble(), 'ceil');
// jet:op round_to_int
static int round_to_int(double x) => _toInt(_roundHalfAway(x), 'round');

static const List<double> _powersOfTen = [1e0, 1e1, 1e2, 1e3, 1e4, 1e5, 1e6, 1e7, 1e8, 1e9, 1e10, 1e11, 1e12, 1e13, 1e14, 1e15];

// jet:op round_digits
static double round_digits(double x, int n) {
  if (n < -15 || n > 15) _fail(_Msg.round_places(n));
  final f = _powersOfTen[n.abs()];
  final r = n >= 0 ? _roundHalfAway(x * f) / f : _roundHalfAway(x / f) * f;
  return r == 0 ? 0.0 : r;
}

// jet:op pow_int
static int pow_int(int a, int b) {
  if (b < 0) _fail(_Msg.pow_exponent(b, a));
  var r = 1, square = a, e = b;
  while (e > 0) {
    if (e.isOdd) r = mul_int(r, square);
    if (e > 1) square = mul_int(square, square);
    e ~/= 2;
  }
  return r;
}
// jet:op pow_double
static double pow_double(double a, double b) {
  // JavaScript's Math.pow, where Dart's pow follows C: pow(1, nan) and pow(-1, inf) are 1 there.
  if (b.isNaN || (b.isInfinite && a.abs() == 1)) return double.nan;
  return math.pow(a, b).toDouble();
}

// jet:op sqrt_double
static double sqrt_double(double a) {
  if (a < 0) _fail(_Msg.sqrt_negative(_numberText(a)));
  return math.sqrt(a);
}

// ---------------------------------------------------------------- conversions

static final RegExp _intText = RegExp(r'^[+-]?[0-9]+$');
static final RegExp _doubleText = RegExp(r'^[+-]?([0-9]+\.?[0-9]*|\.[0-9]+)([eE][+-]?[0-9]+)?$');

// jet:op int_of_int
static int int_of_int(int a) => a;
// jet:op int_of_double
static int int_of_double(double d) => _toInt(d.truncateToDouble(), 'int');

// jet:op int_of_string
static int int_of_string(String s) {
  if (!_intText.hasMatch(s)) _fail(_Msg.not_an_integer(s));
  final v = int.tryParse(s); // null beyond 64 bits; in JavaScript a double, rounded
  if (v == null || v < -_maxExact || v > _maxExact) _fail(_Msg.integer_text_range(s));
  return v == 0 ? 0 : v;
}

// jet:op double_of_double
static double double_of_double(double d) => d;

// jet:op double_of_string
static double double_of_string(String s) {
  if (!_doubleText.hasMatch(s)) _fail(_Msg.not_a_number(s));
  final v = double.parse(s);
  if (!v.isFinite) _fail(_Msg.number_text_range(s));
  return v;
}

// jet:op string_of_bool
static String string_of_bool(bool b) => b.toString();
// jet:op string_of_int
static String string_of_int(int i) => i.toString();
// jet:op string_of_double
static String string_of_double(double d) {
  if (!d.isFinite) _fail(_Msg.string_not_finite(_numberText(d)));
  return _numberText(d);
}
// jet:op string_of_string
static String string_of_string(String s) => s;
// jet:ide-only:begin
}
// jet:ide-only:end
