// The conformance suite compiled to JavaScript or WebAssembly, as Flutter web compiles an app. run-web.mjs
// builds and runs it.
import 'dart:convert';
import 'dart:js_interop';
import 'dart:typed_data';

import 'suite.dart';

/// The case files: a JSON object with the text of each by name.
@JS()
external String get jetCases;

@JS()
external void jetBytecode(String name, JSUint8Array bytes);

/// Called at the end, with whether everything passed.
@JS()
external void jetDone(bool ok);

void main() {
  const web = identical(0, 0.0) ? 'dart (JavaScript)' : 'dart (WebAssembly)';
  final suite = Suite(writeBytecode: (name, Uint8List bytes) => jetBytecode(name, bytes.toJS));
  for (final MapEntry(:key, :value) in (jsonDecode(jetCases) as Json).entries) {
    suite.run(key, jsonDecode(value as String) as Json);
  }
  jetDone(suite.report(web));
}
