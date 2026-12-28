// Fuzzer for the Dart runtime. Checks the contract every runtime shares (fuzz/README.md):
//   1. JetProgram.validate never throws, whatever the bytes.
//   2. JetProgram(...) throws only JetException.
//   3. validate reports no problems exactly when JetProgram(...) succeeds.
//   4. evaluate throws only JetRuntimeException.
// It also compiles every rule that loads to micro-jet bytecode, which throws only JetException.
//
//     fuzz [--seconds 60] [--seed N] [--dict jet.dict] [--crashes DIR] <seed files or directories>
//
// libFuzzer can't drive Dart code, so this changes the seeds itself, without a view of which code an
// input reaches. Every seed runs as it is first; with --seconds 0 that is all, to replay a crash. Input
// number i depends only on the seeds and --seed, so the main isolate can tell which one hangs.
import 'dart:async';
import 'dart:convert';
import 'dart:io';
import 'dart:isolate';
import 'dart:math';
import 'dart:typed_data';

import '../../dist/dart/jet.dart';

const maxLength = 4096, hangAfter = Duration(seconds: 10);

// The same host functions in every harness, so programs that call them load everywhere.
final functions = {
  'limit': JetFunction('double, double, double -> double', (a) => min(max(a[0] as double, a[1] as double), a[2] as double)),
  'count_keys': JetFunction(
      'json -> int', (a) => switch (a[0]) { Map(:final length) => length, List(:final length) => length, _ => 0 }),
  'bad_result': JetFunction('int -> int', (_) => 'oops'),
  'boom': JetFunction('int -> int', (_) => throw StateError('boom')),
};

/// Runs one input; returns what is wrong with the runtime, or null.
String? check(Uint8List data) {
  final nul = data.indexOf(0);
  final text = utf8.decode(nul < 0 ? data : data.sublist(0, nul), allowMalformed: true);
  final inputs = nul < 0 ? '{}' : utf8.decode(data.sublist(nul + 1), allowMalformed: true);

  final List<JetProblem> problems;
  try {
    problems = JetProgram.validate(text, functions: functions);
  } catch (e, stack) {
    return 'validate threw $e\n$stack';
  }
  final JetProgram program;
  try {
    // A low limit on work keeps every input fast: at the default, an instrumented runtime can take many seconds.
    program = JetProgram(text, functions: functions, maxWork: 100000);
  } on JetException catch (e) {
    return problems.isEmpty ? 'loading failed but validate found no problems: $e' : null;
  } catch (e, stack) {
    return 'loading threw something other than JetException: $e\n$stack';
  }
  if (problems.isNotEmpty) return 'validate found problems but loading succeeded: ${problems.first}';

  try {
    JetBytecode.compile(text, functions: functions);
  } on JetException catch (e) {
    if (e.code != 'unsupported') return 'a rule that loads failed to compile: $e';
  } catch (e, stack) {
    return 'compile threw something other than JetException: $e\n$stack';
  }
  try {
    program.evaluateText(inputs);
  } on JetRuntimeException {
    // a clean failure
  } catch (e, stack) {
    return 'evaluate threw something other than JetRuntimeException: $e\n$stack';
  }
  return null;
}

/// The inputs: the seeds as they are, then mutations of them.
class Inputs {
  Inputs(this.seeds, this.words, this.seed);
  final List<Uint8List> seeds, words;
  final int seed;

  Uint8List operator [](int i) {
    if (i < seeds.length) return seeds[i];
    final random = Random((seed + 1) * 0x9E3779B1 + i);
    final data = seeds[random.nextInt(seeds.length)];
    // Random bytes mostly give text that isn't JSON, which tests little: usually change values inside it.
    final changed = random.nextInt(4) == 0 ? null : _changeValues(data, random);
    return changed ?? _changeBytes(data, random, 1 + random.nextInt(6));
  }

  /// Changes a few expressions, types and input values, or null if the seed isn't JSON.
  Uint8List? _changeValues(Uint8List data, Random random) {
    try {
      final parts = utf8.decode(data).split('\u0000').map(jsonDecode).toList();
      for (var n = 1 + random.nextInt(3); n > 0; n--) {
        final k = random.nextInt(parts.length);
        parts[k] = _changeValue(parts[k], random, k == 0);
      }
      final out = utf8.encode(parts.map(jsonEncode).join('\u0000'));
      return out.length > maxLength ? null : out;
    } on FormatException {
      return null;
    } on JsonUnsupportedObjectError {
      return null; // a number too large for a double was read as infinity, which JSON can't hold
    }
  }

  static const _values = [null, true, 0, -1, 1.5, 1e300, 9007199254740993, -9223372036854775808, '', 'é😀', <Object>[], <String, Object>{}];

  Object? _changeValue(Object? v, Random random, bool program) {
    if (v is Map && v.isNotEmpty) {
      final key = v.keys.elementAt(random.nextInt(v.length));
      if (program && key == 'jet') return v;
      return {...v, key: _changeValue(v[key], random, program)};
    }
    if (v is List && v.isNotEmpty && random.nextInt(4) > 0) {
      final at = random.nextInt(v.length);
      return [...v]..[at] = _changeValue(v[at], random, program);
    }
    if (v is String && (program || random.nextBool())) {
      return utf8.decode(_changeBytes(utf8.encode(v), random, 1 + random.nextInt(2)), allowMalformed: true);
    }
    return _values[random.nextInt(_values.length)];
  }

