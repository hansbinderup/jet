/// The shop. It knows nothing about discounts or shipping: it shows what the rule returns.
library;

import 'package:material_ui/material_ui.dart';

import 'pricing.dart';

final shopTheme = ThemeData(
  colorScheme: ColorScheme.fromSeed(seedColor: const Color(0xff166534), surface: const Color(0xfffafaf7)),
);

const _countries = {'DK': 'Denmark', 'SE': 'Sweden', 'DE': 'Germany'};

String kroner(num amount) => '${amount.toStringAsFixed(2)} kr';

class Shop extends StatelessWidget {
  const Shop({super.key, required this.basket, required this.quote, required this.onChanged});

  final Basket basket;
  final Quote? quote;
  final VoidCallback onChanged;

  @override
  Widget build(BuildContext context) {
    final text = Theme.of(context).textTheme;
    final quote = this.quote;
    return SafeArea(
      child: Column(
        children: [
          Expanded(
            child: ListView(
              padding: const EdgeInsets.all(24),
              children: [
                Text('Coffee shop', style: text.headlineMedium?.copyWith(fontWeight: FontWeight.w600)),
                const SizedBox(height: 16),
                if (quote != null) _Message(quote.message),
                const SizedBox(height: 8),
                for (final product in products) _productRow(context, product),
                const Divider(height: 32),
                Row(
                  children: [
                    const Expanded(child: Text('Ship to')),
                    DropdownButton<String>(
                      value: basket.country,
                      underline: const SizedBox(),
                      items: [
                        for (final MapEntry(key: code, value: name) in _countries.entries)
                          DropdownMenuItem(value: code, child: Text(name)),
                      ],
                      onChanged: (code) {
                        basket.country = code!;
                        onChanged();
                      },
                    ),
                  ],
                ),
                SwitchListTile(
                  contentPadding: EdgeInsets.zero,
                  title: Text('Member', style: text.bodyMedium),
                  value: basket.isMember,
                  onChanged: (on) {
                    basket.isMember = on;
                    onChanged();
                  },
                ),
              ],
            ),
          ),
          _Summary(quote),
        ],
      ),
    );
  }

  Widget _productRow(BuildContext context, Product product) {
    final text = Theme.of(context).textTheme;
    final qty = basket.quantities[product] ?? 0;
    void set(int value) {
      basket.quantities[product] = value;
      onChanged();
    }

    return Padding(
      padding: const EdgeInsets.symmetric(vertical: 10),
      child: Row(
        children: [
          Expanded(
            child: Column(
              crossAxisAlignment: CrossAxisAlignment.start,
              children: [
                Text(product.name, style: text.titleMedium),
                Text(product.notes, style: text.bodySmall),
                const SizedBox(height: 2),
                Text(kroner(product.price), style: text.bodyMedium),
              ],
            ),
          ),
          IconButton(
            tooltip: 'Remove one ${product.name}',
            onPressed: qty == 0 ? null : () => set(qty - 1),
            icon: const Icon(Icons.remove),
          ),
          SizedBox(width: 24, child: Text('$qty', textAlign: TextAlign.center, style: text.titleMedium)),
          IconButton(
            tooltip: 'Add one ${product.name}',
            onPressed: qty == 99 ? null : () => set(qty + 1),
            icon: const Icon(Icons.add),
          ),
        ],
      ),
    );
  }
}

class _Message extends StatelessWidget {
  const _Message(this.message);

  final String message;

  @override
  Widget build(BuildContext context) {
    final colors = Theme.of(context).colorScheme;
    return Container(
      padding: const EdgeInsets.symmetric(horizontal: 16, vertical: 12),
      decoration: BoxDecoration(color: colors.primaryContainer, borderRadius: BorderRadius.circular(8)),
      child: Text(message, style: TextStyle(color: colors.onPrimaryContainer)),
    );
  }
}

class _Summary extends StatelessWidget {
  const _Summary(this.quote);

  final Quote? quote;

  @override
  Widget build(BuildContext context) {
    final quote = this.quote;
    final colors = Theme.of(context).colorScheme;
    return Container(
      width: double.infinity,
      padding: const EdgeInsets.all(24),
      decoration: BoxDecoration(border: Border(top: BorderSide(color: colors.outlineVariant))),
      child: quote == null
          ? const Text("The rule can't price this basket.")
          : Column(
              children: [
                _line('Subtotal', kroner(quote.subtotal)),
                if (quote.discount != 0) _line('Discount', '-${kroner(quote.discount)}'),
                _line('Shipping', quote.shipping == 0 ? 'Free' : kroner(quote.shipping)),
                const SizedBox(height: 8),
                DefaultTextStyle.merge(
                  style: const TextStyle(fontSize: 20, fontWeight: FontWeight.w600),
                  child: _line('Total', kroner(quote.total)),
                ),
              ],
            ),
    );
  }

  Widget _line(String label, String amount) => Padding(
        padding: const EdgeInsets.symmetric(vertical: 3),
        child: Row(mainAxisAlignment: MainAxisAlignment.spaceBetween, children: [Text(label), Text(amount)]),
      );
}
