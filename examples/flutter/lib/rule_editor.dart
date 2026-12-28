/// The rule's JSON in a text field, with its problems below as you type.
library;

import 'package:material_ui/material_ui.dart';

import 'pricing.dart';

// The colours of the Jet docs.
const _background = Color(0xff0b1120);
const _surface = Color(0xff111a2e);
const _border = Color(0xff2a3754);
const _foreground = Color(0xfff1f5f9);
const _muted = Color(0xff94a3b8);
const _accent = Color(0xff22c55e);
const _danger = Color(0xfff87171);
const _mono = TextStyle(
  fontFamily: 'JetBrains Mono',
  fontSize: 13,
  height: 1.55,
  color: Color(0xffe2e8f0),
  fontFeatures: [FontFeature.disable('calt')], // show => and <= as they are typed
);

final _theme = ThemeData(
  colorScheme: ColorScheme.fromSeed(
    seedColor: _accent,
    brightness: Brightness.dark,
    primary: _accent,
    surface: _background,
    onSurface: _foreground,
  ),
);

class RuleEditor extends StatelessWidget {
  const RuleEditor({
    super.key,
    required this.controller,
    required this.rules,
    required this.problems,
    required this.quote,
    required this.onChanged,
    required this.onPick,
  });

  final RuleController controller;
  final Map<String, String> rules;
  final List<RuleProblem> problems;
  final Quote? quote;
  final VoidCallback onChanged;
  final ValueChanged<String> onPick;

  @override
  Widget build(BuildContext context) => Theme(
        data: _theme,
        child: Material(
          color: _background,
          child: SafeArea(
            child: Column(
              crossAxisAlignment: CrossAxisAlignment.stretch,
              children: [
                Padding(
                  padding: const EdgeInsets.fromLTRB(24, 24, 24, 12),
                  child: Column(
                    crossAxisAlignment: CrossAxisAlignment.start,
                    children: [
                      const Text('Pricing rule', style: TextStyle(fontSize: 20, fontWeight: FontWeight.w600)),
                      const SizedBox(height: 4),
                      const Text('Change it and the shop follows. Or start from one of these:',
                          style: TextStyle(color: _muted)),
                      const SizedBox(height: 12),
                      Wrap(
                        spacing: 8,
                        runSpacing: 8,
                        children: [
                          for (final MapEntry(key: name, value: text) in rules.entries)
                            ChoiceChip(
                              label: Text(name),
                              selected: controller.text == text,
                              onSelected: (_) => onPick(text),
                            ),
                        ],
                      ),
                    ],
                  ),
                ),
                Expanded(
                  child: TextField(
                    controller: controller,
                    onChanged: (_) => onChanged(),
                    expands: true,
                    maxLines: null,
                    textAlignVertical: TextAlignVertical.top,
                    autocorrect: false,
                    enableSuggestions: false,
                    smartQuotesType: SmartQuotesType.disabled,
                    smartDashesType: SmartDashesType.disabled,
                    style: _mono,
                    decoration: const InputDecoration(
                      filled: true,
                      fillColor: _surface,
                      border: InputBorder.none,
                      contentPadding: EdgeInsets.symmetric(horizontal: 24, vertical: 16),
                    ),
                  ),
                ),
                _status(),
              ],
            ),
          ),
        ),
      );

  Widget _status() {
    final ok = problems.isEmpty;
    return Container(
      constraints: const BoxConstraints(maxHeight: 220),
      decoration: const BoxDecoration(border: Border(top: BorderSide(color: _border))),
      child: SingleChildScrollView(
        padding: const EdgeInsets.symmetric(horizontal: 24, vertical: 16),
        child: Column(
          crossAxisAlignment: CrossAxisAlignment.start,
          children: [
            Row(
              children: [
                Icon(ok ? Icons.check_circle : Icons.error, size: 18, color: ok ? _accent : _danger),
                const SizedBox(width: 8),
                Expanded(
                  child: Text(ok
                      ? 'The shop uses this rule'
                      : '${problems.length == 1 ? '1 problem' : '${problems.length} problems'}. '
                          'The shop keeps the last rule that worked.'),
                ),
              ],
            ),
            const SizedBox(height: 8),
            if (ok && quote != null)
              Text('${quote!.outputs}', style: _mono.copyWith(color: _muted))
            else
              for (final p in problems)
                Padding(
                  padding: const EdgeInsets.only(top: 4),
                  child: Text.rich(
                    TextSpan(children: [
                      if (p.where.isNotEmpty) TextSpan(text: '${p.where}: ', style: const TextStyle(color: _muted)),
                      TextSpan(text: p.message),
                      if (p.hint != null) TextSpan(text: ' (${p.hint})', style: const TextStyle(color: _accent)),
                    ]),
                    style: _mono,
                  ),
                ),
          ],
        ),
      ),
    );
  }
}

/// Colours the JSON and the expressions in it, and underlines the steps that have a problem.
class RuleController extends TextEditingController {
  List<RuleProblem> problems = const [];

  static final _strings = RegExp(r'"(?:\\.|[^"\\\n])*"(\s*:)?');
  static final _tokens = RegExp(r"('[^']*')|\b(if|then|else|in|true|false)\b|(\b\d+(?:\.\d+)?\b)|(\.\w+(?=\())");
  static const _tokenColors = [Color(0xffbef264), Color(0xfff472b6), Color(0xfffdba74), Color(0xff67e8f9)];

  @override
  TextSpan buildTextSpan({required BuildContext context, TextStyle? style, required bool withComposing}) {
    final broken = {
      for (final p in problems)
        if (p.path.startsWith('steps.')) p.path.substring('steps.'.length),
    };
    final stepsStart = text.indexOf('"steps"');
    final spans = <TextSpan>[];
    var end = 0;
    var key = '';
    for (final m in _strings.allMatches(text)) {
      spans.add(TextSpan(text: text.substring(end, m.start), style: const TextStyle(color: Color(0xff64748b))));
      end = m.end;
      if (m[1] != null) {
        key = m[0]!.substring(1, m[0]!.lastIndexOf('"'));
        spans.add(TextSpan(text: m[0], style: const TextStyle(color: Color(0xff93c5fd))));
        continue;
      }
      final underline = m.start > stepsStart && broken.contains(key);
      spans.add(TextSpan(
        children: _expression(m[0]!),
        style: underline
            ? const TextStyle(
                decoration: TextDecoration.underline,
                decorationStyle: TextDecorationStyle.wavy,
                decorationColor: _danger,
              )
            : null,
      ));
    }
    spans.add(TextSpan(text: text.substring(end)));
    return TextSpan(style: style, children: spans);
  }

  static List<TextSpan> _expression(String source) {
    final spans = <TextSpan>[];
    var end = 0;
    for (final m in _tokens.allMatches(source)) {
      final group = [1, 2, 3, 4].firstWhere((i) => m[i] != null);
      spans.add(TextSpan(text: source.substring(end, m.start)));
      spans.add(TextSpan(text: m[0], style: TextStyle(color: _tokenColors[group - 1])));
      end = m.end;
    }
    spans.add(TextSpan(text: source.substring(end)));
    return spans;
  }
}
