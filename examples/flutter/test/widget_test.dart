import 'dart:io';

import 'package:material_ui/material_ui.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:jet_flutter_demo/main.dart';
import 'package:jet_flutter_demo/pricing.dart';

void main() {
  final rules = {
    for (final MapEntry(key: name, value: path) in ruleAssets.entries) name: File(path).readAsStringSync(),
  };

  test('the rules price a basket', () {
    final basket = Basket(); // 89 + 2 * 75
    final pricing = Pricing();

    expect(pricing.update(rules['Everyday']!, basket), isEmpty);
    expect(pricing.quote(basket)!.total, 278); // 239 + 39
    expect(pricing.quote(basket)!.message, '161 kr more for free shipping');
    basket.isMember = true;
    expect(pricing.quote(basket)!.total, closeTo(254.1, 1e-9)); // 215.1 + 39
    basket.isMember = false;
    basket.quantities[products[1]] = 5;
    expect(pricing.quote(basket)!.total, 464); // free shipping

    expect(pricing.update(rules['Black Friday']!, basket), isEmpty);
    expect(pricing.quote(basket)!.total, 389); // one bag of five free

    basket.quantities.clear();
    expect(pricing.quote(basket)!.total, 0);
  });

  test('a rule that does not work is refused, and the one before stays', () {
    final basket = Basket();
    final pricing = Pricing()..update(rules['Everyday']!, basket);

    final problems = pricing.update(rules['With a mistake']!, basket);
    expect([for (final p in problems) p.path], unorderedEquals(['steps.subtotal', 'steps.shipping']));
    expect(pricing.update('{', basket), hasLength(1));
    // Fine as Jet, but not for this shop.
    final problem = pricing.update('{"jet": "0.1", "steps": {"a": "1"}, "outputs": ["a"]}', basket).single;
    expect(problem.message, contains("'subtotal'"));
    final dividing = rules['Everyday']!.replaceFirst('"to_pay + shipping"', '"to_pay / 0.0"');
    expect(pricing.update(dividing, basket).single.message, contains("'total'"));
    expect(pricing.quote(basket)!.total, 278);
  });

  for (final (name, size) in [('phone', const Size(390, 844)), ('desktop', const Size(1280, 800))]) {
    testWidgets('editing the rule changes the shop, on a $name', (tester) async {
      tester.view.devicePixelRatio = 1;
      tester.view.physicalSize = size;
      addTearDown(tester.view.reset);
      Future<void> open(IconData icon) async {
        if (name == 'phone') await tester.tap(find.byIcon(icon));
        await tester.pumpAndSettle();
      }

      await tester.pumpWidget(DemoApp(rules: rules));
      expect(find.text('278.00 kr'), findsOneWidget);

      await open(Icons.data_object);
      await tester.enterText(find.byType(TextField), rules['Everyday']!.replaceFirst('then 39', 'then 10'));
      await open(Icons.storefront_outlined);
      expect(find.text('249.00 kr'), findsOneWidget);

      await open(Icons.data_object);
      await tester.tap(find.text('With a mistake'));
      await tester.pump();
      expect(find.textContaining("did you mean 'price'?"), findsOneWidget);
      await open(Icons.storefront_outlined);
      expect(find.text('249.00 kr'), findsOneWidget);
    });
  }
}
