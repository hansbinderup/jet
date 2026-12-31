// A shipping fee that comes from a Jet rule. Edit the rule and the fee follows.
import 'package:flutter/services.dart' show rootBundle;
import 'package:jet_lang_runtime/jet_lang_runtime.dart';
import 'package:material_ui/material_ui.dart';

Future<void> main() async {
  WidgetsFlutterBinding.ensureInitialized();
  runApp(DemoApp(rule: await rootBundle.loadString('assets/shipping.jet.json')));
}

class DemoApp extends StatelessWidget {
  const DemoApp({super.key, required this.rule});

  final String rule;

  @override
  Widget build(BuildContext context) => MaterialApp(
        title: 'Jet Flutter demo',
        debugShowCheckedModeBanner: false,
        theme: ThemeData(
          colorScheme: ColorScheme.fromSeed(
            seedColor: const Color(0xff22c55e),
            brightness: Brightness.dark,
            primary: const Color(0xff22c55e),
            surface: const Color(0xff0b1120),
          ),
        ),
        home: Demo(rule: rule),
      );
}

class Demo extends StatefulWidget {
  const Demo({super.key, required this.rule});

  final String rule;

  @override
  State<Demo> createState() => _DemoState();
}

class _DemoState extends State<Demo> {
  late final editor = TextEditingController(text: widget.rule.trim());
  late JetProgram program = JetProgram(widget.rule);
  String? error;
  double total = 200;

  @override
  void dispose() {
    editor.dispose();
    super.dispose();
  }

  /// Loads the edited rule. If it is broken, the one before stays in use.
  void load(String text) => setState(() {
        try {
          program = JetProgram(text);
          error = null;
        } on JetException catch (e) {
          error = e.message;
        }
      });

  @override
  Widget build(BuildContext context) {
    final colors = Theme.of(context).colorScheme;
    var fee = '–';
    var problem = error;
    try {
      final value = program.evaluate({'total': total})['fee'];
      if (value == null) {
        problem ??= "the rule has no output 'fee'";
      } else {
        fee = '$value kr';
      }
    } on JetRuntimeException catch (e) {
      problem ??= e.message;
    }

    return Scaffold(
      body: SafeArea(
        child: Center(
          child: ConstrainedBox(
            constraints: const BoxConstraints(maxWidth: 440),
            child: ListView(
              shrinkWrap: true,
              padding: const EdgeInsets.symmetric(horizontal: 16, vertical: 24),
              children: [
                const Text('Shipping'),
                Text(fee, style: const TextStyle(fontSize: 64, height: 1.2, fontWeight: FontWeight.w600)),
                const SizedBox(height: 16),
                Text('Order total: ${total.round()} kr'),
                Slider(
                  value: total,
                  max: 1000,
                  divisions: 100,
                  padding: const EdgeInsets.symmetric(vertical: 16),
                  onChanged: (value) => setState(() => total = value),
                ),
                const SizedBox(height: 16),
                TextField(
                  controller: editor,
                  onChanged: load,
                  maxLines: null,
                  autocorrect: false,
                  enableSuggestions: false,
                  smartQuotesType: SmartQuotesType.disabled,
                  smartDashesType: SmartDashesType.disabled,
                  // Smaller than 16, iOS zooms in on the field.
                  style: const TextStyle(
                    fontFamily: 'JetBrains Mono',
                    fontSize: 16,
                    height: 1.5,
                    letterSpacing: -0.8,
                    fontFeatures: [FontFeature.disable('calt')], // show >= as it is typed
                  ),
                  decoration: InputDecoration(
                    labelText: 'Rule',
                    border: const OutlineInputBorder(),
                    contentPadding: const EdgeInsets.symmetric(horizontal: 10, vertical: 16),
                    errorText: problem,
                    errorMaxLines: 5,
                    errorStyle: TextStyle(fontSize: 14, color: colors.error),
                  ),
                ),
              ],
            ),
          ),
        ),
      ),
    );
  }
}
