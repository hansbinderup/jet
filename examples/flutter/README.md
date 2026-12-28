# Flutter demo

A small shop whose prices come from a Jet rule. Edit the rule's JSON next to it
(on a phone, in the Rule tab) and the discount, the shipping, the total and the
message change as you type. A rule with a mistake is refused, with what is wrong
and where, and the shop keeps the last one that worked.

[Try it in the browser](https://hansbinderup.github.io/jet/flutter/)

## Run it

You need Flutter 3.47 or newer and Python 3. From the repository root, build the Dart
runtime the demo uses, then start it in Chrome:

```sh
python3 generator/package.py dart
cd examples/flutter
flutter run -d chrome
```

For a phone, let Flutter add the platform folders first (git ignores them):

```sh
flutter create --platforms android,ios .
flutter run
```

`flutter test` runs the tests.

## Where things are

| File | |
|---|---|
| [`lib/pricing.dart`](lib/pricing.dart) | The only file that uses Jet: loads a rule, keeps the one before if it doesn't work, and prices a basket. Start here. |
| [`lib/shop.dart`](lib/shop.dart) | The shop. It only shows what the rule returns. |
| [`lib/rule_editor.dart`](lib/rule_editor.dart) | The text field, with colours and the list of problems. |
| [`assets/rules`](assets/rules) | The rules to start from. |

In a real app the rule would come from your server instead of a text field.
Pass the downloaded text to `Pricing.update` in the same way. The
[Dart and Flutter guide](../../docs/languages/dart.md) has the rest.

The editor's font is [JetBrains Mono](https://github.com/JetBrains/JetBrainsMono), under the
[SIL Open Font License](assets/fonts/JetBrainsMono-OFL.txt).
