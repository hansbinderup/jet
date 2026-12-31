# Use cases

Jet fits wherever logic should change without shipping new code. These are the
setups it was built for.

- **[Rules from the cloud on devices](#rules-from-the-cloud-on-devices)**: thresholds, alarms and device behavior, sent to devices while they run.
- **[Business rules without a redeploy](#business-rules-without-a-redeploy)**: pricing, shipping, discounts and eligibility, edited by the people who own them.
- **[The same answer everywhere](#the-same-answer-everywhere)**: a live preview in the browser and the final answer on the server, from one rule.
- **[Rule editors and admin pages](#rule-editors-and-admin-pages)**: underline every mistake while someone types, and reject broken rules at upload.
- **[Batch work over large lists](#batch-work-over-large-lists)**: filter, rank and total thousands of records in one call.
- **[Rules written by AI or non-developers](#rules-written-by-ai-or-non-developers)**: the type check is the safety net for rules nobody compiled.

All of them [load a rule once and evaluate it many times](how-jet-runs.md).

## Rules from the cloud on devices

Sensors, gateways or kiosks get their logic from a server. Changing a threshold
or adding a condition is an upload, not a firmware update.

**Flow:** server sends the rule → device loads it once → evaluates every reading

A rule is checked when the device loads it, so a bad upload is rejected and the
device keeps the version it has.

```json
{
  "jet": "1",
  "inputs": { "temp_c": "double", "humidity": "double", "door_open": "bool", "max_temp": "double = 8.0" },
  "steps": {
    "too_warm": "temp_c > max_temp",
    "too_damp": "humidity > 85",
    "alarm":    "too_warm || too_damp && door_open",
    "level":    "if too_warm then 'critical' else if alarm then 'warning' else 'ok'"
  },
  "outputs": ["alarm", "level"]
}
```

```json inputs
{ "temp_c": 6.5, "humidity": 91, "door_open": true }
```

The [sensor alerts](https://hansbinderup.github.io/jet/#sensor-alerts) and
[thermostat](https://hansbinderup.github.io/jet/#thermostat) examples go
further.

## Business rules without a redeploy

Shipping fees, discounts, loan checks and feature rollouts change more often than
the code around them, and often by other people than those who deploy it. The
service loads the rules from a database or a config store instead.

**Flow:** someone edits the rule → it is validated and stored → the service loads it → every request evaluates it

Typed inputs mean a rule can't read a field that doesn't exist.
[Your own functions](../../SPEC.md#5a-host-functions) let it call your code, such
as a currency lookup.

```json
{
  "jet": "1",
  "types":  { "Line": { "price": "double", "qty": "int" } },
  "inputs": { "cart": "list<Line>", "tier": "string = 'basic'" },
  "steps": {
    "subtotal": "cart.map(l => l.price * l.qty).sum()",
    "tier_pct": "if tier == 'gold' then 10 else if tier == 'silver' then 5 else 0",
    "bulk_pct": "if subtotal >= 1000 then 5 else 0",
    "discount": "round(subtotal * min(tier_pct + bulk_pct, 12) / 100, 2)",
    "total":    "subtotal - discount"
  },
  "outputs": ["subtotal", "discount", "total"]
}
```

```json inputs
{ "cart": [{ "price": 400, "qty": 2 }, { "price": 250, "qty": 1 }], "tier": "silver" }
```

See also the [tiered discount](https://hansbinderup.github.io/jet/#tiered-discount),
[loan check](https://hansbinderup.github.io/jet/#loan-check) and
[feature rollout](https://hansbinderup.github.io/jet/#feature-flag) examples.

## The same answer everywhere

A shop shows the shipping fee while the customer fills the cart, and the server
charges it at checkout. Both sides run the same rule, each in its own language:
the browser or the phone for the preview, the server for the answer that counts.

**Flow:** one rule → the browser evaluates it as the user types → the server evaluates it again on submit

Every runtime passes the same conformance suite, so the two sides agree on every
operator, including rounding and integer division. The
[shipping fee](https://hansbinderup.github.io/jet/#shipping-fee) and
[signup validation](https://hansbinderup.github.io/jet/#signup-validation)
examples work this way.

## Rule editors and admin pages

`validate` returns every problem in a rule at once, with its position and a hint,
so an editor can underline them all while someone types.

**Flow:** the editor validates as the user types → the upload endpoint validates again → only valid rules are sent out

```js
import { validate } from "@jet-lang/runtime";

const problems = validate(ruleText);
// [{ code: "unknown_name", message: "unknown name 'totl'", path: "steps.fee",
//    line: 1, column: 4, hint: "did you mean 'total'?" }]
```

This rule has a typo, so it fails to load. Press **Try it** to see how the
sandbox reports it.

```json load-error
{
  "jet": "1",
  "inputs": { "total": "double" },
  "steps": { "fee": "if totl >= 500 then 0 else 39" },
  "outputs": ["fee"]
}
```

The [Jet sandbox](https://hansbinderup.github.io/jet/#sandbox) is such an editor,
and its [form](https://hansbinderup.github.io/jet/#build) builds rules without
showing any JSON.

## Batch work over large lists

One evaluation can work through a whole report: all orders of the day, every
sensor in a building, the lines of an invoice. Ten thousand records take
[1 to 25 milliseconds](performance.md), depending on the runtime.

**Flow:** load the rule once → evaluate it per batch, file or tenant

```json
{
  "jet": "1",
  "types":  { "Order": { "id": "string", "country": "string", "amount": "double", "paid": "bool" } },
  "inputs": { "orders": "list<Order>", "min_amount": "double = 100.0" },
  "steps": {
    "open":      "orders.filter(o => !o.paid)",
    "large":     "open.filter(o => o.amount >= min_amount)",
    "owed":      "open.map(o => o.amount).sum()",
    "countries": "open.map(o => o.country).distinct()",
    "chase":     "large.sort_by(o => -o.amount).map(o => o.id)"
  },
  "outputs": ["owed", "countries", "chase"]
}
```

```json inputs
{ "orders": [
  { "id": "A1", "country": "DK", "amount": 250, "paid": false },
  { "id": "A2", "country": "SE", "amount": 80,  "paid": false },
  { "id": "A3", "country": "DK", "amount": 900, "paid": true },
  { "id": "A4", "country": "NO", "amount": 410, "paid": false }
] }
```

## Rules written by AI or non-developers

A rule written by an AI assistant, or by someone who doesn't write code, still
has to be right before it runs. Jet checks every name and type when the rule
loads, so a misspelled field fails at upload with a clear message, not in
production.

**Flow:** describe the rule → an assistant or the form writes it → `validate` checks it → try it in the sandbox → upload

The repository ships an AI skill for this. See
[Writing rules with AI](writing-with-ai.md).
