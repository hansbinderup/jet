# Jet sandbox

A static page for trying Jet in the browser. `python3 demo/build.py` writes
`dist/demo/jet-sandbox.html`: one self-contained file with the generated
`jet.js`, the examples and the sandbox host functions inlined, so it opens
straight from disk (no server, no `npm install`).

The live copy is at https://hansbinderup.github.io/jet/, rebuilt from `main`
on every push by `.github/workflows/pages.yml`.

```
demo/sandbox.html         the page: markup and CSS, with @@ placeholders
demo/app/*.js             the page's scripts (one module scope, order in build.py):
                            common.js      highlighting, JSON formatting, the code editor
                            result.js      output rendering and the Pretty / JSON toggle
                            playground.js  the Examples view
                            builder.js     the Build your own view
                            reference.js   the Reference view, rendered from spec/jet.spec.json
                            main.js        views and routing
demo/functions.js         host functions the sandbox registers (matches, fetch, ...)
demo/examples/*.json      one example each, listed in file-name order
demo/build.py             generates jet.js and fills the placeholders
demo/check-examples.mjs   loads and evaluates every example; part of npm run test:js
```

The page has three views, each with a link of its own:

* **Examples** (`#<example-id>`, or `#s=...` for a shared edit): the raw rule and
  inputs in editors, with outputs shown as a table or as JSON.
* **Build your own** (`#build`, or `#build=...` for a shared rule): a form for
  inputs, steps and record types that writes the JSON and shows each step's
  value or error as you type. "Remix in builder" opens any example here.
* **Reference** (`#reference`, `#reference/<function>`): every operator and
  function from `spec/jet.spec.json`, so a new spec entry shows up without
  touching the page.

## Adding an example

Add `demo/examples/NN-some-name.json`:

```json
{
  "title": "Shown in the sidebar",
  "category": "Sidebar group, e.g. Devices",
  "summary": "One or two sentences shown above the editors.",
  "functions": ["matches"],
  "program": { "jet": "0.1", "inputs": {}, "steps": {}, "outputs": [] },
  "inputs": {}
}
```

`functions` is optional and documents which sandbox host functions the
example uses. A link ending in `#some-name` (for example
`https://hansbinderup.github.io/jet/#some-name`) opens the example
directly. Examples in the `Errors` category are expected to fail (a file name
containing `load` must fail to load, any other must fail at evaluation); every
other example must evaluate. Run `npm run test:js` to check.

The page follows a dark developer-tool style (JetBrains Mono and IBM Plex
Sans, a green run accent), picked with the
[ui-ux-pro-max](https://github.com/nextlevelbuilder/ui-ux-pro-max-skill)
design system generator.
