# jet-cli: the command line tool

`jet-cli` runs and tests Jet rules, whichever language your app is in, and
compiles them to [bytecode](../languages/bytecode.md) for devices running
[micro-jet](../languages/micro.md). It uses the Rust runtime, so a rule fails
here with the same problem, path, line and column as in every other runtime,
and before it ever reaches an app or a device.

```sh
jet-cli run shipping.jet.json in.json  # one rule: prints its outputs
jet-cli test                           # every rule, against its saved examples
jet-cli compile shipping.jet.json      # one rule: writes shipping.jetb
jet-cli validate                       # every rule in jet.target.json, for that device
jet-cli build                          # every rule in jet.target.json, to bytecode
jet-cli config-header > jet_config.h   # the device's MICROJET_* flags
```

| Command | Does | Reads a target file |
|---|---|---|
| [`run <rule> [inputs]`](#run-a-rule) | Evaluates one rule and prints its outputs | Yes, if there is one |
| [`test [tests...]`](#test-rules) | Checks rules against saved inputs and expected outputs | Yes, if there is one |
| [`compile <rule>`](#compile-one-rule) | Checks one rule and writes its bytecode | Yes, if there is one |
| [`validate [rules...]`](#check-rules) | Checks rules, and that the device can run them | Yes, if there is one |
| [`build`](#build-every-rule) | Compiles every rule the target file lists | Yes |
| [`config-header`](#configure-the-device) | Prints the device's `MICROJET_*` flags, or Kconfig | Yes |

`jet-cli help <command>` lists a command's options. Every command exits with 0
when all is well and 1 when a rule has a problem, so it fits in a CI step or a
build script as it is.

## Install

On Linux and macOS:

```sh
curl -fsSL https://hansbinderup.github.io/jet/install.sh | sh
```

On Windows, in PowerShell:

```powershell
irm https://hansbinderup.github.io/jet/install.ps1 | iex
```

That installs the latest release; run it again to update. For another release,
add its version:

```sh
curl -fsSL https://hansbinderup.github.io/jet/install.sh | sh -s 0.8.0  # x-release-please-version
```

```powershell
& ([scriptblock]::Create((irm https://hansbinderup.github.io/jet/install.ps1))) 0.8.0  # x-release-please-version
```

`jet-cli` goes to `~/.local/bin`, or `%LOCALAPPDATA%\Programs\jet-cli` on
Windows. Set `JET_CLI_DIR` for another folder.

Or download it from the latest
[release](https://github.com/hansbinderup/jet/releases/latest). It's one file
that needs nothing else installed, so put it in any folder on your `PATH`:

| System | Download |
|---|---|
| Linux, Intel and AMD | [jet-cli-linux-x64.tar.gz](https://github.com/hansbinderup/jet/releases/latest/download/jet-cli-linux-x64.tar.gz) |
| Linux, ARM | [jet-cli-linux-arm64.tar.gz](https://github.com/hansbinderup/jet/releases/latest/download/jet-cli-linux-arm64.tar.gz) |
| macOS, Apple silicon | [jet-cli-macos-arm64.tar.gz](https://github.com/hansbinderup/jet/releases/latest/download/jet-cli-macos-arm64.tar.gz) |
| macOS, Intel | [jet-cli-macos-x64.tar.gz](https://github.com/hansbinderup/jet/releases/latest/download/jet-cli-macos-x64.tar.gz) |
| Windows | [jet-cli-windows-x64.zip](https://github.com/hansbinderup/jet/releases/latest/download/jet-cli-windows-x64.zip) |

The install scripts check the download against the release's
`jet-cli-sha256.txt`. GitHub also signs a record of which commit and build each
file came from. To check it, with the [GitHub CLI](https://cli.github.com):

```sh
gh attestation verify jet-cli-linux-x64.tar.gz --repo hansbinderup/jet
```

The downloads have no Apple or Microsoft signature, so macOS and Windows may
warn about one you got with a browser; the install scripts avoid that. On
macOS, clear the warning with `xattr -d com.apple.quarantine jet-cli`. On
Windows, choose **More info** and then **Run anyway**.

You can also build it with Cargo (it needs Rust and Python 3):

```sh
cargo install --git https://github.com/hansbinderup/jet jet-cli
```

Or with Nix, without cloning anything:

```sh
nix run github:hansbinderup/jet -- compile shipping.jet.json   # run it once
nix profile install github:hansbinderup/jet                     # put jet-cli on your PATH
```

`jet-cli` has the same version as the runtimes, and `jet-cli --version` prints
it: `jet-cli` 1.2 goes with the 1.2 runtimes. Bytecode is tied to a micro-jet
release, so use the `jet-cli` from the release your devices run.

## Run a rule

```sh
$ jet-cli run shipping.jet.json shipping.inputs.json
{
  "fee": 39,
  "total": 271.0
}
```

The inputs are a JSON file, or `-` to read them from stdin. The outputs go to
stdout and problems to stderr, so you can pipe the result to another program.

### Rules that call your functions

Your app's [host functions](../../SPEC.md#5a-host-functions) don't exist on the
command line, so you give their signature, and what they return. The signature
comes from the `functions` in a [target file](#a-target-file) or from `-f`. The
answers come from a JSON file:

```json
{
  "matches": [
    { "args": ["ada@example.com", "@"], "returns": true },
    { "returns": false }
  ]
}
```

```sh
jet-cli run signup.jet.json in.json -f 'matches=string, string -> bool' --answers answers.json
```

The first entry whose `args` equal the call's answers it, and one without
`args` answers any call. `"error": "message"` in place of `returns` makes the
function fail. A call that nothing answers stops the run and prints the call.

## Test rules

Save examples of inputs and the outputs you expect next to the rule, in a file
with the rule's name and `.jet.test.json`. These are some of the tests of
`shipping.jet.json`, in `shipping.jet.test.json`:

```json
{
  "$schema": "https://hansbinderup.github.io/jet/schema/v1/test.schema.json",
  "tests": [
    {
      "name": "free from 500",
      "inputs": { "orders": [{ "price": 250, "qty": 2 }], "country": "DE" },
      "outputs": { "fee": 0 }
    },
    {
      "name": "the country is required",
      "inputs": { "orders": [] },
      "error": "missing input 'country'"
    }
  ]
}
```

`jet-cli test` runs every test file next to the rules in `jet.target.json`, or
in the current folder when there is no target file. You can also name test
files or folders. If someone changes the limit in the rule to 600, the test
says so and the command exits with 1:

```sh
$ jet-cli test
./shipping.jet.test.json: free from 500: fee: expected 0, got 99
2 tests, 1 failed
```

| Key in a test | Means |
|---|---|
| `name` | What the test shows, printed when it fails |
| `inputs` | The rule's inputs. An input the rule doesn't have fails the test, since it's likely a typo |
| `outputs` | The outputs you expect. Outputs you leave out aren't compared, so a new output doesn't break old tests |
| `error` | In place of `outputs`: the evaluation must fail. `true`, or a part of the message |
| `functions` | What your functions return in this test, written as in [the answers file](#rules-that-call-your-functions) |

Numbers compare by value, so `39` equals `39.0`. A fraction may be off by a
billionth, so rounding in `0.1 + 0.2` doesn't fail a test that expects `0.3`.

At the top of the file, `functions` gives answers for all its tests; a test's
own answers go first. `rule` is the path of the rule, for a test file that has
another name or is in another folder. Rules without tests are listed when a
target file names the rules, but don't fail the command.

## Compile one rule

```sh
$ jet-cli compile shipping.jet.json
shipping.jetb: 370 bytes, source hash 8e4d196ffdc5f7af
```

The bytecode goes next to the rule, with `.jetb` in place of `.jet.json`;
`-o` writes it somewhere else. The source hash is a hash of the rule's text,
and the bytecode carries it, so you can always find the rule a file came from.

`compile` reads `jet.target.json` if there is one, and refuses a rule that
device can't run. Without one it writes bytecode for a full micro-jet with no
host functions. Name another target file, or the functions the rule calls:

```sh
jet-cli compile shipping.jet.json -o out/rule.jetb
jet-cli compile shipping.jet.json --target thermostat.target.json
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
the host functions it registers, and the rules to build for it. `run`, `test`,
`validate`, `build` and `config-header` read it from the current folder, or
from `--target`.

Without devices, `rules` and `functions` are all you need: `run` and `test` use
nothing else from it.

```json
{
  "$schema": "https://hansbinderup.github.io/jet/schema/v1/target.schema.json",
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
unless you turn it off. Two more features are about how a device loads rules:

* `"load_json": false` is for a device that loads only bytecode. It halves
  micro-jet's flash.
* `"verify": true` is for one that takes bytecode from a source it doesn't trust
  (see [Checksum and verifier](../languages/bytecode.md#checksum-and-verifier)).

Editors that read JSON schemas complete and check the file as you type. The
address in `$schema` is for every 1.x release: the schema there only gets new
keys, so your files stay valid.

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
./build/rules/split.jetb: 107 bytes, source hash 625db58bde5cee90
./rules/typo.jet.json: steps.fee, column 4: unknown name 'totl'
2 of 3 rules failed
```

`build` compiles every rule in `rules` to `out`, each with its own name and
`.jetb`. A rule that fails is reported with its first problem and skipped,
the others are still written, and the command exits with 1. Run `validate`
for every problem at once.

Two rules with the same name in different folders would become one file in
`out`. `build` then writes nothing and names both.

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

Check and test the rules on every change, and build the bytecode for the firmware or
for your server to send. Pin `jet-cli` to the release your devices run:

```yaml
- run: curl -fsSL "https://github.com/hansbinderup/jet/releases/download/v$JET_VERSION/jet-cli-linux-x64.tar.gz" | sudo tar xz -C /usr/local/bin jet-cli
  env:
    JET_VERSION: 0.8.0  # x-release-please-version
- run: jet-cli validate && jet-cli test && jet-cli build
```
