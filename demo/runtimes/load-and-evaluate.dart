import 'dart:convert';
import 'dart:io';

import 'package:jet_lang_runtime/jet_lang_runtime.dart';

void main() {
  // Load once: parses and type-checks the rule. In Flutter, read the text from an asset or a download.
  final rules = JetProgram(File('shipping.jet.json').readAsStringSync()); // throws JetException: see Handle errors

  // Evaluate as often as you like. Each call throws JetRuntimeException on bad inputs.
  final basket = [{'price': 120.5, 'qty': 2}, {'price': 30, 'qty': 1}];

  final sweden = rules.evaluate({'orders': basket, 'country': 'SE'});
  print(jsonEncode(sweden)); // {"fee":39,"total":271.0}

  final member = rules.evaluate({'orders': basket, 'country': 'US', 'is_member': true});
  print(jsonEncode(member)); // {"fee":0,"total":271.0}
}
