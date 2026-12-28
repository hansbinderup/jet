// The conformance suite, without anything that needs files, so that it runs natively (run.dart) and
// as JavaScript (web.dart).
import 'dart:convert';
import 'dart:typed_data';

import '../../dist/dart/jet.dart';

typedef Json = Map<String, Object?>;

const fetchUrl = 'https://api.example/items';
const fetchResponse =
    '{"data": {"items": [{"name": "apple", "price": 10.5, "tags": ["fruit"]}, {"name": "bread", "price": 2, "tags": []}], "count": 2, "next": null}}';

/// Test host functions; see conformance/README.md.
final testFunctions = {
  'matches': JetFunction('string, string -> bool', (a) => RegExp(a[1] as String).hasMatch(a[0] as String)),
  'limit': JetFunction('double, double, double -> double', (a) => (a[0] as double).clamp(a[1] as double, a[2] as double)),
  'total_qty': JetFunction('list<Item> -> int', (a) => (a[0] as List).fold<int>(0, (s, x) => s + ((x as Json)['qty'] as int))),
  'point': JetFunction('int, int -> Point', (a) => {'x': a[0], 'y': a[1]}),
  'bad_result': JetFunction('int -> int', (_) => 'oops'),
  'boom': JetFunction('int -> int', (_) => throw StateError('boom')),
  'fetch': JetFunction('string -> json', (a) => a[0] == fetchUrl ? jsonDecode(fetchResponse) : {'error': 'not found'}),
  'count_keys': JetFunction('json -> int', (a) => switch (a[0]) {
        Map(:final length) => length,
        List(:final length) => length,
        _ => throw ArgumentError('not a container'),
      }),
};

/// Deep equality; Dart's == compares numbers by value (3 == 3.0).
bool same(Object? a, Object? b) => switch ((a, b)) {
      (List a, List b) => a.length == b.length && a.indexed.every((e) => same(e.$2, b[e.$1])),
      (Map a, Map b) => a.length == b.length && a.keys.every((k) => b.containsKey(k) && same(a[k], b[k])),
      _ => a == b,
    };

class Suite {
  /// Where compiled programs go, if anywhere: the case file's name without .json, and the bytecode.
  Suite({this.writeBytecode, this.target = JetTarget.full});
  final void Function(String name, Uint8List bytes)? writeBytecode;
  final JetTarget target;

  int passed = 0, compiled = 0, notCompiled = 0;
  final failures = <String>[];

  void check(String where, String? problem) => problem == null ? passed++ : failures.add('$where: $problem');

  /// validate() must agree with loading: no problems for a good program, the listed ones otherwise.
  String? _checkProblems(Json suite, List<JetProblem> problems) {
    final want = suite['problems'] as List?;
    if (want != null) {
      if (problems.length != want.length) return 'expected ${want.length} problems, got $problems';
      for (final (i, got) in problems.indexed) {
        final w = want[i] as Json;
        final given = {'code': got.code, 'path': got.path, 'line': got.line, 'column': got.column, 'hint': got.hint};
        for (final MapEntry(:key, :value) in given.entries) {
          if (w[key] != value) return 'problem $i: expected $key ${w[key]}, got $got';
        }
        final message = w['message'] as String? ?? '';
        if (!got.message.contains(message)) return "problem $i: expected message containing '$message', got $got";
      }
      return null;
    }
    final text = suite['compile_error'] as String?;
    if (text != null) {
      return problems.any((p) => '${p.path}: ${p.message}'.contains(text))
          ? null
          : "expected a problem containing '$text', got $problems";
    }
    return problems.isEmpty ? null : 'expected no problems, got $problems';
  }

  /// A JetException must carry the same problems as validate(), and be the first of them.
  String? _checkError(JetException e, List<JetProblem> problems) {
    if (problems.isEmpty) return '$e';
    final want = problems.first;
    if ((e.code, e.path, e.line, e.column, e.hint) != (want.code, want.path, want.line, want.column, want.hint) ||
        !e.message.endsWith(want.message)) {
      return 'expected the first problem, $want, got ${e.code}: ${e.message}';
    }
    return e.problems.length == problems.length && e.problems.indexed.every((p) => p.$2 == problems[p.$1])
        ? null
        : 'expected the problems $problems, got ${e.problems}';
  }

