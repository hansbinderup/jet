# Writing rules with AI

The repository ships a [Claude Code](https://claude.com/claude-code) skill,
[`.claude/skills/jet-rules`](../../.claude/skills/jet-rules/SKILL.md), that
teaches an AI assistant to turn a description in words into a Jet rule.

It covers the program shape, the functions, the usual mistakes, and a check
script that validates the rule, evaluates sample inputs and prints a
playground link to try the result. For C++ and Rust apps it also suggests
mapping your JSON library to Jet's values once, instead of converting at every
call.

## Using it

Open the repository in Claude Code and describe the rule you want, for
example:

> Write a Jet rule that gives free shipping to members or to orders over 500.

The assistant writes the rule, checks it, and gives you a link that opens it
here in the playground.

Other assistants can read the same `SKILL.md` as instructions.
