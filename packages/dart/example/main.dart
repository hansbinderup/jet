// A tiny app that uses the package. CI runs it to check that the built package installs and works.
import 'dart:convert';

import 'package:jet_lang_runtime/jet_lang_runtime.dart';

void main() {
  // Load once: parses and type-checks the rule.
  final rules = JetProgram('''
    {
      "jet": "0.1",
      "inputs": { "total": "double", "is_member": "bool = false" },
      "steps": { "fee": "if is_member || total >= 500 then 0 else 39" },
      "outputs": ["fee"]
    }
  ''');

  // Evaluate as often as you like.
  final outputs = rules.evaluate({'total': 120});
  if (outputs['fee'] != 39) throw StateError('unexpected $outputs');

  // validate() lists every problem instead of throwing, for a rule editor.
  final problems = JetProgram.validate('{"jet": "0.1", "steps": {"a": "b + 1"}, "outputs": ["a"]}');
  if (problems.single.code != 'unknown_name') throw StateError('expected unknown_name, got $problems');

  try {
    JetProgram('{');
    throw StateError('expected a JetException');
  } on JetException catch (e) {
    print('As expected, a broken rule fails to load: ${e.message}');
  }
  print('jet_lang_runtime (Dart) package OK ${jsonEncode(outputs)}');
}
