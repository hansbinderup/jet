// Runs the conformance suite against the generated Dart runtime, from the repository root.
//
//     dart conformance/dart/run.dart [filter] [--write-bytecode DIR] [--target PRESET]
//
// --write-bytecode DIR also compiles every program that runs cases to micro-jet bytecode, as
// DIR/<suite>.jetb, for micro-jet's runner to load (conformance/c-micro: --bytecode-dir DIR).
// --target full|numeric|minimal compiles for that micro-jet preset.
import 'dart:convert';
import 'dart:io';

import '../../dist/dart/jet.dart';
import 'suite.dart';

void main(List<String> argv) {
  final args = [...argv];
  String? flag(String name) {
    final i = args.indexOf(name);
    if (i < 0 || i + 1 >= args.length) return null;
    args.removeAt(i);
    return args.removeAt(i);
  }

  final dir = flag('--write-bytecode');
  if (dir != null) Directory(dir).createSync(recursive: true);
  final suite = Suite(
    writeBytecode: dir == null ? null : (name, bytes) => File('$dir/$name.jetb').writeAsBytesSync(bytes),
    target: switch (flag('--target') ?? 'full') {
      'full' => JetTarget.full,
      'numeric' => JetTarget.numeric,
      'minimal' => JetTarget.minimal,
      final t => throw ArgumentError('--target: expected full, numeric or minimal, got $t'),
    },
  );
  final filter = args.isEmpty ? '' : args.first;
  final files = Directory('conformance/cases').listSync().whereType<File>().toList()
    ..sort((a, b) => a.path.compareTo(b.path));
  for (final f in files) {
    final name = f.uri.pathSegments.last;
    if (name.endsWith('.json') && name.contains(filter)) suite.run(name, jsonDecode(f.readAsStringSync()) as Json);
  }
  if (!suite.report('dart')) exitCode = 1;
  if (dir != null) {
    print('bytecode: ${suite.compiled} programs compiled to $dir, ${suite.notCompiled} not supported by micro-jet');
  }
}
