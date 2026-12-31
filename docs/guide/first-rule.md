# Your first rule

This page builds one rule from nothing, a step at a time. Each rule has a
**Try it** button that opens it in the sandbox with its inputs, so you can
change things as you read.

## Inputs, steps and outputs

A rule is a JSON object with three parts:

- `inputs`: the values your app passes in, each with a type.
- `steps`: named expressions. A step can use inputs and other steps.
- `outputs`: the inputs and steps to hand back.

Here is a rule that decides whether a room needs heating:

```json
{
  "jet": "1",
  "inputs": { "temperature": "double", "target": "double" },
  "steps": {
    "too_cold": "temperature < target - 0.5"
  },
  "outputs": ["too_cold"]
}
```

```json inputs
{ "temperature": 19.2, "target": 21 }
```

The `jet` key is the language version. It is `"1"` in every 1.x release of Jet.

## More steps

Steps can use each other, written in any order. Jet works out which comes first,
and rejects a step that ends up depending on itself.

![The rule below as a graph: the inputs target and temperature feed the step gap, gap feeds too_cold, and power uses gap and too_cold. The outputs are too_cold and power.](../assets/rule-steps.svg)

```json
{
  "jet": "1",
  "inputs": { "temperature": "double", "target": "double" },
  "steps": {
    "power":    "if too_cold then clamp(round(gap * 20), 10, 100) else 0",
    "gap":      "target - temperature",
    "too_cold": "gap > 0.5"
  },
  "outputs": ["too_cold", "power"]
}
```

```json inputs
{ "temperature": 19.2, "target": 21 }
```

`if … then … else` always has both branches, and both must have the same
type. `c ? a : b` means the same thing. `round` and `clamp` are two of the
built-in [math functions](#reference/math).

## Defaults

Give an input a default with `type = value`. Inputs without one are required,
and evaluating without them is an error.

```json
{
  "jet": "1",
  "inputs": {
    "temperature": "double",
    "target":      "double = 21",
    "away":        "bool = false"
  },
  "steps": {
    "goal":  "if away then target - 4 else target",
    "power": "if temperature < goal - 0.5 then clamp(round((goal - temperature) * 20), 10, 100) else 0"
  },
  "outputs": ["goal", "power"]
}
```

```json inputs
{ "temperature": 15.2, "away": true }
```

## Lists and records

Declare record types under `types`, then work with lists of them using
`map`, `filter`, `sum`, `any` and friends. A lambda `x => …` names each
element.

```json
{
  "jet": "1",
  "types": { "Room": { "name": "string", "temperature": "double" } },
  "inputs": { "rooms": "list<Room>", "target": "double = 21" },
  "steps": {
    "cold":       "rooms.filter(r => r.temperature < target - 0.5)",
    "cold_names": "cold.map(r => r.name)",
    "average":    "round(rooms.map(r => r.temperature).avg(), 1)",
    "any_cold":   "cold.size() > 0"
  },
  "outputs": ["cold_names", "average", "any_cold"]
}
```

```json inputs
{
  "rooms": [
    { "name": "Kitchen", "temperature": 21.4 },
    { "name": "Bedroom", "temperature": 18.9 },
    { "name": "Office",  "temperature": 19.8 }
  ]
}
```

## When something is wrong

Jet checks the whole rule when it loads, before any input arrives. A typo in a
name, a field that does not exist or a type mismatch is reported with the
step and column:

```json load-error
{
  "jet": "1",
  "types": { "Room": { "name": "string", "temperature": "double" } },
  "inputs": { "rooms": "list<Room>" },
  "steps": {
    "warmest": "rooms.map(r => r.temprature).max()"
  },
  "outputs": ["warmest"]
}
```

```json inputs
{ "rooms": [{ "name": "Kitchen", "temperature": 21.4 }] }
```

Try it, and the sandbox marks the line and suggests `temperature`. Errors
that depend on the data, such as dividing by zero or reading past the end of a
list, are reported when the rule is evaluated instead. The
[errors section](../../SPEC.md#6-errors) of the specification lists both kinds.

## Next steps

- Run the rule from your own code: pick your language under **Runtimes** in
  the sidebar, or see [Use in your app](#use).
- Look up a function in the [reference](#reference).
- Browse the [examples](#examples) for bigger rules.
