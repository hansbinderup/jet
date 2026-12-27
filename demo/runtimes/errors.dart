import 'dart:convert';
import 'dart:io';

import 'package:jet_lang_runtime/jet_lang_runtime.dart';

void main() {
  // A broken rule fails when it loads, so it can be rejected on upload.
  try {
    JetProgram(File('typo.jet.json').readAsStringSync());
  } on JetException catch (e) {
    print('rejected: ${e.message}'); // rejected: steps.fee, column 4: unknown name 'totl'
  }

  // A valid rule can still fail on bad input while it runs.
  final split = JetProgram(File('split.jet.json').readAsStringSync());
  for (final people in [4, 0]) {
    try {
      print(jsonEncode(split.evaluate({'bill': 100, 'people': people}))); // {"share":25}
    } on JetRuntimeException catch (e) {
      print('failed: ${e.message}'); // failed: division by zero
    }
  }
}
