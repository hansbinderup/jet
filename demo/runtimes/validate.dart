import 'dart:io';

import 'package:jet_lang_runtime/jet_lang_runtime.dart';

void main() {
  // validate never throws: it returns every problem, so an editor can mark them all.
  final problems = JetProgram.validate(File('typo.jet.json').readAsStringSync());

  for (final p in problems) {
    print('${p.path}:${p.line}:${p.column} ${p.code}: ${p.message} (${p.hint})');
  }
  // steps.fee:1:4 unknown_name: unknown name 'totl' (did you mean 'total'?)
  // steps.total:1:29 unknown_field: Order has no field 'qnty' (did you mean 'qty'?)
}
