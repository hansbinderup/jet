# Use cases

Jet fits wherever logic should change without shipping new code: the rule
lives as data, and the app loads it and evaluates it. These are the setups it
was built for.

- **[Rules from the cloud on devices](#rules-from-the-cloud-on-devices)**: thresholds, alarms and device behavior, sent to devices while they run.
- **[Business rules without a redeploy](#business-rules-without-a-redeploy)**: pricing, shipping, discounts and eligibility, edited by the people who own them.
- **[The same answer everywhere](#the-same-answer-everywhere)**: a live preview in the browser and the final answer on the server, from one rule.
- **[Rule editors and admin pages](#rule-editors-and-admin-pages)**: underline every mistake while someone types, and reject broken rules at upload.
- **[Batch work over large lists](#batch-work-over-large-lists)**: filter, rank and total thousands of records in one call.
- **[Rules written by AI or non-developers](#rules-written-by-ai-or-non-developers)**: the type check is the safety net for rules nobody compiled.

All of them follow the same pattern: load a rule once, then evaluate it many
times. [How Jet runs](how-jet-runs.md) explains it and shows a small cache in
each language.

## Rules from the cloud on devices

A fleet of devices, such as sensors, gateways or kiosks, gets its logic from
a server. The server sends the rule as JSON, and the device loads it with the
Jet runtime for its language and evaluates it on every reading. Changing a
threshold or adding a condition is an upload, not a firmware update.

**Flow:** server → device downloads the rule → load once → evaluate on every
reading.

**What helps:** the C++ and Rust runtimes are one file each with one JSON
dependency. Rules are checked when the device loads them, so a bad upload is
rejected and the device keeps the version it has.

```json
{
  "jet": "0.1",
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

Shipping fees, discount tiers, loan checks and feature rollouts change more
often than the code around them, and the people who own them are often not
the people who deploy the service. With Jet the service loads the rules from
a database or a config store, and an update takes effect when the service
loads the new version.

**Flow:** someone edits the rule → it is validated and stored → the service
loads the new version → every request evaluates it.

**What helps:** typed inputs and records, so a rule can't read a field that
doesn't exist. Host functions let the rule call your own code, such as a
currency lookup.

```json
{
  "jet": "0.1",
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

A shop shows the shipping fee while the customer fills the cart, and the
server charges it at checkout. A form shows which fields are wrong before it
is sent, and the server checks them again. With Jet both sides run the same
rule: JavaScript in the browser, or Kotlin, Swift or Dart (Flutter) in the phone app,
for the preview, and C++, .NET, Python, Rust, Kotlin, Swift or Dart on the server for
the answer that counts.

**Flow:** one rule → the browser evaluates it as the user types → the server
evaluates it again on submit.

**What helps:** every runtime passes the same conformance suite, so the two
sides agree on every operator, including rounding and integer division. The
[shipping fee](https://hansbinderup.github.io/jet/#shipping-fee) and
[signup validation](https://hansbinderup.github.io/jet/#signup-validation)
examples work this way.

## Rule editors and admin pages

When people write rules in your product, they need to see their mistakes
right away. `validate` returns every problem in a rule at once, with the
step, line, column and a hint, so an editor can underline all of them while
someone types. Run it again on upload, so a broken rule never reaches an app.

**Flow:** the editor calls `validate` as the user types → the upload endpoint
validates again → only valid rules are stored and sent out.

```js
import { validate } from "@jet-lang/runtime";

const problems = validate(ruleText);
// [{ code: "unknown_name", message: "unknown name 'totl'", path: "steps.fee",
//    line: 1, column: 4, hint: "did you mean 'total'?" }]
```

This rule has a typo, so it fails to load. Press **Try it** to see how the
playground reports it.

```json load-error
{
  "jet": "0.1",
  "inputs": { "total": "double" },
  "steps": { "fee": "if totl >= 500 then 0 else 39" },
  "outputs": ["fee"]
}
```

The [Jet sandbox](https://hansbinderup.github.io/jet/) is itself such an
editor, built on the JavaScript runtime. Its rule
[builder](https://hansbinderup.github.io/jet/#build) shows how a form-based
editor can produce Jet rules for people who don't want to write expressions.

## Batch work over large lists

Jet's list functions (`filter`, `map`, `sort_by`, `sum`, `count` and more)
work on lists of records, so one evaluation can process a whole report: all
orders of the day, every sensor in a building, the lines of an invoice. The
loaded rule runs over ten thousand records in about 5 to 20 milliseconds, depending on the runtime, so reports and
scheduled jobs can call it for each batch.

**Flow:** load the rule once → evaluate it per batch, file or tenant.

```json
{
  "jet": "0.1",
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

A rule that was written by an AI assistant or by someone who doesn't write
code still has to be right before it runs. Jet checks every name and type
when the rule loads, so a misspelled field or a string compared to a number
fails at upload with a clear message, not in production.

**Flow:** describe the rule → an assistant or the builder writes it →
`validate` checks it → try it in the playground → upload.

The repository ships an AI skill for this. See
[Writing rules with AI](writing-with-ai.md).
