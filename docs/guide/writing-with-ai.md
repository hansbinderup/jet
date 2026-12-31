# Writing rules with AI

The repository ships a [Claude Code](https://claude.com/claude-code) skill,
[`.claude/skills/jet-rules`](../../.claude/skills/jet-rules/SKILL.md), that
teaches an AI assistant to turn a description in words into a Jet rule.

The assistant writes the rule, validates it, evaluates sample inputs, and gives
you a link that opens it here in the sandbox.

## Using it

Open the repository in Claude Code and describe the rule you want, for
example:

> Write a Jet rule that gives free shipping to members or to orders over 500.

Other assistants can read the same `SKILL.md` as instructions.
