# Jet sandbox

A static page for trying Jet in the browser. `python3 demo/build.py` writes
`dist/demo/jet-sandbox.html`: one self-contained file with the generated
`jet.js`, the examples and the sandbox host functions inlined, so it opens
straight from disk (no server, no `npm install`).

The live copy is at https://hansbinderup.github.io/jet/, rebuilt from `main`
on every push by `.github/workflows/pages.yml`.

```
demo/sandbox.html         the page (HTML, CSS and UI code) with @@ placeholders
demo/functions.js         host functions the sandbox registers (matches, fetch, ...)
demo/examples/*.json      one example each, listed in file-name order
demo/build.py             generates jet.js and fills the placeholders
demo/check-examples.mjs   loads and evaluates every example; part of npm run test:js
```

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
