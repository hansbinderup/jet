# @jet-lang/runtime

The JavaScript runtime for [Jet](https://github.com/hansbinderup/jet): readable,
CEL-like rules written in JSON, loaded and type-checked at runtime. One ES
module, no dependencies, with TypeScript types. Runs in modern browsers and
Node.js 20+.

```sh
npm install @jet-lang/runtime
```

```js
import { Program } from "@jet-lang/runtime";

const rules = new Program({   // throws JetError if the rule is broken
  jet: "1",
  inputs: { total: "double", is_member: "bool = false" },
  steps: { fee: "if is_member || total >= 500 then 0 else 39" },
  outputs: ["fee"],
});

rules.evaluate({ total: 120 });   // { fee: 39 }, or throws JetRuntimeError on bad inputs
```

Both calls can throw. The guide's
[Errors](https://github.com/hansbinderup/jet/blob/main/docs/languages/javascript.md#errors)
section shows how to catch them.

- [JavaScript guide](https://github.com/hansbinderup/jet/blob/main/docs/languages/javascript.md)
- [Language reference](https://github.com/hansbinderup/jet/blob/main/SPEC.md)
- [Try it in the browser](https://hansbinderup.github.io/jet/#sandbox)

This module is generated from the Jet repository; report issues and send
changes there.
