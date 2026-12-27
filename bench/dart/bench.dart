// Benchmarks the Dart runtime on bench/cases, compiled ahead of time as Flutter compiles a release app.
//
// bench/run.sh copies this file next to the runtime it measures, which is the jet.dart below.
//
// Times "load" (JetProgram from the program text) and "evaluate" (evaluate on parsed inputs) as the
// median of several rounds, each long enough to be steady. Dart can't count allocations, so there is no memory.
import 'dart:convert';
import 'dart:io';
import 'dart:math';

import 'jet.dart';

typedef Json = Map<String, Object?>;

/// Results go here, so the compiler can't drop the work.
Object? sink;

int repeat(int n, Object? Function() f) {
  final time = Stopwatch()..start();
  for (var i = 0; i < n; i++) {
    sink = f();
  }
  return time.elapsedMicroseconds;
}

/// Median nanoseconds per call over 7 rounds of at least 100 ms each.
double timeNs(Object? Function() f) {
  var n = 1;
  while (repeat(n, f) < 100000) {
    n *= 2;
  }
  return ([for (var i = 0; i < 7; i++) repeat(n, f) * 1000 / n]..sort())[3];
}

/// Repeats each list named in "scale" up to its length; copy k adds k * length to an element's "id".
Json scaled(Json test) {
  final inputs = test['inputs'] as Json;
  return {
    ...inputs,
    for (final MapEntry(:key, :value) in (test['scale'] as Json? ?? const {}).entries)
      key: [for (var i = 0; i < (value as int); i++) item(inputs[key] as List, i)],
  };
}

Object? item(List<Object?> src, int i) => switch (src[i % src.length]) {
      final Json x when x['id'] is int => {...x, 'id': (x['id'] as int) + i ~/ src.length * src.length},
      final x => x,
    };

/// Deep equality where numbers compare with a small relative tolerance.
bool close(Object? a, Object? b) => switch ((a, b)) {
      (Map a, Map b) => a.length == b.length && a.keys.every((k) => b.containsKey(k) && close(a[k], b[k])),
      (List a, List b) => a.length == b.length && a.indexed.every((e) => close(e.$2, b[e.$1])),
      (num a, num b) => a == b || (a - b).abs() <= 1e-9 * max(a.abs(), b.abs()),
      _ => a == b,
    };

void main(List<String> argv) {
  final args = [...argv];
  final at = args.indexOf('--json');
  final jsonOut = at < 0 ? null : (args..removeAt(at)).removeAt(at);
  if (args.isEmpty) {
    stderr.writeln('usage: bench <cases dir> [--json out.json] [filter]');
    exit(2);
  }
  final filter = args.length > 1 ? args[1] : '';
  final files = Directory(args[0]).listSync().whereType<File>().where((f) => f.path.endsWith('.json')).toList()
    ..sort((a, b) => a.path.compareTo(b.path));

  final results = <Json>[];
  for (final file in files.where((f) => f.uri.pathSegments.last.contains(filter))) {
    final test = jsonDecode(file.readAsStringSync()) as Json;
    final name = test['name'] as String;
    final text = jsonEncode(test['program']);
    final inputs = scaled(test);
    final program = JetProgram(text);
    final got = program.evaluate(inputs);
    if (!close(got, test['outputs'])) {
      stderr.writeln('$name: outputs differ from the case file:\n  got  $got\n  want ${test['outputs']}');
      exit(1);
    }
    for (final (phase, f) in [('load', () => JetProgram(text)), ('evaluate', () => program.evaluate(inputs))]) {
      final ns = timeNs(f);
      print('${name.padRight(18)} ${phase.padRight(9)} ${(ns / 1000).toStringAsFixed(1).padLeft(12)} µs');
      results.add({'case': name, 'phase': phase, 'ns': ns});
    }
  }
  if (jsonOut != null) {
    File(jsonOut).writeAsStringSync('${jsonEncode({'runtime': 'dart', 'dart': Platform.version, 'results': results})}\n');
  }
}
