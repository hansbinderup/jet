# Jet

**Jet (JSON Expression Transpiler)** is a small, readable logic language that
lives in JSON. A program declares typed inputs, named steps written as
CEL-like expressions, and the outputs to return:

```json
{
  "jet": "0.1",
  "types":   { "Order": { "price": "double", "qty": "int" } },
  "inputs":  { "orders": "list<Order>", "country": "string", "is_member": "bool = false" },
  "steps": {
    "total":       "orders.map(o => o.price * o.qty).sum()",
    "is_domestic": "country in ['DK', 'SE', 'NO']",
    "free_ship":   "is_member || total >= 500",
    "fee":         "if free_ship then 0 else if is_domestic then 39 else 99"
  },
  "outputs": ["fee", "total"]
}
```

The full language is in [SPEC.md](SPEC.md).

## How it fits together

1. **Compiler** (`compiler/`, TypeScript). The only Jet parser. It parses and
   type-checks a program and emits a typed JSON IR.
2. **Generators** turn the IR into native source with no runtime dependency.
3. **Runtimes** (one small tree-walker per language) evaluate the IR directly,
   for rules pushed live from the cloud without an app release. They never
   parse Jet source.
4. **Conformance suite** (`conformance/cases/`): shared JSON test cases that
   every generator and runtime must pass.

## Usage

Requires Node.js 22.18 or later (TypeScript runs directly, no build step).

```sh
npm install
node compiler/src/cli.ts check   examples/shipping.jet.json
node compiler/src/cli.ts compile examples/shipping.jet.json -o shipping.ir.json
node compiler/src/cli.ts run     examples/shipping.jet.json examples/shipping.inputs.json
```

## Status

v0.1 covers the basics: values, arithmetic, comparisons, `if` and list
iteration (`map`, `filter`, `all`, `any`, `sum`, `size`).
