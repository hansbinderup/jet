import 'dart:io';

import 'package:flutter_test/flutter_test.dart';
import 'package:jet_flutter_demo/main.dart';
import 'package:material_ui/material_ui.dart';

void main() {
  testWidgets('the fee follows the rule', (tester) async {
    final rule = File('assets/shipping.jet.json').readAsStringSync();
    await tester.pumpWidget(DemoApp(rule: rule));
    expect(find.text('39 kr'), findsOneWidget);

    await tester.drag(find.byType(Slider), const Offset(300, 0));
    await tester.pumpAndSettle();
    expect(find.text('0 kr'), findsOneWidget);
    await tester.drag(find.byType(Slider), const Offset(-300, 0));

    await tester.enterText(find.byType(TextField), rule.replaceFirst('39', '25'));
    await tester.pumpAndSettle();
    expect(find.text('25 kr'), findsOneWidget);

    // A broken rule is refused, and the one before stays in use.
    await tester.enterText(find.byType(TextField), rule.replaceFirst('if free', 'if fre'));
    await tester.pumpAndSettle();
    expect(find.textContaining("unknown name 'fre'"), findsOneWidget);
    expect(find.text('25 kr'), findsOneWidget);

    // A rule can load and still not give the app what it needs.
    await tester.enterText(find.byType(TextField), rule.replaceFirst('["fee"]', '["free"]'));
    await tester.pumpAndSettle();
    expect(find.text("the rule has no output 'fee'"), findsOneWidget);
    expect(find.textContaining('null'), findsNothing);
  });
}