  /// Loads a suite's program and runs its cases.
  void run(String file, Json suite) {
    final functions = {
      for (final name in suite['functions'] as List? ?? const []) name as String: testFunctions[name]!,
      for (final MapEntry(:key, :value) in (suite['fixed_functions'] as Json? ?? const {}).entries)
        key: JetFunction((value as Json)['sig'] as String, (_) => value['returns']),
    };
    // "source": raw text, for invalid JSON
    final parsed = suite['program'] as Json?;
    final source = suite['source'] as String? ?? jsonEncode(parsed);
    for (final f in (suite['bad_functions'] as List? ?? const []).cast<Json>()) {
      final want = "function '${f['name']}': ${f['error']}";
      String? got = 'loaded';
      try {
        JetProgram(source, functions: {f['name'] as String: JetFunction(f['sig'] as String, (_) => null)});
      } on JetException catch (e) {
        got = e.code == 'invalid_function' && e.message.contains(want) ? null : 'got ${e.code}, ${e.message}';
      }
      check('$file: $want', got);
    }

    final problems = JetProgram.validate(source, functions: functions);
    final wrong = _checkProblems(suite, problems) ??
        (parsed == null ? null : _checkProblems(suite, JetProgram.validateJson(parsed, functions: functions)));
    if (wrong != null) return check('$file: validate', wrong);

    final JetProgram program;
    try {
      program = JetProgram(source, functions: functions);
    } on JetException catch (e) {
      return check('$file: load', _checkError(e, problems));
    }
    if (problems.isNotEmpty) return check(file, 'expected a load error, ${problems.first.message}');
    final names = [(parsed!['inputs'] as Json? ?? const {}).keys.toList(), parsed['outputs']];
    final given = [program.inputNames, program.outputNames];
    check('$file: names', same(given, names) ? null : 'expected the names $names, got $given');
    if (parsed['jet'] != JetProgram.version) check(file, 'version is ${JetProgram.version}');
    if (writeBytecode != null) _compile(file, source, functions);
    // A program that is already parsed loads the same.
    final fromJson = JetProgram.fromJson(parsed, functions: functions);

    for (final c in (suite['cases'] as List).cast<Json>()) {
      final wantError = c['error'] == true;
      // Each case runs with inputs as values and as JSON text; "inputs_text" has only the text.
      final text = c['inputs_text'] as String?;
      final runs = {
        if (text == null) 'values': () => program.evaluate(c['inputs'] as Json),
        if (text == null) 'parsed program': () => fromJson.evaluate(c['inputs'] as Json),
        'text': () => program.evaluateText(text ?? jsonEncode(c['inputs'])),
      };
      for (final MapEntry(key: how, value: run) in runs.entries) {
        String? problem;
        try {
          final out = run();
          if (wantError) {
            problem = 'expected an error, got $out';
          } else if (!same(out, c['outputs'])) {
            problem = 'expected ${c['outputs']}, got $out';
          } else if (how == 'values') {
            problem = _checkWork(c, source, functions);
          }
        } on JetRuntimeException catch (e) {
          if (!wantError) problem = 'threw $e';
        } catch (e) {
          problem = 'threw ${e.runtimeType}: $e'; // any other exception is a runtime bug
        }
        check('$file [${c['name']}] ($how)', problem);
      }
    }
  }

  /// "work" in a case: evaluating passes with that as its limit, and not with one less.
  String? _checkWork(Json c, String source, Map<String, JetFunction> functions) {
    final work = c['work'] as int?;
    if (work == null) return null;
    String? error(int limit) {
      try {
        JetProgram(source, functions: functions, maxWork: limit).evaluate(c['inputs'] as Json);
        return null;
      } on JetRuntimeException catch (e) {
        return e.message;
      }
    }

    final at = error(work);
    if (at != null) return 'with $work as its limit: $at';
    if (work == 0) return null;
    final below = error(work - 1) ?? 'passes too';
    return below.contains('more work than its limit of ${work - 1}') ? null : 'with ${work - 1} as its limit: $below';
  }

  void _compile(String file, String source, Map<String, JetFunction> functions) {
    try {
      final bytes = JetBytecode.compile(source, functions: functions, target: target);
      writeBytecode!(file.replaceFirst(RegExp(r'\.json$'), ''), bytes);
      compiled++;
    } on JetException catch (e) {
      e.code == 'unsupported' ? notCompiled++ : check('$file: compile', '${e.code}: ${e.message}');
    }
  }

  /// Prints the result, and returns whether everything passed.
  bool report(String name) {
    for (final f in failures) {
      print('FAIL $f');
    }
    print('$name: $passed passed, ${failures.length} failed');
    return failures.isEmpty;
  }
}
