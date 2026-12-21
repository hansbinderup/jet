# jet-cli: the command line tool

`jet-cli` checks Jet rules and compiles them to [bytecode](../languages/bytecode.md)
for devices running [micro-jet](../languages/micro.md). It checks with the
Rust runtime, so a rule fails here with the same problem, path, line and
column as in every other runtime, and before it ever reaches a device.

```sh
jet-cli compile shipping.jet.json      # one rule: writes shipping.jetb
jet-cli validate                       # every rule in jet.target.json, for that device
jet-cli build                          # every rule in jet.target.json, to bytecode
jet-cli config-header > jet_config.h   # the device's MICROJET_* flags
```

| Command | Does | Reads a target file |
|---|---|---|
| [`compile <rule>`](#compile-one-rule) | Checks one rule and writes its bytecode | With `--target` |
| [`validate [rules...]`](#check-rules) | Checks rules, and that the device can run them | Yes, if there is one |
| [`build`](#build-every-rule) | Compiles every rule the target file lists | Yes |
| [`config-header`](#configure-the-device) | Prints the device's `MICROJET_*` flags, or Kconfig | Yes |

`jet-cli help <command>` lists a command's options. Every command exits with 0
when all is well and 1 when a rule has a problem, so it fits in a CI step or a
build script as it is.

## Install

With Cargo (it needs Rust and Python 3 to build):

```sh
cargo install --git https://github.com/hansbinderup/jet jet-cli
```

Or with Nix, without cloning anything:

```sh
nix run github:hansbinderup/jet -- compile shipping.jet.json   # run it once
nix profile install github:hansbinderup/jet                     # put jet-cli on your PATH
```

`jet-cli --version` prints the Jet version it compiles for. Bytecode is tied to
a micro-jet release, so use the `jet-cli` from the release your devices run.

## Compile one rule

```sh
$ jet-cli compile shipping.jet.json
shipping.jetb: 372 bytes, source hash 1f8a8e81ff7be575
```

The bytecode goes next to the rule, with `.jetb` in place of `.jet.json`;
`-o` writes it somewhere else. The source hash is a hash of the rule's text,
and the bytecode carries it, so you can always find the rule a file came from.

Without a target file, `compile` writes bytecode for a full micro-jet with no
host functions. Name the device's target file, or the functions the rule
calls:

```sh
jet-cli compile shipping.jet.json -o out/rule.jetb
jet-cli compile shipping.jet.json --target jet.target.json
jet-cli compile signup.jet.json -f 'matches=string, string -> bool'
```

A rule with a problem doesn't compile, and nothing is written:

```sh
$ jet-cli compile signup.jet.json
signup.jet.json: steps.email_ok, column 22: unknown method 'matches'
```

## A target file

Describe the device once, in `jet.target.json` next to your rules: the
micro-jet preset it's built with, the features that differ from the preset,
the host functions it registers, and the rules to build for it. `validate`,
`build` and `config-header` read it from the current folder, or from
`--target`.

```json
{
  "$schema": "https://raw.githubusercontent.com/hansbinderup/jet/main/tools/jet-cli/target.schema.json",
  "preset": "numeric",
  "features": { "error_strings": false },
  "functions": { "read_sensor": "int -> double" },
  "rules": ["rules/*.jet.json"],
  "out": "build/rules"
}
```

| Key | Means | Default |
|---|---|---|
| `preset` | `full`, `numeric` or `minimal`: micro-jet's `MICROJET_PRESET` | `full` |
| `features` | Only the flags that differ from the preset: `doubles`, `strings`, `lists`, `dates`, `host_functions`, `allocator`, `load_json`, `bytecode`, `error_strings`, `verify` | the preset's |
| `functions` | The host functions the device registers, as `name: signature`, exactly as it registers them | none |
| `rules` | Rule files, folders (their `*.jet.json`) or names with `*`, relative to the target file | none |
| `out` | Where `build` writes the bytecode, relative to the target file | next to each rule |

Every device a target file describes loads bytecode, so `bytecode` is on
unless you turn it off. Set `"load_json": false` for a device that loads
only bytecode, which halves micro-jet's flash; set `"verify": true` for one
that takes bytecode from a source it doesn't trust (see
[Checksum and verifier](../languages/bytecode.md#checksum-and-verifier)).
Editors that read JSON schemas complete and check the file as you type.

## Check rules

`validate` checks every rule the target file lists, or the rules you name,
with the target file's host functions. A rule that loads fine on a server but
needs a feature the device leaves out fails here, naming the feature:

With the target file above:

```sh
$ jet-cli validate
./rules/shipping.jet.json: unsupported: the target has no strings (MICROJET_STRINGS), which this rule needs
./rules/typo.jet.json: steps.fee 1:4: unknown_name: unknown name 'totl'
./rules/typo.jet.json: steps.total 1:29: unknown_field: Order has no field 'qnty'
3 rules, 2 with problems
```

It reports every problem in a rule at once, with its path, line, column and
code, as `validate()` does in the runtimes. Without a target file and with
rules named, it checks them for a full micro-jet.

## Build every rule

```sh
$ jet-cli build
./rules/shipping.jet.json: the target has no strings (MICROJET_STRINGS), which this rule needs
./build/rules/split.jetb: 109 bytes, source hash ce6ce8e2e57f2b4a
./rules/typo.jet.json: steps.fee, column 4: unknown name 'totl'
2 of 3 rules failed
```

`build` compiles every rule in `rules` to `out`, each with its own name and
`.jetb`. A rule that fails is reported with its first problem and skipped,
the others are still written, and the command exits with 1. Run `validate`
for every problem at once.

## Configure the device

The target file is also the device's configuration, so the compiler and the
firmware can't disagree. `config-header` prints the `MICROJET_*` flags it
describes:

```sh
jet-cli config-header > jet_config.h          # a C header
jet-cli config-header --kconfig >> prj.conf   # or a Zephyr Kconfig fragment
```

Build micro-jet with `-DMICROJET_CONFIG_HEADER='"jet_config.h"'`, or include
the header before `microjet.h`. On Zephyr, the Kconfig lines turn the module
on with the same preset and features.

## In CI

Check the rules on every change, and build the bytecode for the firmware or
for your server to send. Pin `jet-cli` to the release your devices run, with
`--tag` and that release's tag:

```yaml
- run: cargo install --git https://github.com/hansbinderup/jet jet-cli
- run: jet-cli validate && jet-cli build
```
