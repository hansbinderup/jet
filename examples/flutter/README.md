# Flutter demo

A shipping fee that comes from a Jet rule. Edit the rule and the fee follows. A
broken rule is refused, and the one before stays in use. It is all in
[`lib/main.dart`](lib/main.dart).

[Try it in the browser](https://hansbinderup.github.io/jet/flutter/)

You need Flutter 3.47 or newer. From this folder:

```sh
flutter run -d chrome
```

For a phone, run `flutter create --platforms android,ios .` first.

The demo uses [`jet_lang_runtime`](https://pub.dev/packages/jet_lang_runtime) 0.8 from pub.dev, whose rules still say `"jet": "0.1"`.
