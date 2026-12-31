# jet_lang_runtime for Dart and Flutter

The Dart runtime for [Jet](https://github.com/hansbinderup/jet): readable,
CEL-like rules written in JSON, loaded and type-checked at runtime. Pure Dart
with no dependencies, so it runs everywhere Flutter does, the web included.
Dart 3.0+, Flutter 3.10+.

```sh
flutter pub add jet_lang_runtime   # or: dart pub add jet_lang_runtime
```

```dart
import 'package:jet_lang_runtime/jet_lang_runtime.dart';

void main() {
  // Throws JetException if the rule is broken.
  final rules = JetProgram('''
    {
      "jet": "1",
      "inputs": { "total": "double", "is_member": "bool = false" },
      "steps": { "fee": "if is_member || total >= 500 then 0 else 39" },
      "outputs": ["fee"]
    }
  ''');

  // Throws JetRuntimeException on bad inputs.
  final outputs = rules.evaluate({'total': 120});
  print(outputs['fee']); // 39
}
```

Both calls can throw. The guide's
[Errors](https://github.com/hansbinderup/jet/blob/main/docs/languages/dart.md#errors)
section shows how to catch them.

- [Dart and Flutter guide](https://github.com/hansbinderup/jet/blob/main/docs/languages/dart.md)
- [Language reference](https://github.com/hansbinderup/jet/blob/main/SPEC.md)
- [Try it in the browser](https://hansbinderup.github.io/jet/#sandbox)

This package is generated from the Jet repository; report issues and send
changes there.
