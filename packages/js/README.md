# @jet-lang/runtime

The JavaScript runtime for [Jet](https://github.com/hansbinderup/jet): readable,
CEL-like rules written in JSON, loaded and type-checked at runtime. One ES
module, no dependencies, with TypeScript types. Runs in modern browsers and
Node.js 20+.

```sh
npm install @jet-lang/runtime
```

```js
import { Program, JetError, JetRuntimeError } from "@jet-lang/runtime";

try {
  const rules = new Program({
    jet: "0.1",
    inputs: { total: "double", is_member: "bool = false" },
    steps: { fee: "if is_member || total >= 500 then 0 else 39" },
    outputs: ["fee"],
  });

  rules.evaluate({ total: 120 });   // { fee: 39 }
} catch (e) {
  // JetError: the rule failed to load. JetRuntimeError: the inputs failed to evaluate.
  if (!(e instanceof JetError || e instanceof JetRuntimeError)) throw e;
  console.error(e.message);
}
```

- [JavaScript guide](https://github.com/hansbinderup/jet/blob/main/docs/languages/javascript.md)
- [Language reference](https://github.com/hansbinderup/jet/blob/main/SPEC.md)
- [Try it in the browser](https://hansbinderup.github.io/jet/)

This module is generated from the Jet repository; report issues and send
changes there.
