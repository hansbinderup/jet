/// The only file that talks to Jet: it loads the rule and asks it for prices.
library;

import 'package:jet_lang_runtime/jet_lang_runtime.dart';

class Product {
  const Product(this.name, this.notes, this.price);

  final String name, notes;
  final double price;
}

const products = [
  Product('Morning Fog', 'Light roast, citrus and honey', 89),
  Product('Harbour Blend', 'Medium roast, nuts and cocoa', 75),
  Product('Night Shift', 'Dark roast, liquorice and smoke', 82.5),
];

/// What the customer chose: the rule's inputs.
class Basket {
  final Map<Product, int> quantities = {products[0]: 1, products[1]: 2};
  String country = 'DK';
  bool isMember = false;

  Map<String, Object?> toInputs() => {
        'basket': [
          for (final MapEntry(key: product, value: qty) in quantities.entries)
            if (qty > 0) {'name': product.name, 'price': product.price, 'qty': qty},
        ],
        'country': country,
        'is_member': isMember,
      };
}

/// The rule's outputs, as the shop uses them.
class Quote {
  /// Throws a [FormatException] if the rule doesn't return what the shop needs.
  Quote.fromOutputs(this.outputs)
      : subtotal = _read<num>(outputs, 'subtotal'),
        discount = _read<num>(outputs, 'discount'),
        shipping = _read<num>(outputs, 'shipping'),
        total = _read<num>(outputs, 'total'),
        message = _read<String>(outputs, 'message');

  final Map<String, Object?> outputs;
  final num subtotal, discount, shipping, total;
  final String message;

  static T _read<T>(Map<String, Object?> outputs, String name) {
    final value = outputs[name];
    if (value is T && (value is! num || value.isFinite)) return value;
    final needs = "the shop needs the output '$name' to be a ${T == num ? 'number' : 'string'}";
    throw FormatException(outputs.containsKey(name) ? needs : '$needs, and the rule has no such output');
  }
}

/// Keeps the rule in use, and only replaces it with one that works.
class Pricing {
  JetProgram? _rule;

  /// Starts using [ruleText] and returns an empty list, or returns what is wrong with it and keeps
  /// the rule from before. A small rule loads in microseconds, so the editor calls this on every key.
  List<RuleProblem> update(String ruleText, Basket basket) {
    final problems = JetProgram.validate(ruleText);
    if (problems.isNotEmpty) return [for (final p in problems) RuleProblem.fromJet(p)];
    try {
      final rule = JetProgram(ruleText);
      // A rule can be fine on its own and still not fit this app, so try it before using it.
      Quote.fromOutputs(rule.evaluate(basket.toInputs()));
      _rule = rule;
      return const [];
    } on JetRuntimeException catch (e) {
      return [RuleProblem(e.message)];
    } on FormatException catch (e) {
      return [RuleProblem(e.message)];
    }
  }

  /// The price of [basket], or null if the rule can't price it (or none is loaded yet).
  Quote? quote(Basket basket) {
    try {
      final outputs = _rule?.evaluate(basket.toInputs());
      return outputs == null ? null : Quote.fromOutputs(outputs);
    } on JetRuntimeException {
      return null;
    } on FormatException {
      return null;
    }
  }
}

class RuleProblem {
  const RuleProblem(this.message, {this.path = '', this.column, this.hint});

  RuleProblem.fromJet(JetProblem p) : this(p.message, path: p.path, column: p.column, hint: p.hint);

  final String message, path;
  final int? column;
  final String? hint;

  String get where => [if (path.isNotEmpty) path, if (column != null) 'column $column'].join(', ');
}
