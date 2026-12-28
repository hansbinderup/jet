// A small shop whose prices come from a Jet rule. Edit the rule and the shop follows.
import 'package:material_ui/material_ui.dart';
import 'package:flutter/services.dart' show rootBundle;

import 'pricing.dart';
import 'rule_editor.dart';
import 'shop.dart';

/// The rules that ship with the app, in assets/rules.
const ruleAssets = {
  'Everyday': 'assets/rules/everyday.jet.json',
  'Black Friday': 'assets/rules/black-friday.jet.json',
  'With a mistake': 'assets/rules/with-a-mistake.jet.json',
};

Future<void> main() async {
  WidgetsFlutterBinding.ensureInitialized();
  final rules = {
    for (final MapEntry(key: name, value: path) in ruleAssets.entries) name: await rootBundle.loadString(path),
  };
  runApp(DemoApp(rules: rules));
}

class DemoApp extends StatelessWidget {
  const DemoApp({super.key, required this.rules});

  final Map<String, String> rules;

  @override
  Widget build(BuildContext context) => MaterialApp(
        title: 'Jet Flutter demo',
        debugShowCheckedModeBanner: false,
        theme: shopTheme,
        home: DemoPage(rules: rules),
      );
}

class DemoPage extends StatefulWidget {
  const DemoPage({super.key, required this.rules});

  final Map<String, String> rules;

  @override
  State<DemoPage> createState() => _DemoPageState();
}

class _DemoPageState extends State<DemoPage> {
  final basket = Basket();
  final pricing = Pricing();
  final editor = RuleController();
  List<RuleProblem> problems = const [];
  int tab = 0;

  @override
  void initState() {
    super.initState();
    _pickRule(widget.rules.values.first);
  }

  @override
  void dispose() {
    editor.dispose();
    super.dispose();
  }

  void _pickRule(String text) {
    editor.text = text;
    _ruleChanged();
  }

  void _ruleChanged() => setState(() {
        problems = pricing.update(editor.text, basket);
        editor.problems = problems;
      });

  @override
  Widget build(BuildContext context) {
    final quote = pricing.quote(basket);
    final shop = Shop(basket: basket, quote: quote, onChanged: () => setState(() {}));
    final rule = RuleEditor(
      controller: editor,
      rules: widget.rules,
      problems: problems,
      quote: quote,
      onChanged: _ruleChanged,
      onPick: _pickRule,
    );

    // Side by side where there is room, otherwise one tab each.
    if (MediaQuery.sizeOf(context).width >= 900) {
      return Scaffold(
        body: Row(
          crossAxisAlignment: CrossAxisAlignment.stretch,
          children: [SizedBox(width: 420, child: shop), Expanded(child: rule)],
        ),
      );
    }
    return Scaffold(
      body: IndexedStack(index: tab, children: [shop, rule]),
      bottomNavigationBar: NavigationBar(
        selectedIndex: tab,
        onDestinationSelected: (i) => setState(() => tab = i),
        destinations: [
          const NavigationDestination(icon: Icon(Icons.storefront_outlined), label: 'Shop'),
          NavigationDestination(
            icon: Badge(isLabelVisible: problems.isNotEmpty, child: const Icon(Icons.data_object)),
            label: 'Rule',
          ),
        ],
      ),
    );
  }
}