  Uint8List _changeBytes(List<int> from, Random random, int times) {
    Uint8List any(List<Uint8List> from) => from[random.nextInt(from.length)];
    var data = [...from];
    for (var n = times; n > 0; n--) {
      final a = random.nextInt(data.length + 1);
      final b = min(data.length, a + random.nextInt(random.nextInt(8) == 0 ? 200 : 12));
      switch (random.nextInt(8)) {
        case 0 || 1 when words.isNotEmpty: // a token of the language, instead of what was there
          data.replaceRange(a, random.nextBool() ? a : b, any(words));
        case 2:
          data.removeRange(a, b);
        case 3: // repeat a part, for nesting and long chains
          final part = data.sublist(a, b);
          data.insertAll(a, [for (var k = random.nextInt(random.nextInt(8) == 0 ? 150 : 4); k >= 0; k--) ...part]);
        case 4: // a part of another seed
          final other = any(seeds);
          final start = random.nextInt(other.length + 1);
          data.replaceRange(a, b, other.sublist(start, min(other.length, start + random.nextInt(60))));
        case 5: // move a part
          final part = data.sublist(a, b);
          data.removeRange(a, b);
          data.insertAll(random.nextInt(data.length + 1), part);
        case 6: // another digit or letter
          final at = data.indexWhere((c) => c >= 0x30 && c <= 0x7A, a);
          if (at >= 0) data[at] = 0x30 + random.nextInt(0x4B);
        default:
          data.insert(a, random.nextInt(256));
      }
      if (data.length > maxLength) data = data.sublist(0, maxLength);
    }
    return Uint8List.fromList(data);
  }
}

/// Runs inputs until told to stop: sends the number of each before it runs, and what is wrong after a bug.
void work((SendPort, Inputs, int) job) {
  final (port, inputs, seconds) = job;
  final time = Stopwatch()..start();
  for (var i = 0; i < inputs.seeds.length || time.elapsed.inSeconds < seconds; i++) {
    port.send(i);
    final bug = check(inputs[i]);
    if (bug != null) Isolate.exit(port, bug);
  }
  Isolate.exit(port, true);
}

/// The words of a libFuzzer dictionary: one per line, in quotes, with \" \\ and \xNN.
List<Uint8List> readDictionary(String path) => [
      for (final line in File(path).readAsLinesSync())
        if (line.startsWith('"'))
          utf8.encode(line.substring(1, line.length - 1).replaceAllMapped(RegExp(r'\\(x[0-9a-fA-F]{2}|.)'),
              (m) => m[1]!.length == 3 ? String.fromCharCode(int.parse(m[1]!.substring(1), radix: 16)) : m[1]!)),
    ];

Future<void> main(List<String> args) async {
  final options = {'--seconds': '60', '--seed': '${Random().nextInt(1 << 32)}', '--dict': '', '--crashes': '.'};
  final files = <File>[];
  for (var i = 0; i < args.length; i++) {
    if (options.containsKey(args[i])) {
      options[args[i]] = args[++i];
    } else if (FileSystemEntity.isDirectorySync(args[i])) {
      files.addAll(Directory(args[i]).listSync().whereType<File>());
    } else {
      files.add(File(args[i]));
    }
  }
  files.sort((a, b) => a.path.compareTo(b.path));
  if (files.isEmpty) throw ArgumentError('no seeds');
  final inputs = Inputs(
    [for (final f in files) f.readAsBytesSync()],
    options['--dict']!.isEmpty ? [] : readDictionary(options['--dict']!),
    int.parse(options['--seed']!),
  );
  print('${inputs.seeds.length} seeds, --seed ${inputs.seed}');

  final time = Stopwatch()..start();
  final sinceLast = Stopwatch()..start();
  final port = ReceivePort();
  var last = 0;
  final worker = await Isolate.spawn(work, (port.sendPort, inputs, int.parse(options['--seconds']!)));
  Never fail(String bug) {
    final data = inputs[last];
    var hash = 0;
    for (final b in data) {
      hash = (hash * 31 + b) & 0xFFFFFFFF;
    }
    final file = File('${options['--crashes']}/dart-crash-${hash.toRadixString(16).padLeft(8, '0')}');
    file.writeAsBytesSync(data);
    print('$bug\nInput $last, saved as ${file.path}: ${jsonEncode(utf8.decode(data, allowMalformed: true))}');
    exit(1);
  }

  Timer.periodic(const Duration(seconds: 1), (_) {
    if (sinceLast.elapsed > hangAfter) fail('hangs: still running after ${hangAfter.inSeconds} seconds');
  });
  await for (final message in port) {
    if (message is String) fail(message);
    if (message == true) break;
    last = message as int;
    sinceLast.reset();
  }
  worker.kill();
  // As libFuzzer says it, for scripts/fuzz-totals.py.
  print('Done ${last + 1} runs in ${time.elapsed.inSeconds} second(s)');
  exit(0);
}
