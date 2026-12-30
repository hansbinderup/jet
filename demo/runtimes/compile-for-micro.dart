import 'dart:io';

import 'package:jet_lang_runtime/jet_lang_runtime.dart';

void main() {
  // Compile on the server or in the app; devices load the file with microjet_load_bytecode.
  final rules = File('shipping.jet.json').readAsStringSync();
  final bytes = JetBytecode.compile(rules);
  File('shipping.jetb').writeAsBytesSync(bytes);
  print('shipping.jetb: ${bytes.length} bytes'); // shipping.jetb: 370 bytes

  // Compile for the device's micro-jet build. A rule it can't run fails here, not on the device.
  try {
    JetBytecode.compile(rules, target: JetTarget.numeric);
  } on JetException catch (e) {
    print('${e.code}: ${e.message}'); // unsupported: the target has no strings ...
  }
}
