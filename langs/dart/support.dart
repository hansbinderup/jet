// Shared helpers for the Dart runtime. Spliced into jet.dart by the generator.

/// Evaluation failed: invalid input, division by zero, index out of range, a host function threw, ...
class JetRuntimeException implements Exception {
  /// Creates the exception. A host function can throw one to fail with exactly [message].
  JetRuntimeException(this.message, {this.cause});

  /// What went wrong.
  final String message;

  /// What a host function threw, if that is why evaluation failed.
  final Object? cause;

  @override
  String toString() => 'JetRuntimeException: $message';
}

/// Missing data in a json access chain (no such key, index out of range, null on the way). `??` catches it.
class _JetMissing extends JetRuntimeException {
  _JetMissing(super.message);
}

Never _fail(String message) => throw JetRuntimeException(message);

Never _failMissing(String message) => throw _JetMissing(message);

/// What an evaluation may still do (SPEC.md, "Work"), and what is counted for each kind of thing.
class _Work {
  _Work(this._limit) : _left = _limit;
  static const _perText = @@WORK_TEXT@@; // characters
  final int _limit;
  int _left;

  void spend(int n) {
    _left -= n;
    if (_left < 0) _fail(_Msg.too_much_work(_limit));
  }

  /// What a text counts.
  static int of(String s) => s.length < _perText ? 0 : s.runes.length ~/ _perText;

  // Each counts an operator's argument and returns it.
  String text(String s) {
    if (s.length >= _perText) spend(of(s));
    return s;
  }

  List<Object?> items(List<Object?> xs) {
    spend(xs.length);
    return xs;
  }

  List<Object?> texts(List<Object?> xs) {
    for (final x in items(xs)) {
      text(x as String);
    }
    return xs;
  }
}

/// Whether this is compiled to JavaScript, where every number is a double: ints are exact only up to
/// 2^53, `3.0 is int` is true, and bitwise operators work on 32 bits.
const bool _js = identical(0, 0.0);

/// The largest int that is exact in every runtime: 2^53 - 1.
const int _maxExact = 9007199254740991;

/// A number as double: the elements of a list of doubles may still be ints.
double _num(Object? x) => (x as num).toDouble();

List<Object?> _list(Object? x) => x as List<Object?>;

/// The int a number holds, or null if it isn't whole or doesn't fit. The double -2^63 doesn't, as it is
/// also what -2^63 - 1 is rounded to.
int? _wholeInt(num v) {
  if (!_js && v is int) return v;
  final d = v.toDouble();
  if (!d.isFinite || d != d.truncateToDouble()) return null;
  if (_js ? d.abs() > _maxExact : (d <= -9223372036854775808.0 || d >= 9223372036854775808.0)) return null;
  return d == 0 ? 0 : d.toInt(); // no -0 in JavaScript
}

bool _isSurrogate(int unit) => unit >= 0xD800 && unit <= 0xDFFF;

/// Compares by Unicode code point (not UTF-16 unit), as the spec requires.
int _compareStrings(String a, String b) {
  final n = a.length < b.length ? a.length : b.length;
  for (var i = 0; i < n; i++) {
    final x = a.codeUnitAt(i);
    final y = b.codeUnitAt(i);
    if (x == y) continue;
    // Surrogates (U+D800-DFFF) encode code points above U+FFFF, so they sort after U+E000-FFFF.
    if (_isSurrogate(x) != _isSurrogate(y)) return _isSurrogate(x) ? 1 : -1;
    return x - y;
  }
  return a.length - b.length;
}

/// The shortest text that reads back exactly, formatted like JavaScript (3.0 -> "3", 1e21 -> "1e+21").
String _numberText(double d) {
  if (d == 0) return '0'; // -0.0 too
  // Dart formats doubles as JavaScript does, but for the ".0" of whole numbers (not in JavaScript itself).
  final s = d.toString();
  return s.endsWith('.0') ? s.substring(0, s.length - 2) : s;
}

/// The character at [i], which can be two UTF-16 units; empty at the end.
String _charAt(String s, int i) {
  if (i >= s.length) return '';
  final pair = i + 1 < s.length && s.codeUnitAt(i) & 0xFC00 == 0xD800 && s.codeUnitAt(i + 1) & 0xFC00 == 0xDC00;
  return s.substring(i, i + (pair ? 2 : 1));
}
