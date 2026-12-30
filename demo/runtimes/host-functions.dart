import 'dart:convert';
import 'dart:io';

import 'package:jet_lang_runtime/jet_lang_runtime.dart';

void main() {
  // The app supplies matches(text, regex). Arguments arrive as a list.
  final functions = JetFunctions()
    ..add('matches', 'string, string -> bool', (args) => RegExp(args[1] as String).hasMatch(args[0] as String));

  // Signatures are checked when the rule loads, before anything runs: a mismatch
  // is a load error, like any other mistake in the rule (see Handle errors).
  final rules = JetProgram(File('signup.jet.json').readAsStringSync(), functions: functions);

  final ok = rules.evaluate({'email': ' Ada@Example.com ', 'username': 'ada_l'});
  print(jsonEncode(ok)); // {"valid":true,"email_ok":true,"username_ok":true}

  final bad = rules.evaluate({'email': 'ada@example', 'username': 'Ada L'});
  print(jsonEncode(bad)); // {"valid":false,"email_ok":false,"username_ok":false}
}
