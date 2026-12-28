# Flutter demo

A shipping fee that comes from a Jet rule. Edit the rule and the fee follows. A
broken rule is refused, and the one before stays in use. It is all in
[`lib/main.dart`](lib/main.dart).

[Try it in the browser](https://hansbinderup.github.io/jet/flutter/)

You need Flutter 3.47 or newer and Python 3. From the repository root:

```sh
python3 generator/package.py dart   # builds the Dart runtime the demo uses
cd examples/flutter
flutter run -d chrome
```

For a phone, run `flutter create --platforms android,ios .` first.
