// Runs cases for fuzz/compare/compare.py, which explains the protocol, on the Dart runtime.
import 'dart:convert';
import 'dart:io';

import '../../../dist/dart/jet.dart';

final functions = {
  'limit': JetFunction('double, double, double -> double', (a) {
    final [x as double, lo as double, hi as double] = a;
    return x < lo ? lo : (x > hi ? hi : x);
  }),
  'count_keys': JetFunction(
      'json -> int', (a) => switch (a[0]) { Map(:final length) => length, List(:final length) => length, _ => 0 }),
  'echo': JetFunction('json -> json', (a) => a[0]),
  'bad_result': JetFunction('int -> int', (_) => 'oops'),
  'boom': JetFunction('int -> int', (_) => throw 'boom'),
};

Map<String, Object?> run(String program, String inputs, int maxWork) {
  try {
    final problems = JetProgram.validate(program, functions: functions);
    if (problems.isNotEmpty) return {'problems': problems};
    return {'outputs': JetProgram(program, functions: functions, maxWork: maxWork).evaluateText(inputs)};
  } on JetRuntimeException catch (e) {
    return {'error': e.message};
  } catch (e, stack) {
    return {'crash': '$e\n$stack'};
  }
}

/// JSON has no NaN and infinity: null, as the other runtimes' JSON text has it.
Object? finite(Object? v) => switch (v) {
      double(isFinite: false) => null,
      List() => [for (final x in v) finite(x)],
      Map() => {for (final MapEntry(:key, :value) in v.entries) key: finite(value)},
      _ => v,
    };

Future<void> main() async {
  // LineSplitter would also end a line at a carriage return, but compare.py sends none.
  await for (final line in stdin.transform(utf8.decoder).transform(const LineSplitter())) {
    final [program, inputs, maxWork] = line.split('\t');
    stdout.writeln(jsonEncode(finite(run(program, inputs, int.parse(maxWork)))));
  }
}
